#include <stdbool.h>
#include <stdint.h>
#include "build/include/zlang/bootstrap.h"
#define ZLANG_BRIDGE_SCAFFOLDING_DISABLED

#include "host/bridge/hostio.h"
#include <zlang/runtime/runtime.h>

/* generated value constants */
#define ZLANG_ZERO 0U
#define ZLANG_ONE 1U
#define ZLANG_TWO 2U

/* generated capacities */
#define ZLANG_STARTS_CAPACITY 256U
#define ZLANG_STARTS_LENGTH ZLANG_STARTS_EXTENT_0
#define ZLANG_STARTS_EXTENT_0 256U
#define ZLANG_LENS_CAPACITY 256U
#define ZLANG_LENS_LENGTH ZLANG_LENS_EXTENT_0
#define ZLANG_LENS_EXTENT_0 256U
#define ZLANG_LINE_CAPACITY 512U


/* generated sequence types */
typedef struct zlang_gen_array_u32_256_t {
    uint32_t data_[ZLANG_STARTS_CAPACITY];
} zlang_gen_array_u32_256_t;

/* generated string literals */
#define ZLANG_LITERAL_0_LENGTH 6U
static const char zlang_gen_literal_0_data[] = "uint32";
static const zlang_string_t zlang_gen_literal_0 = { zlang_gen_literal_0_data, ZLANG_LITERAL_0_LENGTH };
#define ZLANG_LITERAL_1_LENGTH 8U
static const char zlang_gen_literal_1_data[] = "uint32_t";
static const zlang_string_t zlang_gen_literal_1 = { zlang_gen_literal_1_data, ZLANG_LITERAL_1_LENGTH };
#define ZLANG_LITERAL_2_LENGTH 5U
static const char zlang_gen_literal_2_data[] = "int32";
static const zlang_string_t zlang_gen_literal_2 = { zlang_gen_literal_2_data, ZLANG_LITERAL_2_LENGTH };
#define ZLANG_LITERAL_3_LENGTH 7U
static const char zlang_gen_literal_3_data[] = "int32_t";
static const zlang_string_t zlang_gen_literal_3 = { zlang_gen_literal_3_data, ZLANG_LITERAL_3_LENGTH };
#define ZLANG_LITERAL_4_LENGTH 7U
static const char zlang_gen_literal_4_data[] = "boolean";
static const zlang_string_t zlang_gen_literal_4 = { zlang_gen_literal_4_data, ZLANG_LITERAL_4_LENGTH };
#define ZLANG_LITERAL_5_LENGTH 4U
static const char zlang_gen_literal_5_data[] = "bool";
static const zlang_string_t zlang_gen_literal_5 = { zlang_gen_literal_5_data, ZLANG_LITERAL_5_LENGTH };
#define ZLANG_LITERAL_6_LENGTH 6U
static const char zlang_gen_literal_6_data[] = "string";
static const zlang_string_t zlang_gen_literal_6 = { zlang_gen_literal_6_data, ZLANG_LITERAL_6_LENGTH };
#define ZLANG_LITERAL_7_LENGTH 14U
static const char zlang_gen_literal_7_data[] = "zlang_string_t";
static const zlang_string_t zlang_gen_literal_7 = { zlang_gen_literal_7_data, ZLANG_LITERAL_7_LENGTH };
#define ZLANG_LITERAL_8_LENGTH 5U
static const char zlang_gen_literal_8_data[] = "clone";
static const zlang_string_t zlang_gen_literal_8 = { zlang_gen_literal_8_data, ZLANG_LITERAL_8_LENGTH };
#define ZLANG_LITERAL_9_LENGTH 9U
static const char zlang_gen_literal_9_data[] = "reference";
static const zlang_string_t zlang_gen_literal_9 = { zlang_gen_literal_9_data, ZLANG_LITERAL_9_LENGTH };
#define ZLANG_LITERAL_10_LENGTH 5U
static const char zlang_gen_literal_10_data[] = "array";
static const zlang_string_t zlang_gen_literal_10 = { zlang_gen_literal_10_data, ZLANG_LITERAL_10_LENGTH };
#define ZLANG_LITERAL_11_LENGTH 2U
static const char zlang_gen_literal_11_data[] = " *";
static const zlang_string_t zlang_gen_literal_11 = { zlang_gen_literal_11_data, ZLANG_LITERAL_11_LENGTH };
#define ZLANG_LITERAL_12_LENGTH 1U
static const char zlang_gen_literal_12_data[] = " ";
static const zlang_string_t zlang_gen_literal_12 = { zlang_gen_literal_12_data, ZLANG_LITERAL_12_LENGTH };
#define ZLANG_LITERAL_13_LENGTH 1U
static const char zlang_gen_literal_13_data[] = ",";
static const zlang_string_t zlang_gen_literal_13 = { zlang_gen_literal_13_data, ZLANG_LITERAL_13_LENGTH };
#define ZLANG_LITERAL_14_LENGTH 2U
static const char zlang_gen_literal_14_data[] = ", ";
static const zlang_string_t zlang_gen_literal_14 = { zlang_gen_literal_14_data, ZLANG_LITERAL_14_LENGTH };
#define ZLANG_LITERAL_15_LENGTH 1U
static const char zlang_gen_literal_15_data[] = "{";
static const zlang_string_t zlang_gen_literal_15 = { zlang_gen_literal_15_data, ZLANG_LITERAL_15_LENGTH };
#define ZLANG_LITERAL_16_LENGTH 4U
static const char zlang_gen_literal_16_data[] = "main";
static const zlang_string_t zlang_gen_literal_16 = { zlang_gen_literal_16_data, ZLANG_LITERAL_16_LENGTH };
#define ZLANG_LITERAL_17_LENGTH 4U
static const char zlang_gen_literal_17_data[] = "int ";
static const zlang_string_t zlang_gen_literal_17 = { zlang_gen_literal_17_data, ZLANG_LITERAL_17_LENGTH };
#define ZLANG_LITERAL_18_LENGTH 5U
static const char zlang_gen_literal_18_data[] = "bool ";
static const zlang_string_t zlang_gen_literal_18 = { zlang_gen_literal_18_data, ZLANG_LITERAL_18_LENGTH };
#define ZLANG_LITERAL_19_LENGTH 9U
static const char zlang_gen_literal_19_data[] = "uint32_t ";
static const zlang_string_t zlang_gen_literal_19 = { zlang_gen_literal_19_data, ZLANG_LITERAL_19_LENGTH };
#define ZLANG_LITERAL_20_LENGTH 8U
static const char zlang_gen_literal_20_data[] = "int32_t ";
static const zlang_string_t zlang_gen_literal_20 = { zlang_gen_literal_20_data, ZLANG_LITERAL_20_LENGTH };
#define ZLANG_LITERAL_21_LENGTH 1U
static const char zlang_gen_literal_21_data[] = "(";
static const zlang_string_t zlang_gen_literal_21 = { zlang_gen_literal_21_data, ZLANG_LITERAL_21_LENGTH };
#define ZLANG_LITERAL_22_LENGTH 1U
static const char zlang_gen_literal_22_data[] = ")";
static const zlang_string_t zlang_gen_literal_22 = { zlang_gen_literal_22_data, ZLANG_LITERAL_22_LENGTH };
#define ZLANG_LITERAL_23_LENGTH 4U
static const char zlang_gen_literal_23_data[] = "void";
static const zlang_string_t zlang_gen_literal_23 = { zlang_gen_literal_23_data, ZLANG_LITERAL_23_LENGTH };
#define ZLANG_LITERAL_24_LENGTH 4U
static const char zlang_gen_literal_24_data[] = ") {\n";
static const zlang_string_t zlang_gen_literal_24 = { zlang_gen_literal_24_data, ZLANG_LITERAL_24_LENGTH };
#define ZLANG_LITERAL_25_LENGTH 5U
static const char zlang_gen_literal_25_data[] = "char ";
static const zlang_string_t zlang_gen_literal_25 = { zlang_gen_literal_25_data, ZLANG_LITERAL_25_LENGTH };
#define ZLANG_LITERAL_26_LENGTH 10U
static const char zlang_gen_literal_26_data[] = "_storage_[";
static const zlang_string_t zlang_gen_literal_26 = { zlang_gen_literal_26_data, ZLANG_LITERAL_26_LENGTH };
#define ZLANG_LITERAL_27_LENGTH 18U
static const char zlang_gen_literal_27_data[] = "]; zlang_string_t ";
static const zlang_string_t zlang_gen_literal_27 = { zlang_gen_literal_27_data, ZLANG_LITERAL_27_LENGTH };
#define ZLANG_LITERAL_28_LENGTH 5U
static const char zlang_gen_literal_28_data[] = " = { ";
static const zlang_string_t zlang_gen_literal_28 = { zlang_gen_literal_28_data, ZLANG_LITERAL_28_LENGTH };
#define ZLANG_LITERAL_29_LENGTH 17U
static const char zlang_gen_literal_29_data[] = "_storage_, 0U };\n";
static const zlang_string_t zlang_gen_literal_29 = { zlang_gen_literal_29_data, ZLANG_LITERAL_29_LENGTH };
#define ZLANG_LITERAL_30_LENGTH 1U
static const char zlang_gen_literal_30_data[] = "[";
static const zlang_string_t zlang_gen_literal_30 = { zlang_gen_literal_30_data, ZLANG_LITERAL_30_LENGTH };
#define ZLANG_LITERAL_31_LENGTH 3U
static const char zlang_gen_literal_31_data[] = "];\n";
static const zlang_string_t zlang_gen_literal_31 = { zlang_gen_literal_31_data, ZLANG_LITERAL_31_LENGTH };
#define ZLANG_LITERAL_32_LENGTH 15U
static const char zlang_gen_literal_32_data[] = "host_read_line(";
static const zlang_string_t zlang_gen_literal_32 = { zlang_gen_literal_32_data, ZLANG_LITERAL_32_LENGTH };
#define ZLANG_LITERAL_33_LENGTH 3U
static const char zlang_gen_literal_33_data[] = ", &";
static const zlang_string_t zlang_gen_literal_33 = { zlang_gen_literal_33_data, ZLANG_LITERAL_33_LENGTH };
#define ZLANG_LITERAL_34_LENGTH 1U
static const char zlang_gen_literal_34_data[] = ";";
static const zlang_string_t zlang_gen_literal_34 = { zlang_gen_literal_34_data, ZLANG_LITERAL_34_LENGTH };
#define ZLANG_LITERAL_35_LENGTH 2U
static const char zlang_gen_literal_35_data[] = ";\n";
static const zlang_string_t zlang_gen_literal_35 = { zlang_gen_literal_35_data, ZLANG_LITERAL_35_LENGTH };
#define ZLANG_LITERAL_36_LENGTH 14U
static const char zlang_gen_literal_36_data[] = "host_read_line";
static const zlang_string_t zlang_gen_literal_36 = { zlang_gen_literal_36_data, ZLANG_LITERAL_36_LENGTH };
#define ZLANG_LITERAL_37_LENGTH 9U
static const char zlang_gen_literal_37_data[] = "to_uint32";
static const zlang_string_t zlang_gen_literal_37 = { zlang_gen_literal_37_data, ZLANG_LITERAL_37_LENGTH };
#define ZLANG_LITERAL_38_LENGTH 10U
static const char zlang_gen_literal_38_data[] = "_zl_to_u32";
static const zlang_string_t zlang_gen_literal_38 = { zlang_gen_literal_38_data, ZLANG_LITERAL_38_LENGTH };
#define ZLANG_LITERAL_39_LENGTH 8U
static const char zlang_gen_literal_39_data[] = "to_int32";
static const zlang_string_t zlang_gen_literal_39 = { zlang_gen_literal_39_data, ZLANG_LITERAL_39_LENGTH };
#define ZLANG_LITERAL_40_LENGTH 10U
static const char zlang_gen_literal_40_data[] = "_zl_to_i32";
static const zlang_string_t zlang_gen_literal_40 = { zlang_gen_literal_40_data, ZLANG_LITERAL_40_LENGTH };
#define ZLANG_LITERAL_41_LENGTH 1U
static const char zlang_gen_literal_41_data[] = "\n";
static const zlang_string_t zlang_gen_literal_41 = { zlang_gen_literal_41_data, ZLANG_LITERAL_41_LENGTH };
#define ZLANG_LITERAL_42_LENGTH 5U
static const char zlang_gen_literal_42_data[] = "stack";
static const zlang_string_t zlang_gen_literal_42 = { zlang_gen_literal_42_data, ZLANG_LITERAL_42_LENGTH };
#define ZLANG_LITERAL_43_LENGTH 6U
static const char zlang_gen_literal_43_data[] = "_zl_s(";
static const zlang_string_t zlang_gen_literal_43 = { zlang_gen_literal_43_data, ZLANG_LITERAL_43_LENGTH };
#define ZLANG_LITERAL_44_LENGTH 1U
static const char zlang_gen_literal_44_data[] = ":";
static const zlang_string_t zlang_gen_literal_44 = { zlang_gen_literal_44_data, ZLANG_LITERAL_44_LENGTH };
#define ZLANG_LITERAL_45_LENGTH 13U
static const char zlang_gen_literal_45_data[] = ": error[ZLANG";
static const zlang_string_t zlang_gen_literal_45 = { zlang_gen_literal_45_data, ZLANG_LITERAL_45_LENGTH };
#define ZLANG_LITERAL_46_LENGTH 3U
static const char zlang_gen_literal_46_data[] = "]: ";
static const zlang_string_t zlang_gen_literal_46 = { zlang_gen_literal_46_data, ZLANG_LITERAL_46_LENGTH };
#define ZLANG_LITERAL_47_LENGTH 27U
static const char zlang_gen_literal_47_data[] = "unterminated string literal";
static const zlang_string_t zlang_gen_literal_47 = { zlang_gen_literal_47_data, ZLANG_LITERAL_47_LENGTH };
#define ZLANG_LITERAL_48_LENGTH 41U
static const char zlang_gen_literal_48_data[] = "line exceeds the bootstrap token capacity";
static const zlang_string_t zlang_gen_literal_48 = { zlang_gen_literal_48_data, ZLANG_LITERAL_48_LENGTH };
#define ZLANG_LITERAL_49_LENGTH 6U
static const char zlang_gen_literal_49_data[] = "import";
static const zlang_string_t zlang_gen_literal_49 = { zlang_gen_literal_49_data, ZLANG_LITERAL_49_LENGTH };
#define ZLANG_LITERAL_50_LENGTH 8U
static const char zlang_gen_literal_50_data[] = "function";
static const zlang_string_t zlang_gen_literal_50 = { zlang_gen_literal_50_data, ZLANG_LITERAL_50_LENGTH };
#define ZLANG_LITERAL_51_LENGTH 23U
static const char zlang_gen_literal_51_data[] = "cannot open source file";
static const zlang_string_t zlang_gen_literal_51 = { zlang_gen_literal_51_data, ZLANG_LITERAL_51_LENGTH };
#define ZLANG_LITERAL_52_LENGTH 14U
static const char zlang_gen_literal_52_data[] = "zlang_selfhost";
static const zlang_string_t zlang_gen_literal_52 = { zlang_gen_literal_52_data, ZLANG_LITERAL_52_LENGTH };
#define ZLANG_LITERAL_53_LENGTH 29U
static const char zlang_gen_literal_53_data[] = "usage: zlang_selfhost FILE...";
static const zlang_string_t zlang_gen_literal_53 = { zlang_gen_literal_53_data, ZLANG_LITERAL_53_LENGTH };
#define ZLANG_LITERAL_54_LENGTH 21U
static const char zlang_gen_literal_54_data[] = "#include <stdbool.h>\n";
static const zlang_string_t zlang_gen_literal_54 = { zlang_gen_literal_54_data, ZLANG_LITERAL_54_LENGTH };
#define ZLANG_LITERAL_55_LENGTH 20U
static const char zlang_gen_literal_55_data[] = "#include <stdint.h>\n";
static const zlang_string_t zlang_gen_literal_55 = { zlang_gen_literal_55_data, ZLANG_LITERAL_55_LENGTH };
#define ZLANG_LITERAL_56_LENGTH 20U
static const char zlang_gen_literal_56_data[] = "#include <string.h>\n";
static const zlang_string_t zlang_gen_literal_56 = { zlang_gen_literal_56_data, ZLANG_LITERAL_56_LENGTH };
#define ZLANG_LITERAL_57_LENGTH 35U
static const char zlang_gen_literal_57_data[] = "#include <zlang/runtime/runtime.h>\n";
static const zlang_string_t zlang_gen_literal_57 = { zlang_gen_literal_57_data, ZLANG_LITERAL_57_LENGTH };
#define ZLANG_LITERAL_58_LENGTH 73U
static const char zlang_gen_literal_58_data[] = "#define _zl_s(text) ((zlang_string_t){ (text), (uint32_t)strlen(text) })\n";
static const zlang_string_t zlang_gen_literal_58 = { zlang_gen_literal_58_data, ZLANG_LITERAL_58_LENGTH };
#define ZLANG_LITERAL_59_LENGTH 45U
static const char zlang_gen_literal_59_data[] = "#define _zl_to_i32(value) ((int32_t)(value))\n";
static const zlang_string_t zlang_gen_literal_59 = { zlang_gen_literal_59_data, ZLANG_LITERAL_59_LENGTH };
#define ZLANG_LITERAL_60_LENGTH 47U
static const char zlang_gen_literal_60_data[] = "#define _zl_to_u32(value) ((uint32_t)(value))\n\n";
static const zlang_string_t zlang_gen_literal_60 = { zlang_gen_literal_60_data, ZLANG_LITERAL_60_LENGTH };
#define ZLANG_LITERAL_61_LENGTH 30U
static const char zlang_gen_literal_61_data[] = "int32_t host_arg_count(void);\n";
static const zlang_string_t zlang_gen_literal_61 = { zlang_gen_literal_61_data, ZLANG_LITERAL_61_LENGTH };
#define ZLANG_LITERAL_62_LENGTH 43U
static const char zlang_gen_literal_62_data[] = "zlang_string_t host_arg_at(int32_t index);\n";
static const zlang_string_t zlang_gen_literal_62 = { zlang_gen_literal_62_data, ZLANG_LITERAL_62_LENGTH };
#define ZLANG_LITERAL_63_LENGTH 40U
static const char zlang_gen_literal_63_data[] = "int32_t host_open(zlang_string_t path);\n";
static const zlang_string_t zlang_gen_literal_63 = { zlang_gen_literal_63_data, ZLANG_LITERAL_63_LENGTH };
#define ZLANG_LITERAL_64_LENGTH 36U
static const char zlang_gen_literal_64_data[] = "int32_t host_close(int32_t handle);\n";
static const zlang_string_t zlang_gen_literal_64 = { zlang_gen_literal_64_data, ZLANG_LITERAL_64_LENGTH };
#define ZLANG_LITERAL_65_LENGTH 88U
static const char zlang_gen_literal_65_data[] = "int32_t host_read_line(int32_t handle, zlang_string_t *destination, uint32_t capacity);\n";
static const zlang_string_t zlang_gen_literal_65 = { zlang_gen_literal_65_data, ZLANG_LITERAL_65_LENGTH };
#define ZLANG_LITERAL_66_LENGTH 42U
static const char zlang_gen_literal_66_data[] = "int32_t host_write(zlang_string_t value);\n";
static const zlang_string_t zlang_gen_literal_66 = { zlang_gen_literal_66_data, ZLANG_LITERAL_66_LENGTH };
#define ZLANG_LITERAL_67_LENGTH 39U
static const char zlang_gen_literal_67_data[] = "int32_t host_write_i32(int32_t value);\n";
static const zlang_string_t zlang_gen_literal_67 = { zlang_gen_literal_67_data, ZLANG_LITERAL_67_LENGTH };
#define ZLANG_LITERAL_68_LENGTH 81U
static const char zlang_gen_literal_68_data[] = "int32_t host_write_range(zlang_string_t value, uint32_t offset, uint32_t count);\n";
static const zlang_string_t zlang_gen_literal_68 = { zlang_gen_literal_68_data, ZLANG_LITERAL_68_LENGTH };
#define ZLANG_LITERAL_69_LENGTH 42U
static const char zlang_gen_literal_69_data[] = "int32_t host_error(zlang_string_t value);\n";
static const zlang_string_t zlang_gen_literal_69 = { zlang_gen_literal_69_data, ZLANG_LITERAL_69_LENGTH };
#define ZLANG_LITERAL_70_LENGTH 39U
static const char zlang_gen_literal_70_data[] = "int32_t host_error_i32(int32_t value);\n";
static const zlang_string_t zlang_gen_literal_70 = { zlang_gen_literal_70_data, ZLANG_LITERAL_70_LENGTH };
#define ZLANG_LITERAL_71_LENGTH 57U
static const char zlang_gen_literal_71_data[] = "int32_t host_byte(zlang_string_t value, uint32_t index);\n";
static const zlang_string_t zlang_gen_literal_71 = { zlang_gen_literal_71_data, ZLANG_LITERAL_71_LENGTH };
#define ZLANG_LITERAL_72_LENGTH 52U
static const char zlang_gen_literal_72_data[] = "uint32_t host_string_length(zlang_string_t value);\n\n";
static const zlang_string_t zlang_gen_literal_72 = { zlang_gen_literal_72_data, ZLANG_LITERAL_72_LENGTH };

/* generated function prototypes */

int32_t app_fn_m_src_output_zlang_out(zlang_string_t app_param_value);
int32_t app_fn_m_src_output_zlang_out_i32(int32_t app_param_value);
int32_t app_fn_m_src_output_zlang_out_range(zlang_string_t app_param_value, uint32_t app_param_start, uint32_t app_param_len);
int32_t app_fn_m_src_output_zlang_err(zlang_string_t app_param_value);
int32_t app_fn_m_src_output_zlang_err_i32(int32_t app_param_value);
bool app_fn_m_src_lexer_zlang_is_space(int32_t app_param_byte);
bool app_fn_m_src_lexer_zlang_is_digit(int32_t app_param_byte);
bool app_fn_m_src_lexer_zlang_is_lower(int32_t app_param_byte);
bool app_fn_m_src_lexer_zlang_is_upper(int32_t app_param_byte);
bool app_fn_m_src_lexer_zlang_is_ident(int32_t app_param_byte);
bool app_fn_m_src_lexer_zlang_is_visible(int32_t app_param_byte);
bool app_fn_m_src_lexer_zlang_token_is(zlang_string_t app_param_line, uint32_t app_param_start, uint32_t app_param_len, zlang_string_t app_param_word);
int32_t app_fn_m_src_lexer_zlang_number_value(zlang_string_t app_param_line, uint32_t app_param_start, uint32_t app_param_len);
bool app_fn_m_src_lexer_zlang_is_pair(int32_t app_param_left, int32_t app_param_right);
uint32_t app_fn_m_src_lexer_zlang_line_text(zlang_string_t app_param_line);
int32_t app_fn_m_src_lexer_zlang_scan_line_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens);
bool app_fn_m_src_lexer_zlang_line_mentions(zlang_string_t app_param_line, zlang_string_t app_param_word);
uint32_t app_fn_m_src_lexer_zlang_line_comment_start(zlang_string_t app_param_line);
bool app_fn_m_src_lexer_zlang_line_starts_with(zlang_string_t app_param_line, zlang_string_t app_param_word);
bool app_fn_m_src_lexer_zlang_line_ends_with_semicolon(zlang_string_t app_param_line);
int32_t app_fn_m_src_emit_zlang_emit_type(zlang_string_t app_param_line, uint32_t app_param_start, uint32_t app_param_len);
int32_t app_fn_m_src_emit_zlang_emit_parameter_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_index);
int32_t app_fn_m_src_emit_zlang_emit_header_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count);
int32_t app_fn_m_src_emit_zlang_emit_string_decl_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens);
int32_t app_fn_m_src_emit_zlang_emit_array_decl_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens);
int32_t app_fn_m_src_emit_zlang_emit_read_line_call_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_index);
int32_t app_fn_m_src_emit_zlang_emit_declaration_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count);
int32_t app_fn_m_src_emit_zlang_emit_statement_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count);
int32_t app_fn_report(zlang_string_t app_param_file, int32_t app_param_line, int32_t app_param_column, int32_t app_param_code, zlang_string_t app_param_message);
int32_t app_fn_compile_line(zlang_string_t app_param_file, zlang_string_t app_param_line, int32_t app_param_number);
int32_t app_fn_compile_file(zlang_string_t app_param_path);
int32_t app_fn_compile_arguments(void);
int32_t app_fn_compile_all(void);

int32_t app_fn_m_src_output_zlang_out(zlang_string_t app_param_value) {
    host_write(app_param_value);

    return 0;
}

int32_t app_fn_m_src_output_zlang_out_i32(int32_t app_param_value_73) {
    host_write_i32(app_param_value_73);

    return 0;
}

int32_t app_fn_m_src_output_zlang_out_range(zlang_string_t app_param_value, uint32_t app_param_start, uint32_t app_param_len) {
    host_write_range(app_param_value, app_param_start, app_param_len);

    return 0;
}

int32_t app_fn_m_src_output_zlang_err(zlang_string_t app_param_value_74) {
    host_error(app_param_value_74);

    return 0;
}

int32_t app_fn_m_src_output_zlang_err_i32(int32_t app_param_value) {
    host_error_i32(app_param_value);

    return 0;
}

bool app_fn_m_src_lexer_zlang_is_space(int32_t app_param_byte) {
    if (app_param_byte == 32) {
        return true;
    }

    if (app_param_byte == 9) {
        return true;
    }

    return false;
}

bool app_fn_m_src_lexer_zlang_is_digit(int32_t app_param_byte_75) {
    if (app_param_byte_75 >= 48) {
        if (app_param_byte_75 <= 57) {
            return true;
        }
    }

    return false;
}

bool app_fn_m_src_lexer_zlang_is_lower(int32_t app_param_byte) {
    if (app_param_byte >= 97) {
        if (app_param_byte <= 122) {
            return true;
        }
    }

    return false;
}

bool app_fn_m_src_lexer_zlang_is_upper(int32_t app_param_byte_76) {
    if (app_param_byte_76 >= 65) {
        if (app_param_byte_76 <= 90) {
            return true;
        }
    }

    return false;
}

bool app_fn_m_src_lexer_zlang_is_ident(int32_t app_param_byte) {
    if (app_fn_m_src_lexer_zlang_is_lower(app_param_byte)) {
        return true;
    }

    if (app_fn_m_src_lexer_zlang_is_upper(app_param_byte)) {
        return true;
    }

    if (app_fn_m_src_lexer_zlang_is_digit(app_param_byte)) {
        return true;
    }

    if (app_param_byte == 95) {
        return true;
    }

    return false;
}

bool app_fn_m_src_lexer_zlang_is_visible(int32_t app_param_byte_77) {
    if (app_param_byte_77 < 0) {
        return false;
    }

    if (app_param_byte_77 == 9) {
        return true;
    }

    if (app_param_byte_77 >= 32) {
        return true;
    }

    return false;
}

bool app_fn_m_src_lexer_zlang_token_is(zlang_string_t app_param_line, uint32_t app_param_start_78, uint32_t app_param_len_79, zlang_string_t app_param_word) {
    if (app_param_len_79 != host_string_length(app_param_word)) {
        return false;
    }

    uint32_t app_local_offset = 0U;

    while (app_local_offset < app_param_len_79) {
        int32_t app_local_left = host_byte(app_param_line, zlang_add_u32(app_param_start_78, app_local_offset));
        int32_t app_local_right = host_byte(app_param_word, app_local_offset);

        if (app_local_left != app_local_right) {
            return false;
        }

        app_local_offset = zlang_add_u32(app_local_offset, 1U);
    }

    return true;
}

int32_t app_fn_m_src_lexer_zlang_number_value(zlang_string_t app_param_line_80, uint32_t app_param_start, uint32_t app_param_len) {
    int32_t app_local_value = 0;
    uint32_t app_local_offset_81 = 0U;

    while (app_local_offset_81 < app_param_len) {
        int32_t app_local_byte = host_byte(app_param_line_80, zlang_add_u32(app_param_start, app_local_offset_81));

        if (app_local_byte >= 48) {
            if (app_local_byte <= 57) {
                app_local_value = zlang_add_i32(zlang_mul_i32(app_local_value, 10), zlang_sub_i32(app_local_byte, 48));
            }
        }

        app_local_offset_81 = zlang_add_u32(app_local_offset_81, 1U);
    }

    return app_local_value;
}

bool app_fn_m_src_lexer_zlang_is_pair(int32_t app_param_left, int32_t app_param_right) {
    if (app_param_left == 60) {
        if (app_param_right == 61) {
            return true;
        }
    }

    if (app_param_left == 62) {
        if (app_param_right == 61) {
            return true;
        }
    }

    if (app_param_left == 61) {
        if (app_param_right == 61) {
            return true;
        }
    }

    if (app_param_left == 33) {
        if (app_param_right == 61) {
            return true;
        }
    }

    if (app_param_left == 38) {
        if (app_param_right == 38) {
            return true;
        }
    }

    if (app_param_left == 124) {
        if (app_param_right == 124) {
            return true;
        }
    }

    if (app_param_left == 43) {
        if (app_param_right == 61) {
            return true;
        }
    }

    if (app_param_left == 45) {
        if (app_param_right == 61) {
            return true;
        }
    }

    if (app_param_left == 42) {
        if (app_param_right == 61) {
            return true;
        }
    }

    if (app_param_left == 47) {
        if (app_param_right == 61) {
            return true;
        }
    }

    return false;
}

uint32_t app_fn_m_src_lexer_zlang_line_text(zlang_string_t app_param_line) {
    uint32_t app_local_len = 0U;

    while (true) {
        int32_t app_local_byte_82 = host_byte(app_param_line, app_local_len);

        if (app_local_byte_82 < 0) {
            return app_local_len;
        }

        app_local_len = zlang_add_u32(app_local_len, 1U);
    }

    return app_local_len;
}

int32_t app_fn_m_src_lexer_zlang_scan_line_256_u32(zlang_string_t app_param_line_83, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens) {
    uint32_t app_local_len = app_fn_m_src_lexer_zlang_line_text(app_param_line_83);
    uint32_t app_local_index = 0U;
    uint32_t app_local_count = 0U;

    while (app_local_index < app_local_len) {
        while (app_local_index < app_local_len) {
            if (!app_fn_m_src_lexer_zlang_is_space(host_byte(app_param_line_83, app_local_index))) {
                break;
            }

            app_local_index = zlang_add_u32(app_local_index, 1U);
        }

        if (app_local_index >= app_local_len) {
            break;
        }

        if (app_local_count >= 256U) {
            return zlang_neg_i32(1);
        }

        int32_t app_local_current = host_byte(app_param_line_83, app_local_index);
        uint32_t app_local_start = app_local_index;

        if (app_fn_m_src_lexer_zlang_is_ident(app_local_current)) {
            while (app_local_index < app_local_len) {
                if (!app_fn_m_src_lexer_zlang_is_ident(host_byte(app_param_line_83, app_local_index))) {
                    break;
                }

                app_local_index = zlang_add_u32(app_local_index, 1U);
            }
        } else {
            if (app_fn_m_src_lexer_zlang_is_digit(app_local_current)) {
                while (app_local_index < app_local_len) {
                    if (!app_fn_m_src_lexer_zlang_is_digit(host_byte(app_param_line_83, app_local_index))) {
                        break;
                    }

                    app_local_index = zlang_add_u32(app_local_index, 1U);
                }
            } else {
                if (app_local_current == 34) {
                    app_local_index = zlang_add_u32(app_local_index, 1U);

                    while (app_local_index < app_local_len) {
                        if (host_byte(app_param_line_83, app_local_index) == 34) {
                            break;
                        }

                        app_local_index = zlang_add_u32(app_local_index, 1U);
                    }

                    if (app_local_index >= app_local_len) {
                        return zlang_neg_i32(2);
                    }

                    app_local_index = zlang_add_u32(app_local_index, 1U);
                } else {
                    if (app_fn_m_src_lexer_zlang_is_pair(app_local_current, host_byte(app_param_line_83, zlang_add_u32(app_local_index, 1U)))) {
                        app_local_index = zlang_add_u32(app_local_index, 2U);
                    } else {
                        app_local_index = zlang_add_u32(app_local_index, 1U);
                    }
                }
            }
        }

        uint32_t zlang_gen_index_84 = app_local_count;
        if (zlang_gen_index_84 < 256) {
            (*app_param_starts).data_[zlang_gen_index_84] = app_local_start;
        } else {
            zlang_trap(ZLANG_TRAP_BOUNDS);
        }

        uint32_t zlang_gen_index_85 = app_local_count;
        if (zlang_gen_index_85 < 256) {
            (*app_param_lens).data_[zlang_gen_index_85] = zlang_sub_u32(app_local_index, app_local_start);
        } else {
            zlang_trap(ZLANG_TRAP_BOUNDS);
        }

        app_local_count = zlang_add_u32(app_local_count, 1U);
    }

    return zlang_to_i32_u32(app_local_count);
}

bool app_fn_m_src_lexer_zlang_line_mentions(zlang_string_t app_param_line, zlang_string_t app_param_word) {
    uint32_t app_local_index_86 = 0U;
    uint32_t app_local_len_87 = app_fn_m_src_lexer_zlang_line_text(app_param_line);

    while (app_local_index_86 < app_local_len_87) {
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, app_local_index_86, host_string_length(app_param_word), app_param_word)) {
            return true;
        }

        app_local_index_86 = zlang_add_u32(app_local_index_86, 1U);
    }

    return false;
}

uint32_t app_fn_m_src_lexer_zlang_line_comment_start(zlang_string_t app_param_line_88) {
    uint32_t app_local_len = app_fn_m_src_lexer_zlang_line_text(app_param_line_88);
    uint32_t app_local_index_89 = 0U;

    while (zlang_add_u32(app_local_index_89, 1U) < app_local_len) {
        if (host_byte(app_param_line_88, app_local_index_89) == 47) {
            if (host_byte(app_param_line_88, zlang_add_u32(app_local_index_89, 1U)) == 47) {
                return app_local_index_89;
            }
        }

        app_local_index_89 = zlang_add_u32(app_local_index_89, 1U);
    }

    return app_local_len;
}

bool app_fn_m_src_lexer_zlang_line_starts_with(zlang_string_t app_param_line, zlang_string_t app_param_word) {
    uint32_t app_local_len = app_fn_m_src_lexer_zlang_line_text(app_param_line);
    uint32_t app_local_index_90 = 0U;

    while (app_local_index_90 < app_local_len) {
        if (!app_fn_m_src_lexer_zlang_is_space(host_byte(app_param_line, app_local_index_90))) {
            break;
        }

        app_local_index_90 = zlang_add_u32(app_local_index_90, 1U);
    }

    return app_fn_m_src_lexer_zlang_token_is(app_param_line, app_local_index_90, host_string_length(app_param_word), app_param_word);
}

bool app_fn_m_src_lexer_zlang_line_ends_with_semicolon(zlang_string_t app_param_line_91) {
    uint32_t app_local_len_92 = app_fn_m_src_lexer_zlang_line_text(app_param_line_91);

    if (app_local_len_92 == 0U) {
        return false;
    }

    uint32_t app_local_index_93 = app_local_len_92;

    while (app_local_index_93 > 0U) {
        int32_t app_local_byte = host_byte(app_param_line_91, zlang_sub_u32(app_local_index_93, 1U));

        if (!app_fn_m_src_lexer_zlang_is_space(app_local_byte)) {
            if (app_local_byte == 59) {
                return true;
            }

            return false;
        }

        app_local_index_93 = zlang_sub_u32(app_local_index_93, 1U);
    }

    return false;
}

int32_t app_fn_m_src_emit_zlang_emit_type(zlang_string_t app_param_line, uint32_t app_param_start, uint32_t app_param_len) {
    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, app_param_start, app_param_len, zlang_gen_literal_0)) {
        return app_fn_m_src_output_zlang_out(zlang_gen_literal_1);
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, app_param_start, app_param_len, zlang_gen_literal_2)) {
        return app_fn_m_src_output_zlang_out(zlang_gen_literal_3);
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, app_param_start, app_param_len, zlang_gen_literal_4)) {
        return app_fn_m_src_output_zlang_out(zlang_gen_literal_5);
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, app_param_start, app_param_len, zlang_gen_literal_6)) {
        return app_fn_m_src_output_zlang_out(zlang_gen_literal_7);
    }

    return app_fn_m_src_output_zlang_out_range(app_param_line, app_param_start, app_param_len);
}

int32_t app_fn_m_src_emit_zlang_emit_parameter_256_u32(zlang_string_t app_param_line_94, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_index) {
    bool app_local_is_reference = false;


    uint32_t zlang_gen_value_95 = zlang_array_get_u32((*app_param_starts).data_, app_param_index, 256);

    uint32_t zlang_gen_value_96 = zlang_array_get_u32((*app_param_lens).data_, app_param_index, 256);
    if (app_fn_m_src_lexer_zlang_token_is(app_param_line_94, zlang_gen_value_95, zlang_gen_value_96, zlang_gen_literal_8)) {
        app_param_index = zlang_add_u32(app_param_index, 1U);
    } else {
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line_94, zlang_gen_value_95, zlang_gen_value_96, zlang_gen_literal_9)) {
            app_local_is_reference = true;
            app_param_index = zlang_add_u32(app_param_index, 1U);
        }
    }


    uint32_t zlang_gen_value_97 = zlang_array_get_u32((*app_param_starts).data_, app_param_index, 256);

    uint32_t zlang_gen_value_98 = zlang_array_get_u32((*app_param_lens).data_, app_param_index, 256);
    if (app_fn_m_src_lexer_zlang_token_is(app_param_line_94, zlang_gen_value_97, zlang_gen_value_98, zlang_gen_literal_10)) {
        app_param_index = zlang_add_u32(app_param_index, 2U);
        app_fn_m_src_emit_zlang_emit_type(app_param_line_94, zlang_array_get_u32((*app_param_starts).data_, app_param_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_param_index, 256));
        app_fn_m_src_output_zlang_out(zlang_gen_literal_11);
        app_param_index = zlang_add_u32(app_param_index, 2U);
        app_fn_m_src_output_zlang_out_range(app_param_line_94, zlang_array_get_u32((*app_param_starts).data_, app_param_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_param_index, 256));
        app_param_index = zlang_add_u32(app_param_index, 1U);
    } else {
        if (app_local_is_reference) {
            if (app_fn_m_src_lexer_zlang_token_is(app_param_line_94, zlang_gen_value_97, zlang_gen_value_98, zlang_gen_literal_6)) {
                app_fn_m_src_output_zlang_out(zlang_gen_literal_7);
            } else {
                app_fn_m_src_emit_zlang_emit_type(app_param_line_94, zlang_gen_value_97, zlang_gen_value_98);
            }

            app_fn_m_src_output_zlang_out(zlang_gen_literal_11);
            app_param_index = zlang_add_u32(app_param_index, 1U);
            app_fn_m_src_output_zlang_out_range(app_param_line_94, zlang_array_get_u32((*app_param_starts).data_, app_param_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_param_index, 256));
            app_param_index = zlang_add_u32(app_param_index, 1U);
        } else {
            app_fn_m_src_emit_zlang_emit_type(app_param_line_94, zlang_gen_value_97, zlang_gen_value_98);
            app_fn_m_src_output_zlang_out(zlang_gen_literal_12);
            app_param_index = zlang_add_u32(app_param_index, 1U);
            app_fn_m_src_output_zlang_out_range(app_param_line_94, zlang_array_get_u32((*app_param_starts).data_, app_param_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_param_index, 256));
            app_param_index = zlang_add_u32(app_param_index, 1U);
        }
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line_94, zlang_array_get_u32((*app_param_starts).data_, app_param_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_param_index, 256), zlang_gen_literal_13)) {
        app_fn_m_src_output_zlang_out(zlang_gen_literal_14);
        app_param_index = zlang_add_u32(app_param_index, 1U);
    }

    return zlang_to_i32_u32(app_param_index);
}

int32_t app_fn_m_src_emit_zlang_emit_header_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts_99, zlang_gen_array_u32_256_t *app_param_lens_100, uint32_t app_param_count) {
    uint32_t app_local_body = 0U;

    while (app_local_body < app_param_count) {
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_99).data_, app_local_body, 256), zlang_array_get_u32((*app_param_lens_100).data_, app_local_body, 256), zlang_gen_literal_15)) {
            break;
        }

        app_local_body = zlang_add_u32(app_local_body, 1U);
    }

    if (app_local_body == 0U) {
        return zlang_neg_i32(1);
    }

    if (app_local_body < 2U) {
        return zlang_neg_i32(1);
    }

    uint32_t app_local_ret = zlang_sub_u32(app_local_body, 1U);

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_99).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_100).data_, 1U, 256), zlang_gen_literal_16)) {
        app_fn_m_src_output_zlang_out(zlang_gen_literal_17);
    } else {

        uint32_t zlang_gen_value_101 = zlang_array_get_u32((*app_param_starts_99).data_, app_local_ret, 256);

        uint32_t zlang_gen_value_102 = zlang_array_get_u32((*app_param_lens_100).data_, app_local_ret, 256);
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_gen_value_101, zlang_gen_value_102, zlang_gen_literal_4)) {
            app_fn_m_src_output_zlang_out(zlang_gen_literal_18);
        } else {
            if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_gen_value_101, zlang_gen_value_102, zlang_gen_literal_0)) {
                app_fn_m_src_output_zlang_out(zlang_gen_literal_19);
            } else {
                app_fn_m_src_output_zlang_out(zlang_gen_literal_20);
            }
        }
    }

    app_fn_m_src_output_zlang_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_99).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_100).data_, 1U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_21);
    uint32_t app_local_index = 2U;

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_99).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens_100).data_, app_local_index, 256), zlang_gen_literal_21)) {
        app_local_index = zlang_add_u32(app_local_index, 1U);
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_99).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens_100).data_, app_local_index, 256), zlang_gen_literal_22)) {
        app_fn_m_src_output_zlang_out(zlang_gen_literal_23);
        app_local_index = app_local_body;
    }

    while (app_local_index < app_local_body) {
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_99).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens_100).data_, app_local_index, 256), zlang_gen_literal_22)) {
            break;
        }

        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_99).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens_100).data_, app_local_index, 256), zlang_gen_literal_13)) {
            app_local_index = zlang_add_u32(app_local_index, 1U);
            continue;
        }

        app_local_index = zlang_to_u32_i64(app_fn_m_src_emit_zlang_emit_parameter_256_u32(app_param_line, app_param_starts_99, app_param_lens_100, app_local_index));
    }

    app_fn_m_src_output_zlang_out(zlang_gen_literal_24);

    return 0;
}

int32_t app_fn_m_src_emit_zlang_emit_string_decl_256_u32(zlang_string_t app_param_line_103, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens) {
    int32_t app_local_capacity = app_fn_m_src_lexer_zlang_number_value(app_param_line_103, zlang_array_get_u32((*app_param_starts).data_, 3U, 256), zlang_array_get_u32((*app_param_lens).data_, 3U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_25);
    app_fn_m_src_output_zlang_out_range(app_param_line_103, zlang_array_get_u32((*app_param_starts).data_, 5U, 256), zlang_array_get_u32((*app_param_lens).data_, 5U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_26);
    app_fn_m_src_output_zlang_out_i32(zlang_add_i32(app_local_capacity, 1));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_27);
    app_fn_m_src_output_zlang_out_range(app_param_line_103, zlang_array_get_u32((*app_param_starts).data_, 5U, 256), zlang_array_get_u32((*app_param_lens).data_, 5U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_28);
    app_fn_m_src_output_zlang_out_range(app_param_line_103, zlang_array_get_u32((*app_param_starts).data_, 5U, 256), zlang_array_get_u32((*app_param_lens).data_, 5U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_29);

    return 0;
}

int32_t app_fn_m_src_emit_zlang_emit_array_decl_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts_104, zlang_gen_array_u32_256_t *app_param_lens_105) {
    app_fn_m_src_emit_zlang_emit_type(app_param_line, zlang_array_get_u32((*app_param_starts_104).data_, 5U, 256), zlang_array_get_u32((*app_param_lens_105).data_, 5U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_12);
    app_fn_m_src_output_zlang_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_104).data_, 6U, 256), zlang_array_get_u32((*app_param_lens_105).data_, 6U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_30);
    app_fn_m_src_output_zlang_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_104).data_, 3U, 256), zlang_array_get_u32((*app_param_lens_105).data_, 3U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_31);

    return 0;
}

int32_t app_fn_m_src_emit_zlang_emit_read_line_call_256_u32(zlang_string_t app_param_line_106, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_index) {
    app_fn_m_src_output_zlang_out(zlang_gen_literal_32);
    app_fn_m_src_output_zlang_out_range(app_param_line_106, zlang_array_get_u32((*app_param_starts).data_, zlang_add_u32(app_param_index, 2U), 256), zlang_array_get_u32((*app_param_lens).data_, zlang_add_u32(app_param_index, 2U), 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_33);
    app_fn_m_src_output_zlang_out_range(app_param_line_106, zlang_array_get_u32((*app_param_starts).data_, zlang_add_u32(app_param_index, 4U), 256), zlang_array_get_u32((*app_param_lens).data_, zlang_add_u32(app_param_index, 4U), 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_14);
    app_fn_m_src_output_zlang_out_range(app_param_line_106, zlang_array_get_u32((*app_param_starts).data_, zlang_add_u32(app_param_index, 6U), 256), zlang_array_get_u32((*app_param_lens).data_, zlang_add_u32(app_param_index, 6U), 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_22);

    return zlang_to_i32_u32(zlang_add_u32(app_param_index, 8U));
}

int32_t app_fn_m_src_emit_zlang_emit_declaration_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts_107, zlang_gen_array_u32_256_t *app_param_lens_108, uint32_t app_param_count) {
    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_107).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_108).data_, 1U, 256), zlang_gen_literal_6)) {
        return app_fn_m_src_emit_zlang_emit_string_decl_256_u32(app_param_line, app_param_starts_107, app_param_lens_108);
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_107).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_108).data_, 1U, 256), zlang_gen_literal_10)) {
        return app_fn_m_src_emit_zlang_emit_array_decl_256_u32(app_param_line, app_param_starts_107, app_param_lens_108);
    }

    app_fn_m_src_emit_zlang_emit_type(app_param_line, zlang_array_get_u32((*app_param_starts_107).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_108).data_, 1U, 256));
    app_fn_m_src_output_zlang_out(zlang_gen_literal_12);
    app_fn_m_src_output_zlang_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_107).data_, 2U, 256), zlang_array_get_u32((*app_param_lens_108).data_, 2U, 256));
    uint32_t app_local_index_109 = 3U;

    while (app_local_index_109 < app_param_count) {
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_107).data_, app_local_index_109, 256), zlang_array_get_u32((*app_param_lens_108).data_, app_local_index_109, 256), zlang_gen_literal_34)) {
            app_fn_m_src_output_zlang_out(zlang_gen_literal_35);

            return 0;
        }

        app_fn_m_src_output_zlang_out(zlang_gen_literal_12);

        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_107).data_, app_local_index_109, 256), zlang_array_get_u32((*app_param_lens_108).data_, app_local_index_109, 256), zlang_gen_literal_36)) {
            app_local_index_109 = zlang_to_u32_i64(app_fn_m_src_emit_zlang_emit_read_line_call_256_u32(app_param_line, app_param_starts_107, app_param_lens_108, app_local_index_109));
            continue;
        }


        uint32_t zlang_gen_value_110 = zlang_array_get_u32((*app_param_starts_107).data_, app_local_index_109, 256);

        uint32_t zlang_gen_value_111 = zlang_array_get_u32((*app_param_lens_108).data_, app_local_index_109, 256);
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_gen_value_110, zlang_gen_value_111, zlang_gen_literal_37)) {
            app_fn_m_src_output_zlang_out(zlang_gen_literal_38);
        } else {
            if (app_fn_m_src_lexer_zlang_token_is(app_param_line, zlang_gen_value_110, zlang_gen_value_111, zlang_gen_literal_39)) {
                app_fn_m_src_output_zlang_out(zlang_gen_literal_40);
            } else {
                app_fn_m_src_output_zlang_out_range(app_param_line, zlang_gen_value_110, zlang_gen_value_111);
            }
        }

        app_local_index_109 = zlang_add_u32(app_local_index_109, 1U);
    }

    app_fn_m_src_output_zlang_out(zlang_gen_literal_41);

    return 0;
}

int32_t app_fn_m_src_emit_zlang_emit_statement_256_u32(zlang_string_t app_param_line_112, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count_113) {
    if (app_fn_m_src_lexer_zlang_token_is(app_param_line_112, zlang_array_get_u32((*app_param_starts).data_, 0U, 256), zlang_array_get_u32((*app_param_lens).data_, 0U, 256), zlang_gen_literal_42)) {
        return app_fn_m_src_emit_zlang_emit_declaration_256_u32(app_param_line_112, app_param_starts, app_param_lens, app_param_count_113);
    }

    uint32_t app_local_index_114 = 0U;

    while (app_local_index_114 < app_param_count_113) {
        if (app_local_index_114 > 0U) {
            app_fn_m_src_output_zlang_out(zlang_gen_literal_12);
        }

        if (app_fn_m_src_lexer_zlang_token_is(app_param_line_112, zlang_array_get_u32((*app_param_starts).data_, app_local_index_114, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index_114, 256), zlang_gen_literal_36)) {
            app_local_index_114 = zlang_to_u32_i64(app_fn_m_src_emit_zlang_emit_read_line_call_256_u32(app_param_line_112, app_param_starts, app_param_lens, app_local_index_114));
            continue;
        }


        uint32_t zlang_gen_value_115 = zlang_array_get_u32((*app_param_starts).data_, app_local_index_114, 256);

        uint32_t zlang_gen_value_116 = zlang_array_get_u32((*app_param_lens).data_, app_local_index_114, 256);
        if (app_fn_m_src_lexer_zlang_token_is(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116, zlang_gen_literal_37)) {
            app_fn_m_src_output_zlang_out(zlang_gen_literal_38);
        } else {
            if (app_fn_m_src_lexer_zlang_token_is(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116, zlang_gen_literal_39)) {
                app_fn_m_src_output_zlang_out(zlang_gen_literal_40);
            } else {
                if (app_fn_m_src_lexer_zlang_token_is(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116, zlang_gen_literal_0)) {
                    app_fn_m_src_emit_zlang_emit_type(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116);
                } else {
                    if (app_fn_m_src_lexer_zlang_token_is(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116, zlang_gen_literal_2)) {
                        app_fn_m_src_emit_zlang_emit_type(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116);
                    } else {
                        if (app_fn_m_src_lexer_zlang_token_is(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116, zlang_gen_literal_4)) {
                            app_fn_m_src_emit_zlang_emit_type(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116);
                        } else {
                            if (host_byte(app_param_line_112, zlang_gen_value_115) == 34) {
                                app_fn_m_src_output_zlang_out(zlang_gen_literal_43);
                                app_fn_m_src_output_zlang_out_range(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116);
                                app_fn_m_src_output_zlang_out(zlang_gen_literal_22);
                            } else {
                                app_fn_m_src_output_zlang_out_range(app_param_line_112, zlang_gen_value_115, zlang_gen_value_116);
                            }
                        }
                    }
                }
            }
        }

        app_local_index_114 = zlang_add_u32(app_local_index_114, 1U);
    }

    app_fn_m_src_output_zlang_out(zlang_gen_literal_41);

    return 0;
}

int32_t app_fn_report(zlang_string_t app_param_file, int32_t app_param_line, int32_t app_param_column, int32_t app_param_code, zlang_string_t app_param_message) {
    app_fn_m_src_output_zlang_err(app_param_file);
    app_fn_m_src_output_zlang_err(zlang_gen_literal_44);
    app_fn_m_src_output_zlang_err_i32(app_param_line);
    app_fn_m_src_output_zlang_err(zlang_gen_literal_44);
    app_fn_m_src_output_zlang_err_i32(app_param_column);
    app_fn_m_src_output_zlang_err(zlang_gen_literal_45);
    app_fn_m_src_output_zlang_err_i32(app_param_code);
    app_fn_m_src_output_zlang_err(zlang_gen_literal_46);
    app_fn_m_src_output_zlang_err(app_param_message);
    app_fn_m_src_output_zlang_err(zlang_gen_literal_41);

    return 1;
}

int32_t app_fn_compile_line(zlang_string_t app_param_file_117, zlang_string_t app_param_line_118, int32_t app_param_number) {
    zlang_gen_array_u32_256_t app_local_starts = { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } };
    zlang_gen_array_u32_256_t app_local_lens = { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } };

    if (app_fn_m_src_lexer_zlang_line_comment_start(app_param_line_118) < app_fn_m_src_lexer_zlang_line_text(app_param_line_118)) {
        return 0;
    }

    int32_t app_local_scanned = app_fn_m_src_lexer_zlang_scan_line_256_u32(app_param_line_118, &app_local_starts, &app_local_lens);

    if (app_local_scanned == zlang_neg_i32(2)) {
        return app_fn_report(app_param_file_117, app_param_number, 1, 1002, zlang_gen_literal_47);
    }

    if (app_local_scanned < 0) {
        return app_fn_report(app_param_file_117, app_param_number, 1, 1004, zlang_gen_literal_48);
    }

    uint32_t app_local_count = zlang_to_u32_i64(app_local_scanned);

    if (app_local_count == 0U) {
        app_fn_m_src_output_zlang_out(zlang_gen_literal_41);

        return 0;
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line_118, zlang_array_get_u32(app_local_starts.data_, 0U, 256), zlang_array_get_u32(app_local_lens.data_, 0U, 256), zlang_gen_literal_49)) {
        return 0;
    }

    if (app_fn_m_src_lexer_zlang_line_starts_with(app_param_line_118, zlang_gen_literal_49)) {
        return 0;
    }

    if (app_fn_m_src_lexer_zlang_token_is(app_param_line_118, zlang_array_get_u32(app_local_starts.data_, 0U, 256), zlang_array_get_u32(app_local_lens.data_, 0U, 256), zlang_gen_literal_50)) {
        app_fn_m_src_emit_zlang_emit_header_256_u32(app_param_line_118, &app_local_starts, &app_local_lens, app_local_count);

        return 0;
    }

    app_fn_m_src_emit_zlang_emit_statement_256_u32(app_param_line_118, &app_local_starts, &app_local_lens, app_local_count);

    return 0;
}

int32_t app_fn_compile_file(zlang_string_t app_param_path) {
    int32_t app_local_handle = host_open(app_param_path);

    if (app_local_handle < 0) {
        return app_fn_report(app_param_path, 1, 1, 1003, zlang_gen_literal_51);
    }

    int32_t app_local_errors = 0;
    int32_t app_local_number = 0;
    bool app_local_skipping = false;

    while (true) {
        char zlang_gen_line_storage_119[ZLANG_LINE_CAPACITY + ZLANG_ONE] = { ZLANG_ZERO };
        zlang_string_t app_local_line = (zlang_string_t){ zlang_gen_line_storage_119, ZLANG_ZERO };
        int32_t app_local_read = host_read_line(app_local_handle, &app_local_line, 512U);

        if (app_local_read < 0) {
            break;
        }

        app_local_number = zlang_add_i32(app_local_number, 1);

        if (app_local_skipping) {
            if (app_fn_m_src_lexer_zlang_line_ends_with_semicolon(app_local_line)) {
                app_local_skipping = false;
            }

            continue;
        }

        if (app_fn_m_src_lexer_zlang_line_starts_with(app_local_line, zlang_gen_literal_49)) {
            if (!app_fn_m_src_lexer_zlang_line_ends_with_semicolon(app_local_line)) {
                app_local_skipping = true;
            }

            continue;
        }

        app_local_errors = zlang_add_i32(app_local_errors, app_fn_compile_line(app_param_path, app_local_line, app_local_number));
    }

    host_close(app_local_handle);

    return app_local_errors;
}

int32_t app_fn_compile_arguments(void) {
    int32_t app_local_count = host_arg_count();

    if (app_local_count < 2) {
        return app_fn_report(zlang_gen_literal_52, 1, 1, 1001, zlang_gen_literal_53);
    }

    int32_t app_local_errors_120 = 0;
    int32_t app_local_index = 1;

    while (app_local_index < app_local_count) {
        app_local_errors_120 = zlang_add_i32(app_local_errors_120, app_fn_compile_file(host_arg_at(app_local_index)));
        app_local_index = zlang_add_i32(app_local_index, 1);
    }

    return app_local_errors_120;
}

int32_t app_fn_compile_all(void) {
    app_fn_m_src_output_zlang_out(zlang_gen_literal_54);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_55);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_56);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_57);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_58);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_59);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_60);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_61);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_62);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_63);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_64);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_65);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_66);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_67);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_68);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_69);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_70);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_71);
    app_fn_m_src_output_zlang_out(zlang_gen_literal_72);
    int32_t app_local_errors = app_fn_compile_arguments();

    if (app_local_errors > 0) {
        return 1;
    }

    return 0;
}

