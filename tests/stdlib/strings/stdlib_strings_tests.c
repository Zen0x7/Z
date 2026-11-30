#include "zlang/testing/testing.h"

#define ZLANG_STD_STRINGS_COMPARE
#define ZLANG_STD_STRINGS_CONTAINS
#define ZLANG_STD_STRINGS_STARTS_WITH
#define ZLANG_STD_STRINGS_PARSE_INT32
#define ZLANG_STD_STRINGS_FORMAT_INT32
#define ZLANG_TRAP_SINK(code) ((void)(code))
#include "zlang/runtime/runtime.h"

#define ZLANG_TEST_CASE(name) static void name(zlang_test_context_t *const context);
#include "test_cases.h"
#undef ZLANG_TEST_CASE

static void strings_helpers_compute(zlang_test_context_t *const context) {
    const zlang_string_t _text_k = {"hello", 5U};

    ZLANG_CHECK(context, zlang_std_strings_compare(_text_k, _text_k).value_ == 0);
    ZLANG_CHECK(context,
                zlang_std_strings_compare(_text_k, (zlang_string_t){"hellp", 5U}).value_ < 0);
    ZLANG_CHECK(context, zlang_std_strings_contains(_text_k, (zlang_string_t){"ell", 3U}).value_);
    ZLANG_CHECK(context, !zlang_std_strings_contains(_text_k, (zlang_string_t){"xyz", 3U}).value_);
    ZLANG_CHECK(context, zlang_std_strings_starts_with(_text_k, (zlang_string_t){"he", 2U}).value_);
    ZLANG_CHECK(context,
                !zlang_std_strings_starts_with(_text_k, (zlang_string_t){"lo", 2U}).value_);
}

static void parse_int32_reads_decimal(zlang_test_context_t *const context) {
    ZLANG_CHECK(context, zlang_std_strings_parse_int32((zlang_string_t){"42", 2U}).value_ == 42);
    ZLANG_CHECK(context, zlang_std_strings_parse_int32((zlang_string_t){"-7", 2U}).value_ == -7);
    ZLANG_CHECK(context, zlang_std_strings_parse_int32((zlang_string_t){"0", 1U}).value_ == 0);
    ZLANG_CHECK(context,
                zlang_std_strings_parse_int32((zlang_string_t){"2147483647", 10U}).value_ ==
                    INT32_MAX);
    ZLANG_CHECK(context,
                zlang_std_strings_parse_int32((zlang_string_t){"-2147483648", 11U}).value_ ==
                    INT32_MIN);
}

static void parse_int32_rejects_malformed(zlang_test_context_t *const context) {
    const zlang_string_t _inputs_k[] = {
        {"", 0U},   {"-", 1U},           {"12x", 3U},         {" 1", 2U},
        {"+1", 2U}, {"2147483648", 10U}, {"-2147483649", 11U}};
    for (size_t _index_k = 0U; _index_k < sizeof(_inputs_k) / sizeof(_inputs_k[0]); ++_index_k) {
        const zlang_std_result_i32_status_t _result_k =
            zlang_std_strings_parse_int32(_inputs_k[_index_k]);
        ZLANG_CHECK(context, !zlang_std_status_is_ok(_result_k.code_));
    }
}

static void format_int32_writes_decimal(zlang_test_context_t *const context) {
    char _storage_k[12];
    zlang_string_t _text_k = {_storage_k, 0U};
    ZLANG_CHECK(context, zlang_std_strings_format_int32(42, &_text_k, _storage_k, 12U).value_ == 2);
    ZLANG_CHECK(context,
                _text_k.length_ == 2U && _text_k.data_[0] == '4' && _text_k.data_[1] == '2');
    ZLANG_CHECK(context, zlang_std_strings_format_int32(-7, &_text_k, _storage_k, 12U).value_ == 2);
    ZLANG_CHECK(context, _text_k.data_[0] == '-' && _text_k.data_[1] == '7');
    ZLANG_CHECK(context,
                zlang_std_strings_format_int32(INT32_MIN, &_text_k, _storage_k, 12U).value_ == 11);
    ZLANG_CHECK(context, zlang_std_strings_format_int32(0, &_text_k, _storage_k, 12U).value_ == 1);
    ZLANG_CHECK(context, _text_k.data_[0] == '0');
}

static void format_int32_reports_capacity(zlang_test_context_t *const context) {
    char _storage_k[4];
    zlang_string_t _text_k = {_storage_k, 0U};
    const zlang_std_result_i32_status_t _result_k =
        zlang_std_strings_format_int32(12345, &_text_k, _storage_k, 4U);
    ZLANG_CHECK(context, _result_k.code_ == zlang_std_status_capacity_);
    ZLANG_CHECK(context, _result_k.value_ == 5);
}

#define ZLANG_TEST_CASE(name) {#name, name},
static const zlang_test_case_t cases_k[] = {
#include "test_cases.h"
};
#undef ZLANG_TEST_CASE

int main(const int argc, char **const argv) {
    return zlang_test_main(argc, argv, "zlang.stdlib.strings", cases_k,
                           sizeof(cases_k) / sizeof(cases_k[0]));
}
