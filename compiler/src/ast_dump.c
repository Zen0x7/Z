/** @file
 * @brief JSON dump of the parsed program.
 */

#include "zlang/compiler/ast_dump.h"

#include <string.h>

static const char *const statement_kinds_k[] = {"declaration",  "array_declaration",
                                                "expression",   "if",
                                                "while",        "foreach",
                                                "repeat",       "function",
                                                "import",       "return",
                                                "block",        "for",
                                                "struct",       "trait",
                                                "interface",    "enum",
                                                "break",        "continue",
                                                "label",        "jump",
                                                "switch",       "case",
                                                "default",      "do_while",
                                                "variant",      "variant_constructor",
                                                "synchronized", "unique_lock",
                                                "shared_lock",  "join"};

static const char *const expression_kinds_k[] = {"integer_literal",
                                                 "float_literal",
                                                 "boolean_literal",
                                                 "string_literal",
                                                 "identifier",
                                                 "add",
                                                 "equal",
                                                 "assignment",
                                                 "append_call",
                                                 "index",
                                                 "index_assignment",
                                                 "string_concat",
                                                 "call",
                                                 "index_tuple",
                                                 "array_get",
                                                 "array_set",
                                                 "less",
                                                 "greater",
                                                 "less_equal",
                                                 "greater_equal",
                                                 "not_equal",
                                                 "not",
                                                 "and",
                                                 "or",
                                                 "negative",
                                                 "sub",
                                                 "mul",
                                                 "div",
                                                 "mod",
                                                 "compound_assignment",
                                                 "length",
                                                 "enum_item",
                                                 "field",
                                                 "field_assignment",
                                                 "direct_index_assignment",
                                                 "conversion",
                                                 "construct",
                                                 "method_call",
                                                 "wildcard",
                                                 "match",
                                                 "ternary",
                                                 "bit_and",
                                                 "bit_or",
                                                 "bit_xor",
                                                 "bit_not",
                                                 "shift_left",
                                                 "shift_right",
                                                 "range",
                                                 "view",
                                                 "variant_construct",
                                                 "variant_pattern",
                                                 "spawn",
                                                 "executor",
                                                 "strand",
                                                 "timer",
                                                 "post",
                                                 "make_strand",
                                                 "work_guard",
                                                 "async_method"};

static const char *storage_kind_name(zlang_storage_kind_t kind) {
    switch (kind) {
    case zlang_storage_kind_stack_:
        return "stack";
    case zlang_storage_kind_static_:
        return "static";
    case zlang_storage_kind_identified_:
        return "static_named";
    case zlang_storage_kind_heap_:
        return "heap";
    case zlang_storage_kind_unspecified_:
    default:
        break;
    }
    return "none";
}

static const char *statement_kind_name(zlang_statement_kind_t kind) {
    const size_t _index_k = (size_t)kind;
    return _index_k < sizeof(statement_kinds_k) / sizeof(statement_kinds_k[0])
               ? statement_kinds_k[_index_k]
               : "unknown";
}

static const char *expression_kind_name(zlang_expression_kind_t kind) {
    const size_t _index_k = (size_t)kind;
    return _index_k < sizeof(expression_kinds_k) / sizeof(expression_kinds_k[0])
               ? expression_kinds_k[_index_k]
               : "unknown";
}

/* A string that has to sit inside a JSON string. Control characters and the two escapes are written
   as escapes; everything else is copied as it is, because source identifiers are ASCII in practice.
 */
static void write_json_string(FILE *stream, const char *text) {
    if (text == NULL) {
        return;
    }
    for (const unsigned char *_cursor_k = (const unsigned char *)text; *_cursor_k != '\0';
         ++_cursor_k) {
        const unsigned char _byte_k = *_cursor_k;
        if (_byte_k == '"' || _byte_k == '\\') {
            (void)fputc('\\', stream);
            (void)fputc((int)_byte_k, stream);
        } else if (_byte_k < 0x20U) {
            (void)fprintf(stream, "\\u%04x", (unsigned)_byte_k);
        } else {
            (void)fputc((int)_byte_k, stream);
        }
    }
}

static void write_key_string(FILE *stream, const char *key, const char *value, bool comma) {
    if (value == NULL) {
        return;
    }
    (void)fprintf(stream, "\"%s\":\"", key);
    write_json_string(stream, value);
    (void)fputs(comma ? "\"," : "\"", stream);
}

static void write_key_unsigned(FILE *stream, const char *key, unsigned long value, bool comma) {
    (void)fprintf(stream, "\"%s\":%lu%s", key, value, comma ? "," : "");
}

/* An absent expression is `ZLANG_NO_EXPRESSION`; JSON says `null` instead of a huge index. */
static void write_key_optional(FILE *stream, const char *key, size_t value, bool comma) {
    if (value == ZLANG_NO_EXPRESSION) {
        (void)fprintf(stream, "\"%s\":null%s", key, comma ? "," : "");
        return;
    }
    write_key_unsigned(stream, key, (unsigned long)value, comma);
}

static void write_extents(FILE *stream, const uint32_t *extents, uint32_t rank) {
    (void)fputs("\"extents\":[", stream);
    for (uint32_t _axis = 0U; _axis < rank; ++_axis) {
        (void)fprintf(stream, "%s%u", _axis > 0U ? "," : "", (unsigned)extents[_axis]);
    }
    (void)fputs("],", stream);
}

static void write_statement(FILE *stream, const zlang_ast_statement_t *statement, size_t index,
                            bool last) {
    (void)fprintf(stream, "{\"index\":%lu,\"kind\":\"%s\",", (unsigned long)index,
                  statement_kind_name(statement->kind_));
    write_key_unsigned(stream, "line", statement->line_, true);
    write_key_unsigned(stream, "column", statement->column_, true);
    write_key_string(stream, "name", statement->name_, true);
    write_key_string(stream, "type", statement->type_name_, true);
    write_key_string(stream, "storage", storage_kind_name(statement->storage_), true);
    write_key_optional(stream, "expression", statement->expression_, true);
    write_key_unsigned(stream, "body_start", statement->body_start_, true);
    write_key_unsigned(stream, "body_count", statement->body_count_, true);
    write_key_unsigned(stream, "parameter_start", statement->parameter_start_, true);
    write_key_unsigned(stream, "parameter_count", statement->parameter_count_, true);
    write_key_unsigned(stream, "initializer_start", statement->initializer_start_, true);
    write_key_unsigned(stream, "initializer_count", statement->initializer_count_, true);
    write_key_unsigned(stream, "rank", statement->rank_, true);
    write_extents(stream, statement->extents_, statement->rank_);
    write_key_unsigned(stream, "capacity", statement->capacity_, false);
    (void)fputs(last ? "}" : "},", stream);
}

static void write_expression(FILE *stream, const zlang_ast_expression_t *expression, size_t index,
                             bool last) {
    (void)fprintf(stream, "{\"index\":%lu,\"kind\":\"%s\",", (unsigned long)index,
                  expression_kind_name(expression->kind_));
    write_key_unsigned(stream, "line", expression->line_, true);
    write_key_unsigned(stream, "column", expression->column_, true);
    write_key_string(stream, "name", expression->name_, true);
    write_key_string(stream, "base", expression->base_name_, true);
    write_key_optional(stream, "left", expression->left_, true);
    write_key_optional(stream, "right", expression->right_, true);
    write_key_unsigned(stream, "argument_count", expression->argument_count_, true);
    const size_t _argument_limit_k = expression->argument_count_ < ZLANG_CALL_ARGUMENT_CAPACITY
                                         ? expression->argument_count_
                                         : ZLANG_CALL_ARGUMENT_CAPACITY;
    (void)fputs("\"arguments\":[", stream);
    for (size_t _argument = 0U; _argument < _argument_limit_k; ++_argument) {
        (void)fprintf(stream, "%s%lu", _argument > 0U ? "," : "",
                      (unsigned long)expression->argument_indices_[_argument]);
    }
    (void)fputs("],\"moves\":[", stream);
    for (size_t _argument = 0U; _argument < _argument_limit_k; ++_argument) {
        (void)fprintf(stream, "%s%s", _argument > 0U ? "," : "",
                      expression->argument_is_move_[_argument] ? "true" : "false");
    }
    (void)fputs(last ? "]}" : "]},", stream);
}

bool zlang_ast_dump_json(const zlang_program_t *program, FILE *stream) {
    if (program == NULL || stream == NULL) {
        return false;
    }
    (void)fputs("{\"language\":\"zlang\",\"statements\":[", stream);
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        write_statement(stream, &program->statements_[_index], _index,
                        _index + 1U == program->statement_count_);
    }
    (void)fputs("],\"expressions\":[", stream);
    for (size_t _index = 0U; _index < program->expression_count_; ++_index) {
        write_expression(stream, &program->expressions_[_index], _index,
                         _index + 1U == program->expression_count_);
    }
    (void)fputs("]}\n", stream);
    return ferror(stream) == 0;
}
