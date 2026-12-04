#ifndef ZLANG_SPEC_FIXTURES_H
#define ZLANG_SPEC_FIXTURES_H

/* These literals are copied from the conformance examples in SPEC.md. The
   parser consumes the source strings and the emitter is checked against the
   expected C strings, keeping the contract in one place. */

#define ZLANG_SPEC_SCALAR_SOURCE "stack int32 var = 10;"
#define ZLANG_SPEC_SCALAR_EXPECTED "int32_t app_local_var = 10;"

#define ZLANG_SPEC_PRINT_SOURCE "write(\"Hello\");"
#define ZLANG_SPEC_PRINT_EXPECTED "zlang_std_io_write_string(zlang_gen_literal_0);"

#define ZLANG_SPEC_FOREACH_SOURCE                                                                  \
    "stack array[4] int32 values;\n"                                                               \
    "foreach (item in values) {\n"                                                                 \
    "    write(\"Hello\");\n"                                                                      \
    "}"
#define ZLANG_SPEC_FOREACH_SEQUENCE_EXPECTED                                                       \
    "zlang_gen_array_i32_4_t app_local_values = { { 0, 0, 0, 0 } };"
#define ZLANG_SPEC_FOREACH_LOOP_EXPECTED                                                           \
    "for (uint32_t zlang_gen_foreach_1 = ZLANG_ZERO; zlang_gen_foreach_1 < 4; "                    \
    "++zlang_gen_foreach_1)"
#define ZLANG_SPEC_FOREACH_ITEM_EXPECTED                                                           \
    "int32_t app_local_item = app_local_values.data_[zlang_gen_foreach_1];"
#define ZLANG_SPEC_FOREACH_CALLBACK "zlang_for_each"

#define ZLANG_SPEC_UNBOUNDED_SOURCE "stack array int32 values;"
#define ZLANG_SPEC_UNBOUNDED_EXPECTED_CODE 3001U

#define ZLANG_SPEC_STATIC_SEQUENCE_SOURCE "static array[32] int32 values;"
#define ZLANG_SPEC_STATIC_SEQUENCE_EXPECTED "static zlang_gen_array_i32_32_t app_local_values ="
#define ZLANG_SPEC_ADD_SOURCE "stack int32 total = 1 + 2;"
#define ZLANG_SPEC_ADD_EXPECTED "int32_t app_local_total = zlang_add_i32(1, 2);"

#define ZLANG_SPEC_IF_SOURCE                                                                       \
    "stack boolean ready = true;\n"                                                                \
    "if (ready) {\n"                                                                               \
    "    write(\"yes\");\n"                                                                        \
    "} else {\n"                                                                                   \
    "    write(\"no\");\n"                                                                         \
    "}"
#define ZLANG_SPEC_IF_EXPECTED "if (app_local_ready) {"
#define ZLANG_SPEC_IF_ELSE_EXPECTED "} else {"

#define ZLANG_SPEC_REPEAT_SOURCE "repeat (2U) { write(\"tick\"); }"
#define ZLANG_SPEC_REPEAT_EXPECTED                                                                 \
    "for (uint32_t zlang_gen_repeat_1 = ZLANG_ZERO; zlang_gen_repeat_1 < 2U; "                     \
    "++zlang_gen_repeat_1) {"

#define ZLANG_SPEC_FUNCTION_SOURCE                                                                 \
    "function add(clone int32 left, clone int32 right): clone int32 {\n"                           \
    "    return left + right;\n"                                                                   \
    "}"
#define ZLANG_SPEC_FUNCTION_EXPECTED                                                               \
    "int32_t app_fn_add(int32_t app_param_left, int32_t app_param_right) {"
#define ZLANG_SPEC_FUNCTION_RETURN_EXPECTED "return zlang_add_i32(app_param_left, app_param_right);"

#define ZLANG_SPEC_FUNCTION_USER_TYPES_SOURCE                                                      \
    "struct Point { stack int32 x; int32 y; }\n"                                                   \
    "enum Color { RED, BLUE }\n"                                                                   \
    "function make(): clone Point {\n"                                                             \
    "    stack Point result;\n"                                                                    \
    "    result.x = 1;\n"                                                                          \
    "    return result;\n"                                                                         \
    "}\n"                                                                                          \
    "function paint(clone Point value, clone Color color): clone Point {\n"                        \
    "    value.x = 2;\n"                                                                           \
    "    return value;\n"                                                                          \
    "}\n"                                                                                          \
    "stack Point made = make();\n"                                                                 \
    "stack Color chosen = BLUE;\n"                                                                 \
    "stack Point painted = paint(made, chosen);"
#define ZLANG_SPEC_FUNCTION_USER_TYPE_RETURN_EXPECTED "app_struct_point_t app_fn_make(void) {"
#define ZLANG_SPEC_FUNCTION_USER_TYPE_PARAMETERS_EXPECTED                                          \
    "app_struct_point_t app_fn_paint(app_struct_point_t app_param_value, app_enum_color_t "        \
    "app_param_color) {"
#define ZLANG_SPEC_FUNCTION_USER_TYPE_CALL_EXPECTED                                                \
    "app_struct_point_t app_local_painted = app_fn_paint(app_local_made, app_local_chosen);"

#define ZLANG_SPEC_APPEND_INDEX_SOURCE                                                             \
    "stack array[4] int32 values;\n"                                                               \
    "stack int32 first = values[0];"
#define ZLANG_SPEC_APPEND_EXPECTED "zlang_gen_array_i32_4_t app_local_values = "
#define ZLANG_SPEC_INDEX_EXPECTED "zlang_array_get_i32(app_local_values.data_, 0"

#define ZLANG_SPEC_CONFORMANCE_SOURCE                                                              \
    "stack int32 first = 1;\n"                                                                     \
    "stack uint32 count = 2U;\n"                                                                   \
    "stack boolean ready = false;\n"                                                               \
    "stack string label = \"text\";\n"                                                             \
    "stack array[4] int32 values;\n"                                                               \
    "{ stack int32 scoped = 3; }\n"                                                                \
    "if (ready) { write(\"yes\"); }\n"                                                             \
    "while (ready) { }\n"                                                                          \
    "foreach (item in values) { write(label); }\n"                                                 \
    "repeat (2U) { }\n"                                                                            \
    "function noop() { return; }\n"                                                                \
    "first = 4;\n"                                                                                 \
    "stack boolean matched = first == 4;\n"

#define ZLANG_SPEC_CONFORMANCE_INTEGER_EXPECTED "int32_t app_local_first = 1;"
#define ZLANG_SPEC_CONFORMANCE_UNSIGNED_EXPECTED "uint32_t app_local_count = 2U;"
#define ZLANG_SPEC_CONFORMANCE_BOOLEAN_EXPECTED "bool app_local_ready = false;"
#define ZLANG_SPEC_CONFORMANCE_STRING_EXPECTED                                                     \
    "zlang_string_t app_local_label = zlang_gen_literal_0;"
#define ZLANG_SPEC_CONFORMANCE_BLOCK_EXPECTED "{\n        int32_t app_local_scoped = 3;"
#define ZLANG_SPEC_CONFORMANCE_IF_EXPECTED "if (app_local_ready) {"
#define ZLANG_SPEC_CONFORMANCE_WHILE_EXPECTED "while (app_local_ready) {"
#define ZLANG_SPEC_CONFORMANCE_FOREACH_EXPECTED                                                    \
    "for (uint32_t zlang_gen_foreach_2 = ZLANG_ZERO; zlang_gen_foreach_2 < 4; "                    \
    "++zlang_gen_foreach_2)"
#define ZLANG_SPEC_CONFORMANCE_REPEAT_EXPECTED                                                     \
    "for (uint32_t zlang_gen_repeat_3 = ZLANG_ZERO; zlang_gen_repeat_3 < 2U;"
#define ZLANG_SPEC_CONFORMANCE_FUNCTION_EXPECTED "void app_fn_noop(void) {"
#define ZLANG_SPEC_CONFORMANCE_RETURN_EXPECTED "return;"
#define ZLANG_SPEC_CONFORMANCE_ASSIGNMENT_EXPECTED "app_local_first = 4;"
#define ZLANG_SPEC_CONFORMANCE_EQUAL_EXPECTED "app_local_first == 4"
#define ZLANG_SPEC_CONFORMANCE_IDENTIFIER_EXPECTED "zlang_std_io_write_string(app_local_label);"

#define ZLANG_SPEC_INFERRED_INITIALIZER_SOURCE "stack array[3] int32 values = {1, 2, 3};"
#define ZLANG_SPEC_INFERRED_INITIALIZER_EXPECTED                                                   \
    "zlang_gen_array_i32_3_t app_local_values = { { 1, 2, 3 } };"

#define ZLANG_SPEC_PARTIAL_INITIALIZER_SOURCE "stack array[5] int32 values = {1, 2, 3};"
#define ZLANG_SPEC_PARTIAL_INITIALIZER_EXPECTED                                                    \
    "zlang_gen_array_i32_5_t app_local_values = { { 1, 2, 3, 0, 0 } };"

#define ZLANG_SPEC_INDEX_ASSIGNMENT_SOURCE                                                         \
    "stack array[4] int32 values;\n"                                                               \
    "values[0] = 10;"
#define ZLANG_SPEC_INDEX_ASSIGNMENT_EXPECTED "app_local_values.data_[zlang_gen_index_0] = 10;"
#define ZLANG_SPEC_INDEX_ASSIGNMENT_TRAP "zlang_trap(ZLANG_TRAP_BOUNDS);"

#define ZLANG_SPEC_LITERAL_CONCAT_SOURCE "stack string message = \"temp_\" + \"_01\";"
#define ZLANG_SPEC_LITERAL_CONCAT_EXPECTED "zlang_gen_literal_0;"

#define ZLANG_SPEC_VARIABLE_CONCAT_SOURCE                                                          \
    "stack string prefix = \"temp_\";\n"                                                           \
    "stack string[32] label = prefix + \"sensor\";"
#define ZLANG_SPEC_VARIABLE_CONCAT_EXPECTED "ZLANG_LABEL_CAPACITY"

#define ZLANG_SPEC_CALL_SOURCE                                                                     \
    "function add(clone int32 left, clone int32 right): clone int32 {\n"                           \
    "    return left + right;\n"                                                                   \
    "}\n"                                                                                          \
    "stack int32 total = add(2, 3);"
#define ZLANG_SPEC_CALL_EXPECTED "int32_t app_local_total = app_fn_add(2, 3);"

#define ZLANG_SPEC_OPERATORS_SOURCE                                                                \
    "stack int32 total = 4;\n"                                                                     \
    "stack boolean smaller = total < 10;\n"                                                        \
    "stack boolean bigger = total > 2;\n"                                                          \
    "stack boolean lower_equal = total <= 4;\n"                                                    \
    "stack boolean greater_equal = total >= 4;\n"                                                  \
    "stack boolean different = total != 2;"
#define ZLANG_SPEC_LESS_EXPECTED "bool app_local_smaller = app_local_total < 10;"
#define ZLANG_SPEC_NOT_EQUAL_EXPECTED "bool app_local_different = app_local_total != 2;"

#define ZLANG_SPEC_SIBLING_SCOPES_SOURCE                                                           \
    "{ stack int32 item = 1; }\n"                                                                  \
    "{ stack int32 item = 2; write(item); }"
#define ZLANG_SPEC_SIBLING_SCOPES_EXPECTED "int32_t app_local_item_0 = 2;"

#define ZLANG_SPEC_ELSE_IF_SOURCE                                                                  \
    "stack int32 value = 2;\n"                                                                     \
    "if (value == 1) { write(\"one\"); }\n"                                                        \
    "else if (value == 2) { write(\"two\"); }\n"                                                   \
    "else if (value == 3) { write(\"three\"); }\n"                                                 \
    "else { write(\"other\"); }"
#define ZLANG_SPEC_ELSE_IF_SECOND_EXPECTED "} else if (app_local_value == 2) {"
#define ZLANG_SPEC_ELSE_IF_THIRD_EXPECTED "} else if (app_local_value == 3) {"
#define ZLANG_SPEC_ELSE_IF_FINAL_EXPECTED "} else {"

#define ZLANG_SPEC_LOGICAL_SOURCE                                                                  \
    "stack boolean a = true;\n"                                                                    \
    "stack boolean b = false;\n"                                                                   \
    "stack boolean negated = !a;\n"                                                                \
    "stack boolean both = a && b;\n"                                                               \
    "stack boolean either = a || b;\n"                                                             \
    "stack boolean mixed = !(a && b) || a;\n"                                                      \
    "stack int32 value = 2;\n"                                                                     \
    "stack boolean compared = !(value > 10);"
#define ZLANG_SPEC_LOGICAL_NOT_EXPECTED "bool app_local_negated = (!app_local_a);"
#define ZLANG_SPEC_LOGICAL_AND_EXPECTED "bool app_local_both = (app_local_a && app_local_b);"
#define ZLANG_SPEC_LOGICAL_OR_EXPECTED "bool app_local_either = (app_local_a || app_local_b);"
#define ZLANG_SPEC_LOGICAL_GROUP_EXPECTED                                                          \
    "bool app_local_mixed = ((!(app_local_a && app_local_b)) || app_local_a);"
#define ZLANG_SPEC_LOGICAL_COMPARISON_EXPECTED                                                     \
    "bool app_local_compared = (!(app_local_value > 10));"

#define ZLANG_SPEC_LOOP_JUMPS_SOURCE                                                               \
    "stack array[3] int32 values = {1, 2, 3};\n"                                                   \
    "foreach (item in values) {\n"                                                                 \
    "    if (item == 2) { continue; }\n"                                                           \
    "    if (item == 3) { break; }\n"                                                              \
    "    write(\"kept\");\n"                                                                       \
    "}\n"                                                                                          \
    "while (true) { break; }\n"                                                                    \
    "repeat (2U) { continue; }"
#define ZLANG_SPEC_BREAK_EXPECTED "break;"
#define ZLANG_SPEC_CONTINUE_EXPECTED "continue;"

#define ZLANG_SPEC_SELF_CONCAT_SOURCE                                                              \
    "stack string[16] label = \"a\";\n"                                                            \
    "label = label + \"b\";"
#define ZLANG_SPEC_SELF_CONCAT_EXPECTED "(zlang_string_t[]){ app_local_label, "

#define ZLANG_SPEC_NESTED_NO_DUPLICATES_SOURCE                                                     \
    "stack array[1] int32 values = {1};\n"                                                         \
    "foreach (item in values) {\n"                                                                 \
    "    if (item == 1) { write(\"once\"); }\n"                                                    \
    "}"

#define ZLANG_SPEC_ARITHMETIC_SOURCE                                                               \
    "stack int32 total = 10 - 2;\n"                                                                \
    "stack int32 product = total * 3;\n"                                                           \
    "stack int32 quotient = product / 2;\n"                                                        \
    "stack int32 remainder = product % 5;\n"                                                       \
    "stack int32 negative = -total;"
#define ZLANG_SPEC_SUB_EXPECTED "int32_t app_local_total = zlang_sub_i32(10, 2);"
#define ZLANG_SPEC_MUL_EXPECTED "zlang_mul_i32(app_local_total, 3)"
#define ZLANG_SPEC_DIV_EXPECTED "zlang_div_i32(app_local_product, 2)"
#define ZLANG_SPEC_MOD_EXPECTED "zlang_mod_i32(app_local_product, 5)"
#define ZLANG_SPEC_NEGATIVE_EXPECTED "int32_t app_local_negative = zlang_neg_i32(app_local_total);"

#define ZLANG_SPEC_COMPOUND_SOURCE                                                                 \
    "stack int32 total = 1;\n"                                                                     \
    "total += 2;\n"                                                                                \
    "total -= 1;\n"                                                                                \
    "total *= 3;\n"                                                                                \
    "total /= 2;\n"                                                                                \
    "total %= 2;"
#define ZLANG_SPEC_COMPOUND_ADD_EXPECTED "app_local_total = zlang_add_i32(app_local_total, 2);"
#define ZLANG_SPEC_COMPOUND_MOD_EXPECTED "app_local_total = zlang_mod_i32(app_local_total, 2);"

#define ZLANG_SPEC_LENGTH_SOURCE                                                                   \
    "stack array[4] int32 values = {1, 2};\n"                                                      \
    "stack uint32 count = length(values);"
#define ZLANG_SPEC_LENGTH_EXPECTED "uint32_t app_local_count = 4;"

#define ZLANG_SPEC_SCALAR_PRINT_SOURCE                                                             \
    "write(1);\n"                                                                                  \
    "write(2U);\n"                                                                                 \
    "write(true);"
#define ZLANG_SPEC_PRINT_I32_EXPECTED "zlang_std_io_write_i32(1);"
#define ZLANG_SPEC_PRINT_U32_EXPECTED "zlang_std_io_write_u32(2U);"
#define ZLANG_SPEC_PRINT_BOOL_EXPECTED "zlang_std_io_write_bool(true);"

#define ZLANG_SPEC_STRING_SEQUENCE_SOURCE                                                          \
    "stack array[2] string[8] names = {\"a\", \"b\"};\n"                                           \
    "names[0] = \"d\";"
#define ZLANG_SPEC_STRING_SEQUENCE_TYPE_EXPECTED "typedef struct zlang_gen_array_string_2_s8_t"
#define ZLANG_SPEC_STRING_SEQUENCE_APPEND_EXPECTED "_names.data_[0] = zlang_string_concat("
#define ZLANG_SPEC_STRING_SEQUENCE_STORAGE_EXPECTED "ZLANG_NAMES_ELEMENT_CAPACITY + ZLANG_ONE"

#define ZLANG_SPEC_LEGACY_SEQUENCE_SOURCE "int32 values[4];"

#define ZLANG_SPEC_FOR_SOURCE                                                                      \
    "stack array[3] int32 values = {1, 2, 3};\n"                                                   \
    "for (stack uint32 index = 0U; index < length(values); index += 1U) {\n"                       \
    "    write(values[index]);\n"                                                                  \
    "}"
#define ZLANG_SPEC_FOR_EXPECTED                                                                    \
    "for (uint32_t app_local_index = 0U; (app_local_index < 3); app_local_index = "                \
    "zlang_add_u32(app_local_index, 1U))"

#define ZLANG_SPEC_NESTED_LOOPS_SOURCE                                                             \
    "stack array[2] int32 values = {1, 2};\n"                                                      \
    "for (stack uint32 outer = 0U; outer < 2U; outer += 1U) {\n"                                   \
    "    for (stack uint32 inner = 0U; inner < 2U; inner += 1U) {\n"                               \
    "        write(outer);\n"                                                                      \
    "    }\n"                                                                                      \
    "}\n"                                                                                          \
    "foreach (row, item in values) {\n"                                                            \
    "    foreach (column, other in values) {\n"                                                    \
    "        write(row);\n"                                                                        \
    "    }\n"                                                                                      \
    "}"

#define ZLANG_SPEC_INDEXED_FOREACH_SOURCE                                                          \
    "stack array[2] int32 values = {1, 2};\n"                                                      \
    "foreach (index, item in values) {\n"                                                          \
    "    write(index);\n"                                                                          \
    "    write(item);\n"                                                                           \
    "}"
#define ZLANG_SPEC_INDEXED_FOREACH_EXPECTED "uint32_t app_local_index = zlang_gen_foreach_0;"

#define ZLANG_SPEC_CONST_SOURCE "const stack int32 limit = 10;"
#define ZLANG_SPEC_CONST_EXPECTED "const int32_t app_local_limit = 10;"
#define ZLANG_SPEC_CONST_ASSIGN_SOURCE "const stack int32 limit = 10;\nlimit = 11;"

#define ZLANG_SPEC_STRING_INDEX_SOURCE                                                             \
    "stack string[8] text = \"abc\";\n"                                                            \
    "stack uint32 first = text[0];"
#define ZLANG_SPEC_STRING_INDEX_EXPECTED "zlang_string_byte(app_local_text, 0)"

#define ZLANG_SPEC_SIBLING_SEQUENCE_TYPES_SOURCE                                                   \
    "{ stack array[2] int32 values; }\n"                                                           \
    "{ stack array[3] int32 values; }"
#define ZLANG_SPEC_SIBLING_CAPACITY_FIRST "ZLANG_VALUES_CAPACITY 2U"
#define ZLANG_SPEC_SIBLING_CAPACITY_SECOND "ZLANG_VALUES_0_CAPACITY 3U"
#define ZLANG_SPEC_SIBLING_TYPE_SECOND "zlang_gen_array_i32_3_t"

#define ZLANG_SPEC_LITERAL_DEDUPE_SOURCE "write(\"a\");\nwrite(\"a\");"

#define ZLANG_SPEC_RECORD_ENUM_SOURCE                                                              \
    "struct Point {\n"                                                                             \
    "    stack int32 x;\n"                                                                         \
    "    stack int32 y;\n"                                                                         \
    "}\n"                                                                                          \
    "enum Color {\n"                                                                               \
    "    RED,\n"                                                                                   \
    "    GREEN,\n"                                                                                 \
    "    BLUE\n"                                                                                   \
    "}\n"                                                                                          \
    "stack Point point;\n"                                                                         \
    "point.x = 1;\n"                                                                               \
    "stack array[2] Point points;\n"                                                               \
    "points[0].x = 2;\n"                                                                           \
    "write(points[0].y);\n"                                                                        \
    "stack Color current = GREEN;\n"                                                               \
    "write(to_int32(current));"
#define ZLANG_SPEC_RECORD_TYPE_EXPECTED "typedef struct app_struct_point_t"
#define ZLANG_SPEC_ENUM_TYPE_EXPECTED "typedef enum app_enum_color_t"
#define ZLANG_SPEC_ENUM_VALUE_EXPECTED "ZLANG_COLOR_GREEN"
#define ZLANG_SPEC_FIELD_ASSIGN_EXPECTED "app_local_point.x_ = 1;"
#define ZLANG_SPEC_SEQUENCE_FIELD_ASSIGN_EXPECTED "zlang_gen_field_ptr_"

#define ZLANG_SPEC_CSE_SOURCE                                                                      \
    "stack array[2] int32 values = {1, 2};\n"                                                      \
    "if (values[0] > 1) { write(\"a\"); }\n"                                                       \
    "else if (values[0] == 2) { write(\"b\"); }"

#define ZLANG_SPEC_READABLE_LAYOUT_SOURCE                                                          \
    "const stack int32 base = 2;\n"                                                                \
    "stack array[3] int32 values = {1, 2, 3};\n"                                                   \
    "stack string label = \"text\";\n"                                                             \
    "stack int32 first = values[0];\n"                                                             \
    "write(label);"

#define ZLANG_SPEC_TEST_STACK_LIMIT 64U

#endif /* ZLANG_SPEC_FIXTURES_H */

#define ZLANG_SPEC_FORWARD_CALL_SOURCE                                                             \
    "function first(): clone int32 {\n"                                                            \
    "    return second();\n"                                                                       \
    "}\n"                                                                                          \
    "function second(): clone int32 {\n"                                                           \
    "    return 7;\n"                                                                              \
    "}\n"                                                                                          \
    "write(first());"
#define ZLANG_SPEC_FORWARD_PROTOTYPE_EXPECTED "int32_t app_fn_second(void);"

#define ZLANG_SPEC_USED_HELPERS_SOURCE                                                             \
    "stack array[2][2] int32 grid = {{1, 2}, {3, 4}};\n"                                           \
    "stack int32 value = grid[0][1];"
#define ZLANG_SPEC_UNUSED_HELPER "static inline void zlang_gen_array_set_2_i32"
