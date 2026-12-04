#include "zlang/compiler/diagnostics.h"
#include "zlang/compiler/emitter.h"
#include "zlang/compiler/lifetime.h"
#include "zlang/compiler/optimizer.h"
#include "zlang/compiler/parser.h"
#include "zlang/compiler/planner.h"
#include "zlang/compiler/semantics.h"
#include "zlang/testing/testing.h"

#include "fixtures.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define ZLANG_TEST_CASE(name) static void name(zlang_test_context_t *const context);
#include "test_cases.h"
#undef ZLANG_TEST_CASE

typedef struct zlang_spec_session_t {
    zlang_token_t tokens_[256];
    zlang_comment_t comments_[64];
    zlang_ast_expression_t expressions_[64];
    zlang_ast_statement_t statements_[64];
    zlang_parameter_t parameters_[32];
    zlang_diagnostic_t diagnostic_items_[8];
    zlang_symbol_t symbols_[32];
    zlang_memory_plan_entry_t plan_entries_[32];
    zlang_diagnostics_t diagnostics_;
    zlang_semantic_context_t semantic_;
    zlang_memory_plan_t plan_;
    zlang_lifetime_plan_t lifetime_;
    zlang_parser_t parser_;
    zlang_parse_result_t result_;
    char source_[8192];
    char scratch_[2048];
    char output_[8192];
    zlang_emitter_t emitter_;
} zlang_spec_session_t;

static const zlang_diagnostic_t *zlang_spec_find_diagnostic(const zlang_spec_session_t *session,
                                                            uint16_t code) {
    for (size_t _index = 0U; _index < session->diagnostics_.count_; ++_index) {
        if (session->diagnostic_items_[_index].code_ == code) {
            return &session->diagnostic_items_[_index];
        }
    }
    return NULL;
}

static size_t zlang_spec_count_diagnostics(const zlang_spec_session_t *session, uint16_t code) {
    size_t _count_k = 0U;
    for (size_t _index = 0U; _index < session->diagnostics_.count_; ++_index) {
        if (session->diagnostic_items_[_index].code_ == code) {
            ++_count_k;
        }
    }
    return _count_k;
}

static size_t zlang_spec_count_occurrences(const char *text, const char *needle) {
    size_t _count_k = 0U;
    const char *const _needle_k = needle;
    while (text != NULL && *text != '\0' && _needle_k[0] != '\0') {
        const char *const _found_k = strstr(text, _needle_k);
        if (_found_k == NULL) {
            break;
        }
        ++_count_k;
        text = _found_k + strlen(_needle_k);
    }
    return _count_k;
}

static void zlang_spec_expect_diagnostic(zlang_test_context_t *context,
                                         const zlang_spec_session_t *session, uint16_t code,
                                         uint32_t line, uint32_t column) {
    const zlang_diagnostic_t *const _item_k = zlang_spec_find_diagnostic(session, code);

    ZLANG_CHECK(context, _item_k != NULL);
    ZLANG_CHECK(context, _item_k->line_ == line);
    ZLANG_CHECK(context, _item_k->column_ == column);
}

static void zlang_spec_expect_warning(zlang_test_context_t *context,
                                      const zlang_spec_session_t *session, uint16_t code,
                                      uint32_t line, uint32_t column) {
    const zlang_diagnostic_t *const _item_k = zlang_spec_find_diagnostic(session, code);

    ZLANG_CHECK(context, _item_k != NULL);
    ZLANG_CHECK(context, _item_k->is_warning_);
    ZLANG_CHECK(context, _item_k->line_ == line);
    ZLANG_CHECK(context, _item_k->column_ == column);
}

static bool zlang_spec_transpile(zlang_spec_session_t *session, const char *source) {
    session->output_[0] = '\0';
    const size_t _source_length_k = strlen(source);
    const bool _has_write_k = strstr(source, "write(") != NULL;
    const bool _has_import_k = strstr(source, "from \"@std/io\"") != NULL;
    if (_has_write_k && !_has_import_k) {
        const char _import_k[] = "\nimport { write } from \"@std/io\";";
        const size_t _import_length_k = sizeof(_import_k) - 1U;
        if (_source_length_k + _import_length_k >= sizeof(session->source_)) {
            return false;
        }
        memcpy(session->source_, source, _source_length_k);
        memcpy(session->source_ + _source_length_k, _import_k, _import_length_k + 1U);
        source = session->source_;
    }
    zlang_diagnostics_init(&session->diagnostics_, session->diagnostic_items_,
                           sizeof(session->diagnostic_items_) /
                               sizeof(session->diagnostic_items_[0]));
    zlang_parser_init(
        &session->parser_, session->tokens_, sizeof(session->tokens_) / sizeof(session->tokens_[0]),
        session->expressions_, sizeof(session->expressions_) / sizeof(session->expressions_[0]),
        session->statements_, sizeof(session->statements_) / sizeof(session->statements_[0]),
        session->parameters_, sizeof(session->parameters_) / sizeof(session->parameters_[0]),
        session->comments_, sizeof(session->comments_) / sizeof(session->comments_[0]),
        &session->diagnostics_);

    if (!zlang_parse(&session->parser_, source, session->scratch_, sizeof(session->scratch_),
                     &session->result_)) {
        return false;
    }

    zlang_semantic_context_init(&session->semantic_, session->symbols_,
                                sizeof(session->symbols_) / sizeof(session->symbols_[0]),
                                &session->diagnostics_, &session->result_.program_);
    if (!zlang_analyze_program(&session->result_.program_, &session->semantic_)) {
        return false;
    }

    zlang_lifetime_plan_init(&session->lifetime_);
    if (!zlang_plan_lifetime(&session->result_.program_, &session->lifetime_,
                             &session->diagnostics_)) {
        return false;
    }
    zlang_memory_plan_init(&session->plan_, session->plan_entries_,
                           sizeof(session->plan_entries_) / sizeof(session->plan_entries_[0]),
                           ZLANG_SPEC_TEST_STACK_LIMIT, &session->diagnostics_);
    if (!zlang_plan_memory(&session->result_.program_, &session->plan_)) {
        return false;
    }

    memset(&session->emitter_, 0, sizeof(session->emitter_));
    zlang_emitter_init(&session->emitter_, session->output_, sizeof(session->output_),
                       &session->diagnostics_, &session->plan_);
    zlang_emitter_set_lifetime(&session->emitter_, &session->lifetime_);
    const bool _emitted_k = zlang_emit_program(&session->result_.program_, &session->emitter_);
    zlang_emitter_destroy(&session->emitter_);
    return _emitted_k;
}

static bool zlang_spec_plan_lifetime(zlang_spec_session_t *session, const char *source) {
    session->output_[0] = '\0';
    zlang_diagnostics_init(&session->diagnostics_, session->diagnostic_items_,
                           sizeof(session->diagnostic_items_) /
                               sizeof(session->diagnostic_items_[0]));
    zlang_parser_init(
        &session->parser_, session->tokens_, sizeof(session->tokens_) / sizeof(session->tokens_[0]),
        session->expressions_, sizeof(session->expressions_) / sizeof(session->expressions_[0]),
        session->statements_, sizeof(session->statements_) / sizeof(session->statements_[0]),
        session->parameters_, sizeof(session->parameters_) / sizeof(session->parameters_[0]),
        session->comments_, sizeof(session->comments_) / sizeof(session->comments_[0]),
        &session->diagnostics_);
    if (!zlang_parse(&session->parser_, source, session->scratch_, sizeof(session->scratch_),
                     &session->result_)) {
        return false;
    }
    zlang_semantic_context_init(&session->semantic_, session->symbols_,
                                sizeof(session->symbols_) / sizeof(session->symbols_[0]),
                                &session->diagnostics_, &session->result_.program_);
    if (!zlang_analyze_program(&session->result_.program_, &session->semantic_)) {
        return false;
    }
    zlang_lifetime_plan_init(&session->lifetime_);
    return zlang_plan_lifetime(&session->result_.program_, &session->lifetime_,
                               &session->diagnostics_);
}

static bool zlang_spec_lifetime_json(zlang_spec_session_t *session, char *output, size_t capacity) {
    FILE *const _stream_k = tmpfile();
    if (_stream_k == NULL || capacity == 0U) {
        return false;
    }
    zlang_lifetime_dump_json(&session->lifetime_, _stream_k);
    if (fflush(_stream_k) != 0 || fseek(_stream_k, 0L, SEEK_SET) != 0) {
        (void)fclose(_stream_k);
        return false;
    }
    errno = 0;
    const size_t _length_k = fread(output, 1U, capacity - 1U, _stream_k);
    const bool _read_ok_k = errno == 0 && !ferror(_stream_k);
    output[_length_k] = '\0';
    (void)fclose(_stream_k);
    return _read_ok_k;
}

static void
uses_static_storage_for_arrays_over_the_stack_limit(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_STATIC_SEQUENCE_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_STATIC_SEQUENCE_EXPECTED) != NULL);
}

static void keeps_small_arrays_automatic(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_FOREACH_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, "static app_array_values_t") == NULL);
}

static void emits_a_scalar_declaration(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_SCALAR_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SCALAR_EXPECTED) != NULL);
}

static void emits_a_write_call(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_PRINT_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_PRINT_EXPECTED) != NULL);
}

static void emits_a_native_foreach_loop(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_FOREACH_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FOREACH_SEQUENCE_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FOREACH_LOOP_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FOREACH_ITEM_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_PRINT_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FOREACH_CALLBACK) == NULL);
}

static void rejects_an_unbounded_array_at_the_declaration(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, ZLANG_SPEC_UNBOUNDED_SOURCE));
    ZLANG_CHECK(context, _session.diagnostics_.count_ == 1U);
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_SPEC_UNBOUNDED_EXPECTED_CODE));
    ZLANG_CHECK(context, _session.diagnostic_items_[0].line_ == 1U);
    ZLANG_CHECK(context, _session.diagnostic_items_[0].column_ == 1U);
    ZLANG_CHECK(context, strstr(_session.output_, "values") == NULL);
}

static void reports_lexer_diagnostics_and_emits_while(zlang_test_context_t *const context) {
    zlang_spec_session_t _invalid_character_session;
    zlang_spec_session_t _while_session;

    ZLANG_CHECK(context,
                !zlang_spec_transpile(&_invalid_character_session, "stack int32 var = @;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_invalid_character_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_INVALID_CHARACTER));

    ZLANG_CHECK(context, zlang_spec_transpile(&_while_session, "while (true) { }"));
    ZLANG_CHECK(context, strstr(_while_session.output_, "while (true) {") != NULL);
}

static void preserves_comments_and_unescapes_strings(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "// first line\nstack int32 var = 10; /* block */\nwrite(\"say \\\"hi\\\"\");";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SCALAR_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "say \\\"hi\\\"") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_literal_0") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "    // first line\n    int32_t app_local_var") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "    /* block */\n    zlang_std_io_write") != NULL);
}

static void attaches_comments_to_source_constructs(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "// function note\n"
                                  "\n"
                                  "function abc(): clone int32 {\n"
                                  "    // body note\n"
                                  "    // second body note\n"
                                  "    return 1;\n"
                                  "}\n"
                                  "// struct note\n"
                                  "struct A {\n"
                                  "    // field note\n"
                                  "    int32 x;\n"
                                  "    /* field block\n"
                                  "       second line */\n"
                                  "    int32 y;\n"
                                  "}\n"
                                  "// enum note\n"
                                  "enum E {\n"
                                  "    // item note\n"
                                  "    VALUE\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "// function note\nint32_t app_fn_abc(void) {") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "    // body note\n    // second body note\n    return 1;") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "// struct note\ntypedef struct app_struct_a_t {") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "    // field note\n    int32_t x_;") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "    /* field block\n       second line */\n    int32_t y_;") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "// enum note\ntypedef enum app_enum_e_t {") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "    // item note\n    ZLANG_E_VALUE = 0U,") != NULL);
}

static void rejects_a_duplicate_declaration(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context,
                !zlang_spec_transpile(&_session, "stack int32 var = 10; stack int32 var = 20;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION));
    ZLANG_CHECK(context, _session.output_[0] == '\0');
}

static void rejects_an_undefined_initializer(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack int32 var = missing;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER));
    ZLANG_CHECK(context, _session.output_[0] == '\0');
}

static void rejects_a_type_mismatch(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack int32 var = \"text\";"));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
    ZLANG_CHECK(context, _session.output_[0] == '\0');
}

static void emits_checked_addition(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_ADD_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_ADD_EXPECTED) != NULL);
}

static void emits_if_and_else(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_IF_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_IF_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_IF_ELSE_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "\"yes\"") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "\"no\"") != NULL);
}

static void emits_repeat_as_native_for(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_REPEAT_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_REPEAT_EXPECTED) != NULL);
}

static void emits_function_and_return(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_FUNCTION_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FUNCTION_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FUNCTION_RETURN_EXPECTED) != NULL);
}

static void emits_functions_with_user_defined_types(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_FUNCTION_USER_TYPES_SOURCE));
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_FUNCTION_USER_TYPE_RETURN_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                ZLANG_SPEC_FUNCTION_USER_TYPE_PARAMETERS_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_FUNCTION_USER_TYPE_CALL_EXPECTED) != NULL);
}

static void passes_complex_function_arguments(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Point { stack int32 x; int32 y; }\n"
        "const stack int32 base = 2;\n"
        "stack array[2] Point points;\n"
        "function add(clone int32 left, clone int32 right): clone int32 { return left + right; }\n"
        "stack Point origin;\n"
        "points[0].x = 9;\n"
        "points[0].y = add(points[0].x, base);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_base);") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "x_, 0);") == NULL);
}

static void emits_temporaries_without_synthetic_blocks(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Point { stack int32 x; }\n"
                                  "stack array[4] int32 values;\n"
                                  "values[0] = 1;\n"
                                  "stack array[2] Point points;\n"
                                  "stack Point origin;\n"
                                  "points[0].x = 2;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "\n    uint32_t zlang_gen_index_") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "\n    app_struct_point_t *zlang_gen_field_ptr_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "\n    {\n") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "\n        {\n") == NULL);
}

static void reuses_field_pointers_contextually(zlang_test_context_t *const context) {
    zlang_spec_session_t _reuse;
    const char *const _reuse_source_k = "struct Point { stack int32 x; int32 y; }\n"
                                        "stack array[2] Point points;\n"
                                        "stack Point origin;\n"
                                        "points[0].x = 9;\n"
                                        "points[0].y = 3;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_reuse, _reuse_source_k));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(
                             _reuse.output_, "app_struct_point_t *zlang_gen_field_ptr_") == 1U);
    ZLANG_CHECK(context, strstr(_reuse.output_, "->x_ = 9;") != NULL);
    ZLANG_CHECK(context, strstr(_reuse.output_, "->y_ = 3;") != NULL);

    zlang_spec_session_t _invalidate;
    const char *const _invalidate_source_k = "struct Point { stack int32 x; }\n"
                                             "stack array[2] Point points;\n"
                                             "stack Point origin;\n"
                                             "stack uint32 index = 0U;\n"
                                             "points[index].x = 1;\n"
                                             "index = 1U;\n"
                                             "points[index].x = 2;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_invalidate, _invalidate_source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_invalidate.output_,
                                             "app_struct_point_t *zlang_gen_field_ptr_") == 2U);
}

static void reuses_index_values_across_if_branches(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array[4] int32 values = {1, 2, 3};\n"
                                  "if (values[0] > 3) {\n"
                                  "    write(\"big\");\n"
                                  "} else if (values[0] == 3) {\n"
                                  "    write(values[0]);\n"
                                  "} else {\n"
                                  "    write(\"small\");\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "int32_t zlang_gen_value_") == 1U);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_array_get_i32") == 1U);
    ZLANG_CHECK(context, strstr(_session.output_, "} else if (zlang_gen_value_") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_io_write_i32(zlang_gen_value_") != NULL);
}

static void keeps_short_circuit_index_reads_inline(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack boolean ready = true;\n"
                                  "stack array[4] int32 values = {1};\n"
                                  "stack boolean ok = ready || values[0] == 1;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_array_get_i32") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t zlang_gen_value_") == NULL);
}

static void emits_parameter_qualifiers(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Point { stack int32 x; }\n"
        "function bump(reference Point point, clone int32 amount) {\n"
        "    point.x = point.x + amount;\n"
        "}\n"
        "function add_to(reference int32 value, clone const int32 amount) {\n"
        "    value = value + amount;\n"
        "}\n"
        "stack Point origin;\n"
        "origin.x = 1;\n"
        "stack int32 total = 1;\n"
        "bump(origin, 2);\n"
        "add_to(total, 2);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_,
                                "void app_fn_bump(app_struct_point_t *app_param_point, ") != NULL);
    ZLANG_CHECK(
        context,
        strstr(_session.output_,
               "app_param_point->x_ = zlang_add_i32(app_param_point->x_, app_param_amount);") !=
            NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_bump(&app_local_origin, 2);") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "int32_t *app_param_value, const int32_t app_param_amount") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_add_to(&app_local_total, 2);") != NULL);
}

static void rejects_missing_parameter_qualifier(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    ZLANG_CHECK(context, !zlang_spec_transpile(
                             &_session, "function bad(int32 value): clone void { return; }"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void rejects_mutation_of_const_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Point { stack int32 x; }\n"
                                  "function bad(reference const Point point) { point.x = 1; }";
    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void rejects_non_lvalue_reference_argument(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function bad(reference int32 value) { return; }\n"
                                  "bad(1);";
    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void warns_about_unnecessary_references(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function read(reference const int32 value): clone int32 { return value; }\n"
        "function unused(reference boolean flag) { return; }";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_diagnostics(
                             &_session, ZLANG_DIAGNOSTIC_UNNECESSARY_REFERENCE) == 2U);
}

static void accepts_mutated_scalar_reference(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function bump(reference int32 value) { value = value + 1; }";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_diagnostics(
                             &_session, ZLANG_DIAGNOSTIC_UNNECESSARY_REFERENCE) == 0U);
}

static void emits_fixed_multidimensional_arrays(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array[2][3] int32 grid;\n"
                                  "grid[1][2] = 7;\n"
                                  "stack int32 value = grid[1][2];";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_offset_2") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_get_2_i32") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_set_2_i32") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_GRID_EXTENT_0 2U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_GRID_EXTENT_1 3U") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_gen_array_set_2_i32(app_local_grid.data_, 2, 3, 1, 2, 7);") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_gen_array_get_2_i32(app_local_grid.data_, 2, 3, 1, 2)") != NULL);
}

static void rejects_source_array_helpers(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array[2][3] int32 grid;\n"
                                  "array_set(grid, {1, 2}, 7);";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void infers_local_array_shape(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array int32 grid;\n"
                                  "for (stack int32 row = 0; row < 2; row += 1) {\n"
                                  "    for (stack int32 col = 0; col < 3; col += 1) {\n"
                                  "        grid[row][col] = row + col;\n"
                                  "    }\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_GRID_EXTENT_0 2U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_GRID_EXTENT_1 3U") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_gen_array_set_2_i32(app_local_grid.data_") != NULL);
}

static void emits_an_explicit_array_shape_signature(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function abc(clone array[2][3] int32 value): clone array[2][3] int32 {\n"
        "    stack array[2][3] int32 result;\n"
        "    return result;\n"
        "}\n"
        "stack array[2][3] int32 grid;\n"
        "stack array[2][3] int32 copied = abc(grid);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_gen_array_i32_2_3_t app_fn_abc(zlang_gen_array_i32_2_3_t "
                                "app_param_value)") != NULL);
    ZLANG_CHECK(
        context,
        strstr(_session.output_,
               "zlang_gen_array_i32_2_3_t app_local_copied = app_fn_abc(app_local_grid);") != NULL);
}

static void rejects_unknown_array_extent(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int32 index = 1;\n"
                                  "stack array int32 values;\n"
                                  "values[index] = 3;";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE));
}

static void emits_nested_array_initializer(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array int32 grid = {{1, 2, 3}, {4, 5, 6}};";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_GRID_EXTENT_0 2U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_GRID_EXTENT_1 3U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "{ { 1, 2, 3, 4, 5, 6 } }") != NULL);
}

static void rejects_const_array_write(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "const stack  array[3] int32 values = {1, 2, 3};\n"
                                  "values[1] = 9;";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void emits_whole_array_copy(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array[3] int32 source = {1, 2, 3};\n"
                                  "stack array[3] int32 target = {0, 0, 0};\n"
                                  "target = source;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "memcpy(&app_local_target, &app_local_source") != NULL);
}

static void emits_multidimensional_foreach(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array[2][3] int32 grid = {{1, 2, 3}, {4, 5, 6}};\n"
                                  "stack int32 total = 0;\n"
                                  "foreach (row, col in grid) {\n"
                                  "    total += grid[row][col];\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_row") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_col") != NULL);
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_, "for (uint32_t ") == 2U);
}

static void emits_array_record_field_access(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Matrix { stack array[2][3] int32 cells; }\n"
                                  "stack Matrix matrix;\n"
                                  "matrix.cells[1][2] = 7;\n"
                                  "stack int32 value = matrix.cells[1][2];";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_i32_2_3_t cells_;") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_gen_array_set_2_i32(app_local_matrix.cells_.data_, 2, 3") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_gen_array_get_2_i32(app_local_matrix.cells_.data_, 2, 3") != NULL);
}

/* A shared parameter owns one reference: the caller retains before the call and the callee releases
   at exit, so the caller keeps its own handle and the function still has a single body. */
/* A result envelope is a value, so it crosses a function boundary as a parameter: the callee checks
   `is_ok()` before taking the handle and the caller keeps its own reference. */
static void passes_a_result_envelope_as_a_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Leaf {\n"
        "    int32 value;\n"
        "}\n"
        "function report(clone result_type<shared Leaf, status_code> got): "
        "clone int32 {\n"
        "    if (got.is_ok()) {\n"
        "        shared heap Leaf strong = got.get();\n"
        "        return strong.value;\n"
        "    }\n"
        "    return -1;\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    shared heap Leaf leaf;\n"
        "    weak heap Leaf borrowed = leaf;\n"
        "    stack result_type<shared Leaf, status_code> result = "
        "borrowed.upgrade();\n"
        "    return report(result);\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "int32_t app_fn_report(zlang_std_result_handle_status_t app_param_got)") !=
                    NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_result_is_ok(app_param_got)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_report(app_local_result)") != NULL);
}

static void retains_before_a_shared_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Leaf {\n"
                                  "    int32 value;\n"
                                  "}\n"
                                  "function peek(clone shared heap Leaf leaf): clone int32 {\n"
                                  "    return leaf.value;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    shared heap Leaf leaf;\n"
                                  "    return peek(leaf);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "(zlang_shared_retain(app_local_leaf), app_fn_peek(app_local_leaf))") !=
                    NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_fn_peek(app_struct_leaf_t app_param") == NULL);
}

/* The declaration owns the handle, so the by-value variant is never emitted. */
static void
emits_one_body_for_a_parameter_that_states_ownership(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Leaf {\n"
                                  "    int32 value;\n"
                                  "}\n"
                                  "function take(clone unique heap Leaf leaf): clone int32 {\n"
                                  "    return leaf.value;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap Leaf leaf;\n"
                                  "    return take(move leaf);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The declaration owns the handle, so the by-value variant is never emitted. */
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_fn_take(app_struct_leaf_t app_param") == NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "int32_t app_fn_take(app_struct_leaf_t *") != NULL);
    /* Prototype, definition and the one call site, under the declared name. */
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_, "app_fn_take(") == 3U);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_take_m1") == NULL);
}

static void nulls_a_moved_argument_before_the_release(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function consume(clone int32 value): clone int32 {\n"
                                  "    return value + 1;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap int32 owned = 7;\n"
                                  "    return consume(move owned);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    const char *_null_k = strstr(_session.output_, "app_local_owned = (void *)0;");
    const char *_release_k = strstr(_session.output_, "zlang_heap_release(app_local_owned)");
    ZLANG_CHECK(context, _null_k != NULL && _release_k != NULL && _null_k < _release_k);
}

static void emits_one_body_per_declared_shape(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function stamp(clone array[2][3] int32 source): clone array[2][3] int32 {\n"
        "    stack array[2][3] int32 result;\n"
        "    return result;\n"
        "}\n"
        "function mark(clone array[4] int32 source): clone int32 {\n"
        "    return source[0];\n"
        "}\n"
        "stack array[2][3] int32 grid;\n"
        "stack array[2][3] int32 copied = stamp(grid);\n"
        "stack array[4] int32 line;\n"
        "stack int32 head = mark(line);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* Each declaration has exactly one body, and its name carries no shape suffix. */
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_gen_array_i32_2_3_t app_fn_stamp(zlang_gen_array_i32_2_3_t ") !=
                    NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_stamp_2_3_i32") == NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "int32_t app_fn_mark(zlang_gen_array_i32_4_t ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_mark_4_i32") == NULL);
}

static void emits_three_dimensional_arrays(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "stack array[2][2][2] int32 cube = {{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}};\n"
        "stack int32 sum = 0;\n"
        "foreach (i, j, k in cube) {\n"
        "    sum += cube[i][j][k];\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_offset_3") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_i") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_j") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_k") != NULL);
}

static void emits_four_dimensional_arrays(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack array[2][2][2][2] int32 hyper = {\n"
                                  "    {{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}},\n"
                                  "    {{{9, 10}, {11, 12}}, {{13, 14}, {15, 16}}}\n"
                                  "};\n"
                                  "stack int32 sum = 0;\n"
                                  "foreach (a, b, c, d in hyper) {\n"
                                  "    sum += hyper[a][b][c][d];\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_offset_4") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_a") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_b") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_c") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t app_local_d") != NULL);
}

static void rejects_reserved_identifiers(zlang_test_context_t *const context) {
    static const char *const sources_k[] = {"stack int32 zlang_value = 1;",
                                            "stack int32 zlang_gen_value = 1;",
                                            "stack int32 ZLANG_VALUE = 1;"};
    for (size_t _index = 0U; _index < sizeof(sources_k) / sizeof(sources_k[0]); ++_index) {
        zlang_spec_session_t _session;
        ZLANG_CHECK(context, !zlang_spec_transpile(&_session, sources_k[_index]));
        ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                        ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
        ZLANG_CHECK(context, _session.output_[0] == '\0');
    }
}

static void covers_every_annex_a_production(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_CONFORMANCE_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_INTEGER_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_UNSIGNED_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_BOOLEAN_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_STRING_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_BLOCK_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_IF_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_WHILE_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_FOREACH_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_REPEAT_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_FUNCTION_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_RETURN_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_ASSIGNMENT_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_EQUAL_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_CONFORMANCE_IDENTIFIER_EXPECTED) != NULL);
}

static void reports_syntax_diagnostics_with_source_locations(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack int32 var 10;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNEXPECTED_TOKEN));

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "write(\"oops);"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNTERMINATED_STRING));

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack int32 var = @;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_INVALID_CHARACTER));

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "break;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void
reports_type_and_resource_diagnostics_with_source_locations(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context,
                !zlang_spec_transpile(&_session, "stack int32 var = 99999999999999999999;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_LITERAL_OUT_OF_RANGE));

    ZLANG_CHECK(context,
                !zlang_spec_transpile(&_session, "stack int32 var = 10; stack int32 var = 20;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION));

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack int32 var = missing;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER));

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack int32 var = \"text\";"));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack array int32 values;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE));
}

static void emits_append_and_checked_index(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_APPEND_INDEX_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_APPEND_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_INDEX_EXPECTED) != NULL);
}

static void emits_an_inferred_array_initializer(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_INFERRED_INITIALIZER_SOURCE));
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_INFERRED_INITIALIZER_EXPECTED) != NULL);
}

static void emits_a_partial_explicit_array_initializer(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_PARTIAL_INITIALIZER_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_PARTIAL_INITIALIZER_EXPECTED) != NULL);
    zlang_spec_expect_warning(context, &_session, ZLANG_DIAGNOSTIC_UNUSED_CAPACITY, 1U, 1U);
}

static void emits_index_assignment_with_a_checked_store(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_INDEX_ASSIGNMENT_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_INDEX_ASSIGNMENT_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_INDEX_ASSIGNMENT_TRAP) != NULL);
}

static void folds_literal_string_concatenation(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_LITERAL_CONCAT_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LITERAL_CONCAT_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_concat") == NULL);
}

static void emits_bounded_variable_string_concatenation(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_VARIABLE_CONCAT_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_VARIABLE_CONCAT_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_LABEL_CAPACITY") != NULL);
}

static void emits_direct_function_calls(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_CALL_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CALL_EXPECTED) != NULL);
}

static void emits_ordering_and_inequality_operators(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_OPERATORS_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LESS_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "> 2") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "<= 4") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ">= 4") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_NOT_EQUAL_EXPECTED) != NULL);
}

static void renames_sibling_scope_declarations(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_SIBLING_SCOPES_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SIBLING_SCOPES_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_io_write_i32(app_local_item_0)") != NULL);
}

static void rejects_a_shadowed_declaration(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(
                             &_session, "stack int32 outer = 1; { stack int32 outer = 2; }"));
    ZLANG_CHECK(context, _session.diagnostics_.count_ == 1U);
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_SHADOWED_DECLARATION));
}

static void rejects_variable_concatenation_without_capacity(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "stack string prefix = \"a\";\nstack string label = prefix + \"b\";";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_STRING_CAPACITY_REQUIRED));
}

static void warns_about_unused_explicit_capacity(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_PARTIAL_INITIALIZER_SOURCE));
    zlang_spec_expect_warning(context, &_session, ZLANG_DIAGNOSTIC_UNUSED_CAPACITY, 1U, 1U);
}

static void rejects_an_initializer_longer_than_capacity(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context,
                !zlang_spec_transpile(&_session, "stack array[2] int32 values = {1, 2, 3};"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_INITIALIZER_TOO_LONG));
}

static void rejects_an_empty_inferred_array(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack array int32 values = {};"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE));
}

static void emits_else_if_chains(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_ELSE_IF_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_ELSE_IF_SECOND_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_ELSE_IF_THIRD_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_ELSE_IF_FINAL_EXPECTED) != NULL);
}

static void emits_logical_operators(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_LOGICAL_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LOGICAL_NOT_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LOGICAL_AND_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LOGICAL_OR_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LOGICAL_GROUP_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LOGICAL_COMPARISON_EXPECTED) != NULL);
}

static void rejects_non_boolean_logical_operands(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack boolean bad = !1;"));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void emits_break_and_continue(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_LOOP_JUMPS_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_BREAK_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONTINUE_EXPECTED) != NULL);
}

static void rejects_break_outside_loop(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "break;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void rejects_continue_outside_loop(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "continue;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void rejects_non_boolean_if_condition(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "if (1) { }"));
    zlang_spec_expect_diagnostic(context, &_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, 1U, 5U);
}

static void rejects_non_unsigned_repeat_count(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "repeat (2) { }"));
    zlang_spec_expect_diagnostic(context, &_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, 1U, 9U);
}

static void validates_return_types(zlang_test_context_t *const context) {
    zlang_spec_session_t _valid;
    zlang_spec_session_t _invalid;

    ZLANG_CHECK(context,
                zlang_spec_transpile(&_valid, "function pick(): clone int32 { return 1; }"));
    ZLANG_CHECK(context,
                !zlang_spec_transpile(&_invalid, "function pick(): clone int32 { return; }"));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_invalid.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void rejects_return_outside_function(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "return 1;"));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void accepts_self_concatenation_with_explicit_capacity(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_SELF_CONCAT_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SELF_CONCAT_EXPECTED) != NULL);
}

static void does_not_duplicate_nested_statements(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_NESTED_NO_DUPLICATES_SOURCE));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_, "\"once\"") == 1U);
}

static void emits_arithmetic_operators(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_ARITHMETIC_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SUB_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_MUL_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_DIV_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_MOD_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_NEGATIVE_EXPECTED) != NULL);
}

static void emits_compound_assignments(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_COMPOUND_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_COMPOUND_ADD_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_COMPOUND_MOD_EXPECTED) != NULL);
}

static void emits_length_builtin(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_LENGTH_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_LENGTH_EXPECTED) != NULL);
}

static void emits_scalar_write(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_SCALAR_PRINT_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_PRINT_I32_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_PRINT_U32_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_PRINT_BOOL_EXPECTED) != NULL);
}

static void emits_string_array_operations(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_STRING_SEQUENCE_SOURCE));
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_STRING_SEQUENCE_TYPE_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_STRING_SEQUENCE_APPEND_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_STRING_SEQUENCE_STORAGE_EXPECTED) != NULL);
}

static void rejects_legacy_array_syntax(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, ZLANG_SPEC_LEGACY_SEQUENCE_SOURCE));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void emits_native_for_loops(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_FOR_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FOR_EXPECTED) != NULL);
}

static void emits_nested_loops(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_NESTED_LOOPS_SOURCE));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_, "for (") == 4U);
}

static void emits_indexed_foreach(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_INDEXED_FOREACH_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_INDEXED_FOREACH_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_io_write_u32(app_local_index)") != NULL);
}

static void emits_const_declarations(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_CONST_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_CONST_EXPECTED) != NULL);
}

static void rejects_assignment_to_const(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, ZLANG_SPEC_CONST_ASSIGN_SOURCE));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void emits_string_index_read(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_STRING_INDEX_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_STRING_INDEX_EXPECTED) != NULL);
}

static void uses_readable_emitted_layout(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_READABLE_LAYOUT_SOURCE));
    const char *const _type_position_k =
        strstr(_session.output_, "typedef struct zlang_gen_array_i32_3_t");
    const char *const _main_position_k = strstr(_session.output_, "int main(void)");
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_VALUES_CAPACITY 3U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t app_local_base = 2;") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_gen_array_i32_3_t app_local_values") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_literal_0") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_array_get_i32") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_ZERO 0U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_ONE 1U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_TWO 2U") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_LITERAL_0_LENGTH") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_VALUES_LENGTH") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(void)app_local_values") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(void)app_local_label") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(void)app_local_total") == NULL);
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_, "\n\n    ") > 0U);
    ZLANG_CHECK(context, _type_position_k != NULL && _main_position_k != NULL &&
                             _type_position_k < _main_position_k);
}

static void emits_unique_array_types_for_sibling_scopes(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_SIBLING_SEQUENCE_TYPES_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SIBLING_CAPACITY_FIRST) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SIBLING_CAPACITY_SECOND) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_SIBLING_TYPE_SECOND) != NULL);
}

static void deduplicates_string_literals(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_LITERAL_DEDUPE_SOURCE));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(
                             _session.output_, "static const char zlang_gen_literal_") == 1U);
}

static void emits_structs_and_enums(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_RECORD_ENUM_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_RECORD_TYPE_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_ENUM_TYPE_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_ENUM_VALUE_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FIELD_ASSIGN_EXPECTED) != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, ZLANG_SPEC_SEQUENCE_FIELD_ASSIGN_EXPECTED) != NULL);
}

static void emits_function_prototypes(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_FORWARD_CALL_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_FORWARD_PROTOTYPE_EXPECTED) != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "/* generated function prototypes */") != NULL);
}

static void emits_io_read_calls(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { read, read_line } from \"@std/io\";\n"
                                  "stack string[16] line;\n"
                                  "stack result_type<int32, status_code> a = read_line(line);\n"
                                  "stack result_type<int32, status_code> b = read(line);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_read_line(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_read(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_result_i32_status_t") != NULL);
}

static void rejects_read_without_bounded_string(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { read } from \"@std/io\";\n"
                                  "stack string text = \"x\";\n"
                                  "stack result_type<int32, status_code> n = read(text);";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static bool zlang_spec_transpile_tto(zlang_spec_session_t *session, const char *source) {
    if (!zlang_spec_transpile(session, source)) {
        return false;
    }
    zlang_optimizer_context_t _optimizer;
    zlang_optimizer_context_init(&_optimizer);
    if (!zlang_optimize_program(&session->result_.program_, &_optimizer)) {
        return false;
    }
    session->output_[0] = '\0';
    memset(&session->emitter_, 0, sizeof(session->emitter_));
    zlang_emitter_init(&session->emitter_, session->output_, sizeof(session->output_),
                       &session->diagnostics_, &session->plan_);
    zlang_emitter_set_lifetime(&session->emitter_, &session->lifetime_);
    const bool _emitted_k = zlang_emit_program(&session->result_.program_, &session->emitter_);
    zlang_emitter_destroy(&session->emitter_);
    return _emitted_k;
}

static void folds_proven_loop_indices(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { write } from \"@std/io\";\n"
                                  "stack array[10] int32 values;\n"
                                  "for (stack int32 index = 2; index < 10; index += 1) {\n"
                                  "    values[index] = values[index - 1] + values[index - 2];\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile_tto(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_trap(ZLANG_TRAP_BOUNDS)") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_array_get_i32") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ".data_[(uint32_t)app_local_index]") != NULL);
}

static void materializes_proven_nested_reads(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { write } from \"@std/io\";\n"
                                  "stack array[10] int32 values;\n"
                                  "for (stack int32 index = 2; index < 10; index += 1) {\n"
                                  "    values[index] = values[index - 1] + values[index - 2];\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile_tto(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "int32_t zlang_gen_read_") == 2U);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_add_i32(zlang_gen_read_") != NULL);
}

static void keeps_unproven_bounds_traps(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { write } from \"@std/io\";\n"
                                  "stack array[4] int32 values;\n"
                                  "stack int32 limit = 6;\n"
                                  "for (stack int32 index = 0; index < limit; index += 1) {\n"
                                  "    values[index] = 1;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile_tto(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_trap(ZLANG_TRAP_BOUNDS)") != NULL);
}

static void emits_struct_constructor_and_methods(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Counter {\n"
        "    stack int32 value;\n"
        "    constructor(clone int32 initial) { value = initial; }\n"
        "    function increment(): clone int32 { value += 1; return value; }\n"
        "}\n"
        "stack Counter counter = Counter(1);\n"
        "stack int32 result = counter.increment();";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_counter_construct") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_counter_increment") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "self->value_") != NULL);
}

static void emits_static_struct_method(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Counter {\n"
        "    stack int32 value;\n"
        "    constructor(clone int32 initial) { value = initial; }\n"
        "    static function zero(): clone Counter { return Counter(0); }\n"
        "}\n"
        "stack Counter counter = Counter.zero();";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_counter_zero(void)") != NULL);
}

static void rejects_method_field_name_conflict(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Counter {\n"
                                  "    stack int32 value;\n"
                                  "    function value(): clone int32 { return 1; }\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_find_diagnostic(
                             &_session, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION) != NULL);
}

static void rejects_print_keyword(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "print(\"x\");"));
    ZLANG_CHECK(context, zlang_spec_find_diagnostic(&_session,
                                                    ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER) != NULL);
}

static void rejects_mixed_numeric_addition(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack int32 value = 1 + 2U;"));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void rejects_mixed_numeric_comparison(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack boolean value = 1.5 == 1;"));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void compares_strings_by_content(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, "stack boolean value = \"a\" == \"a\";"));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_equal(") != NULL);
}

static void rejects_string_ordering(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, "stack boolean value = \"a\" < \"b\";"));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void emits_checked_unary_negation(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, "stack int32 counter = 3;\n"
                                                         "stack int32 value = -counter;"));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_neg_i32(app_local_counter)") != NULL);
}

static void emits_math_overloads(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { abs, clamp, min, max, sqrt } from \"@std/math\";\n"
                                  "stack result_type<int32, status_code> a = abs(3);\n"
                                  "stack result_type<double, status_code> b = sqrt(9.0);\n"
                                  "stack result_type<int32, status_code> c = clamp(7, 1, 5);\n"
                                  "stack result_type<int32, status_code> d = min(2, 3);\n"
                                  "stack result_type<int32, status_code> e = max(2, 3);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_math_abs_i32(3)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_math_sqrt_f64(9.0)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_math_clamp_i32(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_math_min_i32(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_math_max_i32(") != NULL);
}

static void emits_strings_api(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "import { compare, contains, starts_with } from \"@std/strings\";\n"
        "stack result_type<int32, status_code> a = compare(\"a\", \"b\");\n"
        "stack result_type<boolean, status_code> b = contains(\"abc\", \"b\");\n"
        "stack result_type<boolean, status_code> c = starts_with(\"abc\", \"a\");";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_strings_compare(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_strings_contains(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_strings_starts_with(") != NULL);
}

static void emits_wide_and_floating_primitives(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int64 big = 9000000000i64 + 1i64;\n"
                                  "stack uint64 wide = 18000000000000000000u64;\n"
                                  "stack float ratio = 1.5f * 2f;\n"
                                  "stack double exact = 2.5 + 1.25;\n"
                                  "write(big);\n"
                                  "write(wide);\n"
                                  "write(ratio);\n"
                                  "write(exact);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "int64_t app_local_big") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "uint64_t app_local_wide") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "float app_local_ratio") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "double app_local_exact") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_add_i64(9000000000LL, 1LL)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(1.5f * 2.0f)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_io_write_f32(app_local_ratio)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_io_write_f64(app_local_exact)") != NULL);
}

static void emits_explicit_numeric_conversions(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int32 truncated = to_int32(3.75);\n"
                                  "stack double widened = to_double(7);\n"
                                  "stack int64 signed_value = to_int64(9U);\n"
                                  "stack float narrowed = to_float(widened);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_to_i32_f64(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(double)7") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_to_i64_i64(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(float)app_local_widened") != NULL);
}

static void rejects_implicit_numeric_conversion(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int32 value = 2.5;";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void rejects_a_literal_index_past_a_declared_extent(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function bounds(): clone int32 {\n"
                                  "    stack array[2] int32 values;\n"
                                  "    values[9] = 1;\n"
                                  "    return values[0];\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    return bounds();\n"
                                  "}\n";

    /* The declared extent is known at compile time, so the literal is rejected there. */
    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE) != NULL);
}

static void rejects_float_modulo(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack float value = 2.5f % 1.5f;";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void emits_only_used_array_helpers(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_USED_HELPERS_SOURCE));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_get_2_i32") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ZLANG_SPEC_UNUSED_HELPER) == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_array_helpers_keep") == NULL);
}

static void reuses_repeated_index_reads(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, ZLANG_SPEC_CSE_SOURCE));
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_array_get_i32") == 1U);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_value_") != NULL);
}

static void emits_struct_inheritance_and_vtable(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Shape { stack int32 value; function area(): clone int32 { return value; } }\n"
        "struct Square : Shape { stack int32 side; }\n"
        "stack Square square;\n"
        "stack int32 result = square.value;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_struct_shape_t zlang_base_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_TYPE_SQUARE") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_vtable_shape") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_square.zlang_base_.value_") != NULL);
}

static void emits_dynamic_dispatch_call(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Shape { stack int32 value; function area(): clone int32 { return value; } }\n"
        "struct Square : Shape { stack int32 side; function area(): clone int32 { return side; } "
        "}\n"
        "function describe(reference Shape shape): clone int32 { return shape.area(); }\n"
        "stack Square square;\n"
        "stack int32 result = describe(square);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_slot_area_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_vtable_square_area") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, ")->zlang_vtable_->zlang_slot_area_") != NULL);
}

static void emits_trait_method_direct_call(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "interface Named { stack int32 value; function label(): clone int32; }\n"
        "trait NamedTrait requires Named {\n"
        "    function label(): clone int32 { return self.value; }\n"
        "}\n"
        "struct Counter implements Named { use NamedTrait; int32 value; }\n"
        "function main(): clone int32 {\n"
        "    stack Counter counter;\n"
        "    stack int32 result = counter.label();\n"
        "    return result;\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_counter_label") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_fn_counter_label(&app_local_counter)") != NULL);
}

static void rejects_downcast(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Shape { stack int32 value; }\n"
                                  "struct Square : Shape { stack int32 side; }\n"
                                  "stack Shape base;\n"
                                  "stack Square square = base;";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void rejects_override_signature_mismatch(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Shape { function area(): clone int32 { return 1; } }\n"
        "struct Square : Shape { function area(clone int32 scale): clone int32 { return scale; } }";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void rejects_trait_override_of_inherited_method(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "interface AreaContract { stack int32 value; function area(): clone int32; }\n"
        "struct Base { function area(): clone int32 { return 1; } }\n"
        "trait Area requires AreaContract {\n"
        "    function area(): clone int32 { return self.value; }\n"
        "}\n"
        "struct Derived : Base implements AreaContract { use Area; int32 value; }";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_find_diagnostic(
                             &_session, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION) != NULL);
}

static void rejects_conflicting_trait_methods(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "interface Labeled { stack int32 value; function label(): clone int32; }\n"
        "trait Left requires Labeled {\n"
        "    function label(): clone int32 { return self.value; }\n"
        "}\n"
        "trait Right requires Labeled {\n"
        "    function label(): clone int32 { return self.value + 1; }\n"
        "}\n"
        "struct Both implements Labeled { stack int32 value; use Left, Right; }";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_find_diagnostic(
                             &_session, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION) != NULL);
}

static void emits_unbounded_polymorphic_metadata(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct A0 {}\n"
                                  "struct B0 : A0 {}\n"
                                  "struct A1 {}\n"
                                  "struct B1 : A1 {}\n"
                                  "struct A2 {}\n"
                                  "struct B2 : A2 {}\n"
                                  "struct A3 {}\n"
                                  "struct B3 : A3 {}\n"
                                  "struct A4 {}\n"
                                  "struct B4 : A4 {}\n"
                                  "struct A5 {}\n"
                                  "struct B5 : A5 {}\n"
                                  "struct A6 {}\n"
                                  "struct B6 : A6 {}\n"
                                  "struct A7 {}\n"
                                  "struct B7 : A7 {}\n"
                                  "struct A8 {}\n"
                                  "struct B8 : A8 {}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_TYPE_B8 ") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "const zlang_vtable_a8_t zlang_vtable_b8") != NULL);
}

static void emits_generic_struct_specialization(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Pair<T, U> {\n"
                                  "    T first;\n"
                                  "    U second;\n"
                                  "}\n"
                                  "stack Pair<int32, boolean> pair;\n"
                                  "pair.first = 7;\n"
                                  "pair.second = true;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "typedef struct app_struct_pair_int32_boolean_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t first_;") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "bool second_;") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_pair.first_ = 7;") != NULL);
}

static void emits_generic_function_specialization(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function identity<T>(clone T value): clone T {\n"
                                  "    return value;\n"
                                  "}\n"
                                  "stack int32 result = identity<int32>(7);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t app_fn_identity_int32(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_identity_int32(7)") != NULL);
}

static void rejects_generic_argument_count_mismatch(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Pair<T, U> { T first; U second; }\n"
                                  "stack Pair<int32> pair;";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_find_diagnostic(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) != NULL);
}

static void rejects_duplicate_generic_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Pair<T, T> {\n"
                                  "    T first;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_find_diagnostic(
                             &_session, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION) != NULL);
}

static void emits_native_result_type(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack result_type<int32, status_code> result;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_STD_RESULT") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_result_i32_status_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "{ ZLANG_ZERO }") != NULL);
}

static void assigns_native_result_fields(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack result_type<int32, status_code> result;\n"
                                  "result.code = STATUS_SUCCESS;\n"
                                  "result.value = 9;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_,
                                "app_local_result.code_ = zlang_std_status_success_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_result.value_ = 9") != NULL);
}

static void emits_stream_string_write_result(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "import { write } from \"@std/io\";\n"
        "stack result_type<int32, status_code> response = write(STDOUT, \"hello\");";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_write_string_stream(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_stream_stdout()") != NULL);
}

static void emits_stream_write_result(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "import { write } from \"@std/io\";\n"
        "stack result_type<int32, status_code> response = write(STDERR, 7);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_write_i32_stream") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_stream_stderr()") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_result_i32_status_t") != NULL);
}

static void emits_stream_read_result(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "import { read } from \"@std/io\";\n"
        "stack string[16] line;\n"
        "stack result_type<int32, status_code> response = read(STDIN, line, 0U, 8U);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_read_stream") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_io_stream_stdin()") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "0U, 8U") != NULL);
}

static void emits_native_result_methods(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack result_type<int32, status_code> result;\n"
                                  "stack boolean ok = result.is_ok();\n"
                                  "stack int32 value = result.get();\n"
                                  "stack string message = result.message();";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_status_is_ok") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_result.value_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_result.what_") != NULL);
}

static void emits_native_result_time_method(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack result_type<int32, status_code> result;\n"
                                  "stack uint64 elapsed = result.time();";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_STD_RESULT_TIMING") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_result_i32_time(") != NULL);
}

static void emits_native_result_dump_method(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack result_type<int32, status_code> result;\n"
                                  "stack string dump = result.dump();";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "#define ZLANG_STD_RESULT_DUMP") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_result_i32_dump(") != NULL);
}

static void emits_jump_and_label(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "jump done;\n"
                                  "write(1);\n"
                                  "done:\n"
                                  "write(2);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "goto zlang_label_done;") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_label_done: ;") != NULL);
}

static void emits_switch_statement(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int32 value = 2;\n"
                                  "switch (value) {\n"
                                  "case 1:\n"
                                  "    write(1);\n"
                                  "case 2:\n"
                                  "    write(2);\n"
                                  "default:\n"
                                  "    write(0);\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "switch (app_local_value)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "case 1:") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "case 2:") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "default:") != NULL);
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_, "break;") >= 3U);
}

static void emits_match_expression(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int32 value = 2;\n"
                                  "stack int32 label = match (value) {\n"
                                  "    1 => 10,\n"
                                  "    default => 20\n"
                                  "};";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_value == 1 ? 10 : 20") != NULL);
}

static void emits_ternary_expression(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack boolean ok = true;\n"
                                  "stack int32 value = ok ? 1 : 2;";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_ok ? 1 : 2") != NULL);
}

static void emits_bitwise_operators(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "stack uint32 a = 12U;\n"
        "stack uint32 b = 3U;\n"
        "stack uint32 value = (a & b) | (a ^ b) | (~a) | (a << b) | (a >> b);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, " & ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, " | ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, " ^ ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "~") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, " << ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, " >> ") != NULL);
}

static void emits_do_while_statement(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int32 index = 0;\n"
                                  "do {\n"
                                  "    index += 1;\n"
                                  "} while (index < 3);";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "do {") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "} while (app_local_index < 3);") != NULL);
}

static void emits_range_foreach(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "foreach (index in 0U..3U) {\n"
                                  "    write(index);\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "for (uint32_t app_local_index = 0U; "
                                         "app_local_index < 3U; ++app_local_index)") != NULL);
}

static void emits_labeled_loop_jumps(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack int32 index = 0;\n"
                                  "outer:\n"
                                  "while (index < 3) {\n"
                                  "    index += 1;\n"
                                  "    continue outer;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_label_outer: ;") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_label_outer_continue: ;") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "goto zlang_label_outer_continue;") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_label_outer_break: ;") == NULL);
}

static void emits_interface_trait_and_struct(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "interface Named {\n"
                                  "    stack int32 value;\n"
                                  "    function label(): clone int32;\n"
                                  "}\n"
                                  "trait NamedTrait requires Named {\n"
                                  "    function label(): clone int32 { return self.value; }\n"
                                  "}\n"
                                  "struct Counter implements Named {\n"
                                  "    use NamedTrait;\n"
                                  "\n"
                                  "    stack int32 value;\n"
                                  "    constructor(clone int32 initial) { value = initial; }\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Counter counter = Counter(7);\n"
                                  "    return counter.label();\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "typedef struct app_struct_counter_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t app_fn_counter_label(") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_fn_counter_label(&app_local_counter)") != NULL);
}

static void emits_user_result_dump(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "interface Dumpable { function dump(): clone string; }\n"
        "struct Point implements Dumpable {\n"
        "    stack int32 x;\n"
        "    constructor(clone int32 initial) { x = initial; }\n"
        "    function dump(): clone string { if (x > 0) { return \"point\"; } return \"other\"; }\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack result_type<Point, status_code> value;\n"
        "    stack string text = value.dump();\n"
        "    return 0;\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "typedef struct app_result_point_status_t") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_result_point_status_dump(&app_local_value)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_point_dump(&result->value_)") != NULL);
}

static void emits_generic_struct_method(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Box<T> {\n"
                                  "    T value;\n"
                                  "    function get(): clone T { return value; }\n"
                                  "}\n"
                                  "stack Box<int32> box;\n"
                                  "box.value = 9;\n"
                                  "stack int32 value = box.get();";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_box_int32_get") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "return self->value_;") != NULL);
}

static void emits_compound_assignments_on_lvalues(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Counter {\n"
        "    stack int32 value;\n"
        "    constructor(clone int32 initial) { self.value = initial; self.value += 1; }\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack array[4] int32 values;\n"
        "    values[0] += 1;\n"
        "    stack Counter counter = Counter(1);\n"
        "    counter.value += 2;\n"
        "    return counter.value + values[0];\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "self.value_ = app_param_initial;") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "self.value_ = zlang_add_i32(self.value_, 1);") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "app_local_counter.value_ = zlang_add_i32(app_local_counter.value_, 2);") !=
                    NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_add_i32(zlang_array_get_i32(app_local_values.data_, 0, 4),") != NULL);
}

static void emits_self_method_calls(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "interface Named {\n"
        "    stack int32 value;\n"
        "    function label(): clone int32;\n"
        "}\n"
        "trait NamedTrait requires Named {\n"
        "    function read(): clone int32 { return self.value; }\n"
        "    function label(): clone int32 { return self.read(); }\n"
        "}\n"
        "struct Counter implements Named {\n"
        "    use NamedTrait;\n"
        "    stack int32 value;\n"
        "    constructor(clone int32 initial) { value = initial; }\n"
        "    function get(): clone int32 { return self.value; }\n"
        "    function twice(): clone int32 { return self.get() + self.get(); }\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack Counter counter = Counter(1);\n"
        "    return counter.twice() + counter.label();\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_add_i32(app_fn_counter_get((app_struct_counter_t *)self),") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "app_fn_counter_read((app_struct_counter_t *)self)") != NULL);
}

static void rejects_self_method_in_static_function(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Counter {\n"
                                  "    stack int32 value;\n"
                                  "    function get(): clone int32 { return value; }\n"
                                  "    static function bad(): clone int32 { return self.get(); }\n"
                                  "}\n"
                                  "stack Counter counter = Counter.zero();";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER));
}

static void emits_auto_declarations(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function query(): clone result_type<int32, status_code> {\n"
                                  "    stack result_type<int32, status_code> result;\n"
                                  "    return result;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack auto value = query();\n"
                                  "    stack result_type<auto, status_code> result = query();\n"
                                  "    stack int32 copy = result.get();\n"
                                  "    return copy;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_,
                                                      "zlang_std_result_i32_status_t") >= 3U);
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t app_local_copy") != NULL);
}

static void rejects_auto_without_initializer(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "stack auto value;";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    zlang_spec_expect_diagnostic(context, &_session, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, 1U,
                                 1U);
}

static void emits_generic_interface_constraints(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "interface Labeled {\n"
        "    stack int32 value;\n"
        "    function label(): clone int32;\n"
        "}\n"
        "struct Counter implements Labeled {\n"
        "    stack int32 value;\n"
        "    constructor(clone int32 initial) { value = initial; }\n"
        "    function label(): clone int32 { return value; }\n"
        "}\n"
        "function show<T implements { Labeled }>(clone T item): clone int32 {\n"
        "    return item.label();\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack Counter counter = Counter(7);\n"
        "    return show<Counter>(counter);\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_show_counter") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_counter_label(&app_param_item)") != NULL);
}

static void rejects_unsatisfied_generic_constraint(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "interface Named { stack int32 value; }\n"
        "struct Plain { stack int32 value; constructor(clone int32 initial) { value = initial; } "
        "}\n"
        "function read_value<T implements { Named }>(clone T item): clone int32 { return "
        "item.value; }\n"
        "function main(): clone int32 {\n"
        "    stack Plain plain = Plain(7);\n"
        "    return 0;\n"
        "}\n"
        "function bad(): clone int32 {\n"
        "    stack Plain plain = Plain(7);\n"
        "    return read_value<Plain>(plain);\n"
        "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_diagnostics(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) > 0U);
}

static void emits_view_access(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[8] int32 data;\n"
                                  "    stack view<int32> window = to_view(data, 1U, 4U);\n"
                                  "    window[0] = 9;\n"
                                  "    return window[0];\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_view_t app_local_window") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_view_make(app_local_data.data_, 8, 1U, 4U") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_array_get(app_local_window.data_") != NULL);
}

static void rejects_view_from_const_array(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    const stack array[8] int32 data;\n"
                                  "    stack view<int32> window = to_view(data, 1U, 4U);\n"
                                  "    return window[0];\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_diagnostics(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) > 0U);
}

static void emits_bridge_function_call(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function abs(clone int32 value): clone int32;\n"
                                  "function main(): clone int32 {\n"
                                  "    return abs(-7);\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "return abs(zlang_neg_i32(7));") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_abs") == NULL);
}

static void rejects_bridge_function_body(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function bad(clone int32 value): clone int32 from \"stdlib.h\";";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
}

static void emits_view_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function sum(clone view<int32> values): clone int32 {\n"
                                  "    return values[0];\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[4] int32 data;\n"
                                  "    stack view<int32> window = to_view(data, 0U, 4U);\n"
                                  "    return sum(window);\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_fn_sum(zlang_view_t app_param_values)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_array_get(app_param_values.data_, 0, app_param_values.length_") !=
                    NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "return app_fn_sum(app_local_window);") != NULL);
}

static void rejects_duplicate_switch_case(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack int32 value = 1;\n"
                                  "    switch (value) {\n"
                                  "        case 1: value = 2;\n"
                                  "        case 1: value = 3;\n"
                                  "        default: value = 4;\n"
                                  "    }\n"
                                  "    return value;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_diagnostics(&_session,
                                                      ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION) > 0U);
}

static void rejects_duplicate_match_pattern(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack int32 value = 1;\n"
                                  "    stack int32 label = match (value) {\n"
                                  "        1 => 10,\n"
                                  "        1 => 20,\n"
                                  "        default => 30\n"
                                  "    };\n"
                                  "    return label;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_diagnostics(&_session,
                                                      ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION) > 0U);
}

static void rejects_cross_function_jump(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function first(): clone int32 {\n"
                                  "    target:\n"
                                  "    return 1;\n"
                                  "}\n"
                                  "function second(): clone int32 {\n"
                                  "    jump target;\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_diagnostics(&_session,
                                                      ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT) > 0U);
}

static void emits_variant_destructuring(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "variant Shape = Circle(int32 radius)\n"
                                  "              | Rect(int32 width, int32 height);\n"
                                  "function area(clone Shape shape): clone int32 {\n"
                                  "    return match (shape) {\n"
                                  "        Circle(radius) => radius * radius,\n"
                                  "        Rect(width, height) => width * height,\n"
                                  "        default => 0\n"
                                  "    };\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Shape shape = Circle(7);\n"
                                  "    return area(shape);\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "typedef enum app_variant_shape_tag_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "APP_VARIANT_SHAPE_CIRCLE") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_variant_shape_circle(7)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_param_shape.value_.circle_.radius_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_param_shape.value_.rect_.width_") != NULL);
}

static void rejects_duplicate_variant_constructor(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "variant Shape = Circle(int32 radius) | Circle(int32 radius);";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_diagnostics(&_session,
                                                      ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION) > 0U);
}

static void emits_typed_array_signature(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function sum(clone array[4] int32 values): clone int32 {\n"
                                  "    return values[0];\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[4] int32 data;\n"
                                  "    return sum(data);\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The shape is in the signature, so the emitted name carries no shape suffix. */
    ZLANG_CHECK(context,
                strstr(_session.output_, "int32_t app_fn_sum(zlang_gen_array_i32_4_t ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_sum(app_local_data)") != NULL);
}

static void emits_typed_view_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function sum(clone view<int32> values): clone int32 {\n"
                                  "    return values[0];\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[4] int32 data;\n"
                                  "    stack view<int32> window = to_view(data, 0U, 4U);\n"
                                  "    return sum(window);\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_fn_sum(zlang_view_t app_param_values)") != NULL);
}

static void emits_explicit_result_categories(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function clone_value(): clone string {\n"
                                  "    stack string value = \"x\";\n"
                                  "    return value;\n"
                                  "}\n"
                                  "function borrow_value(): reference string {\n"
                                  "    static string value = \"x\";\n"
                                  "    return value;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_fn_clone_value(char *app_return_storage") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_borrow_value(void)") != NULL);
}

static void emits_move_return_expression(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function move_value(): string {\n"
                                  "    stack string value = \"x\";\n"
                                  "    return move value;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(
        context,
        strstr(_session.output_,
               "void app_fn_move_value(zlang_string_t *app_return, char *app_return_storage, "
               "uint32_t app_return_capacity)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_return)") != NULL);
}

static void rejects_move_in_clone_result(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function clone_value(): clone string {\n"
                                  "    stack string value = \"x\";\n"
                                  "    return move value;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT));
}

static void emits_identified_static_container(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function total(): clone int32 {\n"
                                  "    static(\"scratch\") int32 left = 3;\n"
                                  "    static(\"scratch\") int32 right = 4;\n"
                                  "    return left + right;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "typedef struct app_static_scratch_t") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "static app_static_scratch_t app_static_scratch") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_static_scratch.app_field_1") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_static_scratch.app_field_2") != NULL);
}

static void rejects_identified_static_type_conflict(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function total(): clone int32 {\n"
                                  "    static(\"scratch\") int32 left = 3;\n"
                                  "    static(\"scratch\") string right = \"x\";\n"
                                  "    return left;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_STATIC_CONTAINER_CONFLICT));
}

static void emits_const_view_access(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    const stack array[4] int32 data = {1, 2, 3, 4};\n"
                                  "    const stack view<int32> window = to_view(data, 0U, 4U);\n"
                                  "    return window[0];\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "const zlang_view_t app_local_window") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_view_make_const(") != NULL);
}

static void rejects_write_through_const_view(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[4] int32 data;\n"
                                  "    const stack view<int32> window = to_view(data, 0U, 4U);\n"
                                  "    window[0] = 9;\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void rejects_const_view_to_mutable_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function take(clone view<int32> values): clone int32 { return values[0]; }\n"
        "function main(): clone int32 {\n"
        "    const stack array[4] int32 data = {1, 2, 3, 4};\n"
        "    const stack view<int32> window = to_view(data, 0U, 4U);\n"
        "    return take(window);\n"
        "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void emits_thread_local_tls(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function total(): clone int32 {\n"
                                  "    thread_local int32 local = 1;\n"
                                  "    thread_local(\"state\") int32 named = 2;\n"
                                  "    return local + named;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "static ZLANG_THREAD_LOCAL int32_t") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "static ZLANG_THREAD_LOCAL app_static_state_t") != NULL);
}

static void emits_reference_abi(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function borrow(): reference int32 {\n"
                                  "    static int32 value = 7;\n"
                                  "    return value;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    static auto alias = borrow();\n"
                                  "    alias += 1;\n"
                                  "    return alias;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t *app_fn_borrow(void)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "static int32_t *app_local_alias") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_local_alias)") != NULL);
}

static void rejects_reference_to_stack(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function borrow(): reference int32 {\n"
                                  "    stack int32 value = 7;\n"
                                  "    return value;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH));
}

static void rejects_stack_local_move(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Box { int32 value; constructor(clone int32 initial) { value = initial; } }\n"
        "function take(): Box {\n"
        "    stack Box box = Box(7);\n"
        "    stack Box copy = move box;\n"
        "    return move copy;\n"
        "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE));
}
static void emits_deep_string_clone(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function copy(): clone string {\n"
                                  "    stack string[8] value = \"abc\";\n"
                                  "    return value;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack string[8] result = copy();\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "app_fn_copy(char *app_return_storage, uint32_t app_return_capacity)") !=
                    NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_clone(") != NULL);
}

static void rejects_stack_overflow(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[128] int32 values;\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_STACK_OVERFLOW));
}

static void warns_move_downgrade(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Box { int32 value; constructor(clone int32 initial) { value = initial; } }\n"
        "function take(): Box {\n"
        "    static Box saved = Box(7);\n"
        "    return move saved;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_diagnostics(&_session, ZLANG_DIAGNOSTIC_MOVE_DOWNGRADE) > 0U);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_return) = app_local_saved") != NULL);
}
static void rejects_view_escape(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[4] int32 data;\n"
                                  "    static view<int32> escaped = to_view(data, 0U, 4U);\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_VIEW_ESCAPE));
}

static void emits_view_result(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function window(): clone view<int32> {\n"
                                  "    static array[4] int32 data;\n"
                                  "    return to_view(data, 0U, 4U);\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack view<int32> result = window();\n"
                                  "    return result[0];\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_view_t app_fn_window(void)") != NULL);
}

static void rejects_view_result_from_stack(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function window(): clone view<int32> {\n"
                                  "    stack array[4] int32 data;\n"
                                  "    return to_view(data, 0U, 4U);\n"
                                  "}";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_VIEW_ESCAPE));
}

static void warns_shared_static_nesting(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function inner(): clone int32 {\n"
                                  "    static int32 cached = 1;\n"
                                  "    return cached;\n"
                                  "}\n"
                                  "function outer(): clone int32 {\n"
                                  "    static int32 local = 2;\n"
                                  "    return inner();\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_diagnostics(&_session,
                                                      ZLANG_DIAGNOSTIC_SHARED_STATIC_NESTING) > 0U);
}

static void emits_deep_struct_clone(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Note { string[8] text; constructor(clone string initial) { text = initial; } }\n"
        "function copy(): clone Note {\n"
        "    stack Note note = Note(\"abc\");\n"
        "    return note;\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack Note result = copy();\n"
        "    return 0;\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "char text_storage[9]") != NULL);
    ZLANG_CHECK(
        context,
        strstr(_session.output_,
               "self.text_ = zlang_string_clone(app_param_initial, self.text_storage, 8)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_rebind_app_struct_note_t(") != NULL);
}

static void emits_deep_string_array_clone(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function copy(): clone array[2] string {\n"
                                  "    stack array[2] string[8] names = {\"a\", \"b\"};\n"
                                  "    return names;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[2] string[8] result = copy();\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_,
                                "static void app_rebind_zlang_gen_array_string_2_s8_t") != NULL);
}

static void emits_destination_passing_move(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Box { int32 value; constructor(clone int32 initial) { value = initial; } }\n"
        "function make(): Box {\n"
        "    stack Box box = Box(7);\n"
        "    return move box;\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack Box result = make();\n"
        "    return 0;\n"
        "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "void app_fn_make(app_struct_box_t *app_return)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_return)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_make(&app_local_result)") != NULL);
}

static void emits_destination_passing_string_move(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function make(): string {\n"
                                  "    stack string[8] value = \"abc\";\n"
                                  "    return move value;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack string[8] result = make();\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(
        context,
        strstr(_session.output_,
               "(*app_return) = zlang_string_clone(zlang_gen_literal_0, app_return_storage, "
               "app_return_capacity)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_make(&app_local_result, ") != NULL);
}

static void emits_destination_passing_array_move(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function make(): array[2] int32 {\n"
                                  "    stack array[2] int32 values = {1, 2};\n"
                                  "    return move values;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[2] int32 result = make();\n"
                                  "    return 0;\n"
                                  "}";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_,
                                "void app_fn_make(zlang_gen_array_i32_2_t *app_return)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_return) = ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_make(&app_local_result)") != NULL);
}

static void emits_exhaustive_variant_match(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "variant Shape = Circle(int32 radius) | Rect(int32 w, int32 h);\n"
                                  "function area(clone Shape shape): clone int32 {\n"
                                  "    return match (shape) {\n"
                                  "        Circle(radius) => radius * radius,\n"
                                  "        Rect(w, h) => w * h\n"
                                  "    };\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "APP_VARIANT_SHAPE_CIRCLE") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(int32_t){ ZLANG_ZERO }") != NULL);
}

static void rejects_non_exhaustive_variant_match(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "variant Shape = Circle(int32 radius) | Rect(int32 w, int32 h);\n"
                                  "function area(clone Shape shape): clone int32 {\n"
                                  "    return match (shape) {\n"
                                  "        Circle(radius) => radius * radius\n"
                                  "    };\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_NON_EXHAUSTIVE_MATCH));
}

static void warns_default_hides_variant(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "variant Shape = Circle(int32 radius) | Rect(int32 w, int32 h);\n"
                                  "function area(clone Shape shape): clone int32 {\n"
                                  "    return match (shape) {\n"
                                  "        Circle(radius) => radius * radius,\n"
                                  "        default => 0\n"
                                  "    };\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_DEFAULT_HIDES_VARIANTS));
}

static void rejects_stack_local_string_move(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function f(): clone int32 {\n"
                                  "    stack string[8] a = \"abc\";\n"
                                  "    stack string[8] b = move a;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE));
}

static void rejects_stack_local_array_move(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function f(): clone int32 {\n"
                                  "    stack array[2] int32 a = {1, 2};\n"
                                  "    stack array[2] int32 b = move a;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE));
}

static void rejects_stack_local_move_chain(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Box { int32 value; constructor(clone int32 initial) { value = initial; } }\n"
        "function make(): Box {\n"
        "    stack Box a = Box(7);\n"
        "    stack Box b = move a;\n"
        "    return move b;\n"
        "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE));
}

static void keeps_value_return_move_for_stack(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Box { int32 value; constructor(clone int32 initial) { value = initial; } }\n"
        "function make(): Box {\n"
        "    stack Box box = Box(7);\n"
        "    return move box;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "void app_fn_make(app_struct_box_t *app_return)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "(*app_return) = app_fn_box_construct(7)") != NULL);
}

static void emits_heap_scalar_allocation_and_release(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function sum(): clone int32 {\n"
                                  "    unique heap int32 a = 7;\n"
                                  "    a = 9;\n"
                                  "    return a;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t *app_local_a") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_heap_allocate(sizeof(int32_t))") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_local_a) = 7") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_local_a) = 9") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_heap_release(app_local_a)") != NULL);
}

static void emits_heap_string_buffer(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function f(): clone int32 {\n"
                                  "    unique heap string[8] value = \"abc\";\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The characters are the payload: allocate the buffer, attach the view and free the buffer. */
    ZLANG_CHECK(context, strstr(_session.output_, "(char *)zlang_heap_allocate(") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_heap_release(zlang_gen_value_storage") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_string_concat(zlang_gen_value_storage") != NULL);
}

static void releases_heap_on_each_return(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function pick(clone boolean flag): clone int32 {\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    if (flag) {\n"
                                  "        return value;\n"
                                  "    }\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_,
                                                      "zlang_heap_release(app_local_value)") == 2U);
}

static void releases_heap_on_fallthrough(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function touch() {\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    value = 9;\n"
                                  "    return;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_heap_release(app_local_value)") != NULL);
}

static void transfers_heap_without_release_on_move_return(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function make(): int32 {\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    return move value;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_heap_release(app_local_value)") == NULL);
}

static void moves_heap_handle_between_locals(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function move_heap(): clone int32 {\n"
                                  "    unique heap int32 a = 7;\n"
                                  "    unique heap int32 b = move a;\n"
                                  "    b = 9;\n"
                                  "    return b;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_heap_allocate") == 1U);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_heap_release") == 1U);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_local_a) = 9") != NULL);
}

static void rejects_use_of_moved_heap_source(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function bad(): clone int32 {\n"
                                  "    unique heap int32 a = 7;\n"
                                  "    unique heap int32 b = move a;\n"
                                  "    return a;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER));
}

static void specializes_function_for_call_move(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function consume(clone int32 value) {\n"
                                  "    value = value + 1;\n"
                                  "    return;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap int32 x = 7;\n"
                                  "    consume(move x);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "void app_fn_consume(int32_t app_param_value)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "void app_fn_consume_m1(int32_t *app_param_value)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_consume_m1(app_local_x)") != NULL);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_heap_release") == 2U);
}

static void specializes_multiple_parameter_masks(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function consume3(clone int32 a, clone int32 b, clone int32 c) { return; }\n"
        "function main(): clone int32 {\n"
        "    unique heap int32 x = 1;\n"
        "    stack int32 y = 2;\n"
        "    unique heap int32 z = 3;\n"
        "    consume3(move x, y, z);\n"
        "    x = 9;\n"
        "    consume3(x, y, move z);\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "void app_fn_consume3_m1(int32_t *app_param_a, int32_t app_param_b, "
                       "int32_t app_param_c)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "void app_fn_consume3_m4(int32_t app_param_a, int32_t app_param_b, "
                                "int32_t *app_param_c)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_consume3_m1(app_local_x") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_consume3_m4(") != NULL);
}

static void returns_moved_handle_to_heap_destination(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function example(clone int32 name): int32 {\n"
                                  "    return move name;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap int32 my_value = 10;\n"
                                  "    unique heap int32 the_same = example(move my_value);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "void app_fn_example_m1_h(int32_t *app_param_name, "
                                         "int32_t **app_return)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "*app_return = app_param_name") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_example_m1_h(app_local_my_value, "
                                                  "&app_local_the_same)") != NULL);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_heap_release") == 2U);
}

static void moves_heap_handle_into_struct_field(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Node { unique heap int32 payload; }\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Node node;\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    node.payload = move value;\n"
                                  "    return node.payload;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t *payload_;") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_local_node.payload_ = app_local_value") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "(*app_local_node.payload_)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_heap_release(app_local_node.payload_)") != NULL);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_heap_release") == 2U);
}

static void emits_heap_array_block(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    unique heap array[4] string[12] myvar;\n"
                                  "    myvar[0] = \"abc\";\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_heap_allocate(sizeof(zlang_gen_array_string_4_s12_oh_t))") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "#define app_local_myvar") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_myvar.data_[zlang_gen_index") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_heap_release(zlang_gen_myvar_storage") != NULL);
}

static void releases_heap_only_after_declaration(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function pick(clone boolean flag): clone int32 {\n"
                                  "    if (flag) {\n"
                                  "        return 1;\n"
                                  "    }\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    return value;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_,
                                                      "zlang_heap_release(app_local_value)") == 1U);
    const char *const _early_k = strstr(_session.output_, "return 1;");
    const char *const _release_k = strstr(_session.output_, "zlang_heap_release(app_local_value)");
    ZLANG_CHECK(context, _early_k != NULL && _release_k != NULL && _early_k < _release_k);
}

static void rejects_double_move_argument(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function pair(clone int32 a, clone int32 b) { return; }\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap int32 x = 7;\n"
                                  "    pair(move x, move x);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE));
}

static void rejects_jump_reentering_heap_lifetime(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function loop(): clone int32 {\n"
                                  "start:\n"
                                  "    unique heap int32 x = 1;\n"
                                  "    jump start;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_HEAP_CONTROL_FLOW));
}

static void nulls_moved_source_for_path_safe_release(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function consume(clone int32 value) { return; }\n"
                                  "function maybe(clone boolean flag) {\n"
                                  "    unique heap int32 x = 1;\n"
                                  "    if (flag) {\n"
                                  "        consume(move x);\n"
                                  "        return;\n"
                                  "    }\n"
                                  "    return;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_x = (void *)0") != NULL);
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_,
                                                      "zlang_heap_release(app_local_x)") == 2U);
}

static void scopes_heap_release_to_declaring_branch(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function pick(clone boolean flag): clone int32 {\n"
                                  "    if (flag) {\n"
                                  "        unique heap int32 x = 1;\n"
                                  "        return x;\n"
                                  "    }\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_,
                                                      "zlang_heap_release(app_local_x)") == 1U);
}

static void warns_heap_to_stack_copy_downgrade(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    unique heap int32 source = 7;\n"
                                  "    stack int32 copy = source;\n"
                                  "    return copy;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_diagnostics(&_session, ZLANG_DIAGNOSTIC_MOVE_DOWNGRADE) > 0U);
}

static void emits_stack_array_with_owning_elements(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[4] unique heap int32 slots;\n"
                                  "    stack int32 x = 7;\n"
                                  "    slots[0] = move x;\n"
                                  "    return slots[0];\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t *data_[") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_heap_allocate(sizeof(int32_t))") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_heap_release(app_local_slots.data_") != NULL);
}

static void moves_heap_handle_into_owning_slot(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[4] unique heap int32 slots;\n"
                                  "    unique heap int32 x = 7;\n"
                                  "    slots[0] = move x;\n"
                                  "    return slots[0];\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "app_local_slots.data_[0] = app_local_x") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_local_x = (void *)0") != NULL);
}

static void rejects_move_into_non_owning_slot(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[4] int32 slots;\n"
                                  "    stack int32 x = 7;\n"
                                  "    slots[0] = move x;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE));
}

static void emits_owning_string_array_slots(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { write } from \"@std/io\";\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[4] unique heap string[8] names;\n"
                                  "    names[0] = \"abc\";\n"
                                  "    write(names[0]);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_t *data_[") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_heap_allocate") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_clone(") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_heap_release(app_local_names.data_[") != NULL);
}

static void emits_heap_array_with_owning_string_slots(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "import { write } from \"@std/io\";\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap array[4] unique heap string[8] names;\n"
                                  "    names[0] = \"abc\";\n"
                                  "    write(names[0]);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_t *data_[") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_heap_allocate(sizeof(zlang_gen_array_string_4_s8_eh_oh_t))") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_string_heap_allocate") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_heap_release(zlang_gen_names_storage") != NULL);
}

static void rejects_heap_elements_in_thread_local_array(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function bad(): clone int32 {\n"
                                  "    thread_local array[4] unique heap int32 slots;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_HEAP_CONTROL_FLOW));
}

static void emits_nested_owning_array_slots(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    stack array[2][3] unique heap int32 slots;\n"
                                  "    slots[1][2] = 7;\n"
                                  "    return slots[1][2];\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "data_[(1 * 3 + 2)]") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "data_[5]") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "for (uint32_t zlang_gen_heap_index_") != NULL);
}

static void emits_atomic_operations(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    static atomic_int32 counter;\n"
                                  "    counter.store(1, relaxed);\n"
                                  "    counter.exchange(2, seq_cst);\n"
                                  "    return counter.load(acquire);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_atomic_int32_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "atomic_store_explicit(") != NULL &&
                             strstr(_session.output_, "memory_order_relaxed") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "atomic_exchange_explicit(") != NULL &&
                             strstr(_session.output_, "memory_order_seq_cst") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "atomic_load_explicit(") != NULL &&
                             strstr(_session.output_, "memory_order_acquire") != NULL);
}

static void emits_synchronized_block(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    static mutex gate;\n"
                                  "    static int32 value = 0;\n"
                                  "    synchronized(gate) {\n"
                                  "        value = 1;\n"
                                  "    }\n"
                                  "    return value;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_mutex_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_mutex_lock(&app_local_gate)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_mutex_unlock(&app_local_gate)") != NULL);
}

static void rejects_mixed_thread_local_storage(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    thread_local static int32 value;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
}

static void emits_atomic_compare_exchange(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    static atomic_uint32 value;\n"
                                  "    stack uint32 expected = 0U;\n"
                                  "    if (value.compare_exchange(expected, 1U, acq_rel)) {\n"
                                  "        return 1;\n"
                                  "    }\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "atomic_compare_exchange_strong_explicit(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "memory_order_acq_rel") != NULL);
}

static void rejects_unquoted_from(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function abs(clone int32 value): clone int32 from @native/math;\n"
        "function main(): clone int32 {\n"
        "    return abs(-1);\n"
        "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
}

static void emits_shared_mutex_locks(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    static shared_mutex gate;\n"
                                  "    static atomic_int32 counter;\n"
                                  "    unique_lock(gate) {\n"
                                  "        counter.store(1, relaxed);\n"
                                  "    }\n"
                                  "    shared_lock(gate) {\n"
                                  "        counter.load(acquire);\n"
                                  "    }\n"
                                  "    return counter.load(acquire);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_shared_mutex_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_SHARED_MUTEX_INIT") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_shared_mutex_lock_unique(&app_local_gate)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_shared_mutex_unlock_unique(&app_local_gate)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_shared_mutex_lock_shared(&app_local_gate)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_shared_mutex_unlock_shared(&app_local_gate)") != NULL);
}

static void rejects_shared_lock_on_plain_mutex(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    static mutex gate;\n"
                                  "    shared_lock(gate) { }\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_spec_count_diagnostics(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) > 0U);
}

static void emits_spawn_and_join(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function work(clone int32 value) { return; }\n"
        "function main(): clone int32 {\n"
        "    stack int32 value = 7;\n"
        "    stack result_type<thread, status_code> worker_result = spawn work(value);\n"
        "    stack thread worker = worker_result.get();\n"
        "    join worker;\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_thread_t") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_gen_thread_ctx_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_thread_start(") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_concurrent_join(&app_local_worker)") != NULL);
}

static void rejects_unjoined_thread(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function work() { return; }\n"
        "function main(): clone int32 {\n"
        "    stack result_type<thread, status_code> worker_result = spawn work();\n"
        "    stack thread worker = worker_result.get();\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNJOINED_THREAD));
}

static void allows_moved_native_bridge_argument(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function native_take(clone int32 value): clone int32;\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    return native_take(move value);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, !zlang_diagnostics_contains(&_session.diagnostics_,
                                                     ZLANG_DIAGNOSTIC_INVALID_NATIVE_MOVE));
}

static void rejects_invalid_lock_order(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    static mutex first;\n"
                                  "    static mutex second;\n"
                                  "    synchronized(first) { synchronized(second) { } }\n"
                                  "    synchronized(second) { synchronized(first) { } }\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_INVALID_LOCK_ORDER));
}

static void rejects_spawned_function_static_storage(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function work() { static int32 cached; return; }\n"
        "function main(): clone int32 {\n"
        "    stack result_type<thread, status_code> worker_result = spawn work();\n"
        "    stack thread worker = worker_result.get();\n"
        "    join worker;\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_OWNERSHIP_ESCAPE));
}

/* A declared shape pins the element storage too, so an element-heap array cannot bind it. */
static void
rejects_an_element_heap_argument_for_a_plain_shape(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function fill(clone array[4] int32 values) { return; }\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[4] unique heap int32 owned_values;\n"
                                  "    fill(owned_values);\n"
                                  "    return 0;\n"
                                  "}\n";

    (void)zlang_spec_transpile(&_session, _source_k);
    ZLANG_CHECK(context,
                zlang_spec_count_diagnostics(&_session, ZLANG_DIAGNOSTIC_TYPE_MISMATCH) > 0U);
}

static void emits_executor_strand_and_timer(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function work(clone int32 value) { return; }\n"
        "function drive(reference executor e): clone int32 {\n"
        "    e.run();\n"
        "    return 0;\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack int32 value = 7;\n"
        "    stack result_type<executor, status_code> e_result = executor();\n"
        "    stack executor e = e_result.get();\n"
        "    stack result_type<strand, status_code> ordered_result = make_strand(e);\n"
        "    stack strand ordered = ordered_result.get();\n"
        "    post(e, work, value);\n"
        "    post(ordered, work, value);\n"
        "    after(e, 10U, work, value);\n"
        "    stack result_type<thread, status_code> driver_result = spawn drive(e);\n"
        "    stack thread driver = driver_result.get();\n"
        "    join driver;\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_concurrent_executor()") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_concurrent_strand(app_local_e)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_concurrent_post(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_concurrent_timer(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_executor_run(app_param_e)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_concurrent_join(&app_local_driver)") != NULL);
}

static void rejects_unjoined_executor(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function work() { return; }\n"
        "function main(): clone int32 {\n"
        "    stack result_type<thread, status_code> worker_result = spawn work();\n"
        "    stack thread worker = worker_result.get();\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_UNJOINED_THREAD));
}

static void emits_shared_heap_control_block(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function make(): clone int32 {\n"
                                  "    shared heap int32 value = 7;\n"
                                  "    return value;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_allocate(sizeof(int32_t), NULL)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_shared_release(app_local_value)") != NULL);
}

static void accepts_recursive_function(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "recursive function countdown(clone uint32 value): clone uint32 {\n"
        "    if (value == 0U) { return 0U; }\n"
        "    return countdown(value - 1U);\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_countdown") != NULL);
}

static void rejects_shared_heap_self_reference(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Node { shared heap Node next; }\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_SHARED_CYCLE));
}

static void emits_shared_retain_for_copy(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    shared heap int32 first = 7;\n"
                                  "    shared heap int32 second = first;\n"
                                  "    return first + second;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_shared_retain(app_local_first)") != NULL);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_shared_release(") == 2U);
}

static void emits_heap_struct_aggregates_with_a_destructor(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Child {\n"
                                  "    int32 value;\n"
                                  "    constructor() { self.value = 0; }\n"
                                  "}\n"
                                  "struct Parent {\n"
                                  "    shared heap Child child;\n"
                                  "    constructor() { }\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    shared heap Child child = Child();\n"
                                  "    shared heap Parent parent = Parent();\n"
                                  "    parent.child = child;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* Forward declarations come before the definitions so a field can name a later struct. */
    ZLANG_CHECK(context, strstr(_session.output_, "typedef struct app_struct_parent_t "
                                                  "app_struct_parent_t;\n") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "static void app_destroy_parent(void *raw)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_shared_allocate(sizeof(app_struct_parent_t), app_destroy_parent)") !=
                    NULL);
}

static void emits_weak_upgrade_envelope(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "struct Node {\n"
        "    int32 value;\n"
        "    constructor() { self.value = 0; }\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    shared heap Node owner = Node();\n"
        "    weak heap Node borrowed = owner;\n"
        "    stack result_type<shared Node, status_code> maybe = borrowed.upgrade();\n"
        "    if (maybe.is_ok()) {\n"
        "        shared heap Node strong = maybe.get();\n"
        "        return strong.value;\n"
        "    }\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_shared_upgrade_result(app_local_borrowed)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_result_is_ok(app_local_maybe)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_retain_handle((void *)(app_struct_node_t *)"
                                         "app_local_maybe.value_)") != NULL);
    /* The envelope owns one strong reference and releases it on every exit. */
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_,
                                             "zlang_shared_release(app_local_maybe.value_)") >= 1U);
}

static void emits_weak_handle_retain_and_release(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    shared heap int32 owner = 7;\n"
                                  "    weak heap int32 borrowed = owner;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_weak_retain(app_local_owner)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_weak_release(app_local_borrowed)") != NULL);
}

static void
emits_one_body_for_a_parameter_that_states_its_shape(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function first(clone array[3] int32 values): clone int32 {\n"
                                  "    return values[0];\n"
                                  "}\n"
                                  "function scale(reference array[3] int32 values): clone int32 {\n"
                                  "    values[0] = 1;\n"
                                  "    return values[0];\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack array[3] int32 data;\n"
                                  "    return first(data) + scale(data);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The shape is part of the contract, so there is no per-call-site body and no name suffix. */
    ZLANG_CHECK(context,
                strstr(_session.output_, "int32_t app_fn_first(zlang_gen_array_i32_3_t ") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_first_3_i32") == NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "int32_t app_fn_scale(zlang_gen_array_i32_3_t *app_param_values)") != NULL);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "int32_t app_fn_first(") == 2U);
}

static void emits_a_stack_parameter_as_a_plain_value(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function total(clone stack int32 first,\n"
                                  "               clone const stack int32 second): clone int32 {\n"
                                  "    return first + second;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    return total(3, 4);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The qualifier is a contract, not a C storage class: the parameter stays a plain value. */
    ZLANG_CHECK(context, strstr(_session.output_, "int32_t app_param_first") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_total(3, 4)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "stack int32_t") == NULL);
}

static void emits_nested_aggregate_helpers(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Tree {\n"
                                  "    stack Node root;\n"
                                  "}\n"
                                  "struct Node {\n"
                                  "    shared heap Leaf leaf;\n"
                                  "}\n"
                                  "struct Leaf {\n"
                                  "    int32 value;\n"
                                  "    constructor(clone int32 value) {\n"
                                  "        self.value = value;\n"
                                  "    }\n"
                                  "}\n"
                                  "function build(): clone Tree {\n"
                                  "    stack Tree tree;\n"
                                  "    stack Node node;\n"
                                  "    node.leaf = Leaf(6);\n"
                                  "    tree.root = node;\n"
                                  "    return tree;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Tree tree = build();\n"
                                  "    return tree.root.leaf.value;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The outer helper retains through the inner one, so a copy keeps every reference accounted. */
    ZLANG_CHECK(context, strstr(_session.output_, "app_clone_node(&value->root_);") != NULL);
    /* A by-value field needs the complete type, so the inner struct is defined first. */
    const char *_node_k = strstr(_session.output_, "typedef struct app_struct_node_t {");
    const char *_tree_k = strstr(_session.output_, "typedef struct app_struct_tree_t {");
    ZLANG_CHECK(context, _node_k != NULL && _tree_k != NULL && _node_k < _tree_k);
    /* A nested handle field is read through the pointer, not through a value. */
    ZLANG_CHECK(context, strstr(_session.output_, ".root_.leaf_->value_") != NULL);
}

static void emits_helpers_only_when_a_site_needs_them(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Holder {\n"
                                  "    shared heap int32 value;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Holder holder;\n"
                                  "    holder.value = 3;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* Nothing copies or destroys through a destructor, so no helper is emitted at all. */
    ZLANG_CHECK(context, strstr(_session.output_, "app_clone_holder") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_destroy_holder") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "ZLANG_MAYBE_UNUSED static void") == NULL);
}

static void emits_heap_variant_blocks(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "variant Shape = Circle(int32 radius)\n"
                                  "              | Rect(int32 width, int32 height);\n"
                                  "function main(): clone int32 {\n"
                                  "    unique heap Shape first = Circle(2);\n"
                                  "    shared heap Shape owner = Circle(3);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* A variant payload is scalar or enum, so an owned block needs no destructor. */
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_heap_allocate(sizeof(app_variant_shape_t))") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_shared_allocate(sizeof(app_variant_shape_t), NULL)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "(*app_local_first) = app_variant_shape_circle(2)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_heap_release(app_local_first)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_shared_release(app_local_owner)") != NULL);
}

static void emits_heap_variant_match_dereference(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "variant Shape = Circle(int32 radius)\n"
                                  "              | Rect(int32 width, int32 height);\n"
                                  "function area(clone Shape shape): clone int32 {\n"
                                  "    return match (shape) {\n"
                                  "        Circle(radius) => radius,\n"
                                  "        Rect(width, height) => width + height\n"
                                  "    };\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    shared heap Shape shape = Circle(1);\n"
                                  "    return area(shape);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The selector is a handle, so the tag and the payload are read through the dereference. */
    ZLANG_CHECK(context, strstr(_session.output_, "((*app_param_shape).tag_") != NULL ||
                             strstr(_session.output_, "app_param_shape.tag_") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_area((*app_local_shape))") != NULL);
}

static void emits_variant_before_a_struct_that_holds_it(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Holder {\n"
                                  "    shared heap Shape shape;\n"
                                  "}\n"
                                  "variant Shape = Circle(int32 radius)\n"
                                  "              | Rect(int32 width, int32 height);\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Holder holder;\n"
                                  "    holder.shape = Circle(4);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* A field may name a variant declared later, so the variant type comes first. */
    const char *_variant_k = strstr(_session.output_, "typedef struct app_variant_shape_t {");
    const char *_struct_k = strstr(_session.output_, "typedef struct app_struct_holder_t {");
    ZLANG_CHECK(context, _variant_k != NULL && _struct_k != NULL && _variant_k < _struct_k);
    ZLANG_CHECK(context, strstr(_session.output_, "sizeof(app_variant_shape_t), NULL, ") != NULL);
}

static void emits_in_place_shared_field_construction(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Child {\n"
                                  "    int32 value;\n"
                                  "    constructor(clone int32 value) {\n"
                                  "        self.value = value;\n"
                                  "    }\n"
                                  "}\n"
                                  "struct Holder {\n"
                                  "    shared heap Child child;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Holder holder;\n"
                                  "    holder.child = Child(1);\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* The block is built and handed to the field in one call, so no temporary handle leaks. */
    ZLANG_CHECK(context,
                strstr(_session.output_,
                       "zlang_shared_assign_fresh((void **)&app_local_holder."
                       "child_, sizeof(app_struct_child_t), NULL, "
                       "&(app_struct_child_t[]){ app_fn_child_construct(1) }[0])") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_release(app_local_holder.child_)") != NULL);
}

static void emits_shared_and_weak_field_assignment(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Pair {\n"
                                  "    shared heap int32 strong;\n"
                                  "    weak heap int32 weak_link;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Pair pair;\n"
                                  "    shared heap int32 owner = 7;\n"
                                  "    pair.strong = owner;\n"
                                  "    pair.weak_link = owner;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_assign((void **)&app_local_pair.strong_, "
                                         "app_local_owner)") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_weak_assign((void **)&app_local_pair."
                                         "weak_link_, app_local_owner)") != NULL);
    /* Field owners are released with the helper that matches their ownership kind. */
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_shared_release(app_local_pair.strong_)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_,
                                "zlang_shared_weak_release(app_local_pair.weak_link_)") != NULL);
}

static void accepts_weak_shared_cycle_break(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Node { weak heap Node parent; }\n"
                                  "function main(): clone int32 {\n"
                                  "    stack Node node;\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                !zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_SHARED_CYCLE));
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_heap_release") == 0U);
}

static void accepts_weak_indirect_cycle_break(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct A { shared heap B b; }\n"
                                  "struct B { shared heap C c; }\n"
                                  "struct C { weak heap A a; }\n"
                                  "function main(): clone int32 {\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                !zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_SHARED_CYCLE));
}

static void rejects_weak_dangling_use(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    weak heap int32 observer;\n"
                                  "    {\n"
                                  "        shared heap int32 owner = 7;\n"
                                  "        observer = owner;\n"
                                  "    }\n"
                                  "    return observer;\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context,
                zlang_diagnostics_contains(&_session.diagnostics_, ZLANG_DIAGNOSTIC_WEAK_DANGLING));
}

static void marks_executor_and_strand_domains(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "import { executor, strand, make_strand, post } from \"@stdlib/concurrent\";\n"
        "function executor_task() { unique heap int32 value = 1; return; }\n"
        "function strand_task() { unique heap int32 item = 2; return; }\n"
        "function main(): clone int32 {\n"
        "    stack result_type<executor, status_code> e_result = executor();\n"
        "    stack executor engine = e_result.get();\n"
        "    stack result_type<strand, status_code> s_result = make_strand(engine);\n"
        "    stack strand ordered = s_result.get();\n"
        "    post(engine, executor_task);\n"
        "    post(ordered, strand_task);\n"
        "    return 0;\n"
        "}\n";
    char _json_k[8192];

    (void)zlang_spec_plan_lifetime(&_session, _source_k);
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, strstr(_json_k, "\"domain\": 3") != NULL);
    ZLANG_CHECK(context, strstr(_json_k, "\"domain\": 4") != NULL);
}

static void exports_common_release_point(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function pick(clone boolean flag): clone int32 {\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    if (flag) {\n"
                                  "        return 1;\n"
                                  "    }\n"
                                  "    return 2;\n"
                                  "}\n";
    char _json_k[8192];

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_json_k, "\"owner\": 0") == 1U);
    ZLANG_CHECK(context, strstr(_json_k, "\"line\": 3") != NULL);
}

/* An early release needs proof that nothing observes the owner afterwards. A call in the same scope
   can hand the handle to a callee, so the release stays at the exits instead. */
static void borrows_an_ownership_parameter(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "struct Leaf {\n"
                                  "    int32 value;\n"
                                  "}\n"
                                  "function peek(reference shared heap Leaf leaf): clone int32 {\n"
                                  "    return leaf.value;\n"
                                  "}\n"
                                  "function main(): clone int32 {\n"
                                  "    shared heap Leaf leaf;\n"
                                  "    return peek(leaf);\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    /* A borrow neither retains at the call site nor releases in the callee. */
    ZLANG_CHECK(context, strstr(_session.output_, "app_fn_peek(app_local_leaf)") != NULL);
    ZLANG_CHECK(context,
                zlang_spec_count_occurrences(_session.output_, "zlang_shared_release(") == 1U);
}

/* An early release needs proof that nothing observes the owner afterwards. A call in the same scope
   can hand the handle to a callee, so the release stays at the exits instead. */
static void
keeps_releases_at_the_exits_when_a_call_is_in_scope(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function consume(clone int32 value): clone int32 {\n"
                                  "    return value;\n"
                                  "}\n"
                                  "function work(clone boolean flag): clone int32 {\n"
                                  "    unique heap int32 early = 3;\n"
                                  "    stack int32 used = consume(early);\n"
                                  "    if (flag) {\n"
                                  "        return used + 1;\n"
                                  "    }\n"
                                  "    return used;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_session.output_,
                                                      "zlang_heap_release(app_local_early)") == 2U);
}

static void emits_work_guard(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function main(): clone int32 {\n"
        "    stack result_type<executor, status_code> e_result = executor();\n"
        "    stack executor e = e_result.get();\n"
        "    stack result_type<work_guard, status_code> guard_result = work_guard();\n"
        "    stack work_guard guard = guard_result.get();\n"
        "    guard.keep(e);\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_concurrent_work_guard()") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_work_guard_keep(&app_local_guard") != NULL);
}

static void rejects_unannotated_recursion(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function loop(clone uint32 value): clone uint32 {\n"
                                  "    return loop(value);\n"
                                  "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_RECURSIVE_REQUIRED));
}

static void exports_cfg_identity_in_lifetime_json(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    return value;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    char _json_k[4096];
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, strstr(_json_k, "\"block\": 2") != NULL);
    ZLANG_CHECK(context, strstr(_json_k, "\"value\": 1") != NULL);
    ZLANG_CHECK(context, strstr(_json_k, "postdominators") != NULL);
    ZLANG_CHECK(context, strstr(_json_k, "specializations") != NULL);
}

static void rejects_borrowed_owner_in_spawned_domain(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function consume(clone int32 value) { return; }\n"
        "function main(): clone int32 {\n"
        "    unique heap int32 value = 7;\n"
        "    stack result_type<thread, status_code> worker_result = spawn consume(value);\n"
        "    stack thread worker = worker_result.get();\n"
        "    join worker;\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, !zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, zlang_diagnostics_contains(&_session.diagnostics_,
                                                    ZLANG_DIAGNOSTIC_OWNERSHIP_ESCAPE));
}

static void exports_cfg_branch_releases(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function pick(clone boolean flag): clone int32 {\n"
                                  "    unique heap int32 value = 7;\n"
                                  "    if (flag) { return value; }\n"
                                  "    return value;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    char _json_k[4096];
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, strstr(_json_k, "\"exits\": 2") != NULL);
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_json_k, "\"block\":") == 2U);
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_json_k, "\"value\": 1") == 2U);
}

static void exports_cfg_scope_release(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function pick(clone boolean flag): clone int32 {\n"
                                  "    if (flag) {\n"
                                  "        unique heap int32 value = 7;\n"
                                  "        return value;\n"
                                  "    }\n"
                                  "    return 0;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    char _json_k[4096];
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, strstr(_json_k, "postdominators") != NULL);
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_json_k, "\"block\":") == 1U);
}

static void exports_distinct_specialization_keys(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function main(): clone int32 {\n"
                                  "    unique heap int32 scalar = 1;\n"
                                  "    stack array[4] unique heap int32 owned;\n"
                                  "    stack array[4] int32 plain;\n"
                                  "    return scalar;\n"
                                  "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    char _json_k[8192];
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_json_k, "\"key\":") >= 2U);
    ZLANG_CHECK(context, strstr(_json_k, "|4|1|0|0,0|1") != NULL);
    ZLANG_CHECK(context, strstr(_json_k, "|1|4|1|4,0|1") != NULL);
}

static void propagates_native_escape_through_call_chain(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k = "function native_take(clone int32 value): clone int32;\n"
                                  "function leaf(): clone int32 {\n"
                                  "    stack int32 value = 1;\n"
                                  "    return native_take(value);\n"
                                  "}\n"
                                  "function middle(): clone int32 { return leaf(); }\n"
                                  "function main(): clone int32 { return middle(); }\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    char _json_k[8192];
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_json_k, "\"native_escape\": 1") >= 3U);
}

static void propagates_borrowed_through_call_chain(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function leaf(reference int32 value) { return; }\n"
        "function middle(reference int32 value) { leaf(value); return; }\n"
        "function main(): clone int32 {\n"
        "    stack int32 value = 1;\n"
        "    middle(value);\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    char _json_k[8192];
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, zlang_spec_count_occurrences(_json_k, "\"borrowed\": 1") >= 1U &&
                             (strstr(_json_k, "\"borrowed\": 2") != NULL ||
                              strstr(_json_k, "\"borrowed\": 1") != NULL));
}

static void marks_spawned_owner_domain(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "function task(): clone int32 {\n"
        "    unique heap int32 value = 1;\n"
        "    return value;\n"
        "}\n"
        "function main(): clone int32 {\n"
        "    stack result_type<thread, status_code> worker_result = spawn task();\n"
        "    stack thread worker = worker_result.get();\n"
        "    join worker;\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    char _json_k[8192];
    ZLANG_CHECK(context, zlang_spec_lifetime_json(&_session, _json_k, sizeof(_json_k)));
    ZLANG_CHECK(context, strstr(_json_k, "\"domain\": 1") != NULL);
}

static void emits_stdlib_concurrent_api(zlang_test_context_t *const context) {
    zlang_spec_session_t _session;
    const char *const _source_k =
        "import { thread, executor, strand, post, spawn, join, after, work_guard } "
        "from \"@stdlib/concurrent\";\n"
        "function work(clone uint32 value) { return; }\n"
        "function stop(clone executor e): clone int32 { e.stop(); return 0; }\n"
        "function drive(clone executor e): clone int32 { e.run(); return 0; }\n"
        "function main(): clone int32 {\n"
        "    stack result_type<executor, status_code> e_result = executor();\n"
        "    stack executor e = e_result.get();\n"
        "    stack result_type<strand, status_code> ordered_result = strand(e);\n"
        "    stack strand ordered = ordered_result.get();\n"
        "    stack result_type<work_guard, status_code> guard_result = work_guard();\n"
        "    stack work_guard guard = guard_result.get();\n"
        "    guard.keep(e);\n"
        "    post(e, work, 1U);\n"
        "    post(ordered, work, 2U);\n"
        "    after(e, 5U, stop, e);\n"
        "    stack result_type<thread, status_code> driver_result = spawn(drive, e);\n"
        "    stack thread driver = driver_result.get();\n"
        "    join(driver);\n"
        "    return 0;\n"
        "}\n";

    ZLANG_CHECK(context, zlang_spec_transpile(&_session, _source_k));
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_concurrent_executor()") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_concurrent_strand(app_local_e)") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_shared_retain(app_local_first)") == NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_concurrent_post(") != NULL);
    ZLANG_CHECK(context, strstr(_session.output_, "zlang_std_concurrent_timer(") != NULL);
    ZLANG_CHECK(context,
                strstr(_session.output_, "zlang_std_concurrent_join(&app_local_driver)") != NULL);
}

#define ZLANG_TEST_CASE(name) {#name, name},
static const zlang_test_case_t cases_k[] = {
#include "test_cases.h"
};
#undef ZLANG_TEST_CASE

int main(const int argc, char **const argv) {
    return zlang_test_main(argc, argv, "zlang.spec", cases_k, sizeof(cases_k) / sizeof(cases_k[0]));
}
