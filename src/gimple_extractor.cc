// This is the first gcc header to be included

#include <algorithm>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "gcc-plugin.h"
#include "plugin-version.h"
#include "tree.h"
#include "tree-pretty-print.h"

#include "gimple_extractor.h"
#include "gimple_tree_dump.h"
#include "data_formatter.h"
#include "data_utils.h"
#include "diagnostic.h"
#include "cgraph.h"
#include "ext/base64.h"


// We must assert that this plugin is GPL compatible
int plugin_is_GPL_compatible;

Config config;
UnitStats unit_stats;


static struct plugin_info my_gcc_plugin_info = {
    "1.0",
    "This is a gimple extractor plugin to extract gimple instructions" 
};

namespace
{
const pass_data gimple_extractor_pass_data = {
    GIMPLE_PASS,
    "gimple_extractor_pass", /* name */
    OPTGROUP_NONE,         /* optinfo_flags */
    TV_NONE,               /* tv_id */
    PROP_gimple_any | PROP_ssa, /* properties_required */
    0,                     /* properties_provided */
    0,                     /* properties_destroyed */
    0,                     /* todo_flags_start */
    0                      /* todo_flags_finish */
};

static std::string type_as_string(tree type) {
    if (!type) {
        return "(null)";
    }

    // Use GCC's built-in function to print the type as a string
    const char *type_str = print_generic_expr_to_str(type);

    return type_str ? std::string(type_str) : "(unknown)";
}


static void gimple_logger(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    char buf[4096];
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    inform(UNKNOWN_LOCATION, "Gimple-Extractor: %s", buf);
}


struct gimple_extractor_pass : gimple_opt_pass
{
    gimple_extractor_pass (gcc::context *ctx)
        : gimple_opt_pass (gimple_extractor_pass_data, ctx)
    {
    }

    virtual unsigned int
    execute (function *fun) override
    {
        // function *fun
        // `struct GTY(()) function` defined in gcc-10.1.0/gcc/function.h

        unit_stats.seen++;

        function_data_t fn_data;
        fn_data.fn_name = function_name (fun);
        fn_data.fn_unique_id = "::" + fn_data.fn_name;

        gimple_logger("=> %s", fn_data.fn_name.c_str());

        {
            expanded_location xloc
                = expand_location (fun->function_start_locus);
            fn_data.fn_start_line_no = xloc.line;
            fn_data.fn_end_line_no
                = expand_location (fun->function_end_locus).line;

            if (xloc.file) 
            {
                fn_data.fn_filename = xloc.file;
            } 
            else 
            {
                if (current_function_decl) 
                {
                    const char *source_filename = DECL_SOURCE_FILE(current_function_decl);
                    if (source_filename)
                        fn_data.fn_filename = source_filename;
                }
            }
        }

        if (fn_data.fn_filename.size () == 0)
            {
                unit_stats.skipped_nofile++;
                return 0;
            }

        fn_data.fn_filename = get_full_path(fn_data.fn_filename, true);

        if (!starts_with(fn_data.fn_filename, config.source_path)) 
            {
                unit_stats.skipped_outside++;
                return 0;
            }

        if (contains_string(config.skip_functions, fn_data.fn_name) == true)
            {
                unit_stats.skipped_listed++;
                return 0;
            }

        try
            {

        // function tree data
        {
            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (fun->decl, dvalues);

            tvalue.values = dvalues;
            fn_data.fn_decl = tvalue;
        }

        // function args tree data
        if (DECL_ARGUMENTS (fun->decl))
            {
                tree arg;
                for (arg = DECL_ARGUMENTS (fun->decl); arg;
                     arg = DECL_CHAIN (arg))
                    {
                        fn_arg_variable_t var;

                        tree def = ssa_default_def (fun, arg);
                        if (def)
                            {
                                {
                                    tree_value_t tvalue;
                                    std::vector<data_value_t> dvalues;

                                    get_tree_data_values (TREE_TYPE (def),
                                                          dvalues);
                                    tvalue.values = dvalues;

                                    var.var_type = tvalue;
                                }

                                {
                                    tree_value_t tvalue;
                                    std::vector<data_value_t> dvalues;

                                    get_tree_data_values (def, dvalues);
                                    tvalue.values = dvalues;

                                    var.var_def = tvalue;
                                }

                                {
                                    tree_value_t tvalue;
                                    std::vector<data_value_t> dvalues;

                                    get_tree_data_values (SSA_NAME_VAR (def),
                                                          dvalues);
                                    tvalue.values = dvalues;

                                    var.var_ssa_name_var = tvalue;
                                }
                            }

                        {
                            tree_value_t tvalue;
                            std::vector<data_value_t> dvalues;

                            data_value_t dvalue;
                            get_basic_tree_node_info (arg, dvalue);

                            print_declaration (arg, dvalues, dvalue);
                            tvalue.values = dvalues;

                            var.var_declaration = tvalue;
                        }

                        tree_value_t tvalue;
                        std::vector<data_value_t> dvalues;

                        get_tree_data_values (arg, dvalues);
                        tvalue.values = dvalues;

                        var.arg = tvalue;
                        fn_data.fn_args.push_back (var);

                        // function arg hash for uniquely identify
                        // function overloading
                        const char *arg_name = nullptr;

                        tree arg_name_tree = DECL_NAME(arg);

                        if (arg_name_tree != NULL_TREE &&
                            TREE_CODE(arg_name_tree) == IDENTIFIER_NODE) {
                            arg_name = IDENTIFIER_POINTER(arg_name_tree);
                        }

                        tree arg_type = TREE_TYPE(arg);

                        std::string arg_name_str = arg_name ? arg_name : "(unnamed)";
                        std::string arg_type_str = arg_type ? type_as_string(arg_type) : "(unknown type)";

                        fn_data.fn_unique_id += "::" + remove_spaces(arg_type_str);
                        fn_data.fn_unique_id += "::" + remove_spaces(arg_name_str);
                    }
            }

        if (fun->local_decls)
            {
                tree arg;
                unsigned i;
                // unsigned len = vec_safe_length (fun->local_decls);
                FOR_EACH_LOCAL_DECL (fun, i, arg)
                {
                    if (arg)
                        {
                            fn_local_variable_t var;

                            {
                                tree_value_t tvalue;
                                std::vector<data_value_t> dvalues;

                                get_tree_data_values (arg, dvalues);
                                tvalue.values = dvalues;

                                var.arg = tvalue;
                            }

                            {
                                tree_value_t tvalue;
                                std::vector<data_value_t> dvalues;

                                data_value_t dvalue;
                                get_basic_tree_node_info (arg, dvalue);

                                print_declaration (arg, dvalues, dvalue);
                                tvalue.values = dvalues;

                                var.var_declaration = tvalue;
                            }

                            fn_data.fn_local_variables.push_back (var);
                        }
                }
            }

        if (gimple_in_ssa_p (fun))
            {
                unsigned i;
                tree name;
                FOR_EACH_SSA_NAME (i, name, fun)
                {
                    if (!SSA_NAME_VAR (name))
                        {
                            fn_ssa_variable_t var;

                            {
                                tree_value_t tvalue;
                                std::vector<data_value_t> dvalues;

                                get_tree_data_values (TREE_TYPE (name),
                                                      dvalues);

                                tvalue.values = dvalues;
                                var.var_type = tvalue;
                            }

                            {
                                tree_value_t tvalue;
                                std::vector<data_value_t> dvalues;

                                get_tree_data_values (name, dvalues);
                                tvalue.values = dvalues;

                                var.arg = tvalue;
                            }

                            fn_data.fn_ssa_variables.push_back (var);
                        }
                }
            }

        for (unsigned i = 1; i < fun->gimple_df->ssa_names->length (); ++i)
            {
                tree name = ssa_name (i);
                if (name)
                    {
                        tree_value_t tvalue;
                        std::vector<data_value_t> dvalues;

                        get_tree_data_values (name, dvalues);

                        tvalue.values = dvalues;
                        fn_data.fn_ssa_names.push_back (tvalue);
                    }
            }

        edge e;
        edge_iterator ei;
        basic_block bb;

        std::vector<gimple_stmt_data> stmt_data_list;
        std::vector<basicblock_t> basic_block_list;

        FOR_EACH_BB_FN (bb, fun)
        {
            gimple_bb_info *bb_info = &bb->il.gimple;
            std::vector<int> bb_edges;

            FOR_EACH_EDGE (e, ei, bb->succs)
            {
                basic_block succ_bb = e->dest;
                bb_edges.push_back (succ_bb->index);
            }

            basicblock_t bb_data;
            bb_data.bb_index = bb->index;
            bb_data.bb_edges = bb_edges;

            dump_phi_nodes (bb, bb_data);

            gimple_stmt_iterator i;
            for (i = gsi_start (bb_info->seq); !gsi_end_p (i); gsi_next (&i))
                {
                    gimple *gs = gsi_stmt (i);
                    /* Skip debug statements (GIMPLE_DEBUG: debug binds, etc.) */
                    if (is_gimple_debug (gs))
                        continue;
                    gimple_stmt_data stmt_data
                        = gimple_tuple_to_stmt_data (gs, bb->index, bb_edges);
                    stmt_data_list.push_back (stmt_data);
                }

            basic_block_list.push_back (bb_data);
        }

        std::string fn_extract_dump = function_to_string_dump (
            stmt_data_list, basic_block_list, fn_data, config.data_format);

        write_function_to_file (fn_data.fn_filename, fn_data.fn_name,
                                fn_data.fn_unique_id, fn_extract_dump);
        unit_stats.written++;
            }
        catch (const std::exception &e)
            {
                unit_stats.failed++;
                if (unit_stats.errors.size () < 20)
                    unit_stats.errors.push_back (fn_data.fn_name + ": " + e.what ());
                gimple_logger ("ERROR extracting %s: %s",
                               fn_data.fn_name.c_str (), e.what ());
            }
        catch (...)
            {
                unit_stats.failed++;
                if (unit_stats.errors.size () < 20)
                    unit_stats.errors.push_back (fn_data.fn_name + ": unknown error");
                gimple_logger ("UNKNOWN ERROR extracting %s",
                               fn_data.fn_name.c_str ());
            }

        return 0;
    }

    virtual gimple_extractor_pass *
    clone () override
    {
        return new gimple_extractor_pass (*this);
    }
};
}

// Called by GCC at the end of every compile unit.
static void
finish_unit_callback (void * /*gcc_data*/, void * /*user_data*/)
{
    write_receipt ();
}

int
plugin_init (struct plugin_name_args *plugin_info,
             struct plugin_gcc_version *version)
{
    if (!plugin_default_version_check (version, &gcc_version))
        {
            std::cerr << "This GCC plugin is for version "
                      << GCCPLUGIN_VERSION_MAJOR << "."
                      << GCCPLUGIN_VERSION_MINOR << "\n";
            return 1;
        }

    register_callback (plugin_info->base_name,
                       /* event */ PLUGIN_INFO,
                       /* callback */ NULL,
                       /* user_data */ &my_gcc_plugin_info);

    struct register_pass_info pass_info;

    // g is the global GCC context declared in context.h (included via gimple_extractor.h)
    pass_info.pass = new gimple_extractor_pass (g);
    pass_info.reference_pass_name = "ssa";
    pass_info.ref_pass_instance_number = 1;
    pass_info.pos_op = PASS_POS_INSERT_AFTER;

    for (int i = 0; i < plugin_info->argc; i++)
        {
            std::string key = std::string(plugin_info->argv[i].key);
            std::string val = std::string(plugin_info->argv[i].value);

            if (key == "source_path") {
                config.source_path = val;
                config.source_path = get_full_path(config.source_path, true);
            }

            if (key == "output_path") {
                config.output_path = val;
                std::string full = get_full_path(config.output_path, false);
                if (!full.empty())
                    config.output_path = full;
            }

            if (key == "data_format") {
                if (val == "json")
                    config.data_format = "json";

                if (val == "msgpack")
                    config.data_format = "msgpack";
            }

            if (key == "skip_functions") {
                config.skip_functions = split_string_by_comma(val);
            }

            if (key == "receipt_file") {
                config.receipt_file = val;
            }

            if (key == "unit") {
                config.unit = val;
            }
        }

    if (version && version->basever)
        config.gcc_version = version->basever;

    if (!config.receipt_file.empty ())
        register_callback (plugin_info->base_name, PLUGIN_FINISH_UNIT,
                           finish_unit_callback, NULL);

    register_callback (plugin_info->base_name, PLUGIN_PASS_MANAGER_SETUP, NULL,
                       &pass_info);

    return 0;
}


bool contains_string(const std::vector<std::string>& vec, const std::string& search_str) {
    return std::find(vec.begin(), vec.end(), search_str) != vec.end();
}


std::vector<std::string> split_string_by_comma(const std::string& str) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;

    while (std::getline(ss, token, ',')) {
        tokens.push_back(token);
    }
    return tokens;
}


static std::string
json_escape (const std::string &s)
{
    std::string out;
    for (unsigned char c : s)
        {
            switch (c)
                {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20)
                        {
                            char buf[8];
                            snprintf (buf, sizeof (buf), "\\u%04x", c);
                            out += buf;
                        }
                    else
                        out += (char) c;
                }
        }
    return out;
}

// One JSON receipt per compile unit, written to a temporary name and renamed so a
// crash never leaves a half-written receipt. No receipt for a compile means the
// plugin did not run to the end of that unit (never loaded, or the compiler died).
void
write_receipt ()
{
    if (config.receipt_file.empty ())
        return;

    const UnitStats &u = unit_stats;
    std::ostringstream os;
    os << "{\n"
       << "  \"schema\": \"eptakode.cxx-receipt/1\",\n"
       << "  \"unit\": \"" << json_escape (config.unit) << "\",\n"
       << "  \"gcc_version\": \"" << json_escape (config.gcc_version) << "\",\n"
       << "  \"data_format\": \"" << config.data_format << "\",\n"
       << "  \"source_path\": \"" << json_escape (config.source_path) << "\",\n"
       << "  \"functions_seen\": " << u.seen << ",\n"
       << "  \"functions_written\": " << u.written << ",\n"
       << "  \"functions_failed\": " << u.failed << ",\n"
       << "  \"functions_skipped\": {\"outside_source_path\": " << u.skipped_outside
       << ", \"skip_functions\": " << u.skipped_listed
       << ", \"no_source_file\": " << u.skipped_nofile << "},\n"
       << "  \"errors\": [";
    for (size_t i = 0; i < u.errors.size (); i++)
        os << (i ? ", " : "") << "\"" << json_escape (u.errors[i]) << "\"";
    os << "]\n}\n";

    std::string tmp = config.receipt_file + ".tmp";
    {
        std::ofstream f (tmp);
        if (!f.is_open ())
            {
                gimple_logger ("cannot write receipt %s", tmp.c_str ());
                return;
            }
        f << os.str ();
    }
    if (rename (tmp.c_str (), config.receipt_file.c_str ()) != 0)
        gimple_logger ("cannot move receipt into place: %s",
                       config.receipt_file.c_str ());
}

void
write_function_to_file (const std::string &filename,
                        const std::string &function_name,
                        const std::string &function_unique_id,
                        const std::string &function_extract_dump)
{
    std::string output_path = config.output_path;
    if (!ends_with_char (output_path, '/'))
        output_path += '/';

    std::string output_filename_without_source_path
        = filename.substr (config.source_path.size ());

    if (starts_with_char (output_filename_without_source_path, '/'))
        output_filename_without_source_path = output_filename_without_source_path.substr (1);

    std::replace (output_filename_without_source_path.begin (),
                  output_filename_without_source_path.end (), '.', '_');

    std::string output_function_name = function_name;
    std::replace (output_function_name.begin (), output_function_name.end (),
                  ':', '_');
    std::replace (output_function_name.begin (), output_function_name.end (),
                  '~', '_');

    std::string output_dir_path = output_path + output_filename_without_source_path;

    if (!create_directories (output_dir_path))
        {
            throw std::runtime_error (
                "Error creating extract directory: " + output_dir_path);
        }

    // Use URL-safe base64 encoding for filenames (replaces + with -, / with _)
    std::string unique_suffix = base64_encode (function_unique_id, true);

    std::string output_full_path
        = output_dir_path + "/" + output_function_name + "-" + unique_suffix + "."
          + config.data_format;

    // Handle filename collisions by appending a counter
    struct stat st;
    int counter = 0;
    std::string candidate_path = output_full_path;
    while (stat (candidate_path.c_str (), &st) == 0)
        {
            counter++;
            candidate_path
                = output_dir_path + "/" + output_function_name + "-" + unique_suffix
                  + "_" + std::to_string (counter) + "." + config.data_format;
        }

    std::ofstream jsonfile;
    jsonfile.open (candidate_path);
    if (!jsonfile.is_open ())
        {
            throw std::runtime_error (
                "Error opening file for writing: " + candidate_path);
        }
    jsonfile << function_extract_dump;
    jsonfile.close ();
}

gimple_stmt_data
gimple_tuple_to_stmt_data (gimple *g, int bb_index, std::vector<int> &bb_edges)
{

    gimple_stmt_data stmt_data;
    // stmt_data.function_name = function_name;

    stmt_data.gimple_stmt_code = gimple_code (g);
    stmt_data.gimple_stmt_code_str
        = gimple_code_name[stmt_data.gimple_stmt_code];

    /*
        enum tree_code gimple_expr_code (gimple stmt)
        Return the tree code for the expression computed by STMT. This is only
       meaningful for GIMPLE_CALL, GIMPLE_ASSIGN and GIMPLE_COND. If STMT is
       GIMPLE_CALL, it will return CALL_EXPR. For GIMPLE_COND, it returns the
       code of the comparison predicate. For GIMPLE_ASSIGN it returns the code
       of the operation performed by the RHS of the assignment.

        Alternatively not accurate results
        stmt_data.gimple_stmt_expr_code = (enum tree_code)g->subcode;
        stmt_data.gimple_stmt_expr_code_str =
       get_tree_code_name(stmt_data.gimple_stmt_expr_code);

    */
    stmt_data.gimple_stmt_expr_code = gimple_expr_code (g);
    stmt_data.gimple_stmt_expr_code_str
        = get_tree_code_name (stmt_data.gimple_stmt_expr_code);

    // stmt_data.has_substatements = bool_cast (gimple_has_substatements (g));

    if (gimple_has_location (g))
        {
            stmt_data.filename = gimple_filename (g);
            stmt_data.lineno = gimple_lineno (g);
        }

    // stmt_data.has_register_or_memory_operands = bool_cast (gimple_has_ops (g));
    // stmt_data.has_memory_operands = bool_cast (gimple_has_mem_ops (g));

    stmt_data.basic_block_index = bb_index;
    stmt_data.basic_block_edges = bb_edges;

    stmt_data.gimple_num_ops = gimple_num_ops (g);

    get_gimple_mem_ops (g, stmt_data);
    gimple_tuple_arg_values (g, stmt_data);

    return stmt_data;
}

const std::string
bool_cast (const bool b)
{
    return b ? "true" : "false";
}

gimple_phi_t
dump_gimple_phi (const gphi *phi)
{
    gimple_phi_t phi_data;

    size_t i;
    tree lhs = gimple_phi_result (phi);

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (lhs, dvalues);

        tvalue.values = dvalues;
        phi_data.phi_lhs = tvalue;
    }

    for (i = 0; i < gimple_phi_num_args (phi); i++)
        {
            gimple_phi_rhs_t gimple_phi_rhs;

            if (gimple_phi_arg_has_location ((gphi*)phi, i))
                {

                    location_t loc = gimple_phi_arg_location ((gphi*)phi, i);
                    expanded_location xloc = expand_location (loc);
                    gimple_phi_rhs.line = xloc.line;
                    gimple_phi_rhs.column = xloc.column;
                }

            basic_block src = gimple_phi_arg_edge ((gphi*)phi, i)->src;
            gimple_phi_rhs.basic_block_src_index = src->index;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (gimple_phi_arg_def ((gphi*)phi, i), dvalues);

            tvalue.values = dvalues;
            gimple_phi_rhs.phi_rhs = tvalue;

            phi_data.gimple_phi_rhs_list.push_back (gimple_phi_rhs);
        }

    return phi_data;
}

void
dump_phi_nodes (basic_block bb, basicblock_t &bb_data)
{
    gphi_iterator i;

    for (i = gsi_start_phis (bb); !gsi_end_p (i); gsi_next (&i))
        {
            gphi *phi = i.phi ();
            if (!virtual_operand_p (gimple_phi_result (phi)))
                {
                    gimple_phi_t gimple_phi = dump_gimple_phi (phi);
                    bb_data.phis.push_back (gimple_phi);
                }
        }
}

void
append_simple_value (std::vector<data_value_t> &dvalues, data_value_t &dvalue,
                     std::string value)
{
    data_value_t v = dvalue;
    v.value_type = "simple";
    v.simple_data_value = value;
    dvalues.push_back (v);
}

void
append_complex_value (std::vector<data_value_t> &dvalues, data_value_t &dvalue,
                      std::vector<data_value_t> &complex_dvalues)
{
    data_value_t v = dvalue;
    v.value_type = "complex";
    v.complex_data_values = complex_dvalues;
    dvalues.push_back (v);
}

void
get_basic_tree_node_info (tree tree_node, data_value_t &dvalue)
{
    if (tree_node == NULL_TREE)
        {
            dvalue.code = ERROR_MARK;
            dvalue.code_class = "";
            dvalue.code_name = "NULL";
            return;
        }

    dvalue.code = TREE_CODE (tree_node);
    dvalue.code_class = TREE_CODE_CLASS_STRING (TREE_CODE_CLASS (dvalue.code));
    dvalue.code_name = get_tree_code_name (dvalue.code);
    // dvalue.is_expr = EXPR_P (tree_node);

    if (EXPR_HAS_LOCATION (tree_node))
        {
            location_t loc = EXPR_LOCATION (tree_node);
            expanded_location xloc = expand_location (loc);

            if (xloc.file)
                dvalue.location_file = xloc.file;

            dvalue.location_line = xloc.line;
            dvalue.location_column = xloc.column;
        }
}

void
ppp_tree_identifier (std::vector<data_value_t> &dvalues, data_value_t &dvalue,
                     tree id)
{
    // if (pp_translate_identifiers(pp)) {
    //     const char *text = identifier_to_locale(IDENTIFIER_POINTER(id));
    //     pp_append_text(dvalues, dvalue, text, text + strlen(text));
    // } else

    std::string text;
    text.assign (IDENTIFIER_POINTER (id), IDENTIFIER_LENGTH (id));
    append_simple_value (dvalues, dvalue, text);
}

void
dump_decl_name (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    if (node == NULL_TREE)
        return;

    tree name = DECL_NAME (node);
    if (name)
        {
            if (HAS_DECL_ASSEMBLER_NAME_P (node)
                && DECL_ASSEMBLER_NAME_SET_P (node))
                {
                    ppp_tree_identifier (dvalues, dvalue,
                                         DECL_ASSEMBLER_NAME_RAW (node));
                }

            /* For -fcompare-debug don't dump DECL_NAMELESS names at all,
               -g might have created more fancy names and their indexes
               could get out of sync.  Usually those should be DECL_IGNORED_P
               too, SRA can create even non-DECL_IGNORED_P DECL_NAMELESS fancy
               names, let's hope those never get out of sync after doing the
               dump_fancy_name sanitization.  */
            else if (DECL_NAMELESS (node) && DECL_IGNORED_P (node))
                {
                    name = NULL_TREE;
                }

            /* For DECL_NAMELESS names look for embedded uids in the
               names and sanitize them for TDF_NOUID.  */
            else if (DECL_NAMELESS (node))
                {
                    dump_fancy_name (dvalues, dvalue, name);
                }

            else
                {
                    ppp_tree_identifier (dvalues, dvalue, name);
                }
        }

    // char uid_sep = (flags & TDF_GIMPLE) ? '_' : '.';
    char uid_sep = '_';

    if (name == NULL_TREE)
        {
            if (TREE_CODE (node) == LABEL_DECL && LABEL_DECL_UID (node) != -1)
                {
                    append_simple_value (
                        dvalues, dvalue,
                        "L" + std::to_string (uid_sep)
                            + std::to_string ((int)LABEL_DECL_UID (node)));
                }

            else if (TREE_CODE (node) == DEBUG_EXPR_DECL)
                {
                    append_simple_value (
                        dvalues, dvalue,
                        "D#" + std::to_string (DEBUG_TEMP_UID (node)));
                }
            else
                {
                    char c = TREE_CODE (node) == CONST_DECL ? 'C' : 'D';
                    append_simple_value (
                        dvalues, dvalue,
                        std::to_string (c) + std::to_string (uid_sep)
                            + std::to_string (DECL_UID (node)));
                }
        }
    if (DECL_PT_UID (node) != DECL_UID (node))
        {
            append_simple_value (dvalues, dvalue,
                                 "ptD." + std::to_string (DECL_PT_UID (node)));
        }
}

void
print_declaration (tree t, std::vector<data_value_t> &dvalues,
                   data_value_t &dvalue)
{
    if (t == NULL_TREE)
        return;

    int spc = 1;
    INDENT (dvalues, dvalue, spc);

    if (TREE_CODE (t) == NAMELIST_DECL)
        {
            ppp_string (dvalues, dvalue, "namelist ");
            dump_decl_name (t, dvalues, dvalue);
            ppp_semicolon (dvalues, dvalue);
            return;
        }

    if (TREE_CODE (t) == TYPE_DECL)
        {
            ppp_string (dvalues, dvalue, "typedef ");
        }

    if (CODE_CONTAINS_STRUCT (TREE_CODE (t), TS_DECL_WRTL) && DECL_REGISTER (t))
        ppp_string (dvalues, dvalue, "register ");

    if (TREE_PUBLIC (t) && DECL_EXTERNAL (t))
        {
            ppp_string (dvalues, dvalue, "extern ");
        }
    else if (TREE_STATIC (t))
        {
            ppp_string (dvalues, dvalue, "static ");
        }

    /* Print the type and name.  */
    if (TREE_TYPE (t) && TREE_CODE (TREE_TYPE (t)) == ARRAY_TYPE)
        {
            tree tmp;

            /* Print array's type.  */
            tmp = TREE_TYPE (t);
            while (TREE_CODE (TREE_TYPE (tmp)) == ARRAY_TYPE)
                {
                    tmp = TREE_TYPE (tmp);
                }
            get_tree_data_values (TREE_TYPE (tmp), dvalues);

            /* Print variable's name.  */
            ppp_space (dvalues, dvalue);
            get_tree_data_values (t, dvalues);

            /* Print the dimensions.  */
            tmp = TREE_TYPE (t);
            while (TREE_CODE (tmp) == ARRAY_TYPE)
                {
                    dump_array_domain (TYPE_DOMAIN (tmp), dvalues, dvalue);
                    tmp = TREE_TYPE (tmp);
                }
        }
    else if (TREE_CODE (t) == FUNCTION_DECL)
        {
            get_tree_data_values (TREE_TYPE (TREE_TYPE (t)), dvalues);
            ppp_space (dvalues, dvalue);
            dump_decl_name (t, dvalues, dvalue);
            dump_function_declaration (TREE_TYPE (t), dvalues, dvalue);
        }
    else
        {
            /* Print type declaration.  */
            get_tree_data_values (TREE_TYPE (t), dvalues);

            /* Print variable's name.  */
            ppp_space (dvalues, dvalue);
            get_tree_data_values (t, dvalues);
        }

    if (VAR_P (t) && DECL_HARD_REGISTER (t))
        {
            ppp_string (dvalues, dvalue, " __asm__ ");
            ppp_left_paren (dvalues, dvalue);
            get_tree_data_values (DECL_ASSEMBLER_NAME (t), dvalues);
            ppp_right_paren (dvalues, dvalue);
        }

    /* The initial value of a function serves to determine whether the function
       is declared or defined.  So the following does not apply to function
       nodes.  */
    if (TREE_CODE (t) != FUNCTION_DECL)
        {
            /* Print the initial value.  */
            if (DECL_INITIAL (t))
                {
                    ppp_space (dvalues, dvalue);
                    ppp_equal (dvalues, dvalue);
                    ppp_space (dvalues, dvalue);
                    get_tree_data_values (DECL_INITIAL (t), dvalues);
                }
        }

    if (VAR_P (t) && DECL_HAS_VALUE_EXPR_P (t))
        {
            ppp_string (dvalues, dvalue, " [value-expr: ");
            get_tree_data_values (DECL_VALUE_EXPR (t), dvalues);
            ppp_right_bracket (dvalues, dvalue);
        }

    ppp_semicolon (dvalues, dvalue);
}

void
get_tree_data_values (tree node, std::vector<data_value_t> &dvalues)
{   
    // print_generic_expr(stderr, node, TDF_NONE);
    // fprintf(stderr, "\n");

    // fprintf(stderr, "[Eptakode] tree_code: %s\n", get_tree_code_name(TREE_CODE(node)));
    // fprintf(stderr, "\n");

    if (node == NULL_TREE)
        {
            data_value_t dvalue;
            append_simple_value (dvalues, dvalue, "NULL");
            return;
        }

    data_value_t dvalue;
    get_basic_tree_node_info (node, dvalue);

    dump_tree_node_dispatcher (node, dvalues, dvalue);
}

void
get_gimple_mem_ops (const gimple *gs, gimple_stmt_data &stmt_data)
{
    tree vdef = gimple_vdef (gs);
    tree vuse = gimple_vuse (gs);

    if (vdef != NULL_TREE)
        {
            std::vector<data_value_t> dvalues;

            data_value_t dvalue;
            get_basic_tree_node_info (vdef, dvalue);

            ppp_string (dvalues, dvalue, "# ");

            std::vector<data_value_t> vdef_complex_dvalues;
            get_tree_data_values (vdef, vdef_complex_dvalues);
            append_complex_value (dvalues, dvalue, vdef_complex_dvalues);

            ppp_string (dvalues, dvalue, " = VDEF <");

            data_value_t dvalue_vuse;
            if (vuse != NULL_TREE)
                get_basic_tree_node_info (vuse, dvalue_vuse);

            std::vector<data_value_t> vuse_complex_dvalues;
            if (vuse != NULL_TREE)
                get_tree_data_values (vuse, vuse_complex_dvalues);
            append_complex_value (dvalues, dvalue_vuse, vuse_complex_dvalues);

            ppp_greater (dvalues, dvalue);

            tree_value_t tvalue{ .values = dvalues };
            stmt_data.vdef_value = tvalue;
        }

    else if (vuse != NULL_TREE)
        {
            std::vector<data_value_t> dvalues;

            data_value_t dvalue;
            get_basic_tree_node_info (vuse, dvalue);

            ppp_string (dvalues, dvalue, "# VUSE <");

            std::vector<data_value_t> vuse_complex_dvalues;
            get_tree_data_values (vuse, vuse_complex_dvalues);
            append_complex_value (dvalues, dvalue, vuse_complex_dvalues);

            ppp_greater (dvalues, dvalue);

            tree_value_t tvalue{ .values = dvalues };
            stmt_data.vuse_value = tvalue;
        }
}

static void
dump_gimple_call_args (const gcall *gs, gimple_stmt_data &stmt_data)
{
    size_t i = 0;

    /* Pretty print first arg to certain internal fns.  */
    if (gimple_call_internal_p (gs))
        {
            const char *const *enums = NULL;
            unsigned limit = 0;

            switch (gimple_call_internal_fn (gs))
                {
                case IFN_UNIQUE:
#define DEF(X) #X
                    static const char *const unique_args[]
                        = { IFN_UNIQUE_CODES };
#undef DEF
                    enums = unique_args;

                    limit = ARRAY_SIZE (unique_args);
                    break;

                case IFN_GOACC_LOOP:
#define DEF(X) #X
                    static const char *const loop_args[]
                        = { IFN_GOACC_LOOP_CODES };
#undef DEF
                    enums = loop_args;
                    limit = ARRAY_SIZE (loop_args);
                    break;

                case IFN_GOACC_REDUCTION:
#define DEF(X) #X
                    static const char *const reduction_args[]
                        = { IFN_GOACC_REDUCTION_CODES };
#undef DEF
                    enums = reduction_args;
                    limit = ARRAY_SIZE (reduction_args);
                    break;

                case IFN_ASAN_MARK:
#define DEF(X) #X
                    static const char *const asan_mark_args[]
                        = { IFN_ASAN_MARK_FLAGS };
#undef DEF
                    enums = asan_mark_args;
                    limit = ARRAY_SIZE (asan_mark_args);
                    break;

                default:
                    break;
                }
            if (limit)
                {
                    tree arg0 = gimple_call_arg (gs, 0);
                    HOST_WIDE_INT v;

                    if (TREE_CODE (arg0) == INTEGER_CST
                        && tree_fits_shwi_p (arg0)
                        && (v = tree_to_shwi (arg0)) >= 0 && v < limit)
                        {
                            i++;

                            tree_value_t tvalue;
                            data_value_t dvalue;
                            std::vector<data_value_t> dvalues;

                            get_basic_tree_node_info (arg0, dvalue);
                            append_simple_value (dvalues, dvalue, enums[v]);

                            dvalues.push_back (dvalue);
                            tvalue.values = dvalues;
                            stmt_data.gcall_args.push_back (tvalue);

                            // pp_string(buffer, enums[v]);
                        }
                }
        }

    for (; i < gimple_call_num_args (gs); i++)
        {
            // if (i) pp_string(buffer, ", ");

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (gimple_call_arg (gs, i), dvalues);

            tvalue.values = dvalues;
            stmt_data.gcall_args.push_back (tvalue);
        }

    if (gimple_call_va_arg_pack_p ((gcall*)gs))
        {
            // pp_string(buffer, "__builtin_va_arg_pack ()");
        }
}

void
gimple_tuple_arg_values (gimple *g, gimple_stmt_data &stmt_data)
{
    switch (gimple_code (g))
        {
        case GIMPLE_ASM:
            {
                const gasm *gs = reinterpret_cast<const gasm *> (g);
                dump_gimple_asm (gs, stmt_data);
                break;
            }

        case GIMPLE_ASSIGN:
            {
                const gassign *gs = reinterpret_cast<const gassign *> (g);
                dump_gimple_assign (gs, stmt_data);
                break;
            }

        case GIMPLE_BIND:
            {
                const gbind *gs = reinterpret_cast<const gbind *> (g);
                dump_gimple_bind (gs, stmt_data);
                break;
            }

        case GIMPLE_CALL:
            {
                const gcall *gs = reinterpret_cast<const gcall *> (g);
                dump_gimple_call (gs, stmt_data);
                break;
            }

        case GIMPLE_COND:
            {
                const gcond *gs = reinterpret_cast<const gcond *> (g);
                dump_gimple_cond (gs, stmt_data);
                break;
            }

        case GIMPLE_LABEL:
            {
                const glabel *gs = reinterpret_cast<const glabel *> (g);
                dump_gimple_label (gs, stmt_data);
                break;
            }

        case GIMPLE_GOTO:
            {
                const ggoto *gs = reinterpret_cast<const ggoto *> (g);
                dump_gimple_goto (gs, stmt_data);
                break;
            }

        case GIMPLE_NOP:
            {
                stmt_data.gnop_nop_str = "GIMPLE_NOP";
                break;
            }

        case GIMPLE_RETURN:
            {
                const greturn *gs = reinterpret_cast<const greturn *> (g);
                dump_gimple_return (gs, stmt_data);
                break;
            }

        case GIMPLE_SWITCH:
            {
                const gswitch *gs = reinterpret_cast<const gswitch *> (g);
                dump_gimple_switch (gs, stmt_data);
                break;
            }

        case GIMPLE_TRY:
            {
                const gtry *gs = reinterpret_cast<const gtry *> (g);
                dump_gimple_try (gs, stmt_data);
                break;
            }

        case GIMPLE_PHI:
            {
                const gphi *gs = reinterpret_cast<const gphi *> (g);
                dump_gimple_phi (gs, stmt_data);
                break;
            }

        default:
            break;
            // GIMPLE_NIY;
        }
}

void
dump_gimple_asm (const gasm *gs, gimple_stmt_data &stmt_data)
{
    unsigned int i, n;
    stmt_data.gasm_string_code = gimple_asm_string (gs);

    if (gimple_asm_volatile_p (gs))
        {
            // pp_string("__volatile__");
            stmt_data.gasm_volatile = true;
        }

    if (gimple_asm_inline_p (gs))
        {
            // pp_string(" __inline__");
            stmt_data.gasm_inline = true;
        }

    // Return the number of output operands for GIMPLE_ASM G
    n = gimple_asm_noutputs (gs);
    if (n)
        {
            for (i = 0; i < n; i++)
                {
                    tree_value_t tvalue;
                    std::vector<data_value_t> dvalues;

                    get_tree_data_values (gimple_asm_output_op (gs, i),
                                          dvalues);

                    tvalue.values = dvalues;
                    stmt_data.gasm_output_operands.push_back (tvalue);
                }
        }

    // Return the number of input operands for GIMPLE_ASM G.
    n = gimple_asm_ninputs (gs);
    if (n)
        {
            for (i = 0; i < n; i++)
                {
                    tree_value_t tvalue;
                    std::vector<data_value_t> dvalues;

                    get_tree_data_values (gimple_asm_input_op (gs, i), dvalues);

                    tvalue.values = dvalues;
                    stmt_data.gasm_input_operands.push_back (tvalue);
                }
        }

    // Return the number of clobber operands for GIMPLE_ASM G.
    n = gimple_asm_nclobbers (gs);
    if (n)
        {
            for (i = 0; i < n; i++)
                {
                    tree_value_t tvalue;
                    std::vector<data_value_t> dvalues;

                    get_tree_data_values (gimple_asm_clobber_op (gs, i),
                                          dvalues);

                    tvalue.values = dvalues;
                    stmt_data.gasm_clobber_operands.push_back (tvalue);
                }
        }

    n = gimple_asm_nlabels (gs);
    if (n)
        {
            for (i = 0; i < n; i++)
                {
                    tree_value_t tvalue;
                    std::vector<data_value_t> dvalues;

                    get_tree_data_values (gimple_asm_label_op (gs, i), dvalues);

                    tvalue.values = dvalues;
                    stmt_data.gasm_labels.push_back (tvalue);
                }
        }
}

void
dump_gimple_assign (const gassign *gs, gimple_stmt_data &stmt_data)
{
    tree arg1 = NULL;
    tree arg2 = NULL;
    tree arg3 = NULL;

    switch (gimple_num_ops (gs))
        {
        case 4:
            arg3 = gimple_assign_rhs3 (gs);
            /* FALLTHRU */
        case 3:
            arg2 = gimple_assign_rhs2 (gs);
            /* FALLTHRU */
        case 2:
            arg1 = gimple_assign_rhs1 (gs);
            break;
        default:
            gcc_unreachable ();
        }

    stmt_data.gassign_subcode
        = get_tree_code_name (gimple_assign_rhs_code (gs));

    if (arg1 != NULL)
        {
            stmt_data.gassign_has_rhs_arg1 = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (arg1, dvalues);

            tvalue.values = dvalues;
            stmt_data.gassign_rhs_arg1 = tvalue;
        }

    if (arg2 != NULL)
        {
            stmt_data.gassign_has_rhs_arg2 = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (arg2, dvalues);

            tvalue.values = dvalues;
            stmt_data.gassign_rhs_arg2 = tvalue;
        }

    if (arg3 != NULL)
        {
            stmt_data.gassign_has_rhs_arg3 = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (arg3, dvalues);

            tvalue.values = dvalues;
            stmt_data.gassign_rhs_arg3 = tvalue;
        }

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (gimple_assign_lhs (gs), dvalues);

        tvalue.values = dvalues;
        stmt_data.gassign_lhs_arg = tvalue;
    }
}

void
dump_gimple_bind (const gbind *gs, gimple_stmt_data &stmt_data)
{
    tree var;

    for (var = gimple_bind_vars (gs); var; var = DECL_CHAIN (var))
        {
            tree_value_t tvalue;
            data_value_t dvalue;
            std::vector<data_value_t> dvalues;

            get_basic_tree_node_info (var, dvalue);
            print_declaration (var, dvalues, dvalue);

            tvalue.values = dvalues;
            stmt_data.gbind_bind_vars.push_back (tvalue);
        }

    gimple_seq seq = gimple_bind_body ((gbind*)gs);
    gimple_stmt_iterator i;

    for (i = gsi_start (seq); !gsi_end_p (i); gsi_next (&i))
        {
            gimple *inner_gs = gsi_stmt (i);
            if (is_gimple_debug (inner_gs))
                continue;
            gimple_stmt_data stmt_data_tmp = gimple_tuple_to_stmt_data (
                inner_gs, stmt_data.basic_block_index,
                stmt_data.basic_block_edges);
            stmt_data.gbind_bind_body.push_back (stmt_data_tmp);
        }
}

void
dump_gimple_call (const gcall *gs, gimple_stmt_data &stmt_data)
{
    tree lhs = gimple_call_lhs (gs);
    tree fn = gimple_call_fn (gs);

    if (gimple_call_internal_p (gs))
        {
            stmt_data.gcall_isinternal_only_function = true;
            stmt_data.gcall_internal_function_name
                = internal_fn_name (gimple_call_internal_fn (gs));
        }

    if (fn)
        {
            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (fn, dvalues);

            tvalue.values = dvalues;
            stmt_data.gcall_fn = tvalue;
        }

    if (lhs)
        {
            stmt_data.gcall_has_lhs = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (lhs, dvalues);

            tvalue.values = dvalues;
            stmt_data.gcall_lhs_arg = tvalue;
        }

    stmt_data.gcall_call_num_of_args = gimple_call_num_args (gs);
    if (stmt_data.gcall_call_num_of_args > 0)
        {
            dump_gimple_call_args (gs, stmt_data);
        }

    if (gimple_call_chain (gs))
        {
            stmt_data.gcall_has_static_chain_for_call_statement = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (gimple_call_chain (gs), dvalues);

            tvalue.values = dvalues;
            stmt_data.gcall_static_chain_for_call_statement = tvalue;
        }

    if (gimple_call_return_slot_opt_p ((gcall*)gs))
        {
            stmt_data.gcall_is_marked_for_return_slot_optimization = true;
        }

    if (gimple_call_tail_p ((gcall*)gs))
        {
            stmt_data.gcall_is_marked_as_a_tail_call = true;
        }

    if (gimple_call_must_tail_p (gs))
        {
            stmt_data.gcall_is_marked_as_requiring_tail_call_optimization
                = true;
        }

    if (fn == NULL)
        return;

    /* Dump the arguments of _ITM_beginTransaction sanely.  */
    if (TREE_CODE (fn) == ADDR_EXPR)
        {
            fn = TREE_OPERAND (fn, 0);
        }

    if (TREE_CODE (fn) == FUNCTION_DECL && decl_is_tm_clone (fn))
        {
            // pp_string(buffer, " [tm-clone]");
            stmt_data.gcall_is_tm_clone = true;
        }

#ifndef GCC_VERSION_14_OR_LATER
    if (TREE_CODE (fn) == FUNCTION_DECL
        && fndecl_built_in_p (fn, BUILT_IN_TM_START)
        && gimple_call_num_args (gs) > 0)
        {
            tree t = gimple_call_arg (gs, 0);
            unsigned HOST_WIDE_INT props;
            gcc_assert (TREE_CODE (t) == INTEGER_CST);

            /* Get the transaction code properties.  */
            props = TREE_INT_CST_LOW (t);

            if (props & PR_INSTRUMENTEDCODE)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "instrumentedCode");
                }
            if (props & PR_UNINSTRUMENTEDCODE)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "uninstrumentedCode");
                }
            if (props & PR_HASNOXMMUPDATE)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "hasNoXMMUpdate");
                }
            if (props & PR_HASNOABORT)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "hasNoAbort");
                }
            if (props & PR_HASNOIRREVOCABLE)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "hasNoIrrevocable");
                }
            if (props & PR_DOESGOIRREVOCABLE)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "doesGoIrrevocable");
                }
            if (props & PR_HASNOSIMPLEREADS)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "hasNoSimpleReads");
                }
            if (props & PR_AWBARRIERSOMITTED)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "awBarriersOmitted");
                }
            if (props & PR_RARBARRIERSOMITTED)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "RaRBarriersOmitted");
                }
            if (props & PR_UNDOLOGCODE)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "undoLogCode");
                }
            if (props & PR_PREFERUNINSTRUMENTED)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "preferUninstrumented");
                }
            if (props & PR_EXCEPTIONBLOCK)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "exceptionBlock");
                }
            if (props & PR_HASELSE)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "hasElse");
                }
            if (props & PR_READONLY)
                {
                    stmt_data.gcall_transaction_code_properties.push_back (
                        "readOnly");
                }
        }
#endif

}

void
dump_gimple_cond (const gcond *gs, gimple_stmt_data &stmt_data)
{
    stmt_data.gcond_tree_code_name = get_tree_code_name (gimple_cond_code (gs));

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (gimple_cond_lhs (gs), dvalues);

        tvalue.values = dvalues;
        stmt_data.gcond_lhs = tvalue;
    }

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (gimple_cond_rhs (gs), dvalues);

        tvalue.values = dvalues;
        stmt_data.gcond_rhs = tvalue;
    }

    if (gimple_cond_true_label (gs))
        {
            stmt_data.gcond_has_true_goto_label = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (gimple_cond_true_label (gs), dvalues);

            tvalue.values = dvalues;
            stmt_data.gcond_true_goto_label = tvalue;
        }

    if (gimple_cond_false_label (gs))
        {
            stmt_data.gcond_has_false_else_goto_label = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (gimple_cond_false_label (gs), dvalues);

            tvalue.values = dvalues;
            stmt_data.gcond_false_else_goto_label = tvalue;
        }

    edge_iterator ei;
    edge e, true_edge = NULL, false_edge = NULL;
    basic_block bb = gimple_bb (gs);

    if (bb)
        {
            FOR_EACH_EDGE (e, ei, bb->succs)
            {
                if (e->flags & EDGE_TRUE_VALUE)
                    true_edge = e;
                else if (e->flags & EDGE_FALSE_VALUE)
                    false_edge = e;
            }

            if (true_edge != NULL)
                {
                    stmt_data.gcond_has_goto_true_edge = true;
                    basic_block tmp_bb = true_edge->dest;
                    stmt_data.goto_true_edge = tmp_bb->index;
                }

            if (false_edge != NULL)
                {
                    stmt_data.gcond_has_else_goto_false_edge = true;
                    basic_block tmp_bb = false_edge->dest;
                    stmt_data.else_goto_false_edge = tmp_bb->index;
                }
        }
}

void
dump_gimple_label (const glabel *gs, gimple_stmt_data &stmt_data)
{
    tree label = gimple_label_label (gs);

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (label, dvalues);

        tvalue.values = dvalues;
        stmt_data.glabel_label = tvalue;
    }

    if (label != NULL_TREE && DECL_NONLOCAL (label))
        {
            stmt_data.glabel_is_non_local = true;
        }
}

void
dump_gimple_goto (const ggoto *gs, gimple_stmt_data &stmt_data)
{
    tree label = gimple_goto_dest (gs);
    if (label == NULL_TREE)
        return;

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (label, dvalues);

        tvalue.values = dvalues;
        stmt_data.ggoto_dest_goto_label = tvalue;
    }
}

void
dump_gimple_return (const greturn *gs, gimple_stmt_data &stmt_data)
{
    tree t;
    t = gimple_return_retval (gs);

    if (t)
        {
            stmt_data.greturn_has_greturn_return_value = true;

            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (t, dvalues);

            tvalue.values = dvalues;
            stmt_data.greturn_return_value = tvalue;
        }
}

void
dump_gimple_switch (const gswitch *gs, gimple_stmt_data &stmt_data)
{
    unsigned int i;
    GIMPLE_CHECK (gs, GIMPLE_SWITCH);

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (gimple_switch_index (gs), dvalues);

        tvalue.values = dvalues;
        stmt_data.gswitch_switch_index = tvalue;
    }

    for (i = 0; i < gimple_switch_num_labels (gs); i++)
        {
            tree case_label = gimple_switch_label (gs, i);
            if (case_label == NULL_TREE)
                continue;

            {
                tree_value_t tvalue;
                std::vector<data_value_t> dvalues;

                get_tree_data_values (case_label, dvalues);

                tvalue.values = dvalues;
                stmt_data.gswitch_switch_case_labels.push_back (tvalue);
            }

            tree label = CASE_LABEL (case_label);
            {
                tree_value_t tvalue;
                std::vector<data_value_t> dvalues;

                get_tree_data_values (label, dvalues);

                tvalue.values = dvalues;
                stmt_data.gswitch_switch_labels.push_back (tvalue);
            }
        }
}

void
dump_gimple_try (const gtry *gs, gimple_stmt_data &stmt_data)
{
    if (gimple_try_kind (gs) == GIMPLE_TRY_CATCH)
        {
            stmt_data.gtry_try_type_kind = "GIMPLE_TRY_CATCH";
        }

    if (gimple_try_kind (gs) == GIMPLE_TRY_FINALLY)
        {
            stmt_data.gtry_try_type_kind = "GIMPLE_TRY_FINALLY";
        }

    {
        gimple_seq seq = gimple_try_eval ((gimple*)gs);
        gimple_stmt_iterator i;

        for (i = gsi_start (seq); !gsi_end_p (i); gsi_next (&i))
            {
                gimple *gs = gsi_stmt (i);
                if (is_gimple_debug (gs))
                    continue;
                gimple_stmt_data stmt_data_tmp = gimple_tuple_to_stmt_data (
                    gs, stmt_data.basic_block_index,
                    stmt_data.basic_block_edges);
                stmt_data.gtry_try_eval.push_back (stmt_data_tmp);
            }
    }

    gimple_seq seq = gimple_try_cleanup ((gimple*)gs);
    if (seq)
        {
            stmt_data.gtry_has_try_cleanup = true;
            gimple_stmt_iterator i;

            for (i = gsi_start (seq); !gsi_end_p (i); gsi_next (&i))
                {
                    gimple *gs = gsi_stmt (i);
                    if (is_gimple_debug (gs))
                        continue;
                    gimple_stmt_data stmt_data_tmp = gimple_tuple_to_stmt_data (
                        gs, stmt_data.basic_block_index,
                        stmt_data.basic_block_edges);
                    stmt_data.gtry_try_cleanup.push_back (stmt_data_tmp);
                }
        }
}

void
dump_gimple_phi (const gphi *phi, gimple_stmt_data &stmt_data)
{
    size_t i;
    tree lhs = gimple_phi_result (phi);

    {
        tree_value_t tvalue;
        std::vector<data_value_t> dvalues;

        get_tree_data_values (lhs, dvalues);

        tvalue.values = dvalues;
        stmt_data.gphi_lhs = tvalue;
    }

    for (i = 0; i < gimple_phi_num_args (phi); i++)
        {
            tree_value_t tvalue;
            std::vector<data_value_t> dvalues;

            get_tree_data_values (gimple_phi_arg_def ((gphi*)phi, i), dvalues);

            tvalue.values = dvalues;
            stmt_data.gphi_phi_args.push_back (tvalue);

            basic_block src = gimple_phi_arg_edge ((gphi*)phi, i)->src;
            stmt_data.gphi_phi_args_basicblock_src_index.push_back (src->index);

            if (gimple_phi_arg_has_location ((gphi*)phi, i))
                {
                    expanded_location xloc
                        = expand_location (gimple_phi_arg_location ((gphi*)phi, i));
                    std::string loc_str = "";

                    if (xloc.file)
                        loc_str = std::string (xloc.file) + ":"
                                  + std::to_string (xloc.line);

                    stmt_data.gphi_phi_args_locations.push_back (loc_str);
                }
            else
                {
                    stmt_data.gphi_phi_args_locations.push_back ("");
                }
        }
}
