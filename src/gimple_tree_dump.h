#ifndef H_GIMPLE_TREE_DUMP_
#define H_GIMPLE_TREE_DUMP_

#include "gimple_extractor.h"

void dump_fancy_name(std::vector<data_value_t> &dvalues, data_value_t &dvalue, tree name);
void dump_function_declaration(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_array_domain(tree domain, std::vector<data_value_t> &dvalues, data_value_t &dvalue);

// ============================================================
// Tree node dumping functions — one per tree code or group
// Declared here, implemented in gimple_tree_dump.cc
// Grouped by category: Types, Declarations, Constants, Misc, Expressions
// ============================================================

// --- Types ---
void dump_void_or_scalar_type(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_pointer_or_ref_type(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_offset_type(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_mem_ref(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_array_type(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_record_union_type(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_lang_type(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_function_or_method_type(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);

// --- Declarations ---
void dump_function_or_const_decl(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_label_decl(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_type_decl(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_var_or_param_decl(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_result_decl(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);

// --- Constants ---
void dump_integer_cst(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_poly_int_cst(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_real_cst(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_fixed_cst(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_complex_cst(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_string_cst(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_vector_cst(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);

// --- Misc nodes ---
void dump_error_mark(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_identifier_node(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_tree_list(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_tree_binfo(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_tree_vec(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);

// --- Expressions ---
void dump_component_ref(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_bit_field_ref(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_bit_insert_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_array_ref(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_constructor(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_compound_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_statement_list(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_modify_or_init_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_target_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_decl_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_cond_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_bind_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_call_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_cleanup_point_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_placeholder_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_binary_op(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_unary_op(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_postfix_op(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_min_or_max_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue, const char *name);
void dump_abs_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue, const char *name);
void dump_cast_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_view_convert_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_paren_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue, const char *fmt);
void dump_complex_builtin_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue, const char *name);
void dump_va_arg_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_try_finally_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_catch_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_eh_filter_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_label_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_loop_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_predict_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_annotate_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_return_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_exit_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_switch_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_goto_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_asm_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_case_label_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_obj_type_ref(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_ssa_name(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_with_size_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_assert_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_scev(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue, const char *name);
void dump_polynomial_chrec(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_realign_load_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_vec_cond_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_vec_perm_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_dot_prod_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_widen_mult_plus_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue, const char *name);
void dump_with_cleanup_expr(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);
void dump_unknown(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);

void dump_tree_node_dispatcher(tree node, std::vector<data_value_t> &dvalues, data_value_t &dvalue);

#endif
