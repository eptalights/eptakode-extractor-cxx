// ============================================================
// gimple_tree_dump.cc — extracted tree node dump functions
// Organized by category: Types, Declarations, Constants, Misc, Expressions
// ============================================================

#include "gimple_tree_dump.h"

// GCC 13 removed these accessor macros from tree.h; the operands are unchanged
// (ASSERT_EXPR is TREE_OPERAND 0 = variable, 1 = condition).
#ifndef ASSERT_EXPR_VAR
#define ASSERT_EXPR_VAR(NODE) TREE_OPERAND (ASSERT_EXPR_CHECK (NODE), 0)
#endif
#ifndef ASSERT_EXPR_COND
#define ASSERT_EXPR_COND(NODE) TREE_OPERAND (ASSERT_EXPR_CHECK (NODE), 1)
#endif

// ============================================================
// Helper functions
// ============================================================

void
dump_fancy_name (std::vector<data_value_t> &dvalues, data_value_t &dvalue,
                 tree name)
{
    int cnt = 0;
    int length = IDENTIFIER_LENGTH (name);
    const char *n = IDENTIFIER_POINTER (name);
    do
        {
            n = strchr (n, 'D');
            if (n == NULL)
                break;
            if (ISDIGIT (n[1])
                && (n == IDENTIFIER_POINTER (name) || n[-1] == '$'))
                {
                    int l = 2;
                    while (ISDIGIT (n[l]))
                        l++;
                    if (n[l] == '\0' || n[l] == '$')
                        {
                            cnt++;
                            length += 5 - l;
                        }
                    n += l;
                }
            else
                n++;
        }
    while (1);
    if (cnt == 0)
        {
            ppp_tree_identifier (dvalues, dvalue, name);
            return;
        }

    char *str = XNEWVEC (char, length + 1);
    char *p = str;
    const char *q;
    q = n = IDENTIFIER_POINTER (name);
    do
        {
            q = strchr (q, 'D');
            if (q == NULL)
                break;
            if (ISDIGIT (q[1])
                && (q == IDENTIFIER_POINTER (name) || q[-1] == '$'))
                {
                    int l = 2;
                    while (ISDIGIT (q[l]))
                        l++;
                    if (q[l] == '\0' || q[l] == '$')
                        {
                            memcpy (p, n, q - n);
                            memcpy (p + (q - n), "Dxxxx", 5);
                            p += (q - n) + 5;
                            n = q + l;
                        }
                    q += l;
                }
            else
                q++;
        }
    while (1);
    memcpy (p, n, IDENTIFIER_LENGTH (name) - (n - IDENTIFIER_POINTER (name)));
    str[length] = '\0';

    const char *text = identifier_to_locale (str);
    append_simple_value (dvalues, dvalue, text);

    XDELETEVEC (str);
}

void
dump_function_declaration (tree node, std::vector<data_value_t> &dvalues,
                           data_value_t &dvalue)
{
    bool wrote_arg = false;
    tree arg;

    ppp_space (dvalues, dvalue);
    ppp_left_paren (dvalues, dvalue);

    arg = TYPE_ARG_TYPES (node);
    while (arg && arg != void_list_node && arg != error_mark_node)
        {
            if (wrote_arg)
                {
                    ppp_comma (dvalues, dvalue);
                    ppp_space (dvalues, dvalue);
                }
            wrote_arg = true;
            get_tree_data_values (TREE_VALUE (arg), dvalues);
            arg = TREE_CHAIN (arg);
        }

    if (arg == void_list_node && !wrote_arg)
        {
            ppp_string (dvalues, dvalue, "void");
        }
    else if (!arg && wrote_arg)
        {
            ppp_string (dvalues, dvalue, ", ...");
        }

    ppp_right_paren (dvalues, dvalue);
}

static void
do_niy (const_tree node, std::vector<data_value_t> &dvalues,
        data_value_t &dvalue)
{
    if (node == NULL_TREE)
        return;

    int i, len;

    ppp_string (dvalues, dvalue, "<<< Unknown tree: ");
    ppp_string (dvalues, dvalue, get_tree_code_name (TREE_CODE (node)));

    if (EXPR_P (node))
        {
            len = TREE_OPERAND_LENGTH (node);
            for (i = 0; i < len; ++i)
                {
                    get_tree_data_values (TREE_OPERAND (node, i), dvalues);
                }
        }

    ppp_string (dvalues, dvalue, " >>>");
}

void
dump_mem_ref (tree node, std::vector<data_value_t> &dvalues,
              data_value_t &dvalue)
{
    if (node == NULL_TREE)
        return;

    ppp_string (dvalues, dvalue, "__MEM <");
    get_tree_data_values (TREE_TYPE (node), dvalues);

    if (TYPE_ALIGN (TREE_TYPE (node))
        != TYPE_ALIGN (TYPE_MAIN_VARIANT (TREE_TYPE (node))))
        {
            ppp_string (dvalues, dvalue, ", ");
            ppp_decimal_int (dvalues, dvalue, TYPE_ALIGN (TREE_TYPE (node)));
        }
    ppp_greater (dvalues, dvalue);

    if (integer_zerop (TREE_OPERAND (node, 1))
        && TREE_CODE (TREE_OPERAND (node, 0)) != INTEGER_CST
        && TREE_TYPE (TREE_OPERAND (node, 0)) != NULL_TREE
        && (TREE_TYPE (TREE_TYPE (TREE_OPERAND (node, 0)))
            == TREE_TYPE (TREE_TYPE (TREE_OPERAND (node, 1))))
        && (TYPE_MODE (TREE_TYPE (TREE_OPERAND (node, 0)))
            == TYPE_MODE (TREE_TYPE (TREE_OPERAND (node, 1))))
        && (TYPE_REF_CAN_ALIAS_ALL (TREE_TYPE (TREE_OPERAND (node, 0)))
            == TYPE_REF_CAN_ALIAS_ALL (TREE_TYPE (TREE_OPERAND (node, 1))))
        && (TYPE_MAIN_VARIANT (TREE_TYPE (node))
            == TYPE_MAIN_VARIANT (
                TREE_TYPE (TREE_TYPE (TREE_OPERAND (node, 1)))))
        && (MR_DEPENDENCE_CLIQUE (node) == 0))
        {
            if (TREE_CODE (TREE_OPERAND (node, 0)) != ADDR_EXPR)
                {
                    tree op0 = TREE_OPERAND (node, 0);
                    tree op0type = TREE_TYPE (op0);
                    if (POINTER_TYPE_P (op0type)
                        && TREE_CODE (TREE_TYPE (op0type)) == ARRAY_TYPE)
                        ppp_left_paren (dvalues, dvalue);
                    ppp_star (dvalues, dvalue);
                    get_tree_data_values (op0, dvalues);
                    if (POINTER_TYPE_P (op0type)
                        && TREE_CODE (TREE_TYPE (op0type)) == ARRAY_TYPE)
                        ppp_right_paren (dvalues, dvalue);
                }
            else
                get_tree_data_values (TREE_OPERAND (TREE_OPERAND (node, 0), 0),
                                      dvalues);
        }
    else
        {
            ppp_string (dvalues, dvalue, "MEM");

            tree nodetype = TREE_TYPE (node);
            tree op0 = TREE_OPERAND (node, 0);
            tree op1 = TREE_OPERAND (node, 1);
            tree op1type = TYPE_MAIN_VARIANT (TREE_TYPE (op1));

            tree op0size = TYPE_SIZE (nodetype);
            tree op1size = TYPE_SIZE (TREE_TYPE (op1type));

            if (!op0size || !op1size || !operand_equal_p (op0size, op1size, 0))
                {
                    ppp_string (dvalues, dvalue, " <");
                    get_tree_data_values (nodetype, dvalues);
                    ppp_string (dvalues, dvalue, "> ");
                }

            ppp_string (dvalues, dvalue, "[(");
            get_tree_data_values (op1type, dvalues);
            ppp_right_paren (dvalues, dvalue);
            get_tree_data_values (op0, dvalues);
            if (!integer_zerop (op1))
                if (!integer_zerop (TREE_OPERAND (node, 1)))
                    {
                        ppp_string (dvalues, dvalue, " + ");
                        get_tree_data_values (op1, dvalues);
                    }
            if (MR_DEPENDENCE_CLIQUE (node) != 0)
                {
                    ppp_string (dvalues, dvalue, " clique ");
                    append_simple_value (
                        dvalues, dvalue,
                        std::to_string (MR_DEPENDENCE_BASE (node)));

                    ppp_string (dvalues, dvalue, " base ");
                    append_simple_value (
                        dvalues, dvalue,
                        std::to_string (MR_DEPENDENCE_BASE (node)));
                }
            ppp_right_bracket (dvalues, dvalue);
        }
}

void
dump_array_domain (tree domain, std::vector<data_value_t> &dvalues,
                   data_value_t &dvalue)
{
    ppp_left_bracket (dvalues, dvalue);
    if (domain)
        {
            tree min = TYPE_MIN_VALUE (domain);
            tree max = TYPE_MAX_VALUE (domain);

            if (min && max && integer_zerop (min) && tree_fits_shwi_p (max))
                {
                    ppp_string (dvalues, dvalue,
                                std::to_string (tree_to_shwi (max) + 1));
                }
            else
                {
                    if (min)
                        {
                            get_tree_data_values (min, dvalues);
                        }

                    ppp_colon (dvalues, dvalue);
                    if (max)
                        {
                            get_tree_data_values (max, dvalues);
                        }
                }
        }
    else
        ppp_string (dvalues, dvalue, "<unknown>");
    ppp_right_bracket (dvalues, dvalue);
}

static void
dump_function_name (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    if (node == NULL_TREE)
        return;

    if (CONVERT_EXPR_P (node))
        {
            node = TREE_OPERAND (node, 0);
        }
    if (DECL_NAME (node))
        {
            ppp_string (dvalues, dvalue,
                        lang_hooks.decl_printable_name (node, 1));
        }
    else
        {
            dump_decl_name (node, dvalues, dvalue);
        }
}

void
print_call_name (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    if (node == NULL_TREE)
        return;

    tree op0 = node;

    if (TREE_CODE (op0) == NON_LVALUE_EXPR)
        {
            op0 = TREE_OPERAND (op0, 0);
        }

again:
    switch (TREE_CODE (op0))
        {
        case VAR_DECL:
        case PARM_DECL:
        case FUNCTION_DECL:
            {
                dump_function_name (op0, dvalues, dvalue);
                break;
            }

        case ADDR_EXPR:
        case INDIRECT_REF:
        CASE_CONVERT:
            {
                op0 = TREE_OPERAND (op0, 0);
                goto again;
            }

        case COND_EXPR:
            {
                ppp_left_paren (dvalues, dvalue);
                get_tree_data_values (TREE_OPERAND (op0, 0), dvalues);
                ppp_string (dvalues, dvalue, ") ? ");
                get_tree_data_values (TREE_OPERAND (op0, 1), dvalues);
                ppp_string (dvalues, dvalue, " : ");
                get_tree_data_values (TREE_OPERAND (op0, 2), dvalues);
                break;
            }

        case ARRAY_REF:
            {
                if (TREE_CODE (TREE_OPERAND (op0, 0)) == VAR_DECL)
                    {
                        get_tree_data_values (TREE_OPERAND (op0, 0), dvalues);
                    }
                else
                    {
                        get_tree_data_values (op0, dvalues);
                    }
                break;
            }

        case MEM_REF:
            if (integer_zerop (TREE_OPERAND (op0, 1)))
                {
                    op0 = TREE_OPERAND (op0, 0);
                    goto again;
                }
        case COMPONENT_REF:
        case SSA_NAME:
        case OBJ_TYPE_REF:
            get_tree_data_values (op0, dvalues);
            break;

        default:
            do_niy (node, dvalues, dvalue);
        }
}

static const char *
op_symbol (const_tree op)
{
    return op_symbol_code (TREE_CODE (op));
}

static void
pretty_print_string (std::vector<data_value_t> &dvalues, data_value_t &dvalue,
                     const char *str, size_t n)
{
    if (str == NULL)
        return;

    for (; n; --n, ++str)
        {
            switch (str[0])
                {
                case '\b':
                    ppp_string (dvalues, dvalue, "\\b");
                    break;

                case '\f':
                    ppp_string (dvalues, dvalue, "\\f");
                    break;

                case '\n':
                    ppp_string (dvalues, dvalue, "\\n");
                    break;

                case '\r':
                    ppp_string (dvalues, dvalue, "\\r");
                    break;

                case '\t':
                    ppp_string (dvalues, dvalue, "\\t");
                    break;

                case '\v':
                    ppp_string (dvalues, dvalue, "\\v");
                    break;

                case '\\':
                    ppp_string (dvalues, dvalue, "\\\\");
                    break;

                case '\"':
                    ppp_string (dvalues, dvalue, "\\\"");
                    break;

                case '\'':
                    ppp_string (dvalues, dvalue, "\\'");
                    break;

                default:
                    if (!ISPRINT ((unsigned char)str[0]))
                        {
                            char buf[5];
                            sprintf (buf, "\\x%02x",
                                     (unsigned char)str[0]);
                            ppp_string (dvalues, dvalue, buf);
                        }
                    else
                        {
                            ppp_string (dvalues, dvalue,
                                        std::string(1, str[0]));
                        }
                    break;
                }
        }
}

// ============================================================
// Type dump functions
// ============================================================

void
dump_void_or_scalar_type (tree node, std::vector<data_value_t> &dvalues,
                          data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    unsigned int quals = TYPE_QUALS (node);
    enum tree_code_class tclass;

    if (quals & TYPE_QUAL_ATOMIC)
        ppp_string (complex_dvalues, dvalue, "atomic");
    if (quals & TYPE_QUAL_CONST)
        ppp_string (complex_dvalues, dvalue, "const");
    if (quals & TYPE_QUAL_VOLATILE)
        ppp_string (complex_dvalues, dvalue, "volatile");
    if (quals & TYPE_QUAL_RESTRICT)
        ppp_string (complex_dvalues, dvalue, "restrict");

    if (!ADDR_SPACE_GENERIC_P (TYPE_ADDR_SPACE (node)))
        {
            std::string addr_space
                = "<address-space-"
                  + std::to_string (TYPE_ADDR_SPACE (node)) + ">";
            append_simple_value (complex_dvalues, dvalue,
                                 addr_space);
        }

    tclass = TREE_CODE_CLASS (TREE_CODE (node));

    if (tclass == tcc_declaration)
        {
            if (DECL_NAME (node))
                dump_decl_name (node, complex_dvalues, dvalue);
            else
                ppp_string (complex_dvalues, dvalue,
                            "<unnamed type decl>");
        }
    else if (tclass == tcc_type)
        {
            if (TYPE_NAME (node))
                {
                    if (TREE_CODE (TYPE_NAME (node))
                        == IDENTIFIER_NODE)
                        {
                            ppp_tree_identifier (complex_dvalues,
                                                 dvalue,
                                                 TYPE_NAME (node));
                        }
                    else if (TREE_CODE (TYPE_NAME (node))
                                 == TYPE_DECL
                             && DECL_NAME (TYPE_NAME (node)))
                        {
                            dump_decl_name (TYPE_NAME (node),
                                            complex_dvalues,
                                            dvalue);
                        }
                    else
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        "<unnamed type>");
                        }
                }
            else if (TREE_CODE (node) == VECTOR_TYPE)
                {
                    ppp_string (complex_dvalues, dvalue, "vector");
                    ppp_left_paren (complex_dvalues, dvalue);
                    ppp_wide_integer (complex_dvalues, dvalue,
                                      TYPE_VECTOR_SUBPARTS (node));
                    ppp_string (complex_dvalues, dvalue, ") ");
                    get_tree_data_values (TREE_TYPE (node),
                                          complex_dvalues);
                }
            else if (TREE_CODE (node) == INTEGER_TYPE)
                {
                    if (TYPE_PRECISION (node) == CHAR_TYPE_SIZE)
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        (TYPE_UNSIGNED (node)
                                             ? "unsigned char"
                                             : "signed char"));
                        }
                    else if (TYPE_PRECISION (node)
                             == SHORT_TYPE_SIZE)
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        (TYPE_UNSIGNED (node)
                                             ? "unsigned short"
                                             : "signed short"));
                        }
                    else if (TYPE_PRECISION (node) == INT_TYPE_SIZE)
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        (TYPE_UNSIGNED (node)
                                             ? "unsigned int"
                                             : "signed int"));
                        }
                    else if (TYPE_PRECISION (node)
                             == LONG_TYPE_SIZE)
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        (TYPE_UNSIGNED (node)
                                             ? "unsigned long"
                                             : "signed long"));
                        }
                    else if (TYPE_PRECISION (node)
                             == LONG_LONG_TYPE_SIZE)
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        (TYPE_UNSIGNED (node)
                                             ? "unsigned long long"
                                             : "signed long long"));
                        }
                    else if (TYPE_PRECISION (node) >= CHAR_TYPE_SIZE
                             && pow2p_hwi (TYPE_PRECISION (node)))
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        (TYPE_UNSIGNED (node)
                                             ? "uint"
                                             : "int"));
                            ppp_decimal_int (complex_dvalues,
                                             dvalue,
                                             TYPE_PRECISION (node));
                            ppp_string (complex_dvalues, dvalue,
                                        "_t");
                        }
                    else
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        (TYPE_UNSIGNED (node)
                                             ? "<unnamed-unsigned:"
                                             : "<unnamed-signed:"));
                            ppp_decimal_int (complex_dvalues,
                                             dvalue,
                                             TYPE_PRECISION (node));
                            ppp_greater (complex_dvalues, dvalue);
                        }
                }
            else if (TREE_CODE (node) == COMPLEX_TYPE)
                {
                    ppp_string (complex_dvalues, dvalue,
                                "__complex__ ");
                    get_tree_data_values (TREE_TYPE (node),
                                          complex_dvalues);
                }
            else if (TREE_CODE (node) == REAL_TYPE)
                {
                    ppp_string (complex_dvalues, dvalue, "<float:");
                    ppp_decimal_int (complex_dvalues, dvalue,
                                     TYPE_PRECISION (node));
                    ppp_greater (complex_dvalues, dvalue);
                }
            else if (TREE_CODE (node) == FIXED_POINT_TYPE)
                {
                    ppp_string (complex_dvalues, dvalue,
                                "<fixed-point-");
                    ppp_string (complex_dvalues, dvalue,
                                TYPE_SATURATING (node) ? "sat:"
                                                       : "nonsat:");
                    ppp_decimal_int (complex_dvalues, dvalue,
                                     TYPE_PRECISION (node));
                    ppp_greater (complex_dvalues, dvalue);
                }
            else if (TREE_CODE (node) == BOOLEAN_TYPE)
                {
                    ppp_string (complex_dvalues, dvalue,
                                (TYPE_UNSIGNED (node)
                                     ? "<unsigned-boolean:"
                                     : "<signed-boolean:"));
                    ppp_decimal_int (complex_dvalues, dvalue,
                                     TYPE_PRECISION (node));
                    ppp_greater (complex_dvalues, dvalue);
                }
            else if (TREE_CODE (node) == VOID_TYPE)
                {
                    ppp_string (complex_dvalues, dvalue, "void");
                }

            else
                {
                    ppp_string (complex_dvalues, dvalue,
                                "<unnamed type>");
                }
        }
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_pointer_or_ref_type (tree node, std::vector<data_value_t> &dvalues,
                          data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    const char *str
        = (TREE_CODE (node) == POINTER_TYPE ? "*" : "&");

    if (TREE_TYPE (node) == NULL)
        {
            ppp_string (complex_dvalues, dvalue, str);
            ppp_string (complex_dvalues, dvalue, "<null type>");
        }
    else if (TREE_CODE (TREE_TYPE (node)) == FUNCTION_TYPE)
        {
            tree fnode = TREE_TYPE (node);
            get_tree_data_values (TREE_TYPE (fnode),
                                  complex_dvalues);
            ppp_space (complex_dvalues, dvalue);
            ppp_left_paren (complex_dvalues, dvalue);
            ppp_string (complex_dvalues, dvalue, str);
            if (TYPE_IDENTIFIER (node))
                {
                    get_tree_data_values (TYPE_NAME (node),
                                          complex_dvalues);
                }
            else
                {
                    append_simple_value (
                        complex_dvalues, dvalue,
                        "<T" + std::to_string (TYPE_UID (node))
                            + ">");
                }

            ppp_right_paren (complex_dvalues, dvalue);
            dump_function_declaration (fnode, complex_dvalues,
                                       dvalue);
        }
    else
        {
            unsigned int quals = TYPE_QUALS (node);

            get_tree_data_values (TREE_TYPE (node),
                                  complex_dvalues);
            ppp_space (complex_dvalues, dvalue);
            ppp_string (complex_dvalues, dvalue, str);

            if (quals & TYPE_QUAL_CONST)
                ppp_string (complex_dvalues, dvalue, " const");
            if (quals & TYPE_QUAL_VOLATILE)
                ppp_string (complex_dvalues, dvalue, " volatile");
            if (quals & TYPE_QUAL_RESTRICT)
                ppp_string (complex_dvalues, dvalue, " restrict");

            if (!ADDR_SPACE_GENERIC_P (TYPE_ADDR_SPACE (node)))
                {
                    append_simple_value (
                        complex_dvalues, dvalue,
                        "<address-space-"
                            + std::to_string (
                                TYPE_ADDR_SPACE (node))
                            + ">");
                }

            if (TYPE_REF_CAN_ALIAS_ALL (node))
                ppp_string (complex_dvalues, dvalue, " {ref-all}");
        }
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_offset_type (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    do_niy (node, complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_mem_ref_type (tree node, std::vector<data_value_t> &dvalues,
                   data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    dump_mem_ref (node, complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_array_type (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    unsigned int quals = TYPE_QUALS (node);
    tree tmp;

    if (quals & TYPE_QUAL_ATOMIC)
        ppp_string (complex_dvalues, dvalue, "atomic ");
    if (quals & TYPE_QUAL_CONST)
        ppp_string (complex_dvalues, dvalue, "const ");
    if (quals & TYPE_QUAL_VOLATILE)
        ppp_string (complex_dvalues, dvalue, "volatile ");

    for (tmp = TREE_TYPE (node); TREE_CODE (tmp) == ARRAY_TYPE;
         tmp = TREE_TYPE (tmp))
        ;

    if (TREE_CODE (tmp) != POINTER_TYPE || TREE_TYPE (tmp) != node)
        get_tree_data_values (tmp, complex_dvalues);

    for (tmp = node; TREE_CODE (tmp) == ARRAY_TYPE;
         tmp = TREE_TYPE (tmp))
        {
            tree dom = TYPE_DOMAIN(tmp);
            if (dom)
                get_tree_data_values (dom,
                                      complex_dvalues);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_record_union_type (tree node, std::vector<data_value_t> &dvalues,
                        data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    unsigned int quals = TYPE_QUALS (node);

    if (quals & TYPE_QUAL_ATOMIC)
        ppp_string (complex_dvalues, dvalue, "atomic ");
    if (quals & TYPE_QUAL_CONST)
        ppp_string (complex_dvalues, dvalue, "const ");
    if (quals & TYPE_QUAL_VOLATILE)
        ppp_string (complex_dvalues, dvalue, "volatile ");

    if (!ADDR_SPACE_GENERIC_P (TYPE_ADDR_SPACE (node)))
        {
            ppp_string (
                complex_dvalues, dvalue,
                "<address-space-"
                    + std::to_string (TYPE_ADDR_SPACE (node))
                    + "> ");
        }

    if (TREE_CODE (node) == RECORD_TYPE)
        {
            ppp_string (complex_dvalues, dvalue, "struct");
        }
    else if (TREE_CODE (node) == UNION_TYPE)
        {
            ppp_string (complex_dvalues, dvalue, "union");
        }

    if (TYPE_NAME (node))
        get_tree_data_values (TYPE_NAME (node), complex_dvalues);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_lang_type (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    do_niy (node, complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_function_or_method_type (tree node, std::vector<data_value_t> &dvalues,
                              data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    get_tree_data_values (TREE_TYPE (node), complex_dvalues);
    ppp_space (complex_dvalues, dvalue);
    if (TREE_CODE (node) == METHOD_TYPE)
        {
            if (TYPE_METHOD_BASETYPE (node))
                {
                    get_tree_data_values (
                        TYPE_NAME (TYPE_METHOD_BASETYPE (node)),
                        complex_dvalues);
                }
            else
                {
                    ppp_string (complex_dvalues, dvalue,
                                "<null method basetype>");
                }
            ppp_colon_colon (complex_dvalues, dvalue);
        }
    if (TYPE_IDENTIFIER (node))
        {
            get_tree_data_values (TYPE_NAME (node),
                                  complex_dvalues);
        }
    else if (TYPE_NAME (node) && DECL_NAME (TYPE_NAME (node)))
        {
            dump_decl_name (TYPE_NAME (node), complex_dvalues,
                            dvalue);
        }
    else
        {
            ppp_string (complex_dvalues, dvalue,
                        "<T" + std::to_string (TYPE_UID (node))
                            + ">");
        }
    dump_function_declaration (node, complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

// ============================================================
// Declaration dump functions
// ============================================================

void
dump_function_or_const_decl (tree node, std::vector<data_value_t> &dvalues,
                             data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    dump_decl_name (node, complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_label_decl (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (DECL_NAME (node))
        {
            dump_decl_name (node, complex_dvalues, dvalue);
        }
    else if (LABEL_DECL_UID (node) != -1)
        {
            ppp_string (
                complex_dvalues, dvalue,
                "<L" + std::to_string ((int)LABEL_DECL_UID (node))
                    + ">");
        }
    else
        {
            ppp_string (complex_dvalues, dvalue,
                        "<D" + std::to_string (DECL_UID (node))
                            + ">");
        }
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_type_decl (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (DECL_IS_UNDECLARED_BUILTIN (node))
        {
            return;
        }
    if (DECL_NAME (node))
        dump_decl_name (node, complex_dvalues, dvalue);
    else if (TYPE_NAME (TREE_TYPE (node)) != node)
        {
            ppp_string (complex_dvalues, dvalue,
                        (TREE_CODE (TREE_TYPE (node)) == UNION_TYPE
                             ? "union"
                             : "struct "));
            get_tree_data_values (TREE_TYPE (node),
                                  complex_dvalues);
        }
    else
        ppp_string (complex_dvalues, dvalue, "<anon>");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_var_or_param_decl (tree node, std::vector<data_value_t> &dvalues,
                        data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    dump_decl_name (node, complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_result_decl (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    ppp_string (complex_dvalues, dvalue, "<retval>");
    dump_decl_name (node, complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

// ============================================================
// Constant dump functions
// ============================================================

void
dump_integer_cst (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if ((POINTER_TYPE_P (TREE_TYPE (node))
         || (TYPE_PRECISION (TREE_TYPE (node))
             < TYPE_PRECISION (integer_type_node))
         || exact_log2 (TYPE_PRECISION (TREE_TYPE (node))) == -1
         || tree_int_cst_sgn (node) < 0))
        {
            ppp_string (complex_dvalues, dvalue, "_Literal (");
            get_tree_data_values (TREE_TYPE (node),
                                  complex_dvalues);
            ppp_string (complex_dvalues, dvalue, ") ");
        }
    if (TREE_CODE (TREE_TYPE (node)) == POINTER_TYPE)
        {
            append_simple_value (
                complex_dvalues, dvalue,
                std::to_string (TREE_INT_CST_LOW (node)));
            ppp_string (complex_dvalues, dvalue,
                        "B");
        }
    else if (tree_fits_shwi_p (node))
        {
            append_simple_value (
                complex_dvalues, dvalue,
                std::to_string (tree_to_shwi (node)));
        }
    else if (tree_fits_uhwi_p (node))
        {
            append_simple_value (
                complex_dvalues, dvalue,
                std::to_string (tree_to_uhwi (node)));
        }
    else
        {
            wide_int val = wi::to_wide(node);
            tree type = TREE_TYPE(node);

            if (type != NULL_TREE &&
                wi::neg_p(val, TYPE_SIGN(type)))
            {
                ppp_minus(complex_dvalues, dvalue);
                val = -val;
            }

            char buf[128] = {0};

            print_hex(val, buf);

            ppp_string(
                complex_dvalues,
                dvalue,
                std::string(buf)
            );

        }
    if (!(POINTER_TYPE_P (TREE_TYPE (node))
          || (TYPE_PRECISION (TREE_TYPE (node))
              < TYPE_PRECISION (integer_type_node))
          || exact_log2 (TYPE_PRECISION (TREE_TYPE (node))) == -1))
        {
            if (TYPE_UNSIGNED (TREE_TYPE (node)))
                {
                    ppp_string (complex_dvalues, dvalue, "u");
                }

            if (TYPE_PRECISION (TREE_TYPE (node))
                == TYPE_PRECISION (unsigned_type_node))
                {
                    ;
                }
            else if (TYPE_PRECISION (TREE_TYPE (node))
                     == TYPE_PRECISION (long_unsigned_type_node))
                {
                    ppp_string (complex_dvalues, dvalue, "l");
                }
            else if (TYPE_PRECISION (TREE_TYPE (node))
                     == TYPE_PRECISION (
                         long_long_unsigned_type_node))
                {
                    ppp_string (complex_dvalues, dvalue, "ll");
                }
        }
    if (TREE_OVERFLOW (node))
        {
            ppp_string (complex_dvalues, dvalue, "(OVF)");
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_poly_int_cst (tree node, std::vector<data_value_t> &dvalues,
                   data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "POLY_INT_CST [");
    get_tree_data_values (POLY_INT_CST_COEFF (node, 0),
                          complex_dvalues);

    for (unsigned int i = 1; i < NUM_POLY_INT_COEFFS; ++i)
        {
            ppp_string (complex_dvalues, dvalue, ", ");
            get_tree_data_values (POLY_INT_CST_COEFF (node, i),
                                  complex_dvalues);
        }
    ppp_string (complex_dvalues, dvalue, "]");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_real_cst (tree node, std::vector<data_value_t> &dvalues,
               data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    REAL_VALUE_TYPE d;
    if (TREE_OVERFLOW (node))
        ppp_string (complex_dvalues, dvalue, " overflow");

    d = TREE_REAL_CST (node);
    if (REAL_VALUE_ISINF (d))
        {
            ppp_string (complex_dvalues, dvalue,
                        REAL_VALUE_NEGATIVE (d) ? " -Inf" : " Inf");
        }

    else if (REAL_VALUE_ISNAN (d))
        {
            ppp_string (complex_dvalues, dvalue, " Nan");
        }

    else
        {
            char string[100];
            real_to_decimal (string, &d, sizeof (string), 0, 1);
            ppp_string (complex_dvalues, dvalue, string);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_fixed_cst (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    char string[100];
    fixed_to_decimal (string, TREE_FIXED_CST_PTR (node),
                      sizeof (string));
    ppp_string (dvalues, dvalue, string);
}

void
dump_complex_cst (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "__complex__ (");
    get_tree_data_values (TREE_REALPART (node), complex_dvalues);

    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_IMAGPART (node), complex_dvalues);

    ppp_right_paren (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_string_cst (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "\"");
    if (unsigned nbytes = TREE_STRING_LENGTH (node))
        {
            pretty_print_string (complex_dvalues, dvalue,
                                 TREE_STRING_POINTER (node),
                                 nbytes);
        }
    ppp_string (complex_dvalues, dvalue, "\"");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_vector_cst (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    unsigned i;
    ppp_string (complex_dvalues, dvalue, "_Literal (");
    get_tree_data_values (TREE_TYPE (node), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ") ");

    ppp_string (complex_dvalues, dvalue, "{ ");
    unsigned HOST_WIDE_INT nunits;
    if (!VECTOR_CST_NELTS (node).is_constant (&nunits))
        {
            nunits = vector_cst_encoded_nelts (node);
        }
    for (i = 0; i < nunits; ++i)
        {
            if (i != 0)
                {
                    ppp_string (complex_dvalues, dvalue, ", ");
                }
            get_tree_data_values (VECTOR_CST_ELT (node, i),
                                  complex_dvalues);
        }
    if (!VECTOR_CST_NELTS (node).is_constant ())
        {
            ppp_string (complex_dvalues, dvalue, ", ...");
        }
    ppp_string (complex_dvalues, dvalue, " }");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

// ============================================================
// Misc node dump functions
// ============================================================

void
dump_error_mark (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    append_simple_value (dvalues, dvalue, "<<< error >>>");
}

void
dump_identifier_node (tree node, std::vector<data_value_t> &dvalues,
                      data_value_t &dvalue)
{
    const char *text
        = identifier_to_locale (IDENTIFIER_POINTER (node));
    append_simple_value (dvalues, dvalue, text);
}

void
dump_tree_list (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    while (node && node != error_mark_node)
        {
            if (TREE_PURPOSE (node))
                {
                    get_tree_data_values (TREE_PURPOSE (node),
                                          complex_dvalues);

                    ppp_space (complex_dvalues, dvalue);
                }
            get_tree_data_values (TREE_VALUE (node),
                                  complex_dvalues);
            node = TREE_CHAIN (node);
            if (node && TREE_CODE (node) == TREE_LIST)
                {
                    ppp_comma (complex_dvalues, dvalue);
                    ppp_space (complex_dvalues, dvalue);
                }
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_tree_binfo (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    get_tree_data_values (BINFO_TYPE (node), complex_dvalues);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_tree_vec (tree node, std::vector<data_value_t> &dvalues,
               data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    size_t i;
    if (TREE_VEC_LENGTH (node) > 0)
        {
            size_t len = TREE_VEC_LENGTH (node);
            for (i = 0; i < len - 1; i++)
                {
                    get_tree_data_values (TREE_VEC_ELT (node, i),
                                          complex_dvalues);
                    ppp_comma (complex_dvalues, dvalue);
                    ppp_space (complex_dvalues, dvalue);
                }
            get_tree_data_values (TREE_VEC_ELT (node, len - 1),
                                  complex_dvalues);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

// ============================================================
// Expression dump functions
// ============================================================

void
dump_component_ref (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    tree op0 = TREE_OPERAND (node, 0);
    std::string str = ".";
    if (op0
        && (TREE_CODE (op0) == INDIRECT_REF
            || (TREE_CODE (op0) == MEM_REF
                && TREE_CODE (TREE_OPERAND (op0, 0)) != ADDR_EXPR
                && integer_zerop (TREE_OPERAND (op0, 1))
                && TREE_CODE (TREE_OPERAND (op0, 0)) != INTEGER_CST
                && TREE_TYPE (TREE_OPERAND (op0, 0)) != NULL_TREE
                && (TREE_TYPE (TREE_TYPE (TREE_OPERAND (op0, 0)))
                    == TREE_TYPE (
                        TREE_TYPE (TREE_OPERAND (op0, 1))))
                && (TYPE_MODE (TREE_TYPE (TREE_OPERAND (op0, 0)))
                    == TYPE_MODE (
                        TREE_TYPE (TREE_OPERAND (op0, 1))))
                && (TYPE_REF_CAN_ALIAS_ALL (
                        TREE_TYPE (TREE_OPERAND (op0, 0)))
                    == TYPE_REF_CAN_ALIAS_ALL (
                        TREE_TYPE (TREE_OPERAND (op0, 1))))
                && (TYPE_MAIN_VARIANT (TREE_TYPE (op0))
                    == TYPE_MAIN_VARIANT (TREE_TYPE (
                        TREE_TYPE (TREE_OPERAND (op0, 1)))))
                && MR_DEPENDENCE_CLIQUE (op0) == 0)))
        {
            op0 = TREE_OPERAND (op0, 0);
            str = "->";
        }
    if (op_prio (op0) < op_prio (node))
        {
            ppp_left_paren (complex_dvalues, dvalue);
        }

    get_tree_data_values (op0, complex_dvalues);

    if (op_prio (op0) < op_prio (node))
        {
            ppp_right_paren (complex_dvalues, dvalue);
        }

    ppp_string (complex_dvalues, dvalue, str);

    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);

    op0 = component_ref_field_offset (node);

    if (op0 && TREE_CODE (op0) != INTEGER_CST)
        {
            ppp_string (complex_dvalues, dvalue, "{off: ");
            get_tree_data_values (op0, complex_dvalues);
            ppp_right_brace (complex_dvalues, dvalue);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_bit_field_ref (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    ppp_string (complex_dvalues, dvalue, "BIT_FIELD_REF <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 2), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_bit_insert_expr (tree node, std::vector<data_value_t> &dvalues,
                      data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "BIT_INSERT_EXPR <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 2), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " (");
    if (INTEGRAL_TYPE_P (TREE_TYPE (TREE_OPERAND (node, 1))))
        {
            ppp_decimal_int (complex_dvalues, dvalue,
                             TYPE_PRECISION (TREE_TYPE (
                                 TREE_OPERAND (node, 1))));
        }
    else
        {
            get_tree_data_values (
                TYPE_SIZE (TREE_TYPE (TREE_OPERAND (node, 1))),
                complex_dvalues);
        }
    ppp_string (complex_dvalues, dvalue, " bits)>");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_array_ref (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    tree op0 = TREE_OPERAND (node, 0);
    if (op_prio (op0) < op_prio (node))
        {
            ppp_left_paren (complex_dvalues, dvalue);
        }
    get_tree_data_values (op0, complex_dvalues);

    if (op_prio (op0) < op_prio (node))
        {
            ppp_right_paren (complex_dvalues, dvalue);
        }
    ppp_left_bracket (complex_dvalues, dvalue);
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    if (TREE_CODE (node) == ARRAY_RANGE_REF)
        {
            ppp_string (complex_dvalues, dvalue, " ...");
        }
    ppp_right_bracket (complex_dvalues, dvalue);

    op0 = array_ref_low_bound (node);
    tree op1 = array_ref_element_size (node);

    if (!integer_zerop (op0) || TREE_OPERAND (node, 2)
        || TREE_OPERAND (node, 3))
        {
            ppp_string (complex_dvalues, dvalue, "{lb: ");
            get_tree_data_values (op0, complex_dvalues);
            ppp_string (complex_dvalues, dvalue, " sz: ");
            get_tree_data_values (op1, complex_dvalues);
            ppp_right_brace (complex_dvalues, dvalue);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_constructor (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    unsigned HOST_WIDE_INT ix;
    tree field, val;
    bool is_struct_init = false;
    bool is_array_init = false;
    widest_int curidx;

    ppp_string (complex_dvalues, dvalue, "_Literal (");
    get_tree_data_values (TREE_TYPE (node), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ") ");

    ppp_left_brace (complex_dvalues, dvalue);
    if (TREE_CLOBBER_P (node))
        {
            ppp_string (complex_dvalues, dvalue, "CLOBBER");
            if (CLOBBER_KIND (node) == CLOBBER_EOL)
                {
                    ppp_string (complex_dvalues, dvalue, "(eol)");
                }
        }
    else if (TREE_CODE (TREE_TYPE (node)) == RECORD_TYPE
             || TREE_CODE (TREE_TYPE (node)) == UNION_TYPE)
        is_struct_init = true;
    else if (TREE_CODE (TREE_TYPE (node)) == ARRAY_TYPE
             && TYPE_DOMAIN (TREE_TYPE (node))
             && TYPE_MIN_VALUE (TYPE_DOMAIN (TREE_TYPE (node)))
             && TREE_CODE (
                    TYPE_MIN_VALUE (TYPE_DOMAIN (TREE_TYPE (node))))
                    == INTEGER_CST)
        {
            tree minv
                = TYPE_MIN_VALUE (TYPE_DOMAIN (TREE_TYPE (node)));
            is_array_init = true;
            curidx = wi::to_widest (minv);
        }
    FOR_EACH_CONSTRUCTOR_ELT (CONSTRUCTOR_ELTS (node), ix, field,
                              val)
    {
        if (field)
            {
                if (is_struct_init)
                    {
                        ppp_dot (complex_dvalues, dvalue);
                        get_tree_data_values (field,
                                              complex_dvalues);
                        ppp_equal (complex_dvalues, dvalue);
                    }
                else if (is_array_init
                         && (TREE_CODE (field) != INTEGER_CST
                             || curidx != wi::to_widest (field)))
                    {
                        ppp_left_bracket (complex_dvalues, dvalue);
                        if (TREE_CODE (field) == RANGE_EXPR)
                            {
                                get_tree_data_values (
                                    TREE_OPERAND (field, 0),
                                    complex_dvalues);
                                ppp_string (complex_dvalues, dvalue,
                                            " ... ");
                                get_tree_data_values (
                                    TREE_OPERAND (field, 1),
                                    complex_dvalues);

                                if (TREE_CODE (
                                        TREE_OPERAND (field, 1))
                                    == INTEGER_CST)
                                    {
                                        curidx = wi::to_widest (
                                            TREE_OPERAND (field,
                                                          1));
                                    }
                            }
                        else
                            {
                                get_tree_data_values (
                                    field, complex_dvalues);
                            }
                        if (TREE_CODE (field) == INTEGER_CST)
                            {
                                curidx = wi::to_widest (field);
                            }
                        ppp_string (complex_dvalues, dvalue, "]=");
                    }
            }
        if (is_array_init)
            {
                curidx += 1;
            }
        if (val && TREE_CODE (val) == ADDR_EXPR)
            {
                if (TREE_CODE (TREE_OPERAND (val, 0))
                    == FUNCTION_DECL)
                    {
                        val = TREE_OPERAND (val, 0);
                    }
            }

        if (val && TREE_CODE (val) == FUNCTION_DECL)
            {
                dump_decl_name (val, complex_dvalues, dvalue);
            }
        else
            {
                get_tree_data_values (val, complex_dvalues);
            }
        if (ix != CONSTRUCTOR_NELTS (node) - 1)
            {
                ppp_comma (complex_dvalues, dvalue);
                ppp_space (complex_dvalues, dvalue);
            }
    }
    ppp_right_brace (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_compound_expr (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    tree *tp;

    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);

    ppp_comma (complex_dvalues, dvalue);
    ppp_space (complex_dvalues, dvalue);

    for (tp = &TREE_OPERAND (node, 1);
         TREE_CODE (*tp) == COMPOUND_EXPR;
         tp = &TREE_OPERAND (*tp, 1))
        {
            get_tree_data_values (TREE_OPERAND (*tp, 0),
                                  complex_dvalues);

            ppp_comma (complex_dvalues, dvalue);
            ppp_space (complex_dvalues, dvalue);
        }

    get_tree_data_values (*tp, complex_dvalues);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_statement_list (tree node, std::vector<data_value_t> &dvalues,
                     data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    tree_stmt_iterator si;

    for (si = tsi_start (node); !tsi_end_p (si); tsi_next (&si))
        {
            get_tree_data_values (tsi_stmt (si), complex_dvalues);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_modify_or_init_expr (tree node, std::vector<data_value_t> &dvalues,
                          data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_space (complex_dvalues, dvalue);
    ppp_equal (complex_dvalues, dvalue);
    ppp_space (complex_dvalues, dvalue);
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_target_expr (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "TARGET_EXPR <");
    get_tree_data_values (TARGET_EXPR_SLOT (node), complex_dvalues);
    ppp_comma (complex_dvalues, dvalue);
    ppp_space (complex_dvalues, dvalue);
    get_tree_data_values (TARGET_EXPR_INITIAL (node),
                          complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_decl_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    print_declaration (DECL_EXPR_DECL (node), complex_dvalues,
                       dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_cond_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (TREE_TYPE (node) == NULL
        || TREE_TYPE (node) == void_type_node)
        {
            ppp_string (complex_dvalues, dvalue, "if (");
            get_tree_data_values (COND_EXPR_COND (node),
                                  complex_dvalues);
            ppp_right_paren (complex_dvalues, dvalue);
            if (COND_EXPR_THEN (node)
                && (IS_EMPTY_STMT (COND_EXPR_THEN (node))
                    || TREE_CODE (COND_EXPR_THEN (node))
                           == GOTO_EXPR)
                && COND_EXPR_ELSE (node)
                && (IS_EMPTY_STMT (COND_EXPR_ELSE (node))
                    || TREE_CODE (COND_EXPR_ELSE (node))
                           == GOTO_EXPR))
                {
                    ppp_space (complex_dvalues, dvalue);
                    get_tree_data_values (COND_EXPR_THEN (node),
                                          complex_dvalues);
                    if (!IS_EMPTY_STMT (COND_EXPR_ELSE (node)))
                        {
                            ppp_string (complex_dvalues, dvalue,
                                        " else ");
                            get_tree_data_values (
                                COND_EXPR_ELSE (node),
                                complex_dvalues);
                        }
                }

            if (COND_EXPR_THEN (node))
                {
                    ppp_left_brace (complex_dvalues, dvalue);
                    get_tree_data_values (COND_EXPR_THEN (node),
                                          complex_dvalues);
                    ppp_right_brace (complex_dvalues, dvalue);
                }

            if (COND_EXPR_ELSE (node)
                && !IS_EMPTY_STMT (COND_EXPR_ELSE (node)))
                {
                    ppp_string (complex_dvalues, dvalue, "else");
                    ppp_left_brace (complex_dvalues, dvalue);
                    get_tree_data_values (COND_EXPR_ELSE (node),
                                          complex_dvalues);
                    ppp_right_brace (complex_dvalues, dvalue);
                }
        }
    else
        {
            tree cond_op0 = TREE_OPERAND (node, 0);
            tree cond_op1 = TREE_OPERAND (node, 1);
            tree cond_op2 = TREE_OPERAND (node, 2);

            if (cond_op0 != NULL_TREE)
                get_tree_data_values (cond_op0, complex_dvalues);
            ppp_space (complex_dvalues, dvalue);
            ppp_question (complex_dvalues, dvalue);
            ppp_space (complex_dvalues, dvalue);
            if (cond_op1 != NULL_TREE)
                get_tree_data_values (cond_op1, complex_dvalues);
            ppp_space (complex_dvalues, dvalue);
            ppp_colon (complex_dvalues, dvalue);
            ppp_space (complex_dvalues, dvalue);
            if (cond_op2 != NULL_TREE)
                get_tree_data_values (cond_op2, complex_dvalues);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_bind_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_left_brace (complex_dvalues, dvalue);

    if (BIND_EXPR_VARS (node))
        {
            for (tree op0 = BIND_EXPR_VARS (node); op0;
                 op0 = DECL_CHAIN (op0))
                {
                    print_declaration (op0, complex_dvalues,
                                       dvalue);
                }
        }

    get_tree_data_values (BIND_EXPR_BODY (node), complex_dvalues);
    ppp_right_brace (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_call_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (CALL_EXPR_FN (node) != NULL_TREE)
        print_call_name (CALL_EXPR_FN (node), complex_dvalues,
                         dvalue);
    else
        {
            ppp_dot (complex_dvalues, dvalue);
            ppp_string (complex_dvalues, dvalue,
                        internal_fn_name (CALL_EXPR_IFN (node)));
        }

    ppp_space (complex_dvalues, dvalue);
    ppp_left_paren (complex_dvalues, dvalue);
    {
        tree arg;
        call_expr_arg_iterator iter;
        FOR_EACH_CALL_EXPR_ARG (arg, iter, node)
        {
            get_tree_data_values (arg, complex_dvalues);
            if (more_call_expr_args_p (&iter))
                {
                    ppp_comma (complex_dvalues, dvalue);
                    ppp_space (complex_dvalues, dvalue);
                }
        }
    }
    if (CALL_EXPR_VA_ARG_PACK (node))
        {
            if (call_expr_nargs (node) > 0)
                {
                    ppp_comma (complex_dvalues, dvalue);
                    ppp_space (complex_dvalues, dvalue);
                }
            ppp_string (complex_dvalues, dvalue,
                        "__builtin_va_arg_pack ()");
        }
    ppp_right_paren (complex_dvalues, dvalue);

    tree op1 = CALL_EXPR_STATIC_CHAIN (node);
    if (op1)
        {
            ppp_string (complex_dvalues, dvalue,
                        " [static-chain: ");
            get_tree_data_values (op1, complex_dvalues);
            ppp_right_bracket (complex_dvalues, dvalue);
        }

    if (CALL_EXPR_RETURN_SLOT_OPT (node))
        ppp_string (complex_dvalues, dvalue,
                    " [return slot optimization]");
    if (CALL_EXPR_TAILCALL (node))
        ppp_string (complex_dvalues, dvalue, " [tail call]");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_cleanup_point_expr (tree node, std::vector<data_value_t> &dvalues,
                         data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "<<cleanup_point ");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ">>");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_placeholder_expr (tree node, std::vector<data_value_t> &dvalues,
                       data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "<PLACEHOLDER_EXPR ");
    get_tree_data_values (TREE_TYPE (node), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_binary_op (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    const char *op = op_symbol (node);
    tree op0 = TREE_OPERAND (node, 0);
    tree op1 = TREE_OPERAND (node, 1);

    if (op_prio (op0) <= op_prio (node))
        {
            ppp_left_paren (complex_dvalues, dvalue);
            get_tree_data_values (op0, complex_dvalues);
            ppp_right_paren (complex_dvalues, dvalue);
        }
    else
        {
            get_tree_data_values (op0, complex_dvalues);
        }

    ppp_space (complex_dvalues, dvalue);
    ppp_string (complex_dvalues, dvalue, op);
    ppp_space (complex_dvalues, dvalue);

    if (op_prio (op1) <= op_prio (node))
        {
            ppp_left_paren (complex_dvalues, dvalue);
            get_tree_data_values (op1, complex_dvalues);
            ppp_right_paren (complex_dvalues, dvalue);
        }
    else
        {
            get_tree_data_values (op1, complex_dvalues);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_unary_op (tree node, std::vector<data_value_t> &dvalues,
               data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (TREE_CODE (node) == ADDR_EXPR
        && (TREE_CODE (TREE_OPERAND (node, 0)) == STRING_CST
            || TREE_CODE (TREE_OPERAND (node, 0)) == FUNCTION_DECL))
        ;
    else
        {
            ppp_string (complex_dvalues, dvalue, op_symbol (node));
        }

    if (op_prio (TREE_OPERAND (node, 0)) < op_prio (node))
        {
            ppp_left_paren (complex_dvalues, dvalue);
            get_tree_data_values (TREE_OPERAND (node, 0),
                                  complex_dvalues);
            ppp_right_paren (complex_dvalues, dvalue);
        }
    else
        {
            get_tree_data_values (TREE_OPERAND (node, 0),
                                  complex_dvalues);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_postfix_op (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (op_prio (TREE_OPERAND (node, 0)) < op_prio (node))
        {
            ppp_left_paren (complex_dvalues, dvalue);
            get_tree_data_values (TREE_OPERAND (node, 0),
                                  complex_dvalues);
            ppp_right_paren (complex_dvalues, dvalue);
        }
    else
        {
            get_tree_data_values (TREE_OPERAND (node, 0),
                                  complex_dvalues);
        }
    ppp_string (complex_dvalues, dvalue, op_symbol (node));

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_min_or_max_expr (tree node, std::vector<data_value_t> &dvalues,
                      data_value_t &dvalue, const char *name)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, name);
    ppp_string (complex_dvalues, dvalue, " <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_abs_expr (tree node, std::vector<data_value_t> &dvalues,
               data_value_t &dvalue, const char *name)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, name);
    ppp_string (complex_dvalues, dvalue, " <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_cast_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    tree type = TREE_TYPE (node);
    tree op0 = TREE_OPERAND (node, 0);
    if (type != TREE_TYPE (op0))
        {
            ppp_left_paren (complex_dvalues, dvalue);
            get_tree_data_values (type, complex_dvalues);
            ppp_string (complex_dvalues, dvalue, ") ");
        }
    if (op_prio (op0) < op_prio (node))
        {
            ppp_left_paren (complex_dvalues, dvalue);
        }
    get_tree_data_values (op0, complex_dvalues);
    if (op_prio (op0) < op_prio (node))
        {
            ppp_right_paren (complex_dvalues, dvalue);
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_view_convert_expr (tree node, std::vector<data_value_t> &dvalues,
                        data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "VIEW_CONVERT_EXPR<");

    get_tree_data_values (TREE_TYPE (node), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ">(");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_right_paren (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_paren_expr (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue, const char *fmt)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, fmt);
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, "))");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_complex_builtin_expr (tree node, std::vector<data_value_t> &dvalues,
                           data_value_t &dvalue, const char *name)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, name);
    ppp_string (complex_dvalues, dvalue, " <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_va_arg_expr (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "VA_ARG_EXPR <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_try_finally_expr (tree node, std::vector<data_value_t> &dvalues,
                       data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "try");
    ppp_left_brace (complex_dvalues, dvalue);
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_right_brace (complex_dvalues, dvalue);
    if (TREE_CODE (node) == TRY_CATCH_EXPR)
        {
            node = TREE_OPERAND (node, 1);
            ppp_string (complex_dvalues, dvalue, "catch");
        }
    else
        {
            gcc_assert (TREE_CODE (node) == TRY_FINALLY_EXPR);
            node = TREE_OPERAND (node, 1);
            ppp_string (complex_dvalues, dvalue, "finally");
            if (TREE_CODE (node) == EH_ELSE_EXPR)
                {
                    ppp_left_brace (complex_dvalues, dvalue);
                    get_tree_data_values (TREE_OPERAND (node, 0),
                                          complex_dvalues);
                    ppp_right_brace (complex_dvalues, dvalue);
                    node = TREE_OPERAND (node, 1);
                    ppp_string (complex_dvalues, dvalue, "else");
                }
        }
    ppp_left_brace (complex_dvalues, dvalue);
    get_tree_data_values (node, complex_dvalues);
    ppp_right_brace (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_catch_expr (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "catch (");
    get_tree_data_values (CATCH_TYPES (node), complex_dvalues);
    ppp_right_paren (complex_dvalues, dvalue);
    ppp_left_brace (complex_dvalues, dvalue);
    get_tree_data_values (CATCH_BODY (node), complex_dvalues);
    ppp_right_brace (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_eh_filter_expr (tree node, std::vector<data_value_t> &dvalues,
                     data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "<<<eh_filter (");
    get_tree_data_values (EH_FILTER_TYPES (node), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ")>>>");
    ppp_left_brace (complex_dvalues, dvalue);
    get_tree_data_values (EH_FILTER_FAILURE (node),
                          complex_dvalues);
    ppp_right_brace (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_label_expr (tree node, std::vector<data_value_t> &dvalues,
                 data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    tree op0 = TREE_OPERAND (node, 0);
    if (op0 && DECL_NAME (op0))
        {
            const char *name = IDENTIFIER_POINTER (DECL_NAME (op0));
            if (strcmp (name, "break") == 0
                || strcmp (name, "continue") == 0)
                {
                    return;
                }
        }
    get_tree_data_values (op0, complex_dvalues);
    ppp_colon (complex_dvalues, dvalue);
    if (DECL_NONLOCAL (op0))
        {
            ppp_string (complex_dvalues, dvalue, " [non-local]");
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_loop_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "while (1)");

    ppp_left_brace (complex_dvalues, dvalue);
    get_tree_data_values (LOOP_EXPR_BODY (node), complex_dvalues);
    ppp_right_brace (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_predict_expr (tree node, std::vector<data_value_t> &dvalues,
                   data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "// predicted ");
    if (PREDICT_EXPR_OUTCOME (node))
        {
            ppp_string (complex_dvalues, dvalue, "likely by ");
        }
    else
        {
            ppp_string (complex_dvalues, dvalue, "unlikely by ");
        }
    ppp_string (complex_dvalues, dvalue,
                predictor_name (PREDICT_EXPR_PREDICTOR (node)));
    ppp_string (complex_dvalues, dvalue, " predictor.");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_annotate_expr (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "ANNOTATE_EXPR <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    switch ((enum annot_expr_kind)TREE_INT_CST_LOW (
        TREE_OPERAND (node, 1)))
        {
        case annot_expr_ivdep_kind:
            ppp_string (complex_dvalues, dvalue, ", ivdep");
            break;
        case annot_expr_unroll_kind:
            ppp_string (
                complex_dvalues, dvalue,
                ", unroll "
                    + std::to_string ((int)TREE_INT_CST_LOW (
                        TREE_OPERAND (node, 2))));
            break;
        case annot_expr_no_vector_kind:
            ppp_string (complex_dvalues, dvalue, ", no-vector");
            break;
        case annot_expr_vector_kind:
            ppp_string (complex_dvalues, dvalue, ", vector");
            break;
        case annot_expr_parallel_kind:
            ppp_string (complex_dvalues, dvalue, ", parallel");
            break;
        default:
            gcc_unreachable ();
        }
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_return_expr (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "return");
    tree op0 = TREE_OPERAND (node, 0);
    if (op0)
        {
            ppp_space (complex_dvalues, dvalue);
            if (TREE_CODE (op0) == MODIFY_EXPR)
                {
                    get_tree_data_values (TREE_OPERAND (op0, 1),
                                          complex_dvalues);
                }
            else
                {
                    get_tree_data_values (op0, complex_dvalues);
                }
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_exit_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "if (");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ") break");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_switch_expr (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "switch (");
    get_tree_data_values (SWITCH_COND (node), complex_dvalues);
    ppp_right_paren (complex_dvalues, dvalue);

    ppp_left_brace (complex_dvalues, dvalue);
    if (SWITCH_BODY (node))
        {
            get_tree_data_values (SWITCH_BODY (node),
                                  complex_dvalues);
        }
    ppp_right_brace (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_goto_expr (tree node, std::vector<data_value_t> &dvalues,
                data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    tree op0 = GOTO_DESTINATION (node);
    if (op0 == NULL_TREE)
        {
            append_simple_value (complex_dvalues, dvalue, "goto NULL");
            return;
        }
    if (TREE_CODE (op0) != SSA_NAME && DECL_P (op0)
        && DECL_NAME (op0))
        {
            const char *name = IDENTIFIER_POINTER (DECL_NAME (op0));
            if (strcmp (name, "break") == 0
                || strcmp (name, "continue") == 0)
                {
                    ppp_string (complex_dvalues, dvalue, name);
                    return;
                }
        }
    ppp_string (complex_dvalues, dvalue, "goto ");
    get_tree_data_values (op0, complex_dvalues);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_asm_expr (tree node, std::vector<data_value_t> &dvalues,
               data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "__asm__");
    if (ASM_VOLATILE_P (node))
        {
            ppp_string (complex_dvalues, dvalue, " __volatile__");
        }
    ppp_left_paren (complex_dvalues, dvalue);
    get_tree_data_values (ASM_STRING (node), complex_dvalues);
    ppp_colon (complex_dvalues, dvalue);
    get_tree_data_values (ASM_OUTPUTS (node), complex_dvalues);
    ppp_colon (complex_dvalues, dvalue);
    get_tree_data_values (ASM_INPUTS (node), complex_dvalues);
    if (ASM_CLOBBERS (node))
        {
            ppp_colon (complex_dvalues, dvalue);
            get_tree_data_values (ASM_CLOBBERS (node),
                                  complex_dvalues);
        }
    ppp_right_paren (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_case_label_expr (tree node, std::vector<data_value_t> &dvalues,
                      data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (CASE_LOW (node) && CASE_HIGH (node))
        {
            ppp_string (complex_dvalues, dvalue, "case ");
            get_tree_data_values (CASE_LOW (node), complex_dvalues);
            ppp_string (complex_dvalues, dvalue, " ... ");
            get_tree_data_values (CASE_HIGH (node),
                                  complex_dvalues);
        }
    else if (CASE_LOW (node))
        {
            ppp_string (complex_dvalues, dvalue, "case ");
            get_tree_data_values (CASE_LOW (node), complex_dvalues);
        }
    else
        {
            ppp_string (complex_dvalues, dvalue, "default");
        }
    ppp_colon (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_obj_type_ref (tree node, std::vector<data_value_t> &dvalues,
                   data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "OBJ_TYPE_REF");
    ppp_string (complex_dvalues, dvalue, "<");
    get_tree_data_values (OBJ_TYPE_REF_EXPR (node),
                          complex_dvalues);

    ppp_string (complex_dvalues, dvalue, ",");
    if (virtual_method_call_p (node))
        {
            ppp_string (complex_dvalues, dvalue, "(");
            get_tree_data_values (obj_type_ref_class (node),
                                  complex_dvalues);
            ppp_string (complex_dvalues, dvalue, ")");
        }
    get_tree_data_values (OBJ_TYPE_REF_OBJECT (node),
                          complex_dvalues);
    ppp_arrow (complex_dvalues, dvalue);
    get_tree_data_values (OBJ_TYPE_REF_TOKEN (node),
                          complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ">");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_ssa_name (tree node, std::vector<data_value_t> &dvalues,
               data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    if (SSA_NAME_IDENTIFIER (node))
        {
            if (SSA_NAME_VAR (node)
                && DECL_NAMELESS (SSA_NAME_VAR (node)))
                {
                    dump_fancy_name (complex_dvalues, dvalue,
                                     SSA_NAME_IDENTIFIER (node));
                }

            else if (SSA_NAME_VAR (node))
                {
                    get_tree_data_values (
                        SSA_NAME_IDENTIFIER (node),
                        complex_dvalues);
                }
        }
    ppp_underscore (complex_dvalues, dvalue);
    ppp_decimal_int (complex_dvalues, dvalue,
                     SSA_NAME_VERSION (node));

    if (SSA_NAME_IS_DEFAULT_DEF (node))
        {
            ppp_string (complex_dvalues, dvalue, "(D)");
        }
    if (SSA_NAME_OCCURS_IN_ABNORMAL_PHI (node))
        {
            ppp_string (complex_dvalues, dvalue, "(ab)");
        }

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_with_size_expr (tree node, std::vector<data_value_t> &dvalues,
                     data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "WITH_SIZE_EXPR <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_assert_expr (tree node, std::vector<data_value_t> &dvalues,
                  data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "ASSERT_EXPR <");
    get_tree_data_values (ASSERT_EXPR_VAR (node), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (ASSERT_EXPR_COND (node), complex_dvalues);

    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_scev (tree node, std::vector<data_value_t> &dvalues,
           data_value_t &dvalue, const char *name)
{
    ppp_string (dvalues, dvalue, name);
}

void
dump_polynomial_chrec (tree node, std::vector<data_value_t> &dvalues,
                       data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_left_brace (complex_dvalues, dvalue);
    get_tree_data_values (CHREC_LEFT (node), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", +, ");
    get_tree_data_values (CHREC_RIGHT (node), complex_dvalues);
    ppp_string (complex_dvalues, dvalue,
                "}_" + std::to_string (CHREC_VARIABLE (node)));

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_realign_load_expr (tree node, std::vector<data_value_t> &dvalues,
                        data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, "REALIGN_LOAD <");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 2), complex_dvalues);
    ppp_greater (complex_dvalues, dvalue);

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_vec_cond_expr (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, " VEC_COND_EXPR < ");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " , ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " , ");
    get_tree_data_values (TREE_OPERAND (node, 2), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " > ");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_vec_perm_expr (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, " VEC_PERM_EXPR < ");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " , ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " , ");
    get_tree_data_values (TREE_OPERAND (node, 2), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " > ");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_dot_prod_expr (tree node, std::vector<data_value_t> &dvalues,
                    data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, " DOT_PROD_EXPR < ");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 2), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " > ");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_widen_mult_plus_expr (tree node, std::vector<data_value_t> &dvalues,
                           data_value_t &dvalue, const char *name)
{
    std::vector<data_value_t> complex_dvalues;

    ppp_string (complex_dvalues, dvalue, name);
    ppp_string (complex_dvalues, dvalue, " < ");
    get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, ", ");
    get_tree_data_values (TREE_OPERAND (node, 2), complex_dvalues);
    ppp_string (complex_dvalues, dvalue, " > ");

    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_with_cleanup_expr (tree node, std::vector<data_value_t> &dvalues,
                        data_value_t &dvalue)
{
    std::vector<data_value_t> complex_dvalues;
    do_niy (node, complex_dvalues, dvalue);
    append_complex_value (dvalues, dvalue, complex_dvalues);
}

void
dump_unknown (tree node, std::vector<data_value_t> &dvalues,
              data_value_t &dvalue)
{
    append_simple_value (dvalues, dvalue,
                         "<<< Unknown tree: " + dvalue.code_name
                             + " >>");
}

void
dump_tree_node_dispatcher (tree node, std::vector<data_value_t> &dvalues,
                           data_value_t &dvalue)
{
    switch (dvalue.code)
        {
        case ERROR_MARK:
            dump_error_mark (node, dvalues, dvalue);
            break;

        case IDENTIFIER_NODE:
            dump_identifier_node (node, dvalues, dvalue);
            break;

        case TREE_LIST:
            dump_tree_list (node, dvalues, dvalue);
            break;

        case TREE_BINFO:
            dump_tree_binfo (node, dvalues, dvalue);
            break;

        case TREE_VEC:
            dump_tree_vec (node, dvalues, dvalue);
            break;

        case VOID_TYPE:
        case INTEGER_TYPE:
        case REAL_TYPE:
        case FIXED_POINT_TYPE:
        case COMPLEX_TYPE:
        case VECTOR_TYPE:
        case ENUMERAL_TYPE:
        case BOOLEAN_TYPE:
            dump_void_or_scalar_type (node, dvalues, dvalue);
            break;

        case POINTER_TYPE:
        case REFERENCE_TYPE:
            dump_pointer_or_ref_type (node, dvalues, dvalue);
            break;

        case OFFSET_TYPE:
            dump_offset_type (node, dvalues, dvalue);
            break;

        case MEM_REF:
        case TARGET_MEM_REF:
            dump_mem_ref (node, dvalues, dvalue);
            break;

        case ARRAY_TYPE:
            dump_array_type (node, dvalues, dvalue);
            break;

        case RECORD_TYPE:
        case UNION_TYPE:
        case QUAL_UNION_TYPE:
            dump_record_union_type (node, dvalues, dvalue);
            break;

        case LANG_TYPE:
            dump_lang_type (node, dvalues, dvalue);
            break;

        case FUNCTION_TYPE:
        case METHOD_TYPE:
            dump_function_or_method_type (node, dvalues, dvalue);
            break;

        case INTEGER_CST:
            dump_integer_cst (node, dvalues, dvalue);
            break;

        case POLY_INT_CST:
            dump_poly_int_cst (node, dvalues, dvalue);
            break;

        case REAL_CST:
            dump_real_cst (node, dvalues, dvalue);
            break;

        case FIXED_CST:
            dump_fixed_cst (node, dvalues, dvalue);
            break;

        case COMPLEX_CST:
            dump_complex_cst (node, dvalues, dvalue);
            break;

        case STRING_CST:
            dump_string_cst (node, dvalues, dvalue);
            break;

        case VECTOR_CST:
            dump_vector_cst (node, dvalues, dvalue);
            break;

        case FUNCTION_DECL:
        case CONST_DECL:
            dump_function_or_const_decl (node, dvalues, dvalue);
            break;

        case LABEL_DECL:
            dump_label_decl (node, dvalues, dvalue);
            break;

        case TYPE_DECL:
            dump_type_decl (node, dvalues, dvalue);
            break;

        case VAR_DECL:
        case PARM_DECL:
        case FIELD_DECL:
        case DEBUG_EXPR_DECL:
        case NAMESPACE_DECL:
        case NAMELIST_DECL:
            dump_var_or_param_decl (node, dvalues, dvalue);
            break;

        case RESULT_DECL:
            dump_result_decl (node, dvalues, dvalue);
            break;

        case COMPONENT_REF:
            dump_component_ref (node, dvalues, dvalue);
            break;

        case BIT_FIELD_REF:
            dump_bit_field_ref (node, dvalues, dvalue);
            break;

        case BIT_INSERT_EXPR:
            dump_bit_insert_expr (node, dvalues, dvalue);
            break;

        case ARRAY_REF:
        case ARRAY_RANGE_REF:
            dump_array_ref (node, dvalues, dvalue);
            break;

        case CONSTRUCTOR:
            dump_constructor (node, dvalues, dvalue);
            break;

        case COMPOUND_EXPR:
            dump_compound_expr (node, dvalues, dvalue);
            break;

        case STATEMENT_LIST:
            dump_statement_list (node, dvalues, dvalue);
            break;

        case MODIFY_EXPR:
        case INIT_EXPR:
            dump_modify_or_init_expr (node, dvalues, dvalue);
            break;

        case TARGET_EXPR:
            dump_target_expr (node, dvalues, dvalue);
            break;

        case DECL_EXPR:
            dump_decl_expr (node, dvalues, dvalue);
            break;

        case COND_EXPR:
            dump_cond_expr (node, dvalues, dvalue);
            break;

        case BIND_EXPR:
            dump_bind_expr (node, dvalues, dvalue);
            break;

        case CALL_EXPR:
            dump_call_expr (node, dvalues, dvalue);
            break;

        case WITH_CLEANUP_EXPR:
            dump_with_cleanup_expr (node, dvalues, dvalue);
            break;

        case CLEANUP_POINT_EXPR:
            dump_cleanup_point_expr (node, dvalues, dvalue);
            break;

        case PLACEHOLDER_EXPR:
            dump_placeholder_expr (node, dvalues, dvalue);
            break;

        case WIDEN_SUM_EXPR:
        case WIDEN_MULT_EXPR:
        case MULT_EXPR:
        case MULT_HIGHPART_EXPR:
        case PLUS_EXPR:
        case POINTER_PLUS_EXPR:
        case POINTER_DIFF_EXPR:
        case MINUS_EXPR:
        case TRUNC_DIV_EXPR:
        case CEIL_DIV_EXPR:
        case FLOOR_DIV_EXPR:
        case ROUND_DIV_EXPR:
        case TRUNC_MOD_EXPR:
        case CEIL_MOD_EXPR:
        case FLOOR_MOD_EXPR:
        case ROUND_MOD_EXPR:
        case RDIV_EXPR:
        case EXACT_DIV_EXPR:
        case LSHIFT_EXPR:
        case RSHIFT_EXPR:
        case LROTATE_EXPR:
        case RROTATE_EXPR:
        case WIDEN_LSHIFT_EXPR:
        case BIT_IOR_EXPR:
        case BIT_XOR_EXPR:
        case BIT_AND_EXPR:
        case TRUTH_ANDIF_EXPR:
        case TRUTH_ORIF_EXPR:
        case TRUTH_AND_EXPR:
        case TRUTH_OR_EXPR:
        case TRUTH_XOR_EXPR:
        case LT_EXPR:
        case LE_EXPR:
        case GT_EXPR:
        case GE_EXPR:
        case EQ_EXPR:
        case NE_EXPR:
        case UNLT_EXPR:
        case UNLE_EXPR:
        case UNGT_EXPR:
        case UNGE_EXPR:
        case UNEQ_EXPR:
        case LTGT_EXPR:
        case ORDERED_EXPR:
        case UNORDERED_EXPR:
            dump_binary_op (node, dvalues, dvalue);
            break;

        case NEGATE_EXPR:
        case BIT_NOT_EXPR:
        case TRUTH_NOT_EXPR:
        case ADDR_EXPR:
        case PREDECREMENT_EXPR:
        case PREINCREMENT_EXPR:
        case INDIRECT_REF:
            dump_unary_op (node, dvalues, dvalue);
            break;

        case POSTDECREMENT_EXPR:
        case POSTINCREMENT_EXPR:
            dump_postfix_op (node, dvalues, dvalue);
            break;

        case MIN_EXPR:
            dump_min_or_max_expr (node, dvalues, dvalue, "MIN_EXPR");
            break;

        case MAX_EXPR:
            dump_min_or_max_expr (node, dvalues, dvalue, "MAX_EXPR");
            break;

        case ABS_EXPR:
            dump_abs_expr (node, dvalues, dvalue, "ABS_EXPR");
            break;

        case ABSU_EXPR:
            dump_abs_expr (node, dvalues, dvalue, "ABSU_EXPR");
            break;

        case RANGE_EXPR:
            {
                std::vector<data_value_t> complex_dvalues;
                do_niy (node, complex_dvalues, dvalue);
                append_complex_value (dvalues, dvalue, complex_dvalues);
                break;
            }

        case ADDR_SPACE_CONVERT_EXPR:
        case FIXED_CONVERT_EXPR:
        case FIX_TRUNC_EXPR:
        case FLOAT_EXPR:
        CASE_CONVERT:
            dump_cast_expr (node, dvalues, dvalue);
            break;

        case VIEW_CONVERT_EXPR:
            dump_view_convert_expr (node, dvalues, dvalue);
            break;

        case PAREN_EXPR:
            dump_paren_expr (node, dvalues, dvalue, "((");
            break;

        case NON_LVALUE_EXPR:
            {
                std::vector<data_value_t> complex_dvalues;
                ppp_string (complex_dvalues, dvalue, "NON_LVALUE_EXPR <");
                get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
                ppp_greater (complex_dvalues, dvalue);
                append_complex_value (dvalues, dvalue, complex_dvalues);
                break;
            }

        case SAVE_EXPR:
            {
                std::vector<data_value_t> complex_dvalues;
                ppp_string (complex_dvalues, dvalue, "SAVE_EXPR <");
                get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
                ppp_greater (complex_dvalues, dvalue);
                append_complex_value (dvalues, dvalue, complex_dvalues);
                break;
            }

        case COMPLEX_EXPR:
            {
                std::vector<data_value_t> complex_dvalues;
                ppp_string (complex_dvalues, dvalue, "COMPLEX_EXPR <");
                get_tree_data_values (TREE_OPERAND (node, 0), complex_dvalues);
                ppp_string (complex_dvalues, dvalue, ", ");
                get_tree_data_values (TREE_OPERAND (node, 1), complex_dvalues);
                ppp_greater (complex_dvalues, dvalue);
                append_complex_value (dvalues, dvalue, complex_dvalues);
                break;
            }

        case CONJ_EXPR:
            dump_complex_builtin_expr (node, dvalues, dvalue, "CONJ_EXPR");
            break;

        case REALPART_EXPR:
            dump_complex_builtin_expr (node, dvalues, dvalue, "REALPART_EXPR");
            break;

        case IMAGPART_EXPR:
            dump_complex_builtin_expr (node, dvalues, dvalue, "IMAGPART_EXPR");
            break;

        case VA_ARG_EXPR:
            dump_va_arg_expr (node, dvalues, dvalue);
            break;

        case TRY_FINALLY_EXPR:
            dump_try_finally_expr (node, dvalues, dvalue);
            break;

        case CATCH_EXPR:
            dump_catch_expr (node, dvalues, dvalue);
            break;

        case EH_FILTER_EXPR:
            dump_eh_filter_expr (node, dvalues, dvalue);
            break;

        case LABEL_EXPR:
            dump_label_expr (node, dvalues, dvalue);
            break;

        case LOOP_EXPR:
            dump_loop_expr (node, dvalues, dvalue);
            break;

        case PREDICT_EXPR:
            dump_predict_expr (node, dvalues, dvalue);
            break;

        case ANNOTATE_EXPR:
            dump_annotate_expr (node, dvalues, dvalue);
            break;

        case RETURN_EXPR:
            dump_return_expr (node, dvalues, dvalue);
            break;

        case EXIT_EXPR:
            dump_exit_expr (node, dvalues, dvalue);
            break;

        case SWITCH_EXPR:
            dump_switch_expr (node, dvalues, dvalue);
            break;

        case GOTO_EXPR:
            dump_goto_expr (node, dvalues, dvalue);
            break;

        case ASM_EXPR:
            dump_asm_expr (node, dvalues, dvalue);
            break;

        case CASE_LABEL_EXPR:
            dump_case_label_expr (node, dvalues, dvalue);
            break;

        case OBJ_TYPE_REF:
            dump_obj_type_ref (node, dvalues, dvalue);
            break;

        case SSA_NAME:
            dump_ssa_name (node, dvalues, dvalue);
            break;

        case WITH_SIZE_EXPR:
            dump_with_size_expr (node, dvalues, dvalue);
            break;

        case ASSERT_EXPR:
            dump_assert_expr (node, dvalues, dvalue);
            break;

        case SCEV_KNOWN:
            dump_scev (node, dvalues, dvalue, "scev_known");
            break;

        case SCEV_NOT_KNOWN:
            dump_scev (node, dvalues, dvalue, "scev_not_known");
            break;

        case POLYNOMIAL_CHREC:
            dump_polynomial_chrec (node, dvalues, dvalue);
            break;

        case REALIGN_LOAD_EXPR:
            dump_realign_load_expr (node, dvalues, dvalue);
            break;

        case VEC_COND_EXPR:
            dump_vec_cond_expr (node, dvalues, dvalue);
            break;

        case VEC_PERM_EXPR:
            dump_vec_perm_expr (node, dvalues, dvalue);
            break;

        case DOT_PROD_EXPR:
            dump_dot_prod_expr (node, dvalues, dvalue);
            break;

        case WIDEN_MULT_PLUS_EXPR:
            dump_widen_mult_plus_expr (node, dvalues, dvalue,
                                       " WIDEN_MULT_PLUS_EXPR");
            break;

        case WIDEN_MULT_MINUS_EXPR:
            dump_widen_mult_plus_expr (node, dvalues, dvalue,
                                       " WIDEN_MULT_MINUS_EXPR");
            break;

        default:
            dump_unknown (node, dvalues, dvalue);
            break;
        }
}
