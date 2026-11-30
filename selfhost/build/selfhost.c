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
#define ZLANG_LINE_CAPACITY 256U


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
#define ZLANG_LITERAL_8_LENGTH 1U
static const char zlang_gen_literal_8_data[] = "{";
static const zlang_string_t zlang_gen_literal_8 = { zlang_gen_literal_8_data, ZLANG_LITERAL_8_LENGTH };
#define ZLANG_LITERAL_9_LENGTH 5U
static const char zlang_gen_literal_9_data[] = "bool ";
static const zlang_string_t zlang_gen_literal_9 = { zlang_gen_literal_9_data, ZLANG_LITERAL_9_LENGTH };
#define ZLANG_LITERAL_10_LENGTH 9U
static const char zlang_gen_literal_10_data[] = "uint32_t ";
static const zlang_string_t zlang_gen_literal_10 = { zlang_gen_literal_10_data, ZLANG_LITERAL_10_LENGTH };
#define ZLANG_LITERAL_11_LENGTH 8U
static const char zlang_gen_literal_11_data[] = "int32_t ";
static const zlang_string_t zlang_gen_literal_11 = { zlang_gen_literal_11_data, ZLANG_LITERAL_11_LENGTH };
#define ZLANG_LITERAL_12_LENGTH 1U
static const char zlang_gen_literal_12_data[] = "(";
static const zlang_string_t zlang_gen_literal_12 = { zlang_gen_literal_12_data, ZLANG_LITERAL_12_LENGTH };
#define ZLANG_LITERAL_13_LENGTH 1U
static const char zlang_gen_literal_13_data[] = ")";
static const zlang_string_t zlang_gen_literal_13 = { zlang_gen_literal_13_data, ZLANG_LITERAL_13_LENGTH };
#define ZLANG_LITERAL_14_LENGTH 4U
static const char zlang_gen_literal_14_data[] = "void";
static const zlang_string_t zlang_gen_literal_14 = { zlang_gen_literal_14_data, ZLANG_LITERAL_14_LENGTH };
#define ZLANG_LITERAL_15_LENGTH 5U
static const char zlang_gen_literal_15_data[] = "clone";
static const zlang_string_t zlang_gen_literal_15 = { zlang_gen_literal_15_data, ZLANG_LITERAL_15_LENGTH };
#define ZLANG_LITERAL_16_LENGTH 9U
static const char zlang_gen_literal_16_data[] = "reference";
static const zlang_string_t zlang_gen_literal_16 = { zlang_gen_literal_16_data, ZLANG_LITERAL_16_LENGTH };
#define ZLANG_LITERAL_17_LENGTH 1U
static const char zlang_gen_literal_17_data[] = ",";
static const zlang_string_t zlang_gen_literal_17 = { zlang_gen_literal_17_data, ZLANG_LITERAL_17_LENGTH };
#define ZLANG_LITERAL_18_LENGTH 5U
static const char zlang_gen_literal_18_data[] = "array";
static const zlang_string_t zlang_gen_literal_18 = { zlang_gen_literal_18_data, ZLANG_LITERAL_18_LENGTH };
#define ZLANG_LITERAL_19_LENGTH 2U
static const char zlang_gen_literal_19_data[] = " *";
static const zlang_string_t zlang_gen_literal_19 = { zlang_gen_literal_19_data, ZLANG_LITERAL_19_LENGTH };
#define ZLANG_LITERAL_20_LENGTH 2U
static const char zlang_gen_literal_20_data[] = ", ";
static const zlang_string_t zlang_gen_literal_20 = { zlang_gen_literal_20_data, ZLANG_LITERAL_20_LENGTH };
#define ZLANG_LITERAL_21_LENGTH 1U
static const char zlang_gen_literal_21_data[] = " ";
static const zlang_string_t zlang_gen_literal_21 = { zlang_gen_literal_21_data, ZLANG_LITERAL_21_LENGTH };
#define ZLANG_LITERAL_22_LENGTH 4U
static const char zlang_gen_literal_22_data[] = ") {\n";
static const zlang_string_t zlang_gen_literal_22 = { zlang_gen_literal_22_data, ZLANG_LITERAL_22_LENGTH };
#define ZLANG_LITERAL_23_LENGTH 5U
static const char zlang_gen_literal_23_data[] = "char ";
static const zlang_string_t zlang_gen_literal_23 = { zlang_gen_literal_23_data, ZLANG_LITERAL_23_LENGTH };
#define ZLANG_LITERAL_24_LENGTH 10U
static const char zlang_gen_literal_24_data[] = "_storage_[";
static const zlang_string_t zlang_gen_literal_24 = { zlang_gen_literal_24_data, ZLANG_LITERAL_24_LENGTH };
#define ZLANG_LITERAL_25_LENGTH 18U
static const char zlang_gen_literal_25_data[] = "]; zlang_string_t ";
static const zlang_string_t zlang_gen_literal_25 = { zlang_gen_literal_25_data, ZLANG_LITERAL_25_LENGTH };
#define ZLANG_LITERAL_26_LENGTH 5U
static const char zlang_gen_literal_26_data[] = " = { ";
static const zlang_string_t zlang_gen_literal_26 = { zlang_gen_literal_26_data, ZLANG_LITERAL_26_LENGTH };
#define ZLANG_LITERAL_27_LENGTH 17U
static const char zlang_gen_literal_27_data[] = "_storage_, 0U };\n";
static const zlang_string_t zlang_gen_literal_27 = { zlang_gen_literal_27_data, ZLANG_LITERAL_27_LENGTH };
#define ZLANG_LITERAL_28_LENGTH 1U
static const char zlang_gen_literal_28_data[] = "[";
static const zlang_string_t zlang_gen_literal_28 = { zlang_gen_literal_28_data, ZLANG_LITERAL_28_LENGTH };
#define ZLANG_LITERAL_29_LENGTH 3U
static const char zlang_gen_literal_29_data[] = "];\n";
static const zlang_string_t zlang_gen_literal_29 = { zlang_gen_literal_29_data, ZLANG_LITERAL_29_LENGTH };
#define ZLANG_LITERAL_30_LENGTH 1U
static const char zlang_gen_literal_30_data[] = ";";
static const zlang_string_t zlang_gen_literal_30 = { zlang_gen_literal_30_data, ZLANG_LITERAL_30_LENGTH };
#define ZLANG_LITERAL_31_LENGTH 2U
static const char zlang_gen_literal_31_data[] = ";\n";
static const zlang_string_t zlang_gen_literal_31 = { zlang_gen_literal_31_data, ZLANG_LITERAL_31_LENGTH };
#define ZLANG_LITERAL_32_LENGTH 14U
static const char zlang_gen_literal_32_data[] = "host_read_line";
static const zlang_string_t zlang_gen_literal_32 = { zlang_gen_literal_32_data, ZLANG_LITERAL_32_LENGTH };
#define ZLANG_LITERAL_33_LENGTH 16U
static const char zlang_gen_literal_33_data[] = "host_read_line(&";
static const zlang_string_t zlang_gen_literal_33 = { zlang_gen_literal_33_data, ZLANG_LITERAL_33_LENGTH };
#define ZLANG_LITERAL_34_LENGTH 1U
static const char zlang_gen_literal_34_data[] = "\n";
static const zlang_string_t zlang_gen_literal_34 = { zlang_gen_literal_34_data, ZLANG_LITERAL_34_LENGTH };
#define ZLANG_LITERAL_35_LENGTH 5U
static const char zlang_gen_literal_35_data[] = "stack";
static const zlang_string_t zlang_gen_literal_35 = { zlang_gen_literal_35_data, ZLANG_LITERAL_35_LENGTH };
#define ZLANG_LITERAL_36_LENGTH 6U
static const char zlang_gen_literal_36_data[] = "_zl_s(";
static const zlang_string_t zlang_gen_literal_36 = { zlang_gen_literal_36_data, ZLANG_LITERAL_36_LENGTH };
#define ZLANG_LITERAL_37_LENGTH 6U
static const char zlang_gen_literal_37_data[] = "import";
static const zlang_string_t zlang_gen_literal_37 = { zlang_gen_literal_37_data, ZLANG_LITERAL_37_LENGTH };
#define ZLANG_LITERAL_38_LENGTH 8U
static const char zlang_gen_literal_38_data[] = "function";
static const zlang_string_t zlang_gen_literal_38 = { zlang_gen_literal_38_data, ZLANG_LITERAL_38_LENGTH };
#define ZLANG_LITERAL_39_LENGTH 21U
static const char zlang_gen_literal_39_data[] = "#include <stdbool.h>\n";
static const zlang_string_t zlang_gen_literal_39 = { zlang_gen_literal_39_data, ZLANG_LITERAL_39_LENGTH };
#define ZLANG_LITERAL_40_LENGTH 20U
static const char zlang_gen_literal_40_data[] = "#include <stdint.h>\n";
static const zlang_string_t zlang_gen_literal_40 = { zlang_gen_literal_40_data, ZLANG_LITERAL_40_LENGTH };
#define ZLANG_LITERAL_41_LENGTH 20U
static const char zlang_gen_literal_41_data[] = "#include <string.h>\n";
static const zlang_string_t zlang_gen_literal_41 = { zlang_gen_literal_41_data, ZLANG_LITERAL_41_LENGTH };
#define ZLANG_LITERAL_42_LENGTH 35U
static const char zlang_gen_literal_42_data[] = "#include <zlang/runtime/runtime.h>\n";
static const zlang_string_t zlang_gen_literal_42 = { zlang_gen_literal_42_data, ZLANG_LITERAL_42_LENGTH };
#define ZLANG_LITERAL_43_LENGTH 73U
static const char zlang_gen_literal_43_data[] = "#define _zl_s(text) ((zlang_string_t){ (text), (uint32_t)strlen(text) })\n";
static const zlang_string_t zlang_gen_literal_43 = { zlang_gen_literal_43_data, ZLANG_LITERAL_43_LENGTH };
#define ZLANG_LITERAL_44_LENGTH 72U
static const char zlang_gen_literal_44_data[] = "int32_t host_read_line(zlang_string_t *destination, uint32_t capacity);\n";
static const zlang_string_t zlang_gen_literal_44 = { zlang_gen_literal_44_data, ZLANG_LITERAL_44_LENGTH };
#define ZLANG_LITERAL_45_LENGTH 42U
static const char zlang_gen_literal_45_data[] = "int32_t host_write(zlang_string_t value);\n";
static const zlang_string_t zlang_gen_literal_45 = { zlang_gen_literal_45_data, ZLANG_LITERAL_45_LENGTH };
#define ZLANG_LITERAL_46_LENGTH 39U
static const char zlang_gen_literal_46_data[] = "int32_t host_write_i32(int32_t value);\n";
static const zlang_string_t zlang_gen_literal_46 = { zlang_gen_literal_46_data, ZLANG_LITERAL_46_LENGTH };
#define ZLANG_LITERAL_47_LENGTH 81U
static const char zlang_gen_literal_47_data[] = "int32_t host_write_range(zlang_string_t value, uint32_t offset, uint32_t count);\n";
static const zlang_string_t zlang_gen_literal_47 = { zlang_gen_literal_47_data, ZLANG_LITERAL_47_LENGTH };
#define ZLANG_LITERAL_48_LENGTH 58U
static const char zlang_gen_literal_48_data[] = "int32_t host_byte(zlang_string_t value, uint32_t index);\n\n";
static const zlang_string_t zlang_gen_literal_48 = { zlang_gen_literal_48_data, ZLANG_LITERAL_48_LENGTH };

/* generated function prototypes */

bool app_fn_is_space(int32_t app_param_byte);
bool app_fn_is_digit(int32_t app_param_byte);
bool app_fn_is_lower(int32_t app_param_byte);
bool app_fn_is_upper(int32_t app_param_byte);
bool app_fn_is_ident(int32_t app_param_byte);
int32_t app_fn_out(zlang_string_t app_param_value);
int32_t app_fn_out_i32(int32_t app_param_value);
int32_t app_fn_out_range(zlang_string_t app_param_value, uint32_t app_param_start, uint32_t app_param_len);
bool app_fn_token_is(zlang_string_t app_param_line, uint32_t app_param_start, uint32_t app_param_len, zlang_string_t app_param_word);
int32_t app_fn_number_value(zlang_string_t app_param_line, uint32_t app_param_start, uint32_t app_param_len);
int32_t app_fn_emit_type(zlang_string_t app_param_line, uint32_t app_param_start, uint32_t app_param_len);
int32_t app_fn_emit_header_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count);
int32_t app_fn_emit_decl_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count);
int32_t app_fn_emit_statement_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count);
int32_t app_fn_emit_line(zlang_string_t app_param_line);
int32_t app_fn_main(void);

bool app_fn_is_space(int32_t app_param_byte) {
    if (app_param_byte == 32) {
        return true;
    }

    if (app_param_byte == 9) {
        return true;
    }

    return false;
}

bool app_fn_is_digit(int32_t app_param_byte_49) {
    if (app_param_byte_49 >= 48) {
        if (app_param_byte_49 <= 57) {
            return true;
        }
    }

    return false;
}

bool app_fn_is_lower(int32_t app_param_byte) {
    if (app_param_byte >= 97) {
        if (app_param_byte <= 122) {
            return true;
        }
    }

    return false;
}

bool app_fn_is_upper(int32_t app_param_byte_50) {
    if (app_param_byte_50 >= 65) {
        if (app_param_byte_50 <= 90) {
            return true;
        }
    }

    return false;
}

bool app_fn_is_ident(int32_t app_param_byte) {
    if (app_fn_is_lower(app_param_byte)) {
        return true;
    }

    if (app_fn_is_upper(app_param_byte)) {
        return true;
    }

    if (app_fn_is_digit(app_param_byte)) {
        return true;
    }

    if (app_param_byte == 95) {
        return true;
    }

    return false;
}

int32_t app_fn_out(zlang_string_t app_param_value) {
    host_write(app_param_value);

    return 0;
}

int32_t app_fn_out_i32(int32_t app_param_value_51) {
    host_write_i32(app_param_value_51);

    return 0;
}

int32_t app_fn_out_range(zlang_string_t app_param_value, uint32_t app_param_start, uint32_t app_param_len) {
    host_write_range(app_param_value, app_param_start, app_param_len);

    return 0;
}

bool app_fn_token_is(zlang_string_t app_param_line, uint32_t app_param_start_52, uint32_t app_param_len_53, zlang_string_t app_param_word) {
    uint32_t app_local_word_len = 0U;

    while (true) {
        int32_t app_local_byte = host_byte(app_param_word, app_local_word_len);

        if (app_local_byte < 0) {
            break;
        }

        app_local_word_len = zlang_add_u32(app_local_word_len, 1U);
    }

    if (app_param_len_53 != app_local_word_len) {
        return false;
    }

    uint32_t app_local_offset = 0U;

    while (app_local_offset < app_param_len_53) {
        int32_t app_local_a = host_byte(app_param_line, zlang_add_u32(app_param_start_52, app_local_offset));
        int32_t app_local_b = host_byte(app_param_word, app_local_offset);

        if (app_local_a != app_local_b) {
            return false;
        }

        app_local_offset = zlang_add_u32(app_local_offset, 1U);
    }

    return true;
}

int32_t app_fn_number_value(zlang_string_t app_param_line_54, uint32_t app_param_start, uint32_t app_param_len) {
    int32_t app_local_value = 0;
    uint32_t app_local_offset_55 = 0U;

    while (app_local_offset_55 < app_param_len) {
        int32_t app_local_byte = host_byte(app_param_line_54, zlang_add_u32(app_param_start, app_local_offset_55));

        if (app_local_byte >= 48) {
            if (app_local_byte <= 57) {
                app_local_value = zlang_add_i32(zlang_mul_i32(app_local_value, 10), zlang_sub_i32(app_local_byte, 48));
            }
        }

        app_local_offset_55 = zlang_add_u32(app_local_offset_55, 1U);
    }

    return app_local_value;
}

int32_t app_fn_emit_type(zlang_string_t app_param_line, uint32_t app_param_start_56, uint32_t app_param_len_57) {
    if (app_fn_token_is(app_param_line, app_param_start_56, app_param_len_57, zlang_gen_literal_0)) {
        return app_fn_out(zlang_gen_literal_1);
    }

    if (app_fn_token_is(app_param_line, app_param_start_56, app_param_len_57, zlang_gen_literal_2)) {
        return app_fn_out(zlang_gen_literal_3);
    }

    if (app_fn_token_is(app_param_line, app_param_start_56, app_param_len_57, zlang_gen_literal_4)) {
        return app_fn_out(zlang_gen_literal_5);
    }

    if (app_fn_token_is(app_param_line, app_param_start_56, app_param_len_57, zlang_gen_literal_6)) {
        return app_fn_out(zlang_gen_literal_7);
    }

    return app_fn_out_range(app_param_line, app_param_start_56, app_param_len_57);
}

int32_t app_fn_emit_header_256_u32(zlang_string_t app_param_line_58, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count) {
    uint32_t app_local_ret = 0U;

    while (app_local_ret < app_param_count) {
        if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_ret, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_ret, 256), zlang_gen_literal_8)) {
            break;
        }

        app_local_ret = zlang_add_u32(app_local_ret, 1U);
    }

    app_local_ret = zlang_sub_u32(app_local_ret, 1U);


    uint32_t zlang_gen_value_59 = zlang_array_get_u32((*app_param_starts).data_, app_local_ret, 256);

    uint32_t zlang_gen_value_60 = zlang_array_get_u32((*app_param_lens).data_, app_local_ret, 256);
    if (app_fn_token_is(app_param_line_58, zlang_gen_value_59, zlang_gen_value_60, zlang_gen_literal_4)) {
        app_fn_out(zlang_gen_literal_9);
    } else {
        if (app_fn_token_is(app_param_line_58, zlang_gen_value_59, zlang_gen_value_60, zlang_gen_literal_0)) {
            app_fn_out(zlang_gen_literal_10);
        } else {
            app_fn_out(zlang_gen_literal_11);
        }
    }

    app_fn_out_range(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, 1U, 256), zlang_array_get_u32((*app_param_lens).data_, 1U, 256));
    app_fn_out(zlang_gen_literal_12);
    uint32_t app_local_index = 2U;

    if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_12)) {
        app_local_index = zlang_add_u32(app_local_index, 1U);
    }

    if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_13)) {
        app_fn_out(zlang_gen_literal_14);
    }

    while (app_local_index < app_param_count) {
        if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_13)) {
            break;
        }

        if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_15)) {
            app_local_index = zlang_add_u32(app_local_index, 1U);
            continue;
        }

        if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_16)) {
            app_local_index = zlang_add_u32(app_local_index, 1U);
            continue;
        }

        if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_17)) {
            app_local_index = zlang_add_u32(app_local_index, 1U);
            continue;
        }


        uint32_t zlang_gen_value_61 = zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256);

        uint32_t zlang_gen_value_62 = zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256);
        if (app_fn_token_is(app_param_line_58, zlang_gen_value_61, zlang_gen_value_62, zlang_gen_literal_18)) {
            app_local_index = zlang_add_u32(app_local_index, 2U);
            app_fn_emit_type(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256));
            app_fn_out(zlang_gen_literal_19);
            app_local_index = zlang_add_u32(app_local_index, 2U);
            app_fn_out_range(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256));
            app_local_index = zlang_add_u32(app_local_index, 1U);

            if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_17)) {
                app_fn_out(zlang_gen_literal_20);
            }

            continue;
        }

        app_fn_emit_type(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256));
        app_fn_out(zlang_gen_literal_21);
        app_local_index = zlang_add_u32(app_local_index, 1U);
        app_fn_out_range(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256));
        app_local_index = zlang_add_u32(app_local_index, 1U);

        if (app_fn_token_is(app_param_line_58, zlang_array_get_u32((*app_param_starts).data_, app_local_index, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index, 256), zlang_gen_literal_17)) {
            app_fn_out(zlang_gen_literal_20);
        }
    }

    app_fn_out(zlang_gen_literal_22);

    return 0;
}

int32_t app_fn_emit_decl_256_u32(zlang_string_t app_param_line, zlang_gen_array_u32_256_t *app_param_starts_63, zlang_gen_array_u32_256_t *app_param_lens_64, uint32_t app_param_count_65) {
    if (app_fn_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 1U, 256), zlang_gen_literal_6)) {
        int32_t app_local_capacity = app_fn_number_value(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 3U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 3U, 256));
        app_fn_out(zlang_gen_literal_23);
        app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 5U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 5U, 256));
        app_fn_out(zlang_gen_literal_24);
        app_fn_out_i32(zlang_add_i32(app_local_capacity, 1));
        app_fn_out(zlang_gen_literal_25);
        app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 5U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 5U, 256));
        app_fn_out(zlang_gen_literal_26);
        app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 5U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 5U, 256));
        app_fn_out(zlang_gen_literal_27);

        return 0;
    }

    if (app_fn_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 1U, 256), zlang_gen_literal_18)) {
        app_fn_emit_type(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 5U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 5U, 256));
        app_fn_out(zlang_gen_literal_21);
        app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 6U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 6U, 256));
        app_fn_out(zlang_gen_literal_28);
        app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 3U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 3U, 256));
        app_fn_out(zlang_gen_literal_29);

        return 0;
    }

    app_fn_emit_type(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 1U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 1U, 256));
    app_fn_out(zlang_gen_literal_21);
    app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, 2U, 256), zlang_array_get_u32((*app_param_lens_64).data_, 2U, 256));
    uint32_t app_local_index_66 = 3U;

    while (app_local_index_66 < app_param_count_65) {
        if (app_fn_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, app_local_index_66, 256), zlang_array_get_u32((*app_param_lens_64).data_, app_local_index_66, 256), zlang_gen_literal_30)) {
            app_fn_out(zlang_gen_literal_31);

            return 0;
        }

        app_fn_out(zlang_gen_literal_21);

        if (app_fn_token_is(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, app_local_index_66, 256), zlang_array_get_u32((*app_param_lens_64).data_, app_local_index_66, 256), zlang_gen_literal_32)) {
            app_fn_out(zlang_gen_literal_33);
            app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, zlang_add_u32(app_local_index_66, 2U), 256), zlang_array_get_u32((*app_param_lens_64).data_, zlang_add_u32(app_local_index_66, 2U), 256));
            app_fn_out(zlang_gen_literal_20);
            app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, zlang_add_u32(app_local_index_66, 4U), 256), zlang_array_get_u32((*app_param_lens_64).data_, zlang_add_u32(app_local_index_66, 4U), 256));
            app_fn_out(zlang_gen_literal_13);
            app_local_index_66 = zlang_add_u32(app_local_index_66, 6U);
            continue;
        }

        app_fn_out_range(app_param_line, zlang_array_get_u32((*app_param_starts_63).data_, app_local_index_66, 256), zlang_array_get_u32((*app_param_lens_64).data_, app_local_index_66, 256));
        app_local_index_66 = zlang_add_u32(app_local_index_66, 1U);
    }

    app_fn_out(zlang_gen_literal_34);

    return 0;
}

int32_t app_fn_emit_statement_256_u32(zlang_string_t app_param_line_67, zlang_gen_array_u32_256_t *app_param_starts, zlang_gen_array_u32_256_t *app_param_lens, uint32_t app_param_count) {
    if (app_fn_token_is(app_param_line_67, zlang_array_get_u32((*app_param_starts).data_, 0U, 256), zlang_array_get_u32((*app_param_lens).data_, 0U, 256), zlang_gen_literal_35)) {
        return app_fn_emit_decl_256_u32(app_param_line_67, app_param_starts, app_param_lens, app_param_count);
    }

    uint32_t app_local_index_68 = 0U;

    while (app_local_index_68 < app_param_count) {
        if (app_local_index_68 > 0U) {
            app_fn_out(zlang_gen_literal_21);
        }

        if (app_fn_token_is(app_param_line_67, zlang_array_get_u32((*app_param_starts).data_, app_local_index_68, 256), zlang_array_get_u32((*app_param_lens).data_, app_local_index_68, 256), zlang_gen_literal_32)) {
            app_fn_out(zlang_gen_literal_33);
            app_fn_out_range(app_param_line_67, zlang_array_get_u32((*app_param_starts).data_, zlang_add_u32(app_local_index_68, 2U), 256), zlang_array_get_u32((*app_param_lens).data_, zlang_add_u32(app_local_index_68, 2U), 256));
            app_fn_out(zlang_gen_literal_20);
            app_fn_out_range(app_param_line_67, zlang_array_get_u32((*app_param_starts).data_, zlang_add_u32(app_local_index_68, 4U), 256), zlang_array_get_u32((*app_param_lens).data_, zlang_add_u32(app_local_index_68, 4U), 256));
            app_fn_out(zlang_gen_literal_13);
            app_local_index_68 = zlang_add_u32(app_local_index_68, 6U);
            continue;
        }


        uint32_t zlang_gen_value_69 = zlang_array_get_u32((*app_param_starts).data_, app_local_index_68, 256);

        uint32_t zlang_gen_value_70 = zlang_array_get_u32((*app_param_lens).data_, app_local_index_68, 256);
        if (((app_fn_token_is(app_param_line_67, zlang_gen_value_69, zlang_gen_value_70, zlang_gen_literal_0) || app_fn_token_is(app_param_line_67, zlang_gen_value_69, zlang_gen_value_70, zlang_gen_literal_2)) || app_fn_token_is(app_param_line_67, zlang_gen_value_69, zlang_gen_value_70, zlang_gen_literal_4)) || app_fn_token_is(app_param_line_67, zlang_gen_value_69, zlang_gen_value_70, zlang_gen_literal_6)) {
            app_fn_emit_type(app_param_line_67, zlang_gen_value_69, zlang_gen_value_70);
            app_local_index_68 = zlang_add_u32(app_local_index_68, 1U);
            continue;
        }


        uint32_t zlang_gen_value_71 = zlang_array_get_u32((*app_param_starts).data_, app_local_index_68, 256);

        uint32_t zlang_gen_value_72 = zlang_array_get_u32((*app_param_lens).data_, app_local_index_68, 256);
        if (app_fn_token_is(app_param_line_67, zlang_gen_value_71, zlang_gen_value_72, zlang_gen_literal_15) || app_fn_token_is(app_param_line_67, zlang_gen_value_71, zlang_gen_value_72, zlang_gen_literal_16)) {
            app_local_index_68 = zlang_add_u32(app_local_index_68, 1U);
            continue;
        }


        uint32_t zlang_gen_value_73 = zlang_array_get_u32((*app_param_starts).data_, app_local_index_68, 256);
        if (host_byte(app_param_line_67, zlang_gen_value_73) == 34) {
            app_fn_out(zlang_gen_literal_36);
            app_fn_out_range(app_param_line_67, zlang_gen_value_73, zlang_array_get_u32((*app_param_lens).data_, app_local_index_68, 256));
            app_fn_out(zlang_gen_literal_13);
        } else {
            app_fn_out_range(app_param_line_67, zlang_gen_value_73, zlang_array_get_u32((*app_param_lens).data_, app_local_index_68, 256));
        }

        app_local_index_68 = zlang_add_u32(app_local_index_68, 1U);
    }

    app_fn_out(zlang_gen_literal_34);

    return 0;
}

int32_t app_fn_emit_line(zlang_string_t app_param_line) {
    zlang_gen_array_u32_256_t app_local_starts = { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } };
    zlang_gen_array_u32_256_t app_local_lens = { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } };
    uint32_t app_local_count = 0U;
    uint32_t app_local_len = 0U;

    while (true) {
        int32_t app_local_byte = host_byte(app_param_line, app_local_len);

        if (app_local_byte < 0) {
            break;
        }

        app_local_len = zlang_add_u32(app_local_len, 1U);
    }

    uint32_t app_local_index = 0U;

    while (app_local_index < app_local_len) {
        while (app_local_index < app_local_len) {
            if (!app_fn_is_space(host_byte(app_param_line, app_local_index))) {
                break;
            }

            app_local_index = zlang_add_u32(app_local_index, 1U);
        }

        if (app_local_index >= app_local_len) {
            break;
        }

        int32_t app_local_current = host_byte(app_param_line, app_local_index);

        if (app_local_current == 47 && host_byte(app_param_line, zlang_add_u32(app_local_index, 1U)) == 47) {
            break;
        }

        if (app_local_count >= 256U) {
            return zlang_neg_i32(1);
        }

        uint32_t app_local_start = app_local_index;

        if (app_fn_is_ident(app_local_current)) {
            while (app_local_index < app_local_len) {
                int32_t app_local_ident_byte = host_byte(app_param_line, app_local_index);

                if (!app_fn_is_ident(app_local_ident_byte)) {
                    break;
                }

                app_local_index = zlang_add_u32(app_local_index, 1U);
            }
        } else if (app_fn_is_digit(app_local_current)) {
            while (app_local_index < app_local_len) {
                int32_t app_local_digit_byte = host_byte(app_param_line, app_local_index);

                if (!app_fn_is_digit(app_local_digit_byte)) {
                    break;
                }

                app_local_index = zlang_add_u32(app_local_index, 1U);
            }
        } else if (app_local_current == 34) {
            app_local_index = zlang_add_u32(app_local_index, 1U);

            while (app_local_index < app_local_len) {
                int32_t app_local_string_byte = host_byte(app_param_line, app_local_index);

                if (app_local_string_byte == 34) {
                    break;
                }

                app_local_index = zlang_add_u32(app_local_index, 1U);
            }

            if (app_local_index < app_local_len) {
                app_local_index = zlang_add_u32(app_local_index, 1U);
            }
        } else {
            int32_t app_local_lookahead = host_byte(app_param_line, zlang_add_u32(app_local_index, 1U));

            if ((((((app_local_current == 60 && app_local_lookahead == 61) || (app_local_current == 62 && app_local_lookahead == 61)) || (app_local_current == 61 && app_local_lookahead == 61)) || (app_local_current == 33 && app_local_lookahead == 61)) || (app_local_current == 38 && app_local_lookahead == 38)) || (app_local_current == 124 && app_local_lookahead == 124)) {
                app_local_index = zlang_add_u32(app_local_index, 2U);
            } else {
                app_local_index = zlang_add_u32(app_local_index, 1U);
            }
        }

        uint32_t zlang_gen_index_74 = app_local_count;
        if (zlang_gen_index_74 < 256) {
            app_local_starts.data_[zlang_gen_index_74] = app_local_start;
        } else {
            zlang_trap(ZLANG_TRAP_BOUNDS);
        }

        uint32_t zlang_gen_index_75 = app_local_count;
        if (zlang_gen_index_75 < 256) {
            app_local_lens.data_[zlang_gen_index_75] = zlang_sub_u32(app_local_index, app_local_start);
        } else {
            zlang_trap(ZLANG_TRAP_BOUNDS);
        }

        app_local_count = zlang_add_u32(app_local_count, 1U);
    }

    if (app_local_count == 0U) {
        app_fn_out(zlang_gen_literal_34);

        return 0;
    }

    if (app_fn_token_is(app_param_line, zlang_array_get_u32(app_local_starts.data_, 0U, 256), zlang_array_get_u32(app_local_lens.data_, 0U, 256), zlang_gen_literal_37)) {
        return 0;
    }

    if (app_fn_token_is(app_param_line, zlang_array_get_u32(app_local_starts.data_, 0U, 256), zlang_array_get_u32(app_local_lens.data_, 0U, 256), zlang_gen_literal_38)) {
        return app_fn_emit_header_256_u32(app_param_line, &app_local_starts, &app_local_lens, app_local_count);
    }

    return app_fn_emit_statement_256_u32(app_param_line, &app_local_starts, &app_local_lens, app_local_count);
}

int32_t app_fn_main(void) {
    app_fn_out(zlang_gen_literal_39);
    app_fn_out(zlang_gen_literal_40);
    app_fn_out(zlang_gen_literal_41);
    app_fn_out(zlang_gen_literal_42);
    app_fn_out(zlang_gen_literal_43);
    app_fn_out(zlang_gen_literal_44);
    app_fn_out(zlang_gen_literal_45);
    app_fn_out(zlang_gen_literal_46);
    app_fn_out(zlang_gen_literal_47);
    app_fn_out(zlang_gen_literal_48);

    while (true) {
        char zlang_gen_line_storage_76[ZLANG_LINE_CAPACITY + ZLANG_ONE] = { ZLANG_ZERO };
        zlang_string_t app_local_line = (zlang_string_t){ zlang_gen_line_storage_76, ZLANG_ZERO };
        int32_t app_local_count_77 = host_read_line(&app_local_line, 256U);

        if (app_local_count_77 < 0) {
            break;
        }

        app_fn_emit_line(app_local_line);
    }

    return 0;
}

int main(void) {
    return (int)app_fn_main();
}
