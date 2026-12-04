/** @file
 * @brief Recursive-descent parser for the Zlang grammar.
 */

#include "zlang/compiler/parser.h"
#include "zlang/compiler/generics.h"
#include "zlang/compiler/stdlib.h"

#include <stdio.h>
#include <string.h>

static const zlang_token_t *zlang_parser_current(const zlang_parser_t *parser) {
    return &parser->tokens_[parser->position_];
}

static void zlang_parser_advance(zlang_parser_t *parser) {
    if (zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
        ++parser->position_;
    }
}

static bool zlang_parser_expect(zlang_parser_t *parser, const zlang_token_kind_t kind,
                                const char *message);
static void zlang_parser_unsupported(zlang_parser_t *parser, const char *message);
static bool zlang_parser_is_declaration_type(const zlang_parser_t *parser,
                                             const zlang_token_t *token);

bool zlang_parser_record_generic_application(zlang_parser_t *parser, const char *name,
                                             const char *base_name, const char *const *arguments,
                                             size_t argument_count, uint32_t line, uint32_t column,
                                             bool is_function) {
    if (name == NULL || base_name == NULL || argument_count == 0U ||
        argument_count > ZLANG_GENERIC_PARAMETER_CAPACITY ||
        parser->generic_application_count_ >= ZLANG_MAX_GENERIC_APPLICATIONS) {
        return false;
    }
    for (size_t _index = 0U; _index < parser->generic_application_count_; ++_index) {
        const zlang_generic_application_t *const _entry_k = &parser->generic_applications_[_index];
        if (_entry_k->name_ != NULL && strcmp(_entry_k->name_, name) == 0) {
            return true;
        }
    }
    zlang_generic_application_t *const _entry_k =
        &parser->generic_applications_[parser->generic_application_count_++];
    memset(_entry_k, 0, sizeof(*_entry_k));
    _entry_k->name_ = name;
    _entry_k->base_name_ = base_name;
    _entry_k->argument_count_ = argument_count;
    _entry_k->line_ = line;
    _entry_k->column_ = column;
    _entry_k->is_function_ = is_function;
    for (size_t _index = 0U; _index < argument_count; ++_index) {
        _entry_k->arguments_[_index] = arguments[_index];
    }
    return true;
}

const zlang_generic_application_t *
zlang_parser_find_generic_application(const zlang_parser_t *parser, const char *name) {
    if (parser == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < parser->generic_application_count_; ++_index) {
        const zlang_generic_application_t *const _entry_k = &parser->generic_applications_[_index];
        if (_entry_k->name_ != NULL && strcmp(_entry_k->name_, name) == 0) {
            return _entry_k;
        }
    }
    return NULL;
}

static bool zlang_parser_store_generic_name(zlang_parser_t *parser, const char *base_name,
                                            const char *const *arguments, size_t argument_count,
                                            bool is_function, const char **output) {
    char _name_k[ZLANG_GENERIC_NAME_CAPACITY];
    if (!zlang_generic_build_name(base_name, arguments, argument_count, _name_k, sizeof(_name_k))) {
        zlang_parser_unsupported(parser, "generic type name is too long");
        return false;
    }
    char *const _stored_k = parser->lexer_.scratch_ + parser->lexer_.scratch_length_;
    const size_t _length_k = strlen(_name_k) + 1U;
    if (_length_k >= parser->lexer_.scratch_capacity_ - parser->lexer_.scratch_length_) {
        zlang_parser_unsupported(parser, "generic application capacity exceeded");
        return false;
    }
    memcpy(_stored_k, _name_k, _length_k);
    if (!zlang_parser_record_generic_application(
            parser, _stored_k, base_name, arguments, argument_count,
            zlang_parser_current(parser)->line_, zlang_parser_current(parser)->column_,
            is_function)) {
        zlang_parser_unsupported(parser, "generic application capacity exceeded");
        return false;
    }
    parser->lexer_.scratch_length_ += _length_k;
    *output = _stored_k;
    return true;
}

static bool zlang_parser_is_active_generic_parameter(const zlang_parser_t *parser,
                                                     const zlang_token_t *token) {
    if (token == NULL || token->kind_ != zlang_token_identifier_ || token->text_ == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < parser->active_generic_parameter_count_; ++_index) {
        if (strcmp(parser->active_generic_parameters_[_index], token->text_) == 0) {
            return true;
        }
    }
    return false;
}

static bool
zlang_parser_parse_generic_parameters(zlang_parser_t *parser, const char **parameters,
                                      size_t *parameter_count,
                                      const char *constraints[ZLANG_GENERIC_PARAMETER_CAPACITY][4],
                                      size_t constraint_counts[ZLANG_GENERIC_PARAMETER_CAPACITY]) {
    if (zlang_parser_current(parser)->kind_ != zlang_token_less_) {
        return true;
    }
    zlang_parser_advance(parser);
    for (;;) {
        const zlang_token_t *const _parameter_k = zlang_parser_current(parser);
        if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                 "expected a type parameter name")) {
            return false;
        }
        const size_t _index_k = *parameter_count;
        if (_index_k >= ZLANG_GENERIC_PARAMETER_CAPACITY) {
            zlang_parser_unsupported(parser, "generic parameter capacity exceeded");
            return false;
        }
        parameters[(*parameter_count)++] = _parameter_k->text_;
        if (zlang_parser_current(parser)->kind_ == zlang_token_implements_) {
            zlang_parser_advance(parser);
            if (!zlang_parser_expect(parser, zlang_token_left_brace_,
                                     "expected '{' after generic implements")) {
                return false;
            }
            for (;;) {
                const zlang_token_t *const _interface_k = zlang_parser_current(parser);
                if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                         "expected an interface name")) {
                    return false;
                }
                if (constraint_counts[_index_k] >= 4U) {
                    zlang_parser_unsupported(parser, "generic constraint capacity exceeded");
                    return false;
                }
                constraints[_index_k][constraint_counts[_index_k]++] = _interface_k->text_;
                if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
                    break;
                }
                zlang_parser_advance(parser);
            }
            if (!zlang_parser_expect(parser, zlang_token_right_brace_,
                                     "expected '}' after generic interfaces")) {
                return false;
            }
        }
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    return zlang_parser_expect(parser, zlang_token_greater_, "expected '>' after type parameters");
}

static bool zlang_parser_parse_generic_arguments(zlang_parser_t *parser, const char *base_name,
                                                 bool is_function, const char **type_name) {
    if (zlang_parser_current(parser)->kind_ != zlang_token_less_) {
        *type_name = base_name;
        return true;
    }
    zlang_parser_advance(parser);
    const char *_arguments_k[ZLANG_GENERIC_PARAMETER_CAPACITY];
    size_t _argument_count_k = 0U;
    for (;;) {
        if (_argument_count_k >= ZLANG_GENERIC_PARAMETER_CAPACITY) {
            zlang_parser_unsupported(parser, "generic argument capacity exceeded");
            return false;
        }
        const zlang_token_t *const _argument_k = zlang_parser_current(parser);
        if (_argument_k->kind_ == zlang_token_shared_) {
            /* A handle type argument: `result_type<shared Node, status_code>`. */
            zlang_parser_advance(parser);
            const zlang_token_t *const _element_k = zlang_parser_current(parser);
            if (_element_k->kind_ != zlang_token_identifier_) {
                zlang_parser_unsupported(parser, "expected a type after the shared qualifier");
                return false;
            }
            const size_t _remaining_k =
                parser->lexer_.scratch_capacity_ - parser->lexer_.scratch_length_;
            char *const _stored_k = parser->lexer_.scratch_ + parser->lexer_.scratch_length_;
            const int _written_k =
                snprintf(_stored_k, _remaining_k, "shared %s", _element_k->text_);
            if (_written_k < 0 || (size_t)_written_k >= _remaining_k) {
                zlang_parser_unsupported(parser, "generic argument is too long");
                return false;
            }
            parser->lexer_.scratch_length_ += (size_t)_written_k + 1U;
            _arguments_k[_argument_count_k++] = _stored_k;
            zlang_parser_advance(parser);
        } else {
            if (_argument_k->kind_ != zlang_token_identifier_ &&
                _argument_k->kind_ != zlang_token_auto_ &&
                !zlang_parser_is_declaration_type(parser, _argument_k) &&
                !zlang_parser_is_active_generic_parameter(parser, _argument_k)) {
                zlang_parser_unsupported(parser, "expected a type argument");
                return false;
            }
            _arguments_k[_argument_count_k++] = _argument_k->text_;
            zlang_parser_advance(parser);
        }
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    if (!zlang_parser_expect(parser, zlang_token_greater_, "expected '>' after type arguments")) {
        return false;
    }
    return zlang_parser_store_generic_name(parser, base_name, _arguments_k, _argument_count_k,
                                           is_function, type_name);
}

static bool zlang_parser_parse_type_reference(zlang_parser_t *parser, const char **type_name,
                                              bool is_function) {
    const zlang_token_t *const _base_k = zlang_parser_current(parser);
    if (!zlang_parser_is_declaration_type(parser, _base_k) &&
        !zlang_parser_is_active_generic_parameter(parser, _base_k)) {
        zlang_parser_unsupported(parser, "expected a declaration type");
        return false;
    }
    const char *const _base_name_k = _base_k->text_;
    zlang_parser_advance(parser);
    return zlang_parser_parse_generic_arguments(parser, _base_name_k, is_function, type_name);
}

static bool zlang_parse_call_arguments_with_moves(zlang_parser_t *parser, size_t *arguments,
                                                  bool *moves, size_t *count, size_t capacity);
static bool zlang_parse_call_arguments(zlang_parser_t *parser, size_t *arguments, size_t *count,
                                       size_t capacity);
static bool zlang_parse_expression(zlang_parser_t *parser, size_t *expression);

static bool zlang_parser_expect(zlang_parser_t *parser, const zlang_token_kind_t kind,
                                const char *message) {
    if (zlang_parser_current(parser)->kind_ == kind) {
        zlang_parser_advance(parser);
        return true;
    }
    (void)zlang_diagnostics_add(parser->diagnostics_, ZLANG_DIAGNOSTIC_UNEXPECTED_TOKEN,
                                zlang_parser_current(parser)->line_,
                                zlang_parser_current(parser)->column_, message);
    parser->failed_ = true;
    return false;
}

static void zlang_parser_unsupported(zlang_parser_t *parser, const char *message) {
    (void)zlang_diagnostics_add(parser->diagnostics_, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT,
                                zlang_parser_current(parser)->line_,
                                zlang_parser_current(parser)->column_, message);
    parser->failed_ = true;
}

static size_t zlang_parser_add_expression(zlang_parser_t *parser) {
    if (parser->expression_count_ >= parser->expression_capacity_) {
        zlang_parser_unsupported(parser, "expression capacity exceeded");
        return ZLANG_NO_EXPRESSION;
    }
    zlang_ast_expression_t *const _expression_k = &parser->expressions_[parser->expression_count_];
    memset(_expression_k, 0, sizeof(*_expression_k));
    _expression_k->left_ = ZLANG_NO_EXPRESSION;
    _expression_k->right_ = ZLANG_NO_EXPRESSION;
    _expression_k->line_ = zlang_parser_current(parser)->line_;
    _expression_k->column_ = zlang_parser_current(parser)->column_;
    return parser->expression_count_++;
}

static size_t zlang_parser_add_statement(zlang_parser_t *parser) {
    if (parser->statement_count_ >= parser->statement_capacity_) {
        zlang_parser_unsupported(parser, "statement capacity exceeded");
        return (size_t)-1;
    }
    zlang_ast_statement_t *const _statement_k = &parser->statements_[parser->statement_count_];
    memset(_statement_k, 0, sizeof(*_statement_k));
    _statement_k->expression_ = ZLANG_NO_EXPRESSION;
    _statement_k->initializer_statement_ = ZLANG_NO_STATEMENT;
    _statement_k->update_expression_ = ZLANG_NO_EXPRESSION;
    return parser->statement_count_++;
}

static bool zlang_token_is_type(const zlang_token_t *token) {
    return token != NULL &&
           (token->kind_ == zlang_token_integer_ || token->kind_ == zlang_token_unsigned_ ||
            token->kind_ == zlang_token_int64_ || token->kind_ == zlang_token_uint64_ ||
            token->kind_ == zlang_token_float_ || token->kind_ == zlang_token_double_ ||
            token->kind_ == zlang_token_boolean_ || token->kind_ == zlang_token_string_ ||
            token->kind_ == zlang_token_thread_ || token->kind_ == zlang_token_executor_ ||
            token->kind_ == zlang_token_strand_ || token->kind_ == zlang_token_work_guard_ ||
            token->kind_ == zlang_token_timer_ || token->kind_ == zlang_token_auto_);
}

static const char *zlang_conversion_target(const char *name) {
    if (name == NULL) {
        return NULL;
    }
    static const char *const targets_k[] = {"to_int32",  "to_uint32", "to_int64",
                                            "to_uint64", "to_float",  "to_double"};
    static const char *const types_k[] = {"int32", "uint32", "int64", "uint64", "float", "double"};
    for (size_t _index = 0U; _index < sizeof(targets_k) / sizeof(targets_k[0]); ++_index) {
        if (strcmp(name, targets_k[_index]) == 0) {
            return types_k[_index];
        }
    }
    return NULL;
}

static bool zlang_parser_parse_typed_array(zlang_parser_t *parser, const char **element_type);

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parser_parse_view_type(zlang_parser_t *parser, const char **type_name) {
    if (!zlang_parser_expect(parser, zlang_token_view_, "expected 'view'")) {
        return false;
    }
    if (zlang_parser_current(parser)->kind_ != zlang_token_less_) {
        zlang_parser_unsupported(parser, "view requires an element type: view<T>");
        return false;
    }
    zlang_parser_advance(parser);
    if (!zlang_parser_is_declaration_type(parser, zlang_parser_current(parser)) &&
        !zlang_parser_is_active_generic_parameter(parser, zlang_parser_current(parser)) &&
        zlang_parser_current(parser)->kind_ != zlang_token_array_) {
        zlang_parser_unsupported(parser, "view parameter requires an element type");
        return false;
    }
    const char *_element_type_k = NULL;
    if (zlang_parser_current(parser)->kind_ == zlang_token_array_) {
        if (!zlang_parser_parse_typed_array(parser, &_element_type_k)) {
            return false;
        }
    } else if (!zlang_parser_parse_type_reference(parser, &_element_type_k, false)) {
        return false;
    }
    if (zlang_parser_current(parser)->kind_ == zlang_token_greater_) {
        zlang_parser_advance(parser);
    }
    char _name_k[ZLANG_GENERIC_NAME_CAPACITY];
    if (!zlang_generic_build_name("view", &_element_type_k, 1U, _name_k, sizeof(_name_k))) {
        zlang_parser_unsupported(parser, "view type name is too long");
        return false;
    }
    const size_t _length_k = strlen(_name_k) + 1U;
    if (_length_k >= parser->lexer_.scratch_capacity_ - parser->lexer_.scratch_length_) {
        zlang_parser_unsupported(parser, "scratch buffer too small");
        return false;
    }
    char *const _stored_k = parser->lexer_.scratch_ + parser->lexer_.scratch_length_;
    memcpy(_stored_k, _name_k, _length_k);
    parser->lexer_.scratch_length_ += _length_k;
    *type_name = _stored_k;
    return true;
}

/* `[3]` or `[2][3]` after `array` states the shape of an array signature. */
/* `unique`, `shared` and `weak` map to the ownership kind they name. */
static zlang_ownership_kind_t zlang_parser_ownership_of(zlang_token_kind_t kind) {
    if (kind == zlang_token_unique_) {
        return zlang_ownership_unique_;
    }
    return kind == zlang_token_shared_ ? zlang_ownership_shared_ : zlang_ownership_weak_;
}

static bool zlang_parser_parse_array_extents(zlang_parser_t *parser, uint32_t extents[],
                                             uint32_t *rank) {
    *rank = 0U;
    while (zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_) {
        if (*rank >= ZLANG_ARRAY_MAX_RANK) {
            zlang_parser_unsupported(parser, "array rank exceeds the supported rank");
            return false;
        }
        zlang_parser_advance(parser);
        const zlang_token_t *const _extent_k = zlang_parser_current(parser);
        if (_extent_k->kind_ != zlang_token_integer_literal_ || _extent_k->integer_value_ <= 0) {
            zlang_parser_unsupported(parser, "array extent requires a positive literal");
            return false;
        }
        extents[(*rank)++] = (uint32_t)_extent_k->integer_value_;
        zlang_parser_advance(parser);
        if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                 "expected ']' after the array extent")) {
            return false;
        }
    }
    return true;
}

/* An array signature states its shape; `array<T>` alone would let the call sites pick it. */
static bool zlang_parser_reject_shape_generic_array(zlang_parser_t *parser) {
    if (zlang_parser_current(parser)->kind_ != zlang_token_less_) {
        return true;
    }
    zlang_parser_unsupported(parser, "an array signature states its shape: array[N] T");
    return false;
}

static bool zlang_parser_parse_result_type(zlang_parser_t *parser,
                                           zlang_ast_statement_t *statement) {
    zlang_result_category_t _category_k = zlang_result_category_value_;
    if (zlang_parser_current(parser)->kind_ == zlang_token_clone_) {
        _category_k = zlang_result_category_clone_;
        zlang_parser_advance(parser);
    } else if (zlang_parser_current(parser)->kind_ == zlang_token_reference_) {
        _category_k = zlang_result_category_reference_;
        zlang_parser_advance(parser);
    }
    statement->result_category_ = _category_k;
    if (zlang_parser_current(parser)->kind_ == zlang_token_array_) {
        /* An array return states its shape, `array[3] int32`. */
        zlang_parser_advance(parser);
        if (!zlang_parser_reject_shape_generic_array(parser)) {
            return false;
        }
        uint32_t _rank_k = 0U;
        uint32_t _extents_k[ZLANG_ARRAY_MAX_RANK] = {0};
        if (!zlang_parser_parse_array_extents(parser, _extents_k, &_rank_k)) {
            return false;
        }
        if (_rank_k == 0U) {
            zlang_parser_unsupported(parser, "an array signature states its shape: array[N] T");
            return false;
        }
        const char *_element_type_k = NULL;
        if (zlang_parser_current(parser)->kind_ == zlang_token_array_) {
            if (!zlang_parser_parse_typed_array(parser, &_element_type_k)) {
                return false;
            }
        } else if (!zlang_parser_parse_type_reference(parser, &_element_type_k, false)) {
            return false;
        }
        statement->type_name_ = _element_type_k;
        statement->is_array_return_ = true;
        statement->has_explicit_return_extents_ = true;
        statement->return_rank_ = _rank_k;
        for (uint32_t _axis = 0U; _axis < _rank_k; ++_axis) {
            statement->return_extents_[_axis] = _extents_k[_axis];
        }
        return true;
    }
    if (zlang_parser_current(parser)->kind_ == zlang_token_view_) {
        const char *_view_type_k = NULL;
        if (!zlang_parser_parse_view_type(parser, &_view_type_k)) {
            return false;
        }
        statement->type_name_ = _view_type_k;
        return true;
    }
    const char *_return_type_k = NULL;
    if (!zlang_parser_parse_type_reference(parser, &_return_type_k, false)) {
        return false;
    }
    statement->type_name_ = _return_type_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parser_parse_typed_array(zlang_parser_t *parser, const char **element_type) {
    if (!zlang_parser_expect(parser, zlang_token_array_, "expected 'array'")) {
        return false;
    }
    *element_type = NULL;
    if (zlang_parser_current(parser)->kind_ != zlang_token_less_) {
        zlang_parser_unsupported(parser, "array signatures require an element type: array<T>");
        return false;
    }
    zlang_parser_advance(parser);
    const char *_element_type_k = NULL;
    if (zlang_parser_current(parser)->kind_ == zlang_token_array_) {
        if (!zlang_parser_parse_typed_array(parser, &_element_type_k)) {
            return false;
        }
    } else if (zlang_parser_current(parser)->kind_ == zlang_token_view_) {
        if (!zlang_parser_parse_view_type(parser, &_element_type_k)) {
            return false;
        }
    } else if (!zlang_parser_parse_type_reference(parser, &_element_type_k, false)) {
        return false;
    }
    *element_type = _element_type_k;
    return zlang_parser_expect(parser, zlang_token_greater_,
                               "expected '>' after array element type");
}

static bool zlang_parser_is_user_type(const zlang_parser_t *parser, const zlang_token_t *token) {
    if (token == NULL || token->kind_ != zlang_token_identifier_ || token->text_ == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &parser->statements_[_index];
        if ((_statement_k->kind_ == zlang_statement_struct_ ||
             _statement_k->kind_ == zlang_statement_enum_ ||
             _statement_k->kind_ == zlang_statement_interface_ ||
             _statement_k->kind_ == zlang_statement_variant_) &&
            _statement_k->name_ != NULL && strcmp(_statement_k->name_, token->text_) == 0) {
            return true;
        }
    }
    return false;
}

static const zlang_ast_statement_t *zlang_parser_find_struct(const zlang_parser_t *parser,
                                                             const char *name) {
    if (parser == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &parser->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_struct_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *
zlang_parser_find_variant_constructor(const zlang_parser_t *parser, const char *name,
                                      const char **variant_name) {
    if (parser == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &parser->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_variant_constructor_ ||
            _statement_k->name_ == NULL || strcmp(_statement_k->name_, name) != 0) {
            continue;
        }
        if (variant_name != NULL) {
            *variant_name = _statement_k->owner_name_;
        }
        return _statement_k;
    }
    return NULL;
}

static bool zlang_parser_has_forward_type(const zlang_parser_t *parser, const char *name) {
    if (name == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index + 1U < parser->token_count_; ++_index) {
        const zlang_token_t *const _kind_k = &parser->tokens_[_index];
        const bool _declaration_k =
            _kind_k->kind_ == zlang_token_struct_ || _kind_k->kind_ == zlang_token_enum_ ||
            _kind_k->kind_ == zlang_token_interface_ || _kind_k->kind_ == zlang_token_variant_;
        if (!_declaration_k) {
            continue;
        }
        const zlang_token_t *const _name_k = &parser->tokens_[_index + 1U];
        if (_name_k->kind_ == zlang_token_identifier_ && _name_k->text_ != NULL &&
            strcmp(_name_k->text_, name) == 0) {
            return true;
        }
    }
    return false;
}

static bool zlang_parser_is_declaration_type(const zlang_parser_t *parser,
                                             const zlang_token_t *token) {
    return token != NULL &&
           (zlang_token_is_type(token) || token->kind_ == zlang_token_arguments_ ||
            token->kind_ == zlang_token_view_ || zlang_parser_is_user_type(parser, token) ||
            zlang_parser_has_forward_type(parser, token->text_) ||
            zlang_std_is_native_type(token->text_) ||
            zlang_std_is_native_generic_base(token->text_));
}

static bool zlang_parser_generic_application_ahead(const zlang_parser_t *parser) {
    size_t _position_k = parser->position_ + 1U;
    if (_position_k >= parser->token_count_ ||
        parser->tokens_[_position_k].kind_ != zlang_token_less_) {
        return false;
    }
    ++_position_k;
    size_t _arguments_k = 0U;
    while (_position_k < parser->token_count_) {
        const zlang_token_t *const _token_k = &parser->tokens_[_position_k];
        if (_token_k->kind_ == zlang_token_greater_) {
            return _arguments_k > 0U;
        }
        if (_token_k->kind_ != zlang_token_comma_ && _token_k->kind_ != zlang_token_identifier_ &&
            !zlang_parser_is_declaration_type(parser, _token_k) &&
            !zlang_parser_is_active_generic_parameter(parser, _token_k)) {
            return false;
        }
        if (_token_k->kind_ != zlang_token_comma_) {
            ++_arguments_k;
        }
        ++_position_k;
    }
    return false;
}

static bool zlang_parser_starts_label(const zlang_parser_t *parser) {
    return zlang_parser_current(parser)->kind_ == zlang_token_identifier_ &&
           parser->position_ + 1U < parser->token_count_ &&
           parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_colon_;
}

static bool zlang_parser_has_concurrent_import(const zlang_parser_t *parser, const char *name) {
    if (parser == NULL || name == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &parser->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_import_ && _statement_k->name_ != NULL &&
            _statement_k->type_name_ != NULL && strcmp(_statement_k->name_, name) == 0 &&
            strcmp(_statement_k->type_name_, "@stdlib/concurrent") == 0) {
            return true;
        }
    }
    return false;
}

static bool zlang_parser_concurrent_expression_kind(const zlang_parser_t *parser, const char *name,
                                                    zlang_expression_kind_t *kind) {
    if (!zlang_parser_has_concurrent_import(parser, name) || kind == NULL) {
        return false;
    }
    if (strcmp(name, "spawn") == 0) {
        *kind = zlang_expression_spawn_;
    } else if (strcmp(name, "post") == 0) {
        *kind = zlang_expression_post_;
    } else if (strcmp(name, "after") == 0 || strcmp(name, "timer") == 0) {
        *kind = zlang_expression_timer_;
    } else if (strcmp(name, "executor") == 0) {
        *kind = zlang_expression_executor_;
    } else if (strcmp(name, "strand") == 0 || strcmp(name, "make_strand") == 0) {
        *kind = zlang_expression_make_strand_;
    } else if (strcmp(name, "work_guard") == 0) {
        *kind = zlang_expression_work_guard_;
    } else {
        return false;
    }
    return true;
}

static zlang_expression_kind_t program_expression_kind(const zlang_parser_t *parser, size_t index) {
    if (parser == NULL || index >= parser->expression_count_) {
        return zlang_expression_wildcard_;
    }
    return parser->expressions_[index].kind_;
}

static bool zlang_parser_starts_declaration(const zlang_parser_t *parser) {
    const zlang_token_t *const _token_k = zlang_parser_current(parser);
    if (_token_k->kind_ == zlang_token_const_ || _token_k->kind_ == zlang_token_stack_ ||
        _token_k->kind_ == zlang_token_unique_ || _token_k->kind_ == zlang_token_shared_ ||
        _token_k->kind_ == zlang_token_weak_ || _token_k->kind_ == zlang_token_heap_ ||
        _token_k->kind_ == zlang_token_thread_local_ || _token_k->kind_ == zlang_token_thread_ ||
        _token_k->kind_ == zlang_token_executor_ || _token_k->kind_ == zlang_token_strand_ ||
        _token_k->kind_ == zlang_token_work_guard_ || _token_k->kind_ == zlang_token_timer_ ||
        _token_k->kind_ == zlang_token_static_ || _token_k->kind_ == zlang_token_array_ ||
        _token_k->kind_ == zlang_token_view_ || _token_k->kind_ == zlang_token_auto_ ||
        zlang_token_is_type(_token_k) || zlang_std_is_native_generic_base(_token_k->text_) ||
        (_token_k->kind_ == zlang_token_identifier_ &&
         zlang_parser_has_concurrent_import(parser, _token_k->text_))) {
        return true;
    }
    if (_token_k->kind_ != zlang_token_identifier_) {
        return false;
    }
    if (parser->position_ + 1U < parser->token_count_ &&
        parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_identifier_) {
        return true;
    }
    if (!zlang_parser_generic_application_ahead(parser) ||
        parser->position_ + 2U >= parser->token_count_) {
        return false;
    }
    size_t _position_k = parser->position_ + 2U;
    while (_position_k < parser->token_count_ &&
           parser->tokens_[_position_k].kind_ != zlang_token_greater_) {
        ++_position_k;
    }
    return _position_k + 1U < parser->token_count_ &&
           parser->tokens_[_position_k + 1U].kind_ == zlang_token_identifier_;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_call_arguments(zlang_parser_t *parser, size_t *arguments, size_t *count,
                                       size_t capacity) { // NOLINT(misc-no-recursion)
    return zlang_parse_call_arguments_with_moves(parser, arguments, NULL, count, capacity);
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_call_arguments_with_moves(zlang_parser_t *parser, size_t *arguments,
                                                  bool *moves, size_t *count,
                                                  size_t capacity) { // NOLINT(misc-no-recursion)
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after call")) {
        return false;
    }
    *count = 0U;
    if (zlang_parser_current(parser)->kind_ == zlang_token_right_paren_) {
        zlang_parser_advance(parser);
        return true;
    }
    for (;;) {
        size_t _argument_k = ZLANG_NO_EXPRESSION;
        const bool _is_move_k = zlang_parser_current(parser)->kind_ == zlang_token_move_;
        if (_is_move_k) {
            zlang_parser_advance(parser);
        }
        if (!zlang_parse_expression(parser, &_argument_k)) { // NOLINT(misc-no-recursion)
            return false;
        }
        if (*count >= capacity) {
            zlang_parser_unsupported(parser, "call argument capacity exceeded");
            return false;
        }
        arguments[*count] = _argument_k;
        if (moves != NULL) {
            moves[*count] = _is_move_k;
        }
        ++*count;
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    return zlang_parser_expect(parser, zlang_token_right_paren_,
                               "expected ')' after call arguments");
}

static void zlang_parser_remember_string(zlang_parser_t *parser, const char *name) {
    if (name != NULL &&
        parser->string_count_ < sizeof(parser->string_names_) / sizeof(parser->string_names_[0])) {
        parser->string_names_[parser->string_count_++] = name;
    }
}

static bool zlang_parser_is_string_name(const zlang_parser_t *parser, const char *name) {
    if (name == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < parser->string_count_; ++_index) {
        if (strcmp(parser->string_names_[_index], name) == 0) {
            return true;
        }
    }
    return false;
}

static bool zlang_parse_if(zlang_parser_t *parser);
static bool zlang_parse_for(zlang_parser_t *parser);
static bool zlang_parse_struct(zlang_parser_t *parser);
static bool zlang_parse_trait(zlang_parser_t *parser);
static bool zlang_parse_interface(zlang_parser_t *parser);
static bool zlang_parse_enum(zlang_parser_t *parser);
static bool zlang_parse_simple_block_statement(zlang_parser_t *parser, zlang_statement_kind_t kind);
static bool zlang_parse_lock_statement(zlang_parser_t *parser, zlang_statement_kind_t kind);
static bool zlang_parse_foreach(zlang_parser_t *parser);
static bool zlang_parse_function(zlang_parser_t *parser, const char *owner, bool is_static,
                                 bool is_constructor, bool is_recursive);
static bool zlang_parse_import(zlang_parser_t *parser);
static bool zlang_parse_return(zlang_parser_t *parser);
static bool zlang_parse_jump_statement(zlang_parser_t *parser, zlang_statement_kind_t kind);
static bool zlang_parse_label(zlang_parser_t *parser);
static bool zlang_parse_jump(zlang_parser_t *parser);
static bool zlang_parse_switch(zlang_parser_t *parser);
static bool zlang_parse_do_while(zlang_parser_t *parser);
static bool zlang_parse_function_signature(zlang_parser_t *parser, const char *owner);
static bool zlang_parse_block(zlang_parser_t *parser, size_t statement);
static bool zlang_parse_statements(zlang_parser_t *parser);

/* Recursive descent mirrors Annex A directly. NOLINT keeps the policy check
   local: nesting is bounded by the caller-owned AST capacity. */
// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_primary(zlang_parser_t *parser,
                                size_t *expression) { // NOLINT(misc-no-recursion)
    const zlang_token_t *const _token_k = zlang_parser_current(parser);
    size_t _expression_k = ZLANG_NO_EXPRESSION;

    switch (_token_k->kind_) {
    case zlang_token_left_paren_: {
        zlang_parser_advance(parser);
        size_t _inner_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_expression(parser, &_inner_k)) { // NOLINT(misc-no-recursion)
            return false;
        }
        if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                                 "expected ')' after grouped expression")) {
            return false;
        }
        *expression = _inner_k;
        return true;
    }
    case zlang_token_not_: {
        const uint32_t _line_k = _token_k->line_;
        const uint32_t _column_k = _token_k->column_;
        zlang_parser_advance(parser);
        size_t _operand_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_primary(parser, &_operand_k)) { // NOLINT(misc-no-recursion)
            return false;
        }
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_not_;
        parser->expressions_[_expression_k].left_ = _operand_k;
        parser->expressions_[_expression_k].line_ = _line_k;
        parser->expressions_[_expression_k].column_ = _column_k;
        break;
    }
    case zlang_token_tilde_: {
        const uint32_t _line_k = _token_k->line_;
        const uint32_t _column_k = _token_k->column_;
        zlang_parser_advance(parser);
        size_t _operand_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_primary(parser, &_operand_k)) { // NOLINT(misc-no-recursion)
            return false;
        }
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_bit_not_;
        parser->expressions_[_expression_k].left_ = _operand_k;
        parser->expressions_[_expression_k].line_ = _line_k;
        parser->expressions_[_expression_k].column_ = _column_k;
        break;
    }
    case zlang_token_minus_: {
        const uint32_t _line_k = _token_k->line_;
        const uint32_t _column_k = _token_k->column_;
        zlang_parser_advance(parser);
        size_t _operand_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_primary(parser, &_operand_k)) { // NOLINT(misc-no-recursion)
            return false;
        }
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_negative_;
        parser->expressions_[_expression_k].left_ = _operand_k;
        parser->expressions_[_expression_k].line_ = _line_k;
        parser->expressions_[_expression_k].column_ = _column_k;
        break;
    }
    case zlang_token_integer_literal_:
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_integer_literal_;
        parser->expressions_[_expression_k].integer_value_ = _token_k->integer_value_;
        parser->expressions_[_expression_k].integer64_value_ = _token_k->integer64_value_;
        parser->expressions_[_expression_k].is_unsigned_ = _token_k->is_unsigned_;
        parser->expressions_[_expression_k].is_int64_ = _token_k->is_int64_;
        parser->expressions_[_expression_k].is_uint64_ = _token_k->is_uint64_;
        zlang_parser_advance(parser);
        break;
    case zlang_token_float_literal_:
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_float_literal_;
        parser->expressions_[_expression_k].float_value_ = _token_k->float_value_;
        parser->expressions_[_expression_k].is_float_ = _token_k->is_float_;
        zlang_parser_advance(parser);
        break;
    case zlang_token_match_: {
        zlang_parser_advance(parser);
        if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after match")) {
            return false;
        }
        size_t _selector_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_expression(parser, &_selector_k)) { // NOLINT(misc-no-recursion)
            return false;
        }
        if (parser->expressions_[_selector_k].kind_ != zlang_expression_identifier_) {
            zlang_parser_unsupported(parser, "match selector must be an identifier");
            return false;
        }
        if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                                 "expected ')' after match selector") ||
            !zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{' after match")) {
            return false;
        }
        const size_t _match_k = zlang_parser_add_expression(parser);
        if (_match_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_match_k].kind_ = zlang_expression_match_;
        parser->expressions_[_match_k].left_ = _selector_k;
        size_t _arm_count_k = 0U;
        while (zlang_parser_current(parser)->kind_ != zlang_token_right_brace_ &&
               zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
            if (_arm_count_k + 2U > ZLANG_CALL_ARGUMENT_CAPACITY) {
                zlang_parser_unsupported(parser, "match arm capacity exceeded");
                return false;
            }
            size_t _pattern_k = ZLANG_NO_EXPRESSION;
            const zlang_token_t *const _pattern_k_token_k = zlang_parser_current(parser);
            const bool _wildcard_k = _pattern_k_token_k->kind_ == zlang_token_default_;
            if (_wildcard_k) {
                zlang_parser_advance(parser);
                _pattern_k = zlang_parser_add_expression(parser);
                if (_pattern_k == ZLANG_NO_EXPRESSION) {
                    return false;
                }
                parser->expressions_[_pattern_k].kind_ = zlang_expression_wildcard_;
                parser->expressions_[_pattern_k].line_ = _pattern_k_token_k->line_;
                parser->expressions_[_pattern_k].column_ = _pattern_k_token_k->column_;
            } else if (_pattern_k_token_k->kind_ == zlang_token_identifier_ &&
                       parser->position_ + 1U < parser->token_count_ &&
                       parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
                       zlang_parser_find_variant_constructor(parser, _pattern_k_token_k->text_,
                                                             NULL) != NULL) {
                const char *_variant_name_k = NULL;
                (void)zlang_parser_find_variant_constructor(parser, _pattern_k_token_k->text_,
                                                            &_variant_name_k);
                zlang_parser_advance(parser);
                if (!zlang_parser_expect(parser, zlang_token_left_paren_,
                                         "expected '(' after variant pattern")) {
                    return false;
                }
                _pattern_k = zlang_parser_add_expression(parser);
                if (_pattern_k == ZLANG_NO_EXPRESSION) {
                    return false;
                }
                parser->expressions_[_pattern_k].kind_ = zlang_expression_variant_pattern_;
                parser->expressions_[_pattern_k].name_ = _pattern_k_token_k->text_;
                parser->expressions_[_pattern_k].base_name_ = _variant_name_k;
                parser->expressions_[_pattern_k].line_ = _pattern_k_token_k->line_;
                parser->expressions_[_pattern_k].column_ = _pattern_k_token_k->column_;
                while (zlang_parser_current(parser)->kind_ != zlang_token_right_paren_ &&
                       zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
                    const zlang_token_t *const _binding_k = zlang_parser_current(parser);
                    if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                             "expected a variant binding name") ||
                        parser->expressions_[_pattern_k].argument_count_ >=
                            ZLANG_CALL_ARGUMENT_CAPACITY) {
                        return false;
                    }
                    const size_t _binding_k_index_k = zlang_parser_add_expression(parser);
                    if (_binding_k_index_k == ZLANG_NO_EXPRESSION) {
                        return false;
                    }
                    parser->expressions_[_binding_k_index_k].kind_ = zlang_expression_identifier_;
                    parser->expressions_[_binding_k_index_k].name_ = _binding_k->text_;
                    parser->expressions_[_binding_k_index_k].line_ = _binding_k->line_;
                    parser->expressions_[_binding_k_index_k].column_ = _binding_k->column_;
                    parser->expressions_[_pattern_k]
                        .argument_indices_[parser->expressions_[_pattern_k].argument_count_++] =
                        _binding_k_index_k;
                    if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
                        break;
                    }
                    zlang_parser_advance(parser);
                }
                if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                                         "expected ')' after variant pattern")) {
                    return false;
                }
            } else if (_pattern_k_token_k->kind_ == zlang_token_integer_literal_ ||
                       _pattern_k_token_k->kind_ == zlang_token_true_ ||
                       _pattern_k_token_k->kind_ == zlang_token_false_ ||
                       (_pattern_k_token_k->kind_ == zlang_token_identifier_ &&
                        zlang_parser_is_user_type(parser, _pattern_k_token_k))) {
                if (!zlang_parse_primary(parser, &_pattern_k)) {
                    return false;
                }
            } else {
                zlang_parser_unsupported(parser,
                                         "expected a literal, enum item or 'default' in match");
                return false;
            }
            if (!zlang_parser_expect(parser, zlang_token_arrow_,
                                     "expected '=>' after match pattern")) {
                return false;
            }
            size_t _value_k = ZLANG_NO_EXPRESSION;
            if (!zlang_parse_expression(parser, &_value_k)) { // NOLINT(misc-no-recursion)
                return false;
            }
            parser->expressions_[_match_k].argument_indices_[_arm_count_k++] = _pattern_k;
            parser->expressions_[_match_k].argument_indices_[_arm_count_k++] = _value_k;
            if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
                break;
            }
            zlang_parser_advance(parser);
        }
        if (!zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after match")) {
            return false;
        }
        parser->expressions_[_match_k].argument_count_ = _arm_count_k;
        *expression = _match_k;
        return true;
    }
    case zlang_token_true_:
    case zlang_token_false_:
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_boolean_literal_;
        parser->expressions_[_expression_k].bool_value_ = _token_k->kind_ == zlang_token_true_;
        zlang_parser_advance(parser);
        break;
    case zlang_token_string_literal_:
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_string_literal_;
        parser->expressions_[_expression_k].string_.data_ = _token_k->text_;
        parser->expressions_[_expression_k].string_.length_ = _token_k->value_length_;
        parser->expressions_[_expression_k].is_string_ = true;
        zlang_parser_advance(parser);
        break;
    case zlang_token_length_: {
        zlang_parser_advance(parser);
        if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after length")) {
            return false;
        }
        const zlang_token_t *const _name_k = zlang_parser_current(parser);
        if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                 "expected a sequence name in length")) {
            return false;
        }
        if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                                 "expected ')' after length argument")) {
            return false;
        }
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_length_;
        parser->expressions_[_expression_k].name_ = _name_k->text_;
        parser->expressions_[_expression_k].line_ = _token_k->line_;
        parser->expressions_[_expression_k].column_ = _token_k->column_;
        break;
    }
    case zlang_token_executor_:
    case zlang_token_strand_:
    case zlang_token_timer_:
    case zlang_token_post_:
    case zlang_token_make_strand_:
    case zlang_token_work_guard_:
    case zlang_token_after_: {
        const size_t _line_k = _token_k->line_;
        const size_t _column_k = _token_k->column_;
        zlang_parser_advance(parser);
        size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
        bool _moves_k[ZLANG_CALL_ARGUMENT_CAPACITY];
        size_t _argument_count_k = 0U;
        if (!zlang_parse_call_arguments_with_moves(
                parser, _arguments_k, _moves_k, &_argument_count_k, ZLANG_CALL_ARGUMENT_CAPACITY)) {
            return false;
        }
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        zlang_expression_kind_t _kind_k = zlang_expression_call_;
        if (_token_k->kind_ == zlang_token_executor_) {
            _kind_k = zlang_expression_executor_;
        } else if (_token_k->kind_ == zlang_token_strand_ ||
                   _token_k->kind_ == zlang_token_make_strand_) {
            _kind_k = zlang_expression_make_strand_;
        } else if (_token_k->kind_ == zlang_token_work_guard_) {
            _kind_k = zlang_expression_work_guard_;
        } else if (_token_k->kind_ == zlang_token_timer_ || _token_k->kind_ == zlang_token_after_) {
            _kind_k = zlang_expression_timer_;
        } else {
            _kind_k = zlang_expression_post_;
        }
        parser->expressions_[_expression_k].kind_ = _kind_k;
        parser->expressions_[_expression_k].name_ = _token_k->text_;
        for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
            parser->expressions_[_expression_k].argument_indices_[_argument] =
                _arguments_k[_argument];
            parser->expressions_[_expression_k].argument_is_move_[_argument] = _moves_k[_argument];
        }
        parser->expressions_[_expression_k].argument_count_ = _argument_count_k;
        parser->expressions_[_expression_k].line_ = (uint32_t)_line_k;
        parser->expressions_[_expression_k].column_ = (uint32_t)_column_k;
        break;
    }
    case zlang_token_spawn_: {
        zlang_parser_advance(parser);
        const char *_name_k = NULL;
        size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
        bool _moves_k[ZLANG_CALL_ARGUMENT_CAPACITY];
        size_t _argument_count_k = 0U;
        if (zlang_parser_current(parser)->kind_ == zlang_token_left_paren_) {
            if (!zlang_parse_call_arguments_with_moves(parser, _arguments_k, _moves_k,
                                                       &_argument_count_k,
                                                       ZLANG_CALL_ARGUMENT_CAPACITY) ||
                _argument_count_k == 0U ||
                parser->expressions_[_arguments_k[0U]].kind_ != zlang_expression_identifier_) {
                zlang_parser_unsupported(parser, "spawn requires a function name");
                return false;
            }
            _name_k = parser->expressions_[_arguments_k[0U]].name_;
            for (size_t _argument = 1U; _argument < _argument_count_k; ++_argument) {
                _arguments_k[_argument - 1U] = _arguments_k[_argument];
                _moves_k[_argument - 1U] = _moves_k[_argument];
            }
            --_argument_count_k;
        } else {
            _name_k = zlang_parser_current(parser)->text_;
            if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                     "expected a function name after spawn")) {
                return false;
            }
            if (!zlang_parse_call_arguments_with_moves(parser, _arguments_k, _moves_k,
                                                       &_argument_count_k,
                                                       ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
        }
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_spawn_;
        parser->expressions_[_expression_k].name_ = _name_k;
        for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
            parser->expressions_[_expression_k].argument_indices_[_argument] =
                _arguments_k[_argument];
            parser->expressions_[_expression_k].argument_is_move_[_argument] = _moves_k[_argument];
        }
        parser->expressions_[_expression_k].argument_count_ = _argument_count_k;
        parser->expressions_[_expression_k].line_ = _token_k->line_;
        parser->expressions_[_expression_k].column_ = _token_k->column_;
        break;
    }
    case zlang_token_identifier_: {
        bool _generic_call_k = false;
        if (parser->position_ + 2U < parser->token_count_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_less_ &&
            zlang_parser_is_declaration_type(parser, &parser->tokens_[parser->position_ + 2U])) {
            size_t _position_k = parser->position_ + 3U;
            while (_position_k < parser->token_count_ &&
                   parser->tokens_[_position_k].kind_ != zlang_token_greater_ &&
                   parser->tokens_[_position_k].kind_ != zlang_token_left_paren_) {
                ++_position_k;
            }
            _generic_call_k = _position_k < parser->token_count_ &&
                              parser->tokens_[_position_k].kind_ == zlang_token_greater_ &&
                              _position_k + 1U < parser->token_count_ &&
                              parser->tokens_[_position_k + 1U].kind_ == zlang_token_left_paren_;
        }
        if (_generic_call_k) {
            const char *_generic_name_k = NULL;
            const char *const _base_name_k = _token_k->text_;
            zlang_parser_advance(parser);
            if (!zlang_parser_parse_generic_arguments(parser, _base_name_k, true,
                                                      &_generic_name_k) ||
                zlang_parser_current(parser)->kind_ != zlang_token_left_paren_) {
                return false;
            }
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                            ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_expression_k].kind_ = zlang_expression_call_;
            parser->expressions_[_expression_k].name_ = _generic_name_k;
            parser->expressions_[_expression_k].base_name_ = _base_name_k;
            for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
                parser->expressions_[_expression_k].argument_indices_[_argument] =
                    _arguments_k[_argument];
            }
            parser->expressions_[_expression_k].argument_count_ = _argument_count_k;
            break;
        }
        zlang_expression_kind_t _concurrent_kind_k = zlang_expression_call_;
        if (parser->position_ + 1U < parser->token_count_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
            zlang_parser_concurrent_expression_kind(parser, _token_k->text_, &_concurrent_kind_k)) {
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            bool _moves_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments_with_moves(parser, _arguments_k, _moves_k,
                                                       &_argument_count_k,
                                                       ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            zlang_ast_expression_t *const _concurrent_k = &parser->expressions_[_expression_k];
            _concurrent_k->kind_ = _concurrent_kind_k;
            size_t _start_k = 0U;
            if (_concurrent_kind_k == zlang_expression_spawn_) {
                if (_argument_count_k == 0U || program_expression_kind(parser, _arguments_k[0U]) !=
                                                   zlang_expression_identifier_) {
                    zlang_parser_unsupported(parser, "spawn requires a function name");
                    return false;
                }
                _concurrent_k->name_ = parser->expressions_[_arguments_k[0U]].name_;
                _start_k = 1U;
            }
            for (size_t _argument = _start_k; _argument < _argument_count_k; ++_argument) {
                _concurrent_k->argument_indices_[_argument - _start_k] = _arguments_k[_argument];
                _concurrent_k->argument_is_move_[_argument - _start_k] = _moves_k[_argument];
            }
            _concurrent_k->argument_count_ = _argument_count_k - _start_k;
            _concurrent_k->line_ = _token_k->line_;
            _concurrent_k->column_ = _token_k->column_;
            break;
        }
        if (parser->position_ + 1U < parser->token_count_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
            zlang_token_is(_token_k, "to_view")) {
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                            ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
            if (_argument_count_k != 3U) {
                zlang_parser_unsupported(parser, "to_view requires source, offset and count");
                return false;
            }
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_expression_k].kind_ = zlang_expression_view_;
            parser->expressions_[_expression_k].name_ = _token_k->text_;
            for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
                parser->expressions_[_expression_k].argument_indices_[_argument] =
                    _arguments_k[_argument];
            }
            parser->expressions_[_expression_k].argument_count_ = _argument_count_k;
            parser->expressions_[_expression_k].line_ = _token_k->line_;
            parser->expressions_[_expression_k].column_ = _token_k->column_;
            break;
        }
        if (parser->position_ + 1U < parser->token_count_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
            zlang_conversion_target(_token_k->text_) != NULL) {
            const char *const _target_k = zlang_conversion_target(_token_k->text_);
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                            ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
            if (_argument_count_k != 1U) {
                zlang_parser_unsupported(parser, "conversion requires one argument");
                return false;
            }
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_expression_k].kind_ = zlang_expression_conversion_;
            parser->expressions_[_expression_k].name_ = _target_k;
            parser->expressions_[_expression_k].left_ = _arguments_k[0];
            parser->expressions_[_expression_k].line_ = _token_k->line_;
            parser->expressions_[_expression_k].column_ = _token_k->column_;
            break;
        }
        const char *_variant_name_k = NULL;
        const zlang_ast_statement_t *const _variant_constructor_k =
            zlang_parser_find_variant_constructor(parser, _token_k->text_, &_variant_name_k);
        if (parser->position_ + 1U < parser->token_count_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
            _variant_constructor_k != NULL) {
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                            ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_expression_k].kind_ = zlang_expression_variant_construct_;
            parser->expressions_[_expression_k].name_ = _token_k->text_;
            parser->expressions_[_expression_k].base_name_ = _variant_name_k;
            for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
                parser->expressions_[_expression_k].argument_indices_[_argument] =
                    _arguments_k[_argument];
            }
            parser->expressions_[_expression_k].argument_count_ = _argument_count_k;
            parser->expressions_[_expression_k].line_ = _token_k->line_;
            parser->expressions_[_expression_k].column_ = _token_k->column_;
            break;
        }
        if (parser->position_ + 1U < parser->token_count_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
            zlang_parser_find_struct(parser, _token_k->text_) != NULL) {
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                            ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_expression_k].kind_ = zlang_expression_construct_;
            parser->expressions_[_expression_k].name_ = _token_k->text_;
            for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
                parser->expressions_[_expression_k].argument_indices_[_argument] =
                    _arguments_k[_argument];
            }
            parser->expressions_[_expression_k].argument_count_ = _argument_count_k;
            parser->expressions_[_expression_k].line_ = _token_k->line_;
            parser->expressions_[_expression_k].column_ = _token_k->column_;
            break;
        }
        if (parser->position_ + 1U < parser->token_count_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_) {
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            bool _argument_moves_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments_with_moves(parser, _arguments_k, _argument_moves_k,
                                                       &_argument_count_k,
                                                       ZLANG_CALL_ARGUMENT_CAPACITY)) {
                return false;
            }
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_expression_k].kind_ = zlang_expression_call_;
            parser->expressions_[_expression_k].name_ = _token_k->text_;
            for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
                parser->expressions_[_expression_k].argument_indices_[_argument] =
                    _arguments_k[_argument];
                parser->expressions_[_expression_k].argument_is_move_[_argument] =
                    _argument_moves_k[_argument];
            }
            parser->expressions_[_expression_k].argument_count_ = _argument_count_k;
            parser->expressions_[_expression_k].is_string_ =
                zlang_parser_is_string_name(parser, _token_k->text_);
            break;
        }

        zlang_parser_advance(parser);
        _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_identifier_;
        parser->expressions_[_expression_k].name_ = _token_k->text_;
        parser->expressions_[_expression_k].is_string_ =
            zlang_parser_is_string_name(parser, _token_k->text_);
        parser->expressions_[_expression_k].line_ = _token_k->line_;
        parser->expressions_[_expression_k].column_ = _token_k->column_;

        while (zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_) {
            zlang_parser_advance(parser);
            size_t _index_k = ZLANG_NO_EXPRESSION;
            if (!zlang_parse_expression(parser, &_index_k)) {
                return false;
            }
            if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                     "expected ']' after index expression")) {
                return false;
            }
            zlang_ast_expression_t *const _index_ptr_k = &parser->expressions_[_expression_k];
            if (_index_ptr_k->argument_count_ >= ZLANG_CALL_ARGUMENT_CAPACITY) {
                zlang_parser_unsupported(parser, "array rank exceeds the supported limit");
                return false;
            }
            if (_index_ptr_k->argument_count_ == 0U) {
                _index_ptr_k->right_ = _index_k;
            }
            _index_ptr_k->kind_ = zlang_expression_index_;
            _index_ptr_k->argument_indices_[_index_ptr_k->argument_count_++] = _index_k;
        }
        while (zlang_parser_current(parser)->kind_ == zlang_token_dot_) {
            const zlang_token_t *const _dot_k = zlang_parser_current(parser);
            zlang_parser_advance(parser);
            const zlang_token_t *const _field_k = zlang_parser_current(parser);
            if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                     "expected a field or method name after '.'")) {
                return false;
            }
            if (zlang_parser_current(parser)->kind_ == zlang_token_left_paren_) {
                size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
                size_t _argument_count_k = 0U;
                if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                                ZLANG_CALL_ARGUMENT_CAPACITY)) {
                    return false;
                }
                const char *const _base_name_k = parser->expressions_[_expression_k].name_ != NULL
                                                     ? parser->expressions_[_expression_k].name_
                                                     : NULL;
                const size_t _method_k = zlang_parser_add_expression(parser);
                if (_method_k == ZLANG_NO_EXPRESSION) {
                    return false;
                }
                parser->expressions_[_method_k].kind_ = zlang_expression_method_call_;
                parser->expressions_[_method_k].name_ = _field_k->text_;
                parser->expressions_[_method_k].base_name_ = _base_name_k;
                for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
                    parser->expressions_[_method_k].argument_indices_[_argument] =
                        _arguments_k[_argument];
                }
                parser->expressions_[_method_k].argument_count_ = _argument_count_k;
                parser->expressions_[_method_k].line_ = _dot_k->line_;
                parser->expressions_[_method_k].column_ = _dot_k->column_;
                _expression_k = _method_k;
                break;
            }
            zlang_ast_expression_t *const _base_ptr_k = &parser->expressions_[_expression_k];
            const zlang_expression_kind_t _base_kind_k = _base_ptr_k->kind_;
            const char *const _base_name_k = _base_ptr_k->name_;
            if (_base_kind_k == zlang_expression_identifier_ ||
                _base_kind_k == zlang_expression_index_) {
                _base_ptr_k->kind_ = zlang_expression_field_;
                _base_ptr_k->base_name_ = _base_name_k;
                _base_ptr_k->name_ = _field_k->text_;
                if (_base_kind_k == zlang_expression_identifier_) {
                    _base_ptr_k->right_ = ZLANG_NO_EXPRESSION;
                }
                _base_ptr_k->line_ = _dot_k->line_;
                _base_ptr_k->column_ = _dot_k->column_;
                while (zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_) {
                    zlang_parser_advance(parser);
                    size_t _index_k = ZLANG_NO_EXPRESSION;
                    if (!zlang_parse_expression(parser, &_index_k)) {
                        return false;
                    }
                    if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                             "expected ']' after field index")) {
                        return false;
                    }
                    if (_base_ptr_k->argument_count_ >= ZLANG_ARRAY_MAX_RANK) {
                        zlang_parser_unsupported(parser, "array field index exceeds rank limit");
                        return false;
                    }
                    if (_base_ptr_k->argument_count_ == 0U) {
                        _base_ptr_k->right_ = _index_k;
                    }
                    _base_ptr_k->argument_indices_[_base_ptr_k->argument_count_++] = _index_k;
                }
                continue;
            }
            const size_t _base_k = _expression_k;
            _expression_k = zlang_parser_add_expression(parser);
            if (_expression_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_expression_k].kind_ = zlang_expression_field_;
            parser->expressions_[_expression_k].left_ = _base_k;
            parser->expressions_[_expression_k].name_ = _field_k->text_;
            parser->expressions_[_expression_k].line_ = _dot_k->line_;
            parser->expressions_[_expression_k].column_ = _dot_k->column_;
        }
        break;
    }
    default:
        zlang_parser_unsupported(parser, "unsupported expression");
        return false;
    }

    *expression = _expression_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_multiplicative(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_primary(parser, &_left_k)) {
        return false;
    }
    for (;;) {
        const zlang_token_kind_t _kind_k = zlang_parser_current(parser)->kind_;
        zlang_expression_kind_t _operator_k = zlang_expression_mul_;
        if (_kind_k == zlang_token_star_) {
            _operator_k = zlang_expression_mul_;
        } else if (_kind_k == zlang_token_slash_) {
            _operator_k = zlang_expression_div_;
        } else if (_kind_k == zlang_token_percent_) {
            _operator_k = zlang_expression_mod_;
        } else {
            break;
        }
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_primary(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = _operator_k;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_additive(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_multiplicative(parser, &_left_k)) {
        return false;
    }
    while (zlang_parser_current(parser)->kind_ == zlang_token_plus_ ||
           zlang_parser_current(parser)->kind_ == zlang_token_minus_) {
        const bool _is_plus_k = zlang_parser_current(parser)->kind_ == zlang_token_plus_;
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_multiplicative(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        const bool _is_string_k = _is_plus_k && (parser->expressions_[_left_k].is_string_ ||
                                                 parser->expressions_[_right_k].is_string_);
        zlang_expression_kind_t _operator_k = zlang_expression_sub_;
        if (_is_string_k) {
            _operator_k = zlang_expression_string_concat_;
        } else if (_is_plus_k) {
            _operator_k = zlang_expression_add_;
        }
        parser->expressions_[_binary_k].kind_ = _operator_k;
        parser->expressions_[_binary_k].is_string_ = _is_string_k;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_shift(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_additive(parser, &_left_k)) {
        return false;
    }
    for (;;) {
        const zlang_token_kind_t _kind_k = zlang_parser_current(parser)->kind_;
        zlang_expression_kind_t _operator_k = zlang_expression_shift_left_;
        if (_kind_k == zlang_token_shift_left_) {
            _operator_k = zlang_expression_shift_left_;
        } else if (_kind_k == zlang_token_shift_right_) {
            _operator_k = zlang_expression_shift_right_;
        } else {
            break;
        }
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_additive(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = _operator_k;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_range(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_shift(parser, &_left_k)) {
        return false;
    }
    if (zlang_parser_current(parser)->kind_ != zlang_token_dot_dot_) {
        *expression = _left_k;
        return true;
    }
    zlang_parser_advance(parser);
    size_t _right_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_shift(parser, &_right_k)) {
        return false;
    }
    const size_t _range_k = zlang_parser_add_expression(parser);
    if (_range_k == ZLANG_NO_EXPRESSION) {
        return false;
    }
    parser->expressions_[_range_k].kind_ = zlang_expression_range_;
    parser->expressions_[_range_k].left_ = _left_k;
    parser->expressions_[_range_k].right_ = _right_k;
    *expression = _range_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_relational(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_range(parser, &_left_k)) {
        return false;
    }
    for (;;) {
        const zlang_token_kind_t _kind_k = zlang_parser_current(parser)->kind_;
        zlang_expression_kind_t _expression_kind_k = zlang_expression_less_;
        if (_kind_k == zlang_token_less_) {
            _expression_kind_k = zlang_expression_less_;
        } else if (_kind_k == zlang_token_greater_) {
            _expression_kind_k = zlang_expression_greater_;
        } else if (_kind_k == zlang_token_less_equal_) {
            _expression_kind_k = zlang_expression_less_equal_;
        } else if (_kind_k == zlang_token_greater_equal_) {
            _expression_kind_k = zlang_expression_greater_equal_;
        } else {
            break;
        }
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_additive(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = _expression_kind_k;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_equality(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_relational(parser, &_left_k)) {
        return false;
    }
    while (zlang_parser_current(parser)->kind_ == zlang_token_equal_equal_ ||
           zlang_parser_current(parser)->kind_ == zlang_token_not_equal_) {
        const bool _not_equal_k = zlang_parser_current(parser)->kind_ == zlang_token_not_equal_;
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_additive(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ =
            _not_equal_k ? zlang_expression_not_equal_ : zlang_expression_equal_;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_bit_and(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_equality(parser, &_left_k)) {
        return false;
    }
    while (zlang_parser_current(parser)->kind_ == zlang_token_ampersand_) {
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_equality(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = zlang_expression_bit_and_;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_bit_xor(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_bit_and(parser, &_left_k)) {
        return false;
    }
    while (zlang_parser_current(parser)->kind_ == zlang_token_caret_) {
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_bit_and(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = zlang_expression_bit_xor_;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_bit_or(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_bit_xor(parser, &_left_k)) {
        return false;
    }
    while (zlang_parser_current(parser)->kind_ == zlang_token_pipe_) {
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_bit_xor(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = zlang_expression_bit_or_;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_logical_and(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_bit_or(parser, &_left_k)) {
        return false;
    }
    while (zlang_parser_current(parser)->kind_ == zlang_token_and_) {
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_equality(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = zlang_expression_and_;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_logical_or(zlang_parser_t *parser, size_t *expression) {
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_logical_and(parser, &_left_k)) {
        return false;
    }
    while (zlang_parser_current(parser)->kind_ == zlang_token_or_) {
        zlang_parser_advance(parser);
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_logical_and(parser, &_right_k)) {
            return false;
        }
        const size_t _binary_k = zlang_parser_add_expression(parser);
        if (_binary_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_binary_k].kind_ = zlang_expression_or_;
        parser->expressions_[_binary_k].left_ = _left_k;
        parser->expressions_[_binary_k].right_ = _right_k;
        _left_k = _binary_k;
    }
    *expression = _left_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static zlang_expression_kind_t zlang_compound_operator(zlang_token_kind_t kind) {
    switch (kind) {
    case zlang_token_plus_equal_:
        return zlang_expression_add_;
    case zlang_token_minus_equal_:
        return zlang_expression_sub_;
    case zlang_token_star_equal_:
        return zlang_expression_mul_;
    case zlang_token_slash_equal_:
        return zlang_expression_div_;
    case zlang_token_percent_equal_:
        return zlang_expression_mod_;
    default:
        return zlang_expression_add_;
    }
}

static bool
// NOLINTNEXTLINE(misc-no-recursion)
zlang_parse_ternary(zlang_parser_t *parser,
                    size_t *expression) { // NOLINT(misc-no-recursion)
    size_t _condition_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_logical_or(parser, &_condition_k)) {
        return false;
    }
    if (zlang_parser_current(parser)->kind_ != zlang_token_question_) {
        *expression = _condition_k;
        return true;
    }
    zlang_parser_advance(parser);
    size_t _then_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_expression(parser, &_then_k) || // NOLINT(misc-no-recursion)
        !zlang_parser_expect(parser, zlang_token_colon_, "expected ':' after ternary branch") ||
        !zlang_parse_expression(parser, expression)) { // NOLINT(misc-no-recursion)
        return false;
    }
    const size_t _ternary_k = zlang_parser_add_expression(parser);
    if (_ternary_k == ZLANG_NO_EXPRESSION) {
        return false;
    }
    parser->expressions_[_ternary_k].kind_ = zlang_expression_ternary_;
    parser->expressions_[_ternary_k].left_ = _condition_k;
    parser->expressions_[_ternary_k].right_ = _then_k;
    const size_t _else_k = *expression;
    parser->expressions_[_ternary_k].argument_indices_[0] = _else_k;
    parser->expressions_[_ternary_k].argument_count_ = 1U;
    *expression = _ternary_k;
    return true;
}

static bool
// NOLINTNEXTLINE(misc-no-recursion)
zlang_parse_expression(zlang_parser_t *parser,
                       size_t *expression) { // NOLINT(misc-no-recursion)
    size_t _left_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_ternary(parser, &_left_k)) {
        return false;
    }
    const zlang_token_kind_t _assignment_kind_k = zlang_parser_current(parser)->kind_;
    const bool _is_assignment_k = _assignment_kind_k == zlang_token_equal_ ||
                                  _assignment_kind_k == zlang_token_plus_equal_ ||
                                  _assignment_kind_k == zlang_token_minus_equal_ ||
                                  _assignment_kind_k == zlang_token_star_equal_ ||
                                  _assignment_kind_k == zlang_token_slash_equal_ ||
                                  _assignment_kind_k == zlang_token_percent_equal_;
    if (_is_assignment_k) {
        zlang_parser_advance(parser);
        const bool _rhs_move_k = zlang_parser_current(parser)->kind_ == zlang_token_move_;
        if (_rhs_move_k) {
            zlang_parser_advance(parser);
        }
        size_t _right_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_expression(parser, &_right_k)) { // NOLINT(misc-no-recursion)
            return false;
        }
        const size_t _assignment_k = zlang_parser_add_expression(parser);
        if (_assignment_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        const zlang_expression_kind_t _left_kind_k = parser->expressions_[_left_k].kind_;
        const bool _compound_lvalue_k =
            _assignment_kind_k != zlang_token_equal_ &&
            (_left_kind_k == zlang_expression_index_ || _left_kind_k == zlang_expression_field_);
        size_t _value_k = _right_k;
        if (_compound_lvalue_k) {
            const size_t _operation_k = zlang_parser_add_expression(parser);
            if (_operation_k == ZLANG_NO_EXPRESSION) {
                return false;
            }
            parser->expressions_[_operation_k].kind_ = zlang_compound_operator(_assignment_kind_k);
            parser->expressions_[_operation_k].left_ = _left_k;
            parser->expressions_[_operation_k].right_ = _right_k;
            parser->expressions_[_operation_k].line_ = parser->expressions_[_left_k].line_;
            parser->expressions_[_operation_k].column_ = parser->expressions_[_left_k].column_;
            _value_k = _operation_k;
        }
        zlang_expression_kind_t _assignment_expression_k = zlang_expression_compound_assignment_;
        if (_assignment_kind_k == zlang_token_equal_ || _compound_lvalue_k) {
            if (_left_kind_k == zlang_expression_index_) {
                _assignment_expression_k = zlang_expression_index_assignment_;
            } else if (_left_kind_k == zlang_expression_field_) {
                _assignment_expression_k = zlang_expression_field_assignment_;
            } else {
                _assignment_expression_k = zlang_expression_assignment_;
            }
        }
        parser->expressions_[_assignment_k].kind_ = _assignment_expression_k;
        parser->expressions_[_assignment_k].operator_ = zlang_compound_operator(_assignment_kind_k);
        parser->expressions_[_assignment_k].is_move_assignment_ =
            _assignment_kind_k == zlang_token_equal_ && _rhs_move_k;
        parser->expressions_[_assignment_k].left_ = _left_k;
        parser->expressions_[_assignment_k].right_ = _value_k;
        _left_k = _assignment_k;
    }
    *expression = _left_k;
    return true;
}

static bool
// NOLINTNEXTLINE(misc-no-recursion)
zlang_parse_array_initializer(zlang_parser_t *parser, zlang_ast_statement_t *statement,
                              uint32_t depth,
                              uint32_t extents[ZLANG_ARRAY_MAX_RANK]) { // NOLINT(misc-no-recursion)
    if (zlang_parser_current(parser)->kind_ != zlang_token_left_brace_) {
        size_t _value_k = ZLANG_NO_EXPRESSION;
        if (!zlang_parse_expression(parser, &_value_k)) {
            return false;
        }
        ++statement->initializer_count_;
        return true;
    }
    if (depth >= ZLANG_ARRAY_MAX_RANK) {
        zlang_parser_unsupported(parser, "array initializer exceeds the rank limit");
        return false;
    }
    zlang_parser_advance(parser);
    size_t _count_k = 0U;
    bool _first_child_k = true;
    while (zlang_parser_current(parser)->kind_ != zlang_token_right_brace_) {
        uint32_t _child_extents_k[ZLANG_ARRAY_MAX_RANK] = {0};
        if (!zlang_parse_array_initializer(parser, statement, depth + 1U, _child_extents_k)) {
            return false;
        }
        if (_first_child_k) {
            _first_child_k = false;
            for (uint32_t _axis = depth + 1U; _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
                extents[_axis] = _child_extents_k[_axis];
            }
        } else {
            for (uint32_t _axis = depth + 1U; _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
                if (extents[_axis] != _child_extents_k[_axis]) {
                    zlang_parser_unsupported(parser, "array initializer rows have different sizes");
                    return false;
                }
            }
        }
        ++_count_k;
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    if (!zlang_parser_expect(parser, zlang_token_right_brace_,
                             "expected '}' after array initializer")) {
        return false;
    }
    extents[depth] = (uint32_t)_count_k;
    return true;
}

static bool zlang_parse_declaration(zlang_parser_t *parser) {
    const zlang_token_t *const _start_k = zlang_parser_current(parser);
    bool _is_const_k = false;
    if (zlang_parser_current(parser)->kind_ == zlang_token_const_) {
        _is_const_k = true;
        zlang_parser_advance(parser);
    }
    zlang_storage_kind_t _storage_k = zlang_storage_kind_unspecified_;
    const char *_storage_name_k = NULL;
    bool _is_thread_local_k = false;
    bool _is_unique_heap_k = false;
    bool _is_shared_heap_k = false;
    bool _is_weak_heap_k = false;
    const zlang_token_kind_t _ownership_kind_k = zlang_parser_current(parser)->kind_;
    if (_ownership_kind_k == zlang_token_unique_ || _ownership_kind_k == zlang_token_shared_ ||
        _ownership_kind_k == zlang_token_weak_) {
        _is_unique_heap_k = _ownership_kind_k == zlang_token_unique_;
        _is_shared_heap_k = _ownership_kind_k == zlang_token_shared_;
        _is_weak_heap_k = _ownership_kind_k == zlang_token_weak_;
        zlang_parser_advance(parser);
        if (zlang_parser_current(parser)->kind_ != zlang_token_heap_) {
            zlang_parser_unsupported(parser, "unique, shared and weak require heap storage");
            return false;
        }
    }
    if (zlang_parser_current(parser)->kind_ == zlang_token_thread_local_) {
        _is_thread_local_k = true;
        zlang_parser_advance(parser);
        _storage_k = zlang_storage_kind_static_;
        if (zlang_parser_current(parser)->kind_ == zlang_token_left_paren_) {
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_string_literal_) {
                zlang_parser_unsupported(parser, "expected a thread_local container name");
                return false;
            }
            _storage_name_k = zlang_parser_current(parser)->text_;
            _storage_k = zlang_storage_kind_identified_;
            zlang_parser_advance(parser);
            if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                                     "expected ')' after thread_local container name")) {
                return false;
            }
        }
    } else if (zlang_parser_current(parser)->kind_ == zlang_token_stack_) {
        _storage_k = zlang_storage_kind_stack_;
        zlang_parser_advance(parser);
    } else if (zlang_parser_current(parser)->kind_ == zlang_token_heap_) {
        _storage_k = zlang_storage_kind_heap_;
        if (!_is_unique_heap_k && !_is_shared_heap_k && !_is_weak_heap_k) {
            (void)zlang_diagnostics_add(
                parser->diagnostics_, ZLANG_DIAGNOSTIC_HEAP_OWNERSHIP_REQUIRED,
                zlang_parser_current(parser)->line_, zlang_parser_current(parser)->column_,
                "heap requires unique or shared ownership");
            return false;
        }
        zlang_parser_advance(parser);
    } else if (zlang_parser_current(parser)->kind_ == zlang_token_static_) {
        zlang_parser_advance(parser);
        _storage_k = zlang_storage_kind_static_;
        if (zlang_parser_current(parser)->kind_ == zlang_token_left_paren_) {
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_string_literal_) {
                zlang_parser_unsupported(parser, "expected a static container name");
                return false;
            }
            _storage_name_k = zlang_parser_current(parser)->text_;
            _storage_k = zlang_storage_kind_identified_;
            zlang_parser_advance(parser);
            if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                                     "expected ')' after static container name")) {
                return false;
            }
        }
    }
    bool _is_array_k = false;
    bool _is_view_k = false;
    bool _has_explicit_view_type_k = false;
    bool _has_element_type_k = false;
    const char *_element_type_k = NULL;
    uint32_t _extents_k[ZLANG_ARRAY_MAX_RANK];
    uint32_t _rank_k = 0U;
    bool _has_explicit_extents_k = true;
    if (zlang_parser_current(parser)->kind_ == zlang_token_view_) {
        zlang_parser_advance(parser);
        _is_view_k = true;
        if (zlang_parser_current(parser)->kind_ == zlang_token_less_) {
            zlang_parser_advance(parser);
            const char *_view_element_k = NULL;
            if (zlang_parser_current(parser)->kind_ == zlang_token_array_) {
                if (!zlang_parser_parse_typed_array(parser, &_view_element_k)) {
                    return false;
                }
            } else if (!zlang_parser_parse_type_reference(parser, &_view_element_k, false)) {
                return false;
            }
            char _stored_view_k[ZLANG_GENERIC_NAME_CAPACITY];
            if (!zlang_generic_build_name("view", &_view_element_k, 1U, _stored_view_k,
                                          sizeof(_stored_view_k))) {
                zlang_parser_unsupported(parser, "view type name is too long");
                return false;
            }
            const size_t _view_length_k = strlen(_stored_view_k) + 1U;
            if (_view_length_k >=
                parser->lexer_.scratch_capacity_ - parser->lexer_.scratch_length_) {
                zlang_parser_unsupported(parser, "scratch buffer too small");
                return false;
            }
            memcpy(parser->lexer_.scratch_ + parser->lexer_.scratch_length_, _stored_view_k,
                   _view_length_k);
            _element_type_k = parser->lexer_.scratch_ + parser->lexer_.scratch_length_;
            parser->lexer_.scratch_length_ += _view_length_k;
            _has_element_type_k = true;
            _has_explicit_view_type_k = true;
            if (!zlang_parser_expect(parser, zlang_token_greater_,
                                     "expected '>' after view element type")) {
                return false;
            }
        } else {
            if (!zlang_parser_expect(parser, zlang_token_left_bracket_,
                                     "expected '[' after view")) {
                return false;
            }
            if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                     "expected ']' after view")) {
                return false;
            }
        }
    }
    if (zlang_parser_current(parser)->kind_ == zlang_token_array_) {
        zlang_parser_advance(parser);
        _is_array_k = true;
        while (zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_) {
            if (_rank_k >= ZLANG_ARRAY_MAX_RANK) {
                zlang_parser_unsupported(parser, "array rank exceeds the supported limit");
                return false;
            }
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_integer_literal_) {
                if (_rank_k != 0U) {
                    zlang_parser_unsupported(parser, "only the first array extent may be inferred");
                    return false;
                }
                _has_explicit_extents_k = false;
                _extents_k[_rank_k++] = 0U;
            } else {
                const uint64_t _extent_k = (uint64_t)zlang_parser_current(parser)->integer_value_;
                if (_extent_k == 0U || _extent_k > UINT32_MAX) {
                    zlang_parser_unsupported(parser, "array extent must fit in uint32_t");
                    return false;
                }
                _extents_k[_rank_k++] = (uint32_t)_extent_k;
                zlang_parser_advance(parser);
            }
            if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                     "expected ']' after array extent")) {
                return false;
            }
        }
    }

    bool _is_element_heap_k = false;
    bool _is_element_unique_heap_k = false;
    bool _is_element_shared_heap_k = false;
    if (_is_array_k && (zlang_parser_current(parser)->kind_ == zlang_token_unique_ ||
                        zlang_parser_current(parser)->kind_ == zlang_token_shared_)) {
        _is_element_unique_heap_k = zlang_parser_current(parser)->kind_ == zlang_token_unique_;
        _is_element_shared_heap_k = !_is_element_unique_heap_k;
        zlang_parser_advance(parser);
    }
    if (_is_array_k && zlang_parser_current(parser)->kind_ == zlang_token_heap_) {
        if (!_is_element_unique_heap_k && !_is_element_shared_heap_k) {
            (void)zlang_diagnostics_add(
                parser->diagnostics_, ZLANG_DIAGNOSTIC_HEAP_OWNERSHIP_REQUIRED,
                zlang_parser_current(parser)->line_, zlang_parser_current(parser)->column_,
                "heap requires unique or shared ownership");
            return false;
        }
        _is_element_heap_k = true;
        zlang_parser_advance(parser);
    } else if (_is_element_unique_heap_k || _is_element_shared_heap_k) {
        zlang_parser_unsupported(parser, "unique and shared require heap storage");
        return false;
    }
    const zlang_token_t *const _type_k = zlang_parser_current(parser);
    if (!_has_element_type_k) {
        _has_element_type_k = zlang_parser_is_declaration_type(parser, _type_k) ||
                              zlang_parser_is_active_generic_parameter(parser, _type_k);
    }
    char _view_type_k[ZLANG_GENERIC_NAME_CAPACITY];
    if (_is_view_k && !_has_element_type_k) {
        _has_element_type_k = true;
        _element_type_k = "auto";
    }
    if (_has_element_type_k && (_element_type_k == NULL || strcmp(_element_type_k, "auto") != 0) &&
        !_is_view_k) {
        if (!zlang_parser_parse_type_reference(parser, &_element_type_k, false)) {
            return false;
        }
    }
    if (!_has_element_type_k && !_is_array_k) {
        zlang_parser_unsupported(parser, "expected a declaration type");
        return false;
    }

    const bool _is_string_k = _has_element_type_k && zlang_token_is(_type_k, "string");
    bool _has_element_capacity_k = false;
    uint32_t _element_capacity_k = 0U;
    if (zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_) {
        zlang_parser_advance(parser);
        if (zlang_parser_current(parser)->kind_ != zlang_token_integer_literal_) {
            zlang_parser_unsupported(parser, "type capacity must be an int32 literal");
            return false;
        }
        _element_capacity_k = (uint32_t)zlang_parser_current(parser)->integer_value_;
        _has_element_capacity_k = true;
        zlang_parser_advance(parser);
        if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                 "expected ']' after type capacity")) {
            return false;
        }
        if (!_is_string_k) {
            zlang_parser_unsupported(parser, "type capacity is only valid for string");
            return false;
        }
    }

    if (_is_view_k && !_has_explicit_view_type_k && _has_element_type_k &&
        _element_type_k != NULL && strcmp(_element_type_k, "auto") != 0) {
        if (!zlang_generic_build_name("view", &_element_type_k, 1U, _view_type_k,
                                      sizeof(_view_type_k))) {
            zlang_parser_unsupported(parser, "view type name is too long");
            return false;
        }
        const size_t _length_k = strlen(_view_type_k) + 1U;
        if (_length_k >= parser->lexer_.scratch_capacity_ - parser->lexer_.scratch_length_) {
            zlang_parser_unsupported(parser, "scratch buffer too small");
            return false;
        }
        char *const _stored_k = parser->lexer_.scratch_ + parser->lexer_.scratch_length_;
        memcpy(_stored_k, _view_type_k, _length_k);
        parser->lexer_.scratch_length_ += _length_k;
        _element_type_k = _stored_k;
    }

    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a declaration name")) {
        return false;
    }
    if (zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_ && !_is_string_k) {
        zlang_parser_unsupported(parser, "array syntax uses a leading array[N] modifier");
        return false;
    }

    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t *const _statement_ptr_k = &parser->statements_[_statement_k];
    _statement_ptr_k->type_name_ = _has_element_type_k ? _element_type_k : NULL;
    _statement_ptr_k->is_view_ = _is_view_k;
    _statement_ptr_k->is_auto_ =
        _has_element_type_k &&
        (zlang_token_is(_type_k, "auto") || strcmp(_element_type_k, "auto") == 0 ||
         (_element_type_k != NULL &&
          (strstr(_element_type_k, "<auto") != NULL || strstr(_element_type_k, ",auto") != NULL)));
    _statement_ptr_k->name_ = _name_k->text_;
    _statement_ptr_k->line_ = _start_k->line_;
    _statement_ptr_k->column_ = _start_k->column_;
    _statement_ptr_k->kind_ =
        _is_array_k ? zlang_statement_array_declaration_ : zlang_statement_declaration_;
    _statement_ptr_k->is_const_ = _is_const_k;
    _statement_ptr_k->storage_ = _storage_k;
    _statement_ptr_k->storage_name_ = _storage_name_k;
    _statement_ptr_k->is_element_unique_heap_ = _is_element_unique_heap_k;
    _statement_ptr_k->is_element_shared_heap_ = _is_element_shared_heap_k;
    _statement_ptr_k->is_unique_heap_ = _is_unique_heap_k;
    _statement_ptr_k->is_shared_heap_ = _is_shared_heap_k;
    _statement_ptr_k->is_weak_heap_ = _is_weak_heap_k;
    _statement_ptr_k->is_thread_local_ = _is_thread_local_k;
    _statement_ptr_k->rank_ = _rank_k;
    for (uint32_t _index = 0U; _index < _rank_k; ++_index) {
        _statement_ptr_k->extents_[_index] = _extents_k[_index];
    }
    uint64_t _capacity_k = 1U;
    for (uint32_t _index = 0U; _index < _rank_k; ++_index) {
        _capacity_k *= (uint64_t)_extents_k[_index];
        if (_capacity_k > UINT32_MAX) {
            zlang_parser_unsupported(parser, "array total size exceeds uint32_t");
            return false;
        }
    }
    _statement_ptr_k->capacity_ = _is_array_k ? (uint32_t)_capacity_k : _element_capacity_k;
    _statement_ptr_k->has_explicit_capacity_ =
        _is_array_k ? _has_explicit_extents_k : _has_element_capacity_k;
    _statement_ptr_k->is_inferred_ = _is_array_k && !_has_explicit_extents_k;
    _statement_ptr_k->use_canonical_type_ = _statement_ptr_k->is_inferred_;
    _statement_ptr_k->element_capacity_ = _element_capacity_k;
    _statement_ptr_k->has_element_capacity_ = _has_element_capacity_k;
    _statement_ptr_k->is_element_heap_ = _is_element_heap_k;

    if (_is_string_k && !_is_array_k) {
        zlang_parser_remember_string(parser, _name_k->text_);
    }

    if (zlang_parser_current(parser)->kind_ == zlang_token_left_paren_ ||
        zlang_parser_current(parser)->kind_ == zlang_token_colon_) {
        parser->statement_count_--;
        return false;
    }
    if (_is_array_k && !_has_explicit_extents_k) {
        zlang_parser_unsupported(parser, "local arrays require explicit extents");
        return false;
    }
    if (!parser->parsing_struct_field_ && !parser->parsing_for_init_ &&
        _storage_k == zlang_storage_kind_unspecified_) {
        zlang_parser_unsupported(parser,
                                 "declaration requires explicit stack, static or heap storage");
        return false;
    }
    if (zlang_parser_current(parser)->kind_ == zlang_token_equal_) {
        zlang_parser_advance(parser);
        if (zlang_parser_current(parser)->kind_ == zlang_token_move_) {
            _statement_ptr_k->is_move_expression_ = true;
            zlang_parser_advance(parser);
        }
        if (_is_array_k && zlang_parser_current(parser)->kind_ == zlang_token_left_brace_) {
            _statement_ptr_k->initializer_start_ = parser->expression_count_;
            uint32_t _initializer_extents_k[ZLANG_ARRAY_MAX_RANK] = {0};
            if (!zlang_parse_array_initializer(parser, _statement_ptr_k, 0U,
                                               _initializer_extents_k)) {
                return false;
            }
            for (uint32_t _axis = 0U; _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
                _statement_ptr_k->initializer_extents_[_axis] = _initializer_extents_k[_axis];
            }
            _statement_ptr_k->initializer_count_ =
                parser->expression_count_ - _statement_ptr_k->initializer_start_;
            if (!_statement_ptr_k->has_explicit_capacity_) {
                uint32_t _inferred_rank_k = 0U;
                uint64_t _inferred_capacity_k = 1U;
                for (uint32_t _axis = 0U; _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
                    if (_initializer_extents_k[_axis] == 0U) {
                        break;
                    }
                    _inferred_rank_k = _axis + 1U;
                    _inferred_capacity_k *= _initializer_extents_k[_axis];
                }
                if (_inferred_rank_k == 0U) {
                    (void)zlang_diagnostics_add(
                        parser->diagnostics_, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE, _start_k->line_,
                        _start_k->column_, "array initializer cannot be empty");
                    return false;
                }
                _statement_ptr_k->rank_ = _inferred_rank_k;
                for (uint32_t _axis = 0U; _axis < _inferred_rank_k; ++_axis) {
                    _statement_ptr_k->extents_[_axis] = _initializer_extents_k[_axis];
                }
                _statement_ptr_k->capacity_ = (uint32_t)_inferred_capacity_k;
            }
        } else if (!zlang_parse_expression(parser, &_statement_ptr_k->expression_)) {
            return false;
        }
    }
    return zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after declaration");
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_struct(zlang_parser_t *parser) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a struct name")) {
        return false;
    }
    const char *_generic_parameters_k[ZLANG_GENERIC_PARAMETER_CAPACITY];
    const char *_generic_constraints_k[ZLANG_GENERIC_PARAMETER_CAPACITY][4] = {{NULL}};
    size_t _generic_constraint_counts_k[ZLANG_GENERIC_PARAMETER_CAPACITY] = {0};
    size_t _generic_parameter_count_k = 0U;
    if (!zlang_parser_parse_generic_parameters(parser, _generic_parameters_k,
                                               &_generic_parameter_count_k, _generic_constraints_k,
                                               _generic_constraint_counts_k)) {
        return false;
    }
    const char *_base_name_k = NULL;
    if (zlang_parser_current(parser)->kind_ == zlang_token_colon_) {
        zlang_parser_advance(parser);
        const zlang_token_t *const _base_k = zlang_parser_current(parser);
        if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a base struct name")) {
            return false;
        }
        _base_name_k = _base_k->text_;
    }
    size_t _uses_count_k = 0U;
    const char *_uses_names_k[4] = {NULL};
    size_t _implements_count_k = 0U;
    const char *_implements_names_k[4] = {NULL};
    if (zlang_parser_current(parser)->kind_ == zlang_token_implements_) {
        zlang_parser_advance(parser);
        for (;;) {
            const zlang_token_t *const _interface_k = zlang_parser_current(parser);
            if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                     "expected an interface name")) {
                return false;
            }
            if (_implements_count_k >= 4U) {
                zlang_parser_unsupported(parser, "interface capacity exceeded");
                return false;
            }
            _implements_names_k[_implements_count_k++] = _interface_k->text_;
            if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
                break;
            }
            zlang_parser_advance(parser);
        }
    }
    if (!zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{' after struct header")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_struct_;
    parser->statements_[_statement_k].name_ = _name_k->text_;
    parser->statements_[_statement_k].base_name_ = _base_name_k;
    for (size_t _trait = 0U; _trait < _uses_count_k; ++_trait) {
        parser->statements_[_statement_k].uses_names_[_trait] = _uses_names_k[_trait];
    }
    parser->statements_[_statement_k].uses_count_ = _uses_count_k;
    for (size_t _interface = 0U; _interface < _implements_count_k; ++_interface) {
        parser->statements_[_statement_k].implements_names_[_interface] =
            _implements_names_k[_interface];
    }
    parser->statements_[_statement_k].implements_count_ = _implements_count_k;
    parser->statements_[_statement_k].is_generic_ = _generic_parameter_count_k > 0U;
    parser->statements_[_statement_k].generic_parameter_count_ = _generic_parameter_count_k;
    for (size_t _generic = 0U; _generic < _generic_parameter_count_k; ++_generic) {
        parser->statements_[_statement_k].generic_parameters_[_generic] =
            _generic_parameters_k[_generic];
        parser->statements_[_statement_k].generic_constraint_counts_[_generic] =
            _generic_constraint_counts_k[_generic];
        for (size_t _constraint = 0U; _constraint < _generic_constraint_counts_k[_generic];
             ++_constraint) {
            parser->statements_[_statement_k].generic_constraint_names_[_generic][_constraint] =
                _generic_constraints_k[_generic][_constraint];
        }
    }
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    const size_t _member_start_k = parser->statement_count_;
    const char *_previous_generic_k[ZLANG_GENERIC_PARAMETER_CAPACITY];
    const size_t _previous_generic_count_k = parser->active_generic_parameter_count_;
    for (size_t _slot = 0U; _slot < ZLANG_GENERIC_PARAMETER_CAPACITY; ++_slot) {
        _previous_generic_k[_slot] = parser->active_generic_parameters_[_slot];
    }
    if (_generic_parameter_count_k > 0U) {
        for (size_t _slot = 0U; _slot < _generic_parameter_count_k; ++_slot) {
            parser->active_generic_parameters_[_slot] = _generic_parameters_k[_slot];
        }
        parser->active_generic_parameter_count_ = _generic_parameter_count_k;
    }
    while (zlang_parser_current(parser)->kind_ != zlang_token_right_brace_ &&
           zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
        const zlang_token_kind_t _kind_k = zlang_parser_current(parser)->kind_;
        bool _member_ok_k = false;
        if (_kind_k == zlang_token_use_) {
            zlang_parser_advance(parser);
            for (;;) {
                const zlang_token_t *const _trait_k = zlang_parser_current(parser);
                if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                         "expected a trait name")) {
                    return false;
                }
                if (_uses_count_k >= 4U) {
                    zlang_parser_unsupported(parser, "trait capacity exceeded");
                    return false;
                }
                _uses_names_k[_uses_count_k++] = _trait_k->text_;
                parser->statements_[_statement_k].uses_names_[_uses_count_k - 1U] = _trait_k->text_;
                parser->statements_[_statement_k].uses_count_ = _uses_count_k;
                if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
                    break;
                }
                zlang_parser_advance(parser);
            }
            if (!zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after use")) {
                return false;
            }
            continue;
        }
        if (_kind_k == zlang_token_constructor_) {
            _member_ok_k = zlang_parse_function(parser, _name_k->text_, false, true, false);
        } else if (_kind_k == zlang_token_static_) {
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_function_) {
                zlang_parser_unsupported(parser, "expected 'function' after 'static'");
                return false;
            }
            _member_ok_k = zlang_parse_function(parser, _name_k->text_, true, false, false);
        } else if (_kind_k == zlang_token_function_) {
            _member_ok_k = zlang_parse_function(parser, _name_k->text_, false, false, false);
        } else if (zlang_parser_starts_declaration(parser)) {
            parser->parsing_struct_field_ = true;
            _member_ok_k = zlang_parse_declaration(parser);
            parser->parsing_struct_field_ = false;
            if (!_member_ok_k) {
                return false;
            }
        } else {
            zlang_parser_unsupported(parser, "expected a struct field or method");
            return false;
        }
        if (!_member_ok_k) {
            return false;
        }
    }
    parser->statements_[_statement_k].body_start_ = _member_start_k;
    parser->statements_[_statement_k].body_count_ = parser->statement_count_ - _member_start_k;
    for (size_t _slot = 0U; _slot < ZLANG_GENERIC_PARAMETER_CAPACITY; ++_slot) {
        parser->active_generic_parameters_[_slot] = _previous_generic_k[_slot];
    }
    parser->active_generic_parameter_count_ = _previous_generic_count_k;
    for (size_t _member = _member_start_k; _member < parser->statement_count_; ++_member) {
        if (parser->statements_[_member].kind_ == zlang_statement_array_declaration_) {
            parser->statements_[_member].use_canonical_type_ = true;
        }
    }
    return zlang_parser_expect(parser, zlang_token_right_brace_,
                               "expected '}' after struct fields");
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_interface(zlang_parser_t *parser) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected an interface name")) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_left_brace_,
                             "expected '{' after interface name")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_interface_;
    parser->statements_[_statement_k].name_ = _name_k->text_;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    const size_t _member_start_k = parser->statement_count_;
    while (zlang_parser_current(parser)->kind_ != zlang_token_right_brace_ &&
           zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
        bool _member_ok_k = false;
        if (zlang_parser_current(parser)->kind_ == zlang_token_function_) {
            _member_ok_k = zlang_parse_function_signature(parser, _name_k->text_);
        } else if (zlang_parser_starts_declaration(parser)) {
            parser->parsing_struct_field_ = true;
            _member_ok_k = zlang_parse_declaration(parser);
            parser->parsing_struct_field_ = false;
        } else {
            zlang_parser_unsupported(parser, "expected an interface field or method signature");
            return false;
        }
        if (!_member_ok_k) {
            return false;
        }
    }
    parser->statements_[_statement_k].body_start_ = _member_start_k;
    parser->statements_[_statement_k].body_count_ = parser->statement_count_ - _member_start_k;
    return zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after interface");
}

static bool zlang_parse_trait(zlang_parser_t *parser) { // NOLINT(misc-no-recursion)
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a trait name")) {
        return false;
    }
    size_t _requires_count_k = 0U;
    const char *_require_names_k[4] = {NULL};
    if (zlang_parser_current(parser)->kind_ == zlang_token_requires_) {
        zlang_parser_advance(parser);
        for (;;) {
            const zlang_token_t *const _interface_k = zlang_parser_current(parser);
            if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                     "expected a required interface name")) {
                return false;
            }
            if (_requires_count_k >= 4U) {
                zlang_parser_unsupported(parser, "trait requirement capacity exceeded");
                return false;
            }
            _require_names_k[_requires_count_k++] = _interface_k->text_;
            ++_requires_count_k;
            if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
                break;
            }
            zlang_parser_advance(parser);
        }
    }
    if (!zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{' after trait header")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_trait_;
    parser->statements_[_statement_k].name_ = _name_k->text_;
    for (size_t _requirement = 0U; _requirement < _requires_count_k; ++_requirement) {
        parser->statements_[_statement_k].requires_names_[_requirement] =
            _require_names_k[_requirement];
    }
    parser->statements_[_statement_k].requires_count_ = _requires_count_k;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    const size_t _member_start_k = parser->statement_count_;
    while (zlang_parser_current(parser)->kind_ != zlang_token_right_brace_ &&
           zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
        const zlang_token_kind_t _kind_k = zlang_parser_current(parser)->kind_;
        bool _member_ok_k = false;
        if (_kind_k == zlang_token_static_) {
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_function_) {
                zlang_parser_unsupported(parser, "expected 'function' after 'static'");
                return false;
            }
            _member_ok_k = zlang_parse_function(parser, _name_k->text_, true, false, false);
        } else if (_kind_k == zlang_token_function_) {
            _member_ok_k = zlang_parse_function(parser, _name_k->text_, false, false, false);
        } else {
            zlang_parser_unsupported(parser, "expected a trait method");
            return false;
        }
        if (!_member_ok_k) {
            return false;
        }
    }
    parser->statements_[_statement_k].body_start_ = _member_start_k;
    parser->statements_[_statement_k].body_count_ = parser->statement_count_ - _member_start_k;
    return zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after trait");
}

static bool zlang_parse_enum(zlang_parser_t *parser) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected an enum name")) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{' after enum name")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_enum_;
    parser->statements_[_statement_k].name_ = _name_k->text_;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    const size_t _item_start_k = parser->expression_count_;
    uint32_t _value_k = 0U;
    while (zlang_parser_current(parser)->kind_ == zlang_token_identifier_) {
        const zlang_token_t *const _item_k = zlang_parser_current(parser);
        zlang_parser_advance(parser);
        const size_t _expression_k = zlang_parser_add_expression(parser);
        if (_expression_k == ZLANG_NO_EXPRESSION) {
            return false;
        }
        parser->expressions_[_expression_k].kind_ = zlang_expression_enum_item_;
        parser->expressions_[_expression_k].name_ = _item_k->text_;
        parser->expressions_[_expression_k].integer_value_ = (int32_t)_value_k++;
        parser->expressions_[_expression_k].line_ = _item_k->line_;
        parser->expressions_[_expression_k].column_ = _item_k->column_;
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    parser->statements_[_statement_k].initializer_start_ = _item_start_k;
    parser->statements_[_statement_k].initializer_count_ =
        parser->expression_count_ - _item_start_k;
    return zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after enum values");
}

static bool zlang_parse_variant(zlang_parser_t *parser) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a variant name")) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_equal_, "expected '=' after variant name")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_variant_;
    parser->statements_[_statement_k].name_ = _name_k->text_;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    const size_t _constructor_start_k = parser->statement_count_;
    uint32_t _tag_k = 1U;
    for (;;) {
        if (_tag_k > 4U) {
            zlang_parser_unsupported(parser, "variant constructor capacity exceeded");
            return false;
        }
        const zlang_token_t *const _constructor_k = zlang_parser_current(parser);
        if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                 "expected a variant constructor name")) {
            return false;
        }
        if (!zlang_parser_expect(parser, zlang_token_left_paren_,
                                 "expected '(' after variant constructor")) {
            return false;
        }
        const size_t _parameter_start_k = parser->parameter_count_;
        while (zlang_parser_current(parser)->kind_ != zlang_token_right_paren_ &&
               zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
            if (parser->parameter_count_ >= parser->parameter_capacity_ ||
                parser->parameter_count_ - _parameter_start_k >= 4U) {
                zlang_parser_unsupported(parser, "variant payload capacity exceeded");
                return false;
            }
            const char *_type_k = NULL;
            if (!zlang_parser_parse_type_reference(parser, &_type_k, false)) {
                return false;
            }
            const zlang_token_t *const _field_k = zlang_parser_current(parser);
            if (!zlang_parser_expect(parser, zlang_token_identifier_,
                                     "expected a variant payload field name")) {
                return false;
            }
            zlang_parameter_t *const _parameter_k =
                &parser->parameters_[parser->parameter_count_++];
            memset(_parameter_k, 0, sizeof(*_parameter_k));
            _parameter_k->type_name_ = _type_k;
            _parameter_k->name_ = _field_k->text_;
            _parameter_k->line_ = _constructor_k->line_;
            _parameter_k->column_ = _constructor_k->column_;
            if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
                break;
            }
            zlang_parser_advance(parser);
        }
        if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                                 "expected ')' after variant payload")) {
            return false;
        }
        const size_t _constructor_statement_k = zlang_parser_add_statement(parser);
        if (_constructor_statement_k == (size_t)-1) {
            return false;
        }
        parser->statements_[_constructor_statement_k].kind_ = zlang_statement_variant_constructor_;
        parser->statements_[_constructor_statement_k].name_ = _constructor_k->text_;
        parser->statements_[_constructor_statement_k].owner_name_ = _name_k->text_;
        parser->statements_[_constructor_statement_k].parameter_start_ = _parameter_start_k;
        parser->statements_[_constructor_statement_k].parameter_count_ =
            parser->parameter_count_ - _parameter_start_k;
        parser->statements_[_constructor_statement_k].expression_ = (size_t)_tag_k++;
        parser->statements_[_constructor_statement_k].line_ = _constructor_k->line_;
        parser->statements_[_constructor_statement_k].column_ = _constructor_k->column_;
        if (zlang_parser_current(parser)->kind_ != zlang_token_pipe_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    parser->statements_[_statement_k].body_start_ = _constructor_start_k;
    parser->statements_[_statement_k].body_count_ = parser->statement_count_ - _constructor_start_k;
    return zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after variant");
}

static bool zlang_parse_header_expression(zlang_parser_t *parser, size_t statement) {
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after keyword")) {
        return false;
    }
    if (!zlang_parse_expression(parser, &parser->statements_[statement].expression_)) {
        return false;
    }
    return zlang_parser_expect(parser, zlang_token_right_paren_, "expected ')' after expression");
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_if(zlang_parser_t *parser) {
    zlang_parser_advance(parser);
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_if_;
    parser->statements_[_statement_k].line_ = zlang_parser_current(parser)->line_;
    parser->statements_[_statement_k].column_ = zlang_parser_current(parser)->column_;
    if (!zlang_parse_header_expression(parser, _statement_k)) {
        return false;
    }

    const size_t _body_start_k = parser->statement_count_;
    if (!zlang_parse_block(parser, _statement_k)) { // NOLINT(misc-no-recursion)
        return false;
    }
    const size_t _body_count_k = parser->statement_count_ - _body_start_k;
    parser->statements_[_statement_k].body_start_ = _body_start_k;
    parser->statements_[_statement_k].body_count_ = _body_count_k;

    if (zlang_parser_current(parser)->kind_ == zlang_token_else_) {
        zlang_parser_advance(parser);
        const size_t _else_start_k = parser->statement_count_;
        size_t _else_count_k = 0U;
        if (zlang_parser_current(parser)->kind_ == zlang_token_if_) {
            if (!zlang_parse_if(parser)) { // NOLINT(misc-no-recursion)
                return false;
            }
            _else_count_k = 1U;
        } else {
            if (!zlang_parser_expect(parser, zlang_token_left_brace_,
                                     "expected '{' or 'if' after else")) {
                return false;
            }
            if (!zlang_parse_statements(parser) ||
                !zlang_parser_expect(parser, zlang_token_right_brace_,
                                     "expected '}' after else block")) {
                return false;
            }
            _else_count_k = parser->statement_count_ - _else_start_k;
        }
        parser->statements_[_statement_k].else_start_ = _else_start_k;
        parser->statements_[_statement_k].else_count_ = _else_count_k;
    }
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_simple_block_statement(zlang_parser_t *parser,
                                               const zlang_statement_kind_t kind) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = kind;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    if (!zlang_parse_header_expression(parser, _statement_k)) {
        return false;
    }
    const size_t _body_start_k = parser->statement_count_;
    if (!zlang_parse_block(parser, _statement_k)) { // NOLINT(misc-no-recursion)
        return false;
    }
    parser->statements_[_statement_k].body_start_ = _body_start_k;
    parser->statements_[_statement_k].body_count_ = parser->statement_count_ - _body_start_k;
    return true;
}

static const zlang_ast_statement_t *zlang_parser_find_array(const zlang_parser_t *parser,
                                                            const char *name) {
    for (size_t _index = 0U; _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &parser->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_array_declaration_ &&
            _statement_k->name_ != NULL && strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static const char *zlang_parser_sequence_type(const zlang_parser_t *parser, const char *name) {
    const zlang_ast_statement_t *const _statement_k = zlang_parser_find_array(parser, name);
    return _statement_k != NULL && _statement_k->type_name_ != NULL ? _statement_k->type_name_
                                                                    : "int32";
}

static uint32_t zlang_parser_array_rank(const zlang_parser_t *parser, const char *name) {
    const zlang_ast_statement_t *const _statement_k = zlang_parser_find_array(parser, name);
    return _statement_k != NULL ? _statement_k->rank_ : 0U;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_foreach(zlang_parser_t *parser) {
    zlang_parser_advance(parser);
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after foreach")) {
        return false;
    }
    const zlang_token_t *_names_k[ZLANG_ARRAY_MAX_RANK] = {0};
    size_t _name_count_k = 0U;
    for (;;) {
        if (_name_count_k >= ZLANG_ARRAY_MAX_RANK) {
            zlang_parser_unsupported(parser, "too many foreach names");
            return false;
        }
        _names_k[_name_count_k++] = zlang_parser_current(parser);
        if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected an iteration name")) {
            return false;
        }
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    if (!zlang_parser_expect(parser, zlang_token_in_, "expected 'in' in foreach")) {
        return false;
    }
    size_t _range_k = ZLANG_NO_EXPRESSION;
    const zlang_token_t *const _iterable_k = zlang_parser_current(parser);
    const bool _range_kind_k = _iterable_k->kind_ == zlang_token_integer_literal_ ||
                               _iterable_k->kind_ == zlang_token_identifier_;
    if (!_range_kind_k) {
        zlang_parser_unsupported(parser, "expected an array name or range");
        return false;
    }
    if (!zlang_parse_expression(parser, &_range_k)) {
        return false;
    }
    const bool _is_range_k = _range_k < parser->expression_count_ &&
                             parser->expressions_[_range_k].kind_ == zlang_expression_range_;
    if (!_is_range_k && _iterable_k->kind_ != zlang_token_identifier_) {
        zlang_parser_unsupported(parser, "expected an array name or range");
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_right_paren_, "expected ')' in foreach")) {
        return false;
    }

    const uint32_t _array_rank_k =
        _is_range_k ? 0U : zlang_parser_array_rank(parser, _iterable_k->text_);
    const bool _coordinates_k = _array_rank_k > 1U && _name_count_k == _array_rank_k;
    if (_array_rank_k > 1U && !_coordinates_k) {
        zlang_parser_unsupported(parser,
                                 "foreach over a multidimensional array needs one name per axis");
        return false;
    }
    if (!_coordinates_k && _name_count_k > 2U) {
        zlang_parser_unsupported(parser, "foreach expects index and item, or one item name");
        return false;
    }
    if (_is_range_k && _name_count_k > 2U) {
        zlang_parser_unsupported(parser, "foreach over a range expects one index name");
        return false;
    }

    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t *const _statement_k_k = &parser->statements_[_statement_k];
    _statement_k_k->kind_ = zlang_statement_foreach_;
    _statement_k_k->type_name_ =
        _is_range_k ? "uint32" : zlang_parser_sequence_type(parser, _iterable_k->text_);
    _statement_k_k->iterable_name_ = _is_range_k ? NULL : _iterable_k->text_;
    _statement_k_k->expression_ = _is_range_k ? _range_k : ZLANG_NO_EXPRESSION;
    _statement_k_k->line_ = _names_k[0]->line_;
    _statement_k_k->column_ = _names_k[0]->column_;
    if (_coordinates_k) {
        _statement_k_k->foreach_rank_ = (uint32_t)_name_count_k;
        for (size_t _name = 0U; _name < _name_count_k; ++_name) {
            _statement_k_k->foreach_names_[_name] = _names_k[_name]->text_;
        }
    } else {
        _statement_k_k->name_ = _names_k[_name_count_k - 1U]->text_;
        if (_name_count_k == 2U) {
            _statement_k_k->index_name_ = _names_k[0]->text_;
        }
    }

    const size_t _body_start_k = parser->statement_count_;
    if (!zlang_parse_block(parser, _statement_k)) { // NOLINT(misc-no-recursion)
        return false;
    }
    _statement_k_k->body_start_ = _body_start_k;
    _statement_k_k->body_count_ = parser->statement_count_ - _body_start_k;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_function_signature(zlang_parser_t *parser, const char *owner) {
    zlang_parser_advance(parser);
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a method name")) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after method name")) {
        return false;
    }
    const size_t _parameter_start_k = parser->parameter_count_;
    while (zlang_parser_current(parser)->kind_ != zlang_token_right_paren_ &&
           zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
        if (parser->parameter_count_ >= parser->parameter_capacity_) {
            zlang_parser_unsupported(parser, "parameter capacity exceeded");
            return false;
        }
        bool _is_const_k = false;
        /* A parameter is a binding mode followed by the tail a declaration has. */
        const zlang_token_kind_t _mode_kind_k = zlang_parser_current(parser)->kind_;
        if (_mode_kind_k != zlang_token_clone_ && _mode_kind_k != zlang_token_reference_) {
            zlang_parser_unsupported(parser, "expected 'clone' or 'reference' parameter qualifier");
            return false;
        }
        const bool _is_reference_k = _mode_kind_k == zlang_token_reference_;
        zlang_parser_advance(parser);
        /* `stack` states where the binding lives, so the stack limit becomes a contract the
           signature can be checked against. */
        zlang_storage_kind_t _storage_k = zlang_storage_kind_unspecified_;
        for (;;) {
            if (zlang_parser_current(parser)->kind_ == zlang_token_const_) {
                _is_const_k = true;
                zlang_parser_advance(parser);
                continue;
            }
            if (zlang_parser_current(parser)->kind_ == zlang_token_stack_) {
                if (_storage_k != zlang_storage_kind_unspecified_) {
                    zlang_parser_unsupported(parser, "a parameter has one storage qualifier");
                    return false;
                }
                _storage_k = zlang_storage_kind_stack_;
                zlang_parser_advance(parser);
                continue;
            }
            break;
        }
        /* `unique heap`, `shared heap` and `weak heap` state who owns the handle the callee
           receives. */
        zlang_ownership_kind_t _parameter_ownership_k = zlang_ownership_none_;
        const zlang_token_kind_t _owner_kind_k = zlang_parser_current(parser)->kind_;
        if (_owner_kind_k == zlang_token_unique_ || _owner_kind_k == zlang_token_shared_ ||
            _owner_kind_k == zlang_token_weak_) {
            _parameter_ownership_k = zlang_parser_ownership_of(_owner_kind_k);
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_heap_) {
                zlang_parser_unsupported(parser, "unique, shared and weak require heap storage");
                return false;
            }
            zlang_parser_advance(parser);
        }
        const zlang_token_t *const _type_k = zlang_parser_current(parser);
        const bool _is_array_type_k = _type_k->kind_ == zlang_token_array_;
        const bool _is_view_type_k = _type_k->kind_ == zlang_token_view_;
        const char *_parameter_type_k = NULL;
        if (_is_array_type_k) {
            if (!zlang_parser_parse_typed_array(parser, &_parameter_type_k)) {
                return false;
            }
        } else if (_is_view_type_k) {
            if (!zlang_parser_parse_view_type(parser, &_parameter_type_k)) {
                return false;
            }
        } else if (!zlang_parser_parse_type_reference(parser, &_parameter_type_k, false)) {
            return false;
        }
        const zlang_token_t *const _parameter_name_k = zlang_parser_current(parser);
        if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a parameter name")) {
            return false;
        }
        zlang_parameter_t *const _parameter_k = &parser->parameters_[parser->parameter_count_++];
        memset(_parameter_k, 0, sizeof(*_parameter_k));
        _parameter_k->type_name_ = _is_array_type_k ? NULL : _parameter_type_k;
        _parameter_k->name_ = _parameter_name_k->text_;
        _parameter_k->is_array_ = _is_array_type_k;
        _parameter_k->is_view_ = _is_view_type_k;
        _parameter_k->line_ = _type_k->line_;
        _parameter_k->column_ = _type_k->column_;
        _parameter_k->is_const_ = _is_const_k;
        _parameter_k->is_reference_ = _is_reference_k;
        _parameter_k->ownership_ = _parameter_ownership_k;
        _parameter_k->is_view_ = zlang_std_is_view_type(_parameter_type_k);
        _parameter_k->storage_ = _storage_k;
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    if (!zlang_parser_expect(parser, zlang_token_right_paren_, "expected ')' after parameters")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t *const _statement_k_k = &parser->statements_[_statement_k];
    memset(_statement_k_k, 0, sizeof(*_statement_k_k));
    _statement_k_k->kind_ = zlang_statement_function_;
    _statement_k_k->name_ = _name_k->text_;
    _statement_k_k->owner_name_ = owner;
    _statement_k_k->type_name_ = "void";
    _statement_k_k->parameter_start_ = _parameter_start_k;
    _statement_k_k->parameter_count_ = parser->parameter_count_ - _parameter_start_k;
    _statement_k_k->expression_ = ZLANG_NO_EXPRESSION;
    _statement_k_k->initializer_statement_ = ZLANG_NO_STATEMENT;
    _statement_k_k->update_expression_ = ZLANG_NO_EXPRESSION;
    _statement_k_k->body_start_ = ZLANG_NO_STATEMENT;
    _statement_k_k->body_count_ = 0U;
    _statement_k_k->line_ = _name_k->line_;
    _statement_k_k->column_ = _name_k->column_;
    if (zlang_parser_current(parser)->kind_ == zlang_token_colon_) {
        zlang_parser_advance(parser);
        if (!zlang_parser_parse_result_type(parser, _statement_k_k)) {
            return false;
        }
    }
    return zlang_parser_expect(parser, zlang_token_semicolon_,
                               "expected ';' after method signature");
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_function(zlang_parser_t *parser, const char *owner, bool is_static,
                                 bool is_constructor, bool is_recursive) {
    zlang_parser_advance(parser);
    const zlang_token_t *_name_k = zlang_parser_current(parser);
    const char *_function_name_k = "constructor";
    if (is_constructor) {
        if (zlang_parser_current(parser)->kind_ != zlang_token_left_paren_) {
            zlang_parser_unsupported(parser, "constructor has no name");
            return false;
        }
    } else {
        if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a function name")) {
            return false;
        }
        _function_name_k = _name_k->text_;
    }
    const char *_generic_parameters_k[ZLANG_GENERIC_PARAMETER_CAPACITY];
    const char *_generic_constraints_k[ZLANG_GENERIC_PARAMETER_CAPACITY][4] = {{NULL}};
    size_t _generic_constraint_counts_k[ZLANG_GENERIC_PARAMETER_CAPACITY] = {0};
    size_t _generic_parameter_count_k = 0U;
    if (!is_constructor && !zlang_parser_parse_generic_parameters(
                               parser, _generic_parameters_k, &_generic_parameter_count_k,
                               _generic_constraints_k, _generic_constraint_counts_k)) {
        return false;
    }
    const char *_previous_generic_k[ZLANG_GENERIC_PARAMETER_CAPACITY];
    const size_t _previous_generic_count_k = parser->active_generic_parameter_count_;
    for (size_t _slot = 0U; _slot < ZLANG_GENERIC_PARAMETER_CAPACITY; ++_slot) {
        _previous_generic_k[_slot] = parser->active_generic_parameters_[_slot];
    }
    if (_generic_parameter_count_k > 0U) {
        for (size_t _slot = 0U; _slot < _generic_parameter_count_k; ++_slot) {
            parser->active_generic_parameters_[_slot] = _generic_parameters_k[_slot];
        }
        parser->active_generic_parameter_count_ = _generic_parameter_count_k;
    }
    const bool _is_main_k = _name_k != NULL && !is_constructor && zlang_token_is(_name_k, "main");
    if (_is_main_k && _generic_parameter_count_k > 0U) {
        zlang_parser_unsupported(parser, "main cannot be generic");
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after function name")) {
        return false;
    }

    const size_t _parameter_start_k = parser->parameter_count_;
    size_t _main_parameter_k = 0U;
    for (;;) {
        const zlang_token_kind_t _qualifier_kind_k = zlang_parser_current(parser)->kind_;
        if (_qualifier_kind_k != zlang_token_const_ && _qualifier_kind_k != zlang_token_clone_ &&
            _qualifier_kind_k != zlang_token_reference_ &&
            _qualifier_kind_k != zlang_token_stack_ && _qualifier_kind_k != zlang_token_array_ &&
            !zlang_parser_is_declaration_type(parser, zlang_parser_current(parser))) {
            break;
        }
        if (parser->parameter_count_ >= parser->parameter_capacity_) {
            zlang_parser_unsupported(parser, "parameter capacity exceeded");
            return false;
        }
        const zlang_token_t *const _start_k = zlang_parser_current(parser);
        bool _is_const_k = false;
        bool _is_reference_k = false;
        zlang_storage_kind_t _parameter_storage_k = zlang_storage_kind_unspecified_;
        zlang_ownership_kind_t _parameter_ownership_k = zlang_ownership_none_;
        if (_is_main_k) {
            if (_qualifier_kind_k == zlang_token_const_ ||
                _qualifier_kind_k == zlang_token_clone_ ||
                _qualifier_kind_k == zlang_token_reference_) {
                zlang_parser_unsupported(parser, "main parameters use implicit binding modes");
                return false;
            }
            _is_reference_k = _main_parameter_k == 1U;
            ++_main_parameter_k;
        } else {
            /* A parameter is a binding mode followed by the same tail a declaration has: `const`,
               storage, type and name. `stack` states where the binding lives, so the stack limit
               becomes a contract the signature can be checked against. */
            const zlang_token_kind_t _mode_kind_k = zlang_parser_current(parser)->kind_;
            if (_mode_kind_k != zlang_token_clone_ && _mode_kind_k != zlang_token_reference_) {
                zlang_parser_unsupported(parser,
                                         "expected 'clone' or 'reference' parameter qualifier");
                return false;
            }
            _is_reference_k = _mode_kind_k == zlang_token_reference_;
            zlang_parser_advance(parser);
            zlang_storage_kind_t _storage_k = zlang_storage_kind_unspecified_;
            for (;;) {
                if (zlang_parser_current(parser)->kind_ == zlang_token_const_) {
                    if (_is_const_k) {
                        zlang_parser_unsupported(parser, "a parameter is const once");
                        return false;
                    }
                    _is_const_k = true;
                    zlang_parser_advance(parser);
                    continue;
                }
                if (zlang_parser_current(parser)->kind_ == zlang_token_stack_) {
                    if (_storage_k != zlang_storage_kind_unspecified_) {
                        zlang_parser_unsupported(parser, "a parameter has one storage qualifier");
                        return false;
                    }
                    _storage_k = zlang_storage_kind_stack_;
                    zlang_parser_advance(parser);
                    continue;
                }
                break;
            }
            _parameter_storage_k = _storage_k;
            /* `unique heap`, `shared heap` and `weak heap` state who owns the handle the callee
               receives. */
            const zlang_token_kind_t _owner_kind_k = zlang_parser_current(parser)->kind_;
            if (_owner_kind_k == zlang_token_unique_ || _owner_kind_k == zlang_token_shared_ ||
                _owner_kind_k == zlang_token_weak_) {
                _parameter_ownership_k = zlang_parser_ownership_of(_owner_kind_k);
                zlang_parser_advance(parser);
                if (zlang_parser_current(parser)->kind_ != zlang_token_heap_) {
                    zlang_parser_unsupported(parser,
                                             "unique, shared and weak require heap storage");
                    return false;
                }
                zlang_parser_advance(parser);
            }
        }
        const zlang_token_t *const _type_k = zlang_parser_current(parser);
        const bool _is_array_type_k = _type_k->kind_ == zlang_token_array_;
        const bool _is_view_type_k = _type_k->kind_ == zlang_token_view_;
        const char *_parameter_type_k = NULL;
        bool _has_explicit_extents_k = false;
        bool _has_parameter_element_capacity_k = false;
        uint32_t _parameter_element_capacity_k = 0U;
        uint32_t _parameter_rank_k = 0U;
        uint32_t _parameter_extents_k[ZLANG_ARRAY_MAX_RANK] = {0};
        if (_is_array_type_k && zlang_parser_current(parser)->kind_ == zlang_token_array_ &&
            parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_bracket_) {
            /* `array[3] int32` states the shape, which makes the signature concrete. */
            zlang_parser_advance(parser);
            while (zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_) {
                if (_parameter_rank_k >= ZLANG_ARRAY_MAX_RANK) {
                    zlang_parser_unsupported(parser, "array rank exceeds the supported rank");
                    return false;
                }
                zlang_parser_advance(parser);
                const zlang_token_t *const _extent_k = zlang_parser_current(parser);
                if (_extent_k->kind_ != zlang_token_integer_literal_ ||
                    _extent_k->integer_value_ <= 0) {
                    zlang_parser_unsupported(parser, "array extent requires a positive literal");
                    return false;
                }
                _parameter_extents_k[_parameter_rank_k++] = (uint32_t)_extent_k->integer_value_;
                zlang_parser_advance(parser);
                if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                         "expected ']' after the array extent")) {
                    return false;
                }
            }
            const char *_element_type_k = NULL;
            if (zlang_parser_current(parser)->kind_ == zlang_token_array_) {
                if (!zlang_parser_parse_typed_array(parser, &_element_type_k)) {
                    return false;
                }
            } else if (zlang_parser_current(parser)->kind_ == zlang_token_view_) {
                if (!zlang_parser_parse_view_type(parser, &_element_type_k)) {
                    return false;
                }
            } else if (!zlang_parser_parse_type_reference(parser, &_element_type_k, false)) {
                return false;
            }
            /* `array[N] string[M]` states the element capacity in the signature. */
            if (_element_type_k != NULL && strcmp(_element_type_k, "string") == 0 &&
                zlang_parser_current(parser)->kind_ == zlang_token_left_bracket_) {
                zlang_parser_advance(parser);
                const zlang_token_t *const _capacity_k = zlang_parser_current(parser);
                if (_capacity_k->kind_ != zlang_token_integer_literal_ ||
                    _capacity_k->integer_value_ <= 0) {
                    zlang_parser_unsupported(parser,
                                             "a string element needs a positive capacity literal");
                    return false;
                }
                _parameter_element_capacity_k = (uint32_t)_capacity_k->integer_value_;
                _has_parameter_element_capacity_k = true;
                zlang_parser_advance(parser);
                if (!zlang_parser_expect(parser, zlang_token_right_bracket_,
                                         "expected ']' after the string element capacity")) {
                    return false;
                }
            }
            _parameter_type_k = _element_type_k;
            _has_explicit_extents_k = true;
        } else if (_is_array_type_k) {
            /* An array signature states its shape; the call sites no longer pick it. */
            zlang_parser_advance(parser);
            if (!zlang_parser_reject_shape_generic_array(parser)) {
                return false;
            }
            zlang_parser_unsupported(parser, "an array signature states its shape: array[N] T");
            return false;
        } else if (_is_view_type_k) {
            if (!zlang_parser_parse_view_type(parser, &_parameter_type_k)) {
                return false;
            }
        } else if (!zlang_parser_parse_type_reference(parser, &_parameter_type_k, false)) {
            return false;
        }
        const zlang_token_t *const _parameter_name_k = zlang_parser_current(parser);
        if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a parameter name")) {
            return false;
        }
        zlang_parameter_t *const _parameter_k = &parser->parameters_[parser->parameter_count_++];
        /* An `array<T>` parameter takes its element type from the call-site shape, so it keeps no
           type of its own; an `array[N] T` parameter states both and keeps the element type. */
        _parameter_k->type_name_ =
            (_is_array_type_k && !_has_explicit_extents_k) ? NULL : _parameter_type_k;
        _parameter_k->name_ = _parameter_name_k->text_;
        _parameter_k->is_array_ = _is_array_type_k;
        _parameter_k->is_view_ = _is_view_type_k;
        _parameter_k->line_ = _start_k->line_;
        _parameter_k->column_ = _start_k->column_;
        _parameter_k->is_const_ = _is_const_k;
        _parameter_k->is_reference_ = _is_reference_k;
        _parameter_k->storage_ = _parameter_storage_k;
        _parameter_k->ownership_ = _parameter_ownership_k;
        _parameter_k->has_explicit_extents_ = _has_explicit_extents_k;
        _parameter_k->has_element_capacity_ = _has_parameter_element_capacity_k;
        _parameter_k->element_capacity_ = _parameter_element_capacity_k;
        memset(_parameter_k->extents_, 0, sizeof(_parameter_k->extents_));
        _parameter_k->rank_ = _has_explicit_extents_k ? _parameter_rank_k : 0U;
        for (uint32_t _axis = 0U; _axis < _parameter_rank_k; ++_axis) {
            _parameter_k->extents_[_axis] = _parameter_extents_k[_axis];
        }
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    if (!zlang_parser_expect(parser, zlang_token_right_paren_, "expected ')' after parameters")) {
        return false;
    }

    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t *const _statement_ptr_k = &parser->statements_[_statement_k];
    _statement_ptr_k->kind_ = zlang_statement_function_;
    _statement_ptr_k->name_ = _function_name_k;
    _statement_ptr_k->is_main_ = _is_main_k;
    _statement_ptr_k->is_static_ = is_static;
    _statement_ptr_k->is_constructor_ = is_constructor;
    _statement_ptr_k->is_recursive_ = is_recursive;
    _statement_ptr_k->owner_name_ = owner;
    _statement_ptr_k->is_generic_ = _generic_parameter_count_k > 0U;
    _statement_ptr_k->generic_parameter_count_ = _generic_parameter_count_k;
    for (size_t _generic = 0U; _generic < _generic_parameter_count_k; ++_generic) {
        _statement_ptr_k->generic_parameters_[_generic] = _generic_parameters_k[_generic];
        _statement_ptr_k->generic_constraint_counts_[_generic] =
            _generic_constraint_counts_k[_generic];
        for (size_t _constraint = 0U; _constraint < _generic_constraint_counts_k[_generic];
             ++_constraint) {
            _statement_ptr_k->generic_constraint_names_[_generic][_constraint] =
                _generic_constraints_k[_generic][_constraint];
        }
    }

    _statement_ptr_k->type_name_ = is_constructor ? owner : "void";
    _statement_ptr_k->parameter_start_ = _parameter_start_k;
    _statement_ptr_k->parameter_count_ = parser->parameter_count_ - _parameter_start_k;
    _statement_ptr_k->line_ = _name_k->line_;
    _statement_ptr_k->column_ = _name_k->column_;
    if (zlang_parser_current(parser)->kind_ == zlang_token_colon_) {
        zlang_parser_advance(parser);
        if (!zlang_parser_parse_result_type(parser, _statement_ptr_k)) {
            return false;
        }
    }

    if (owner == NULL && zlang_parser_current(parser)->kind_ == zlang_token_semicolon_) {
        zlang_parser_advance(parser);
        _statement_ptr_k->is_extern_ = true;
        return true;
    }

    const size_t _body_start_k = parser->statement_count_;
    const bool _body_ok_k = zlang_parse_block(parser, _statement_k);
    for (size_t _slot = 0U; _slot < ZLANG_GENERIC_PARAMETER_CAPACITY; ++_slot) {
        parser->active_generic_parameters_[_slot] = _previous_generic_k[_slot];
    }
    parser->active_generic_parameter_count_ = _previous_generic_count_k;
    if (!_body_ok_k) { // NOLINT(misc-no-recursion)
        return false;
    }
    _statement_ptr_k->body_start_ = _body_start_k;
    _statement_ptr_k->body_count_ = parser->statement_count_ - _body_start_k;
    return true;
}

static bool zlang_parse_return(zlang_parser_t *parser) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_return_;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    if (zlang_parser_current(parser)->kind_ == zlang_token_move_) {
        parser->statements_[_statement_k].is_move_expression_ = true;
        zlang_parser_advance(parser);
    }
    if (zlang_parser_current(parser)->kind_ != zlang_token_semicolon_ &&
        !zlang_parse_expression(parser, &parser->statements_[_statement_k].expression_)) {
        return false;
    }
    return zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after return");
}

static bool zlang_parse_jump_statement(zlang_parser_t *parser, zlang_statement_kind_t kind) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const char *_label_k = NULL;
    if (zlang_parser_current(parser)->kind_ == zlang_token_identifier_) {
        _label_k = zlang_parser_current(parser)->text_;
        zlang_parser_advance(parser);
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = kind;
    parser->statements_[_statement_k].name_ = _label_k;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    return zlang_parser_expect(parser, zlang_token_semicolon_,
                               kind == zlang_statement_break_ ? "expected ';' after break"
                                                              : "expected ';' after continue");
}

static bool zlang_parse_label(zlang_parser_t *parser) {
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    if (!zlang_parser_expect(parser, zlang_token_colon_, "expected ':' after label")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_label_;
    parser->statements_[_statement_k].name_ = _name_k->text_;
    parser->statements_[_statement_k].line_ = _name_k->line_;
    parser->statements_[_statement_k].column_ = _name_k->column_;
    return true;
}

static bool zlang_parse_jump(zlang_parser_t *parser) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    const zlang_token_t *const _name_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_identifier_, "expected a label after jump")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_jump_;
    parser->statements_[_statement_k].name_ = _name_k->text_;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    return zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after jump");
}

static bool zlang_parse_do_while(zlang_parser_t *parser) { // NOLINT(misc-no-recursion)
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    if (!zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{' after do")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_do_while_;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    const size_t _body_start_k = parser->statement_count_;
    if (!zlang_parse_statements(parser)) { // NOLINT(misc-no-recursion)
        return false;
    }
    parser->statements_[_statement_k].body_start_ = _body_start_k;
    parser->statements_[_statement_k].body_count_ = parser->statement_count_ - _body_start_k;
    if (!zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after do body") ||
        !zlang_parser_expect(parser, zlang_token_while_, "expected 'while' after do body") ||
        !zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after do while")) {
        return false;
    }
    if (!zlang_parse_expression(parser, &parser->statements_[_statement_k].expression_)) {
        return false;
    }
    return zlang_parser_expect(parser, zlang_token_right_paren_,
                               "expected ')' after do while condition") &&
           zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after do while");
}

static bool zlang_parse_switch(zlang_parser_t *parser) { // NOLINT(misc-no-recursion)
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after switch")) {
        return false;
    }
    size_t _selector_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_expression(parser, &_selector_k)) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_right_paren_,
                             "expected ')' after switch selector") ||
        !zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{' after switch")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    parser->statements_[_statement_k].kind_ = zlang_statement_switch_;
    parser->statements_[_statement_k].expression_ = _selector_k;
    parser->statements_[_statement_k].line_ = _keyword_k->line_;
    parser->statements_[_statement_k].column_ = _keyword_k->column_;
    const size_t _case_start_k = parser->statement_count_;
    while (zlang_parser_current(parser)->kind_ != zlang_token_right_brace_ &&
           zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
        const zlang_token_t *const _clause_k = zlang_parser_current(parser);
        zlang_statement_kind_t _clause_kind_k = zlang_statement_default_;
        size_t _case_expression_k = ZLANG_NO_EXPRESSION;
        if (_clause_k->kind_ == zlang_token_case_) {
            _clause_kind_k = zlang_statement_case_;
            zlang_parser_advance(parser);
            if (!zlang_parse_expression(parser, &_case_expression_k)) {
                return false;
            }
        } else if (_clause_k->kind_ == zlang_token_default_) {
            zlang_parser_advance(parser);
        } else {
            zlang_parser_unsupported(parser, "expected 'case' or 'default' in switch");
            return false;
        }
        if (!zlang_parser_expect(parser, zlang_token_colon_, "expected ':' after switch clause")) {
            return false;
        }
        const size_t _clause_statement_k = zlang_parser_add_statement(parser);
        if (_clause_statement_k == (size_t)-1) {
            return false;
        }
        parser->statements_[_clause_statement_k].kind_ = _clause_kind_k;
        parser->statements_[_clause_statement_k].expression_ = _case_expression_k;
        parser->statements_[_clause_statement_k].line_ = _clause_k->line_;
        parser->statements_[_clause_statement_k].column_ = _clause_k->column_;
        const size_t _body_start_k = parser->statement_count_;
        ++parser->switch_depth_;
        while (zlang_parser_current(parser)->kind_ != zlang_token_case_ &&
               zlang_parser_current(parser)->kind_ != zlang_token_default_ &&
               zlang_parser_current(parser)->kind_ != zlang_token_right_brace_ &&
               zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
            if (!zlang_parse_statements(parser)) {
                return false;
            }
        }
        --parser->switch_depth_;
        parser->statements_[_clause_statement_k].body_start_ = _body_start_k;
        parser->statements_[_clause_statement_k].body_count_ =
            parser->statement_count_ - _body_start_k;
    }
    parser->statements_[_statement_k].body_start_ = _case_start_k;
    parser->statements_[_statement_k].body_count_ = parser->statement_count_ - _case_start_k;
    return zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after switch");
}

static bool
// NOLINTNEXTLINE(misc-no-recursion)
zlang_parse_for(zlang_parser_t *parser) { // NOLINT(misc-no-recursion)
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after for")) {
        return false;
    }

    size_t _initializer_k = ZLANG_NO_STATEMENT;
    if (zlang_parser_current(parser)->kind_ == zlang_token_semicolon_) {
        zlang_parser_advance(parser);
    } else if (zlang_token_is_type(zlang_parser_current(parser)) ||
               zlang_parser_current(parser)->kind_ == zlang_token_array_ ||
               zlang_parser_current(parser)->kind_ == zlang_token_const_ ||
               zlang_parser_current(parser)->kind_ == zlang_token_stack_ ||
               zlang_parser_current(parser)->kind_ == zlang_token_static_ ||
               zlang_parser_current(parser)->kind_ == zlang_token_heap_ ||
               zlang_parser_current(parser)->kind_ == zlang_token_thread_local_) {
        _initializer_k = parser->statement_count_;
        parser->parsing_for_init_ = true;
        const bool _initializer_ok_k = zlang_parse_declaration(parser);
        parser->parsing_for_init_ = false;
        if (!_initializer_ok_k) {
            return false;
        }
    } else {
        _initializer_k = parser->statement_count_;
        const size_t _statement_k = zlang_parser_add_statement(parser);
        if (_statement_k == (size_t)-1) {
            return false;
        }
        parser->statements_[_statement_k].kind_ = zlang_statement_expression_;
        parser->statements_[_statement_k].line_ = zlang_parser_current(parser)->line_;
        parser->statements_[_statement_k].column_ = zlang_parser_current(parser)->column_;
        if (!zlang_parse_expression(parser, &parser->statements_[_statement_k].expression_) ||
            !zlang_parser_expect(parser, zlang_token_semicolon_,
                                 "expected ';' after for initializer")) {
            return false;
        }
    }

    size_t _condition_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_expression(parser, &_condition_k) ||
        !zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after for condition")) {
        return false;
    }
    size_t _update_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_expression(parser, &_update_k) ||
        !zlang_parser_expect(parser, zlang_token_right_paren_, "expected ')' after for update")) {
        return false;
    }

    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t *const _statement_ptr_k = &parser->statements_[_statement_k];
    _statement_ptr_k->kind_ = zlang_statement_for_;
    _statement_ptr_k->expression_ = _condition_k;
    _statement_ptr_k->update_expression_ = _update_k;
    _statement_ptr_k->initializer_statement_ = _initializer_k;
    _statement_ptr_k->line_ = _keyword_k->line_;
    _statement_ptr_k->column_ = _keyword_k->column_;

    const size_t _body_start_k = parser->statement_count_;
    if (!zlang_parse_block(parser, _statement_k)) { // NOLINT(misc-no-recursion)
        return false;
    }
    _statement_ptr_k->body_start_ = _body_start_k;
    _statement_ptr_k->body_count_ = parser->statement_count_ - _body_start_k;
    return true;
}

static bool zlang_parser_is_import_name(const zlang_token_t *token) {
    if (token == NULL) {
        return false;
    }
    return token->kind_ == zlang_token_identifier_ || token->kind_ == zlang_token_thread_ ||
           token->kind_ == zlang_token_executor_ || token->kind_ == zlang_token_strand_ ||
           token->kind_ == zlang_token_work_guard_ || token->kind_ == zlang_token_timer_ ||
           token->kind_ == zlang_token_spawn_ || token->kind_ == zlang_token_post_ ||
           token->kind_ == zlang_token_after_ || token->kind_ == zlang_token_join_ ||
           token->kind_ == zlang_token_make_strand_;
}

static bool zlang_parse_import(zlang_parser_t *parser) {
    const zlang_token_t *const _start_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_import_, "expected 'import'")) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{' after import")) {
        return false;
    }
    const char *_names_k[ZLANG_CALL_ARGUMENT_CAPACITY];
    size_t _name_count_k = 0U;
    for (;;) {
        const zlang_token_t *const _name_k = zlang_parser_current(parser);
        if (!zlang_parser_is_import_name(zlang_parser_current(parser))) {
            zlang_parser_unsupported(parser, "expected imported function name");
            return false;
        }
        zlang_parser_advance(parser);
        if (_name_count_k >= ZLANG_CALL_ARGUMENT_CAPACITY) {
            zlang_parser_unsupported(parser, "too many imported names");
            return false;
        }
        _names_k[_name_count_k++] = _name_k->text_;
        if (zlang_parser_current(parser)->kind_ != zlang_token_comma_) {
            break;
        }
        zlang_parser_advance(parser);
    }
    if (!zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after imports")) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_from_, "expected 'from' after imports")) {
        return false;
    }
    const zlang_token_t *const _domain_k = zlang_parser_current(parser);
    if (!zlang_parser_expect(parser, zlang_token_string_literal_, "expected a domain string")) {
        return false;
    }
    if (!zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after import")) {
        return false;
    }
    for (size_t _index = 0U; _index < _name_count_k; ++_index) {
        const size_t _statement_k = zlang_parser_add_statement(parser);
        if (_statement_k == (size_t)-1) {
            return false;
        }
        zlang_ast_statement_t *const _import_statement_k = &parser->statements_[_statement_k];
        _import_statement_k->kind_ = zlang_statement_import_;
        _import_statement_k->name_ = _names_k[_index];
        _import_statement_k->type_name_ = _domain_k->text_;
        _import_statement_k->line_ = _start_k->line_;
        _import_statement_k->column_ = _start_k->column_;
    }
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_lock_statement(zlang_parser_t *parser, zlang_statement_kind_t kind) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    if (!zlang_parser_expect(parser, zlang_token_left_paren_, "expected '(' after synchronized")) {
        return false;
    }
    size_t _mutex_k = ZLANG_NO_EXPRESSION;
    if (!zlang_parse_expression(parser, &_mutex_k) ||
        !zlang_parser_expect(parser, zlang_token_right_paren_,
                             "expected ')' after synchronized mutex")) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t *const _statement_k_k = &parser->statements_[_statement_k];
    memset(_statement_k_k, 0, sizeof(*_statement_k_k));
    _statement_k_k->kind_ = kind;
    _statement_k_k->expression_ = _mutex_k;
    _statement_k_k->initializer_statement_ = ZLANG_NO_STATEMENT;
    _statement_k_k->update_expression_ = ZLANG_NO_EXPRESSION;
    _statement_k_k->body_start_ = ZLANG_NO_STATEMENT;
    _statement_k_k->body_count_ = 0U;
    _statement_k_k->else_start_ = ZLANG_NO_STATEMENT;
    _statement_k_k->line_ = _keyword_k->line_;
    _statement_k_k->column_ = _keyword_k->column_;
    const size_t _body_start_k = parser->statement_count_;
    if (!zlang_parse_block(parser, _statement_k)) {
        return false;
    }
    _statement_k_k->body_start_ = _body_start_k;
    _statement_k_k->body_count_ = parser->statement_count_ - _body_start_k;
    return true;
}

static bool zlang_parse_join(zlang_parser_t *parser) {
    const zlang_token_t *const _keyword_k = zlang_parser_current(parser);
    zlang_parser_advance(parser);
    size_t _mutex_k = ZLANG_NO_EXPRESSION;
    if (zlang_parser_current(parser)->kind_ == zlang_token_left_paren_) {
        size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
        size_t _argument_count_k = 0U;
        if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                        ZLANG_CALL_ARGUMENT_CAPACITY) ||
            _argument_count_k != 1U) {
            return false;
        }
        _mutex_k = _arguments_k[0U];
    } else if (!zlang_parse_expression(parser, &_mutex_k)) {
        return false;
    }
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t *const _statement_k_k = &parser->statements_[_statement_k];
    memset(_statement_k_k, 0, sizeof(*_statement_k_k));
    _statement_k_k->kind_ = zlang_statement_join_;
    _statement_k_k->expression_ = _mutex_k;
    _statement_k_k->initializer_statement_ = ZLANG_NO_STATEMENT;
    _statement_k_k->update_expression_ = ZLANG_NO_EXPRESSION;
    _statement_k_k->body_start_ = ZLANG_NO_STATEMENT;
    _statement_k_k->else_start_ = ZLANG_NO_STATEMENT;
    _statement_k_k->line_ = _keyword_k->line_;
    _statement_k_k->column_ = _keyword_k->column_;
    return zlang_parser_expect(parser, zlang_token_semicolon_, "expected ';' after join");
}

static bool zlang_parse_statements(zlang_parser_t *parser) { // NOLINT(misc-no-recursion)
    while (zlang_parser_current(parser)->kind_ != zlang_token_right_brace_ &&
           zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_ &&
           !(parser->switch_depth_ > 0U &&
             (zlang_parser_current(parser)->kind_ == zlang_token_case_ ||
              zlang_parser_current(parser)->kind_ == zlang_token_default_))) {
        const zlang_token_kind_t _kind_k = zlang_parser_current(parser)->kind_;
        if (_kind_k == zlang_token_recursive_) {
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_function_ ||
                !zlang_parse_function(parser, NULL, false, false, true)) {
                return false;
            }
            continue;
        }
        if (zlang_parser_starts_label(parser)) {
            if (!zlang_parse_label(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_jump_) {
            if (!zlang_parse_jump(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_switch_) {
            if (!zlang_parse_switch(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_synchronized_) {
            if (!zlang_parse_lock_statement(parser, zlang_statement_synchronized_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_unique_lock_) {
            if (!zlang_parse_lock_statement(parser, zlang_statement_unique_lock_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_shared_lock_) {
            if (!zlang_parse_lock_statement(parser, zlang_statement_shared_lock_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_identifier_ &&
                   parser->position_ + 1U < parser->token_count_ &&
                   parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
                   zlang_parser_has_concurrent_import(parser,
                                                      parser->tokens_[parser->position_].text_) &&
                   strcmp(parser->tokens_[parser->position_].text_, "join") == 0) {
            const zlang_token_t *const _join_token_k = &parser->tokens_[parser->position_];
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                            ZLANG_CALL_ARGUMENT_CAPACITY) ||
                _argument_count_k != 1U) {
                return false;
            }
            const size_t _statement_k = zlang_parser_add_statement(parser);
            if (_statement_k == (size_t)-1) {
                return false;
            }
            zlang_ast_statement_t *const _join_k = &parser->statements_[_statement_k];
            memset(_join_k, 0, sizeof(*_join_k));
            _join_k->kind_ = zlang_statement_join_;
            _join_k->expression_ = _arguments_k[0U];
            _join_k->initializer_statement_ = ZLANG_NO_STATEMENT;
            _join_k->update_expression_ = ZLANG_NO_EXPRESSION;
            _join_k->body_start_ = ZLANG_NO_STATEMENT;
            _join_k->else_start_ = ZLANG_NO_STATEMENT;
            _join_k->line_ = _join_token_k->line_;
            _join_k->column_ = _join_token_k->column_;
        } else if (_kind_k == zlang_token_join_) {
            if (!zlang_parse_join(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_do_) {
            if (!zlang_parse_do_while(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_struct_) {
            if (!zlang_parse_struct(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_trait_) {
            if (!zlang_parse_trait(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_interface_) {
            if (!zlang_parse_interface(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_enum_) {
            if (!zlang_parse_enum(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_variant_) {
            if (!zlang_parse_variant(parser)) {
                return false;
            }
        } else if (zlang_parser_starts_declaration(parser)) {
            if (!zlang_parse_declaration(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_if_) {
            if (!zlang_parse_if(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_while_) {
            if (!zlang_parse_simple_block_statement(parser, zlang_statement_while_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_repeat_) {
            if (!zlang_parse_simple_block_statement(parser, zlang_statement_repeat_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_for_) {
            if (!zlang_parse_for(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_foreach_) {
            if (!zlang_parse_foreach(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_function_) {
            if (!zlang_parse_function(parser, NULL, false, false, false)) {
                return false;
            }
        } else if (_kind_k == zlang_token_import_) {
            if (!zlang_parse_import(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_return_) {
            if (!zlang_parse_return(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_break_) {
            if (!zlang_parse_jump_statement(parser, zlang_statement_break_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_continue_) {
            if (!zlang_parse_jump_statement(parser, zlang_statement_continue_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_left_brace_) {
            const size_t _block_k = zlang_parser_add_statement(parser);
            if (_block_k == (size_t)-1) {
                return false;
            }
            parser->statements_[_block_k].kind_ = zlang_statement_block_;
            const size_t _body_start_k = parser->statement_count_;
            if (!zlang_parse_block(parser, _block_k)) { // NOLINT(misc-no-recursion)
                return false;
            }
            parser->statements_[_block_k].body_start_ = _body_start_k;
            parser->statements_[_block_k].body_count_ = parser->statement_count_ - _body_start_k;
        } else {
            const size_t _statement_k = zlang_parser_add_statement(parser);
            if (_statement_k == (size_t)-1) {
                return false;
            }
            parser->statements_[_statement_k].kind_ = zlang_statement_expression_;
            parser->statements_[_statement_k].line_ = zlang_parser_current(parser)->line_;
            parser->statements_[_statement_k].column_ = zlang_parser_current(parser)->column_;
            if (!zlang_parse_expression(parser, &parser->statements_[_statement_k].expression_)) {
                return false;
            }
            if (!zlang_parser_expect(parser, zlang_token_semicolon_,
                                     "expected ';' after expression")) {
                return false;
            }
        }
    }
    return true;
}

/* The statement parameter is the block owner; a standalone block owns itself. */
// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_parse_block(zlang_parser_t *parser,
                              size_t statement) { // NOLINT(misc-no-recursion)
    (void)statement;
    if (!zlang_parser_expect(parser, zlang_token_left_brace_, "expected '{'")) {
        return false;
    }
    if (!zlang_parse_statements(parser)) {
        return false;
    }
    return zlang_parser_expect(parser, zlang_token_right_brace_, "expected '}' after block");
}

void zlang_parser_init(zlang_parser_t *parser, zlang_token_t *tokens, size_t token_capacity,
                       zlang_ast_expression_t *expressions, size_t expression_capacity,
                       zlang_ast_statement_t *statements, size_t statement_capacity,
                       zlang_parameter_t *parameters, size_t parameter_capacity,
                       zlang_comment_t *comments, size_t comment_capacity,
                       zlang_diagnostics_t *diagnostics) {
    memset(parser, 0, sizeof(*parser));
    parser->tokens_ = tokens;
    parser->token_capacity_ = token_capacity;
    parser->expressions_ = expressions;
    parser->expression_capacity_ = expression_capacity;
    parser->statements_ = statements;
    parser->statement_capacity_ = statement_capacity;
    parser->parameters_ = parameters;
    parser->parameter_capacity_ = parameter_capacity;
    memset(parameters, 0, parameter_capacity * sizeof(*parameters));
    parser->lexer_.comments_ = comments;
    parser->lexer_.comment_capacity_ = comment_capacity;
    parser->diagnostics_ = diagnostics;
}

static const zlang_ast_statement_t *zlang_find_array_statement(const zlang_program_t *program,
                                                               const char *name) {
    if (name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_array_declaration_ &&
            _statement_k->name_ != NULL && strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static bool
// NOLINTNEXTLINE(misc-no-recursion)
zlang_expression_constant_int(const zlang_program_t *program, size_t index,
                              int32_t *value) { // NOLINT(misc-no-recursion)
    if (index == ZLANG_NO_EXPRESSION || index >= program->expression_count_) {
        return false;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[index];
    if (_expression_k->kind_ == zlang_expression_integer_literal_ && !_expression_k->is_unsigned_) {
        *value = _expression_k->integer_value_;
        return true;
    }
    if (_expression_k->kind_ == zlang_expression_identifier_ && _expression_k->name_ != NULL) {
        for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_statement];
            if (_statement_k->kind_ == zlang_statement_declaration_ && _statement_k->is_const_ &&
                _statement_k->name_ != NULL &&
                strcmp(_statement_k->name_, _expression_k->name_) == 0) {
                return zlang_expression_constant_int(program, _statement_k->expression_, value);
            }
        }
    }
    return false;
}

static bool
// NOLINTNEXTLINE(misc-no-recursion)
zlang_expression_contains(const zlang_program_t *program, size_t root, size_t index) {
    if (root == ZLANG_NO_EXPRESSION || root >= program->expression_count_) {
        return false;
    }
    if (root == index) {
        return true;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[root];
    if (zlang_expression_contains(program, _expression_k->left_, index) ||
        zlang_expression_contains(program, _expression_k->right_, index)) {
        return true;
    }
    for (size_t _argument = 0U;
         _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
         ++_argument) {
        if (zlang_expression_contains(program, _expression_k->argument_indices_[_argument],
                                      index)) {
            return true;
        }
    }
    return false;
}

static size_t zlang_find_owner_statement(const zlang_program_t *program, size_t index) {
    for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_statement];
        if (zlang_expression_contains(program, _statement_k->expression_, index) ||
            zlang_expression_contains(program, _statement_k->update_expression_, index)) {
            return _statement;
        }
        const size_t _end_k = _statement_k->initializer_start_ + _statement_k->initializer_count_;
        for (size_t _item = _statement_k->initializer_start_;
             _item < _end_k && _item < program->expression_count_; ++_item) {
            if (_item == index) {
                return _statement;
            }
        }
    }
    return ZLANG_NO_STATEMENT;
}

static bool zlang_loop_variable_max(const zlang_program_t *program, size_t owner, const char *name,
                                    int32_t *max) {
    if (name == NULL) {
        return false;
    }
    for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
        const zlang_ast_statement_t *const _loop_k = &program->statements_[_statement];
        if (_loop_k->kind_ != zlang_statement_for_) {
            continue;
        }
        const size_t _end_k = _loop_k->body_start_ + _loop_k->body_count_;
        if (owner < _loop_k->body_start_ || owner >= _end_k) {
            continue;
        }
        if (_loop_k->initializer_statement_ == ZLANG_NO_STATEMENT ||
            _loop_k->initializer_statement_ >= program->statement_count_) {
            continue;
        }
        const zlang_ast_statement_t *const _init_k =
            &program->statements_[_loop_k->initializer_statement_];
        if (_init_k->name_ == NULL || strcmp(_init_k->name_, name) != 0) {
            continue;
        }
        int32_t _start_k = 0;
        if (!zlang_expression_constant_int(program, _init_k->expression_, &_start_k) ||
            _start_k < 0) {
            continue;
        }
        if (_loop_k->expression_ >= program->expression_count_) {
            continue;
        }
        const zlang_ast_expression_t *const _condition_k =
            &program->expressions_[_loop_k->expression_];
        if (_condition_k->kind_ != zlang_expression_less_ &&
            _condition_k->kind_ != zlang_expression_less_equal_) {
            continue;
        }
        if (_condition_k->left_ >= program->expression_count_ ||
            program->expressions_[_condition_k->left_].kind_ != zlang_expression_identifier_ ||
            program->expressions_[_condition_k->left_].name_ == NULL ||
            strcmp(program->expressions_[_condition_k->left_].name_, name) != 0) {
            continue;
        }
        int32_t _bound_k = 0;
        if (!zlang_expression_constant_int(program, _condition_k->right_, &_bound_k)) {
            continue;
        }
        *max = _bound_k - (_condition_k->kind_ == zlang_expression_less_ ? 1 : 0);
        return *max >= 0;
    }
    return false;
}

static bool zlang_infer_array_shapes(zlang_program_t *program, zlang_diagnostics_t *diagnostics) {
    for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
        zlang_ast_statement_t *const _array_k = &program->statements_[_statement];
        if (_array_k->kind_ != zlang_statement_array_declaration_ || _array_k->type_name_ == NULL ||
            (_array_k->rank_ != 0U && _array_k->extents_[0] != 0U)) {
            continue;
        }
        uint32_t _rank_k = _array_k->rank_;
        uint32_t _extents_k[ZLANG_ARRAY_MAX_RANK] = {0};
        if (_array_k->initializer_extents_[0] != 0U) {
            uint32_t _initializer_rank_k = 0U;
            uint32_t _initializer_capacity_k = 1U;
            for (uint32_t _axis = 0U; _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
                if (_array_k->initializer_extents_[_axis] == 0U) {
                    break;
                }
                ++_initializer_rank_k;
                _initializer_capacity_k *= _array_k->initializer_extents_[_axis];
            }
            _array_k->rank_ = _initializer_rank_k;
            for (uint32_t _axis = 0U; _axis < _initializer_rank_k; ++_axis) {
                _array_k->extents_[_axis] = _array_k->initializer_extents_[_axis];
            }
            _array_k->capacity_ = _initializer_capacity_k;
            _array_k->has_explicit_capacity_ = true;
            continue;
        }
        if (_array_k->initializer_count_ > 0U && _rank_k == 0U) {
            _rank_k = 1U;
            _extents_k[0] = (uint32_t)_array_k->initializer_count_;
        }
        for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
            const zlang_ast_expression_t *const _expression_k = &program->expressions_[_expression];
            if (_expression_k->kind_ != zlang_expression_index_ || _expression_k->name_ == NULL ||
                _expression_k->argument_count_ == 0U ||
                strcmp(_expression_k->name_, _array_k->name_) != 0) {
                continue;
            }
            if (_expression_k->argument_count_ > _rank_k) {
                _rank_k = (uint32_t)_expression_k->argument_count_;
            }
            const size_t _owner_k = zlang_find_owner_statement(program, _expression);
            for (size_t _axis = 0U;
                 _axis < _expression_k->argument_count_ && _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
                const size_t _index_k = _expression_k->argument_indices_[_axis];
                int32_t _max_k = -1;
                if (zlang_expression_constant_int(program, _index_k, &_max_k) && _max_k >= 0) {
                    _extents_k[_axis] = _extents_k[_axis] > (uint32_t)_max_k + 1U
                                            ? _extents_k[_axis]
                                            : (uint32_t)_max_k + 1U;
                    continue;
                }
                if (_index_k < program->expression_count_ &&
                    program->expressions_[_index_k].kind_ == zlang_expression_identifier_ &&
                    zlang_loop_variable_max(program, _owner_k,
                                            program->expressions_[_index_k].name_, &_max_k)) {
                    _extents_k[_axis] = _extents_k[_axis] > (uint32_t)_max_k + 1U
                                            ? _extents_k[_axis]
                                            : (uint32_t)_max_k + 1U;
                }
            }
        }
        if (_rank_k == 0U) {
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE,
                                        _array_k->line_, _array_k->column_,
                                        "cannot infer array rank");
            return false;
        }
        uint32_t _capacity_k = 1U;
        for (uint32_t _axis = 0U; _axis < _rank_k; ++_axis) {
            if (_extents_k[_axis] == 0U) {
                (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE,
                                            _array_k->line_, _array_k->column_,
                                            "cannot infer array extent");
                return false;
            }
            _capacity_k *= _extents_k[_axis];
        }
        _array_k->rank_ = _rank_k;
        for (uint32_t _axis = 0U; _axis < _rank_k; ++_axis) {
            _array_k->extents_[_axis] = _extents_k[_axis];
        }
        _array_k->capacity_ = _capacity_k;
        _array_k->has_explicit_capacity_ = true;
    }
    return true;
}

static bool zlang_parameter_has_array(const zlang_program_t *program,
                                      const zlang_ast_statement_t *function) {
    const size_t _end_k = function->parameter_start_ + function->parameter_count_;
    for (size_t _index = function->parameter_start_;
         _index < _end_k && _index < program->parameter_count_; ++_index) {
        if (program->parameters_[_index].is_array_ &&
            !program->parameters_[_index].has_explicit_extents_) {
            return true;
        }
    }
    return false;
}

static bool zlang_infer_foreach_shapes(zlang_program_t *program, zlang_diagnostics_t *diagnostics) {
    for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
        zlang_ast_statement_t *const _foreach_k = &program->statements_[_statement];
        if (_foreach_k->kind_ != zlang_statement_foreach_ || _foreach_k->foreach_rank_ != 0U) {
            continue;
        }
        const zlang_ast_statement_t *const _array_k =
            zlang_find_array_statement(program, _foreach_k->iterable_name_);
        if (_array_k == NULL || _array_k->rank_ <= 1U) {
            continue;
        }
        if (_foreach_k->index_name_ != NULL && _foreach_k->name_ != NULL && _array_k->rank_ == 2U) {
            _foreach_k->foreach_rank_ = 2U;
            _foreach_k->foreach_names_[0] = _foreach_k->index_name_;
            _foreach_k->foreach_names_[1] = _foreach_k->name_;
            _foreach_k->index_name_ = NULL;
            _foreach_k->name_ = NULL;
        } else {
            (void)zlang_diagnostics_add(
                diagnostics, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, _foreach_k->line_, _foreach_k->column_,
                "foreach over a multidimensional array needs one name per axis");
            return false;
        }
    }
    return true;
}

static bool zlang_add_inferred_shape(zlang_program_t *program, size_t function_statement,
                                     const zlang_ast_statement_t *array) {
    if (array == NULL || array->type_name_ == NULL || array->rank_ == 0U ||
        program->inferred_shape_count_ >= ZLANG_MAX_INFERRED_SHAPES) {
        return false;
    }
    for (size_t _index = 0U; _index < program->inferred_shape_count_; ++_index) {
        const zlang_inferred_shape_t *const _entry_k = &program->inferred_shapes_[_index];
        if (_entry_k->function_statement_ != function_statement ||
            _entry_k->rank_ != array->rank_ ||
            strcmp(_entry_k->type_name_, array->type_name_) != 0) {
            continue;
        }
        bool _same_k = true;
        for (uint32_t _axis = 0U; _axis < array->rank_; ++_axis) {
            if (_entry_k->extents_[_axis] != array->extents_[_axis]) {
                _same_k = false;
                break;
            }
        }
        if (_same_k) {
            return true;
        }
    }
    zlang_inferred_shape_t *const _entry_k =
        &program->inferred_shapes_[program->inferred_shape_count_++];
    _entry_k->function_statement_ = function_statement;
    _entry_k->type_name_ = array->type_name_;
    _entry_k->rank_ = array->rank_;
    _entry_k->capacity_ = array->capacity_;
    for (uint32_t _axis = 0U; _axis < array->rank_; ++_axis) {
        _entry_k->extents_[_axis] = array->extents_[_axis];
    }
    return true;
}

static bool zlang_collect_inferred_shapes(zlang_program_t *program, size_t function_statement,
                                          const zlang_ast_statement_t *function) {
    for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
        const zlang_ast_expression_t *const _call_k = &program->expressions_[_expression];
        if (_call_k->kind_ != zlang_expression_call_ || _call_k->name_ == NULL ||
            strcmp(_call_k->name_, function->name_) != 0) {
            continue;
        }
        const zlang_ast_statement_t *_shape_k = NULL;
        for (size_t _argument = 0U;
             _argument < _call_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            const size_t _argument_k = _call_k->argument_indices_[_argument];
            if (_argument_k >= program->expression_count_ ||
                program->expressions_[_argument_k].kind_ != zlang_expression_identifier_) {
                continue;
            }
            _shape_k =
                zlang_find_array_statement(program, program->expressions_[_argument_k].name_);
            if (_shape_k != NULL) {
                break;
            }
        }
        if (_shape_k == NULL) {
            for (size_t _candidate = 0U; _candidate < program->statement_count_; ++_candidate) {
                const zlang_ast_statement_t *const _candidate_k = &program->statements_[_candidate];
                if (_candidate_k->kind_ == zlang_statement_array_declaration_ &&
                    _candidate_k->expression_ == _expression) {
                    _shape_k = _candidate_k;
                    break;
                }
            }
        }
        if (_shape_k != NULL && !zlang_add_inferred_shape(program, function_statement, _shape_k)) {
            return false;
        }
    }
    return true;
}

static bool zlang_infer_function_array_shapes(zlang_program_t *program,
                                              zlang_diagnostics_t *diagnostics) {
    for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
        zlang_ast_statement_t *const _function_k = &program->statements_[_statement];
        if (_function_k->kind_ != zlang_statement_function_ ||
            ((!_function_k->is_array_return_ || _function_k->has_explicit_return_extents_) &&
             !zlang_parameter_has_array(program, _function_k))) {
            continue;
        }
        const zlang_ast_statement_t *_shape_k = NULL;
        for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
            const zlang_ast_expression_t *const _call_k = &program->expressions_[_expression];
            if (_call_k->kind_ != zlang_expression_call_ || _call_k->name_ == NULL ||
                strcmp(_call_k->name_, _function_k->name_) != 0) {
                continue;
            }
            for (size_t _argument = 0U;
                 _argument < _call_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
                 ++_argument) {
                const size_t _argument_k = _call_k->argument_indices_[_argument];
                if (_argument_k >= program->expression_count_ ||
                    program->expressions_[_argument_k].kind_ != zlang_expression_identifier_) {
                    continue;
                }
                _shape_k =
                    zlang_find_array_statement(program, program->expressions_[_argument_k].name_);
                if (_shape_k != NULL) {
                    break;
                }
            }
            if (_shape_k == NULL) {
                for (size_t _candidate = 0U; _candidate < program->statement_count_; ++_candidate) {
                    const zlang_ast_statement_t *const _candidate_k =
                        &program->statements_[_candidate];
                    if (_candidate_k->kind_ == zlang_statement_array_declaration_ &&
                        _candidate_k->expression_ == _expression) {
                        _shape_k = _candidate_k;
                        break;
                    }
                }
            }
            if (_shape_k != NULL) {
                break;
            }
        }
        if (_shape_k == NULL || !zlang_collect_inferred_shapes(program, _statement, _function_k)) {
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE,
                                        _function_k->line_, _function_k->column_,
                                        "cannot infer function array shape");
            return false;
        }
        for (size_t _candidate = 0U; _candidate < program->statement_count_; ++_candidate) {
            zlang_ast_statement_t *const _candidate_k = &program->statements_[_candidate];
            if (_candidate_k->kind_ != zlang_statement_array_declaration_ ||
                _candidate_k->type_name_ == NULL ||
                strcmp(_candidate_k->type_name_, _shape_k->type_name_) != 0 ||
                _candidate_k->rank_ != _shape_k->rank_) {
                continue;
            }
            bool _same_k = true;
            for (uint32_t _axis = 0U; _axis < _shape_k->rank_; ++_axis) {
                if (_candidate_k->extents_[_axis] != _shape_k->extents_[_axis]) {
                    _same_k = false;
                    break;
                }
            }
            if (_same_k) {
                _candidate_k->use_canonical_type_ = true;
            }
        }
        if (_function_k->is_array_return_) {
            _function_k->type_name_ = _shape_k->type_name_;
            _function_k->return_rank_ = _shape_k->rank_;
            for (uint32_t _axis = 0U; _axis < _shape_k->rank_; ++_axis) {
                _function_k->return_extents_[_axis] = _shape_k->extents_[_axis];
            }
        }
        for (size_t _index = _function_k->parameter_start_;
             _index < _function_k->parameter_start_ + _function_k->parameter_count_ &&
             _index < program->parameter_count_;
             ++_index) {
            zlang_parameter_t *const _parameter_k = &program->parameters_[_index];
            if (!_parameter_k->is_array_ || _parameter_k->has_explicit_extents_) {
                continue;
            }
            _parameter_k->type_name_ = _shape_k->type_name_;
            _parameter_k->rank_ = _shape_k->rank_;
            for (uint32_t _axis = 0U; _axis < _shape_k->rank_; ++_axis) {
                _parameter_k->extents_[_axis] = _shape_k->extents_[_axis];
            }
        }
        const size_t _body_end_k = _function_k->body_start_ + _function_k->body_count_;
        for (size_t _body = _function_k->body_start_;
             _body < _body_end_k && _body < program->statement_count_; ++_body) {
            zlang_ast_statement_t *const _local_k = &program->statements_[_body];
            if (_local_k->kind_ != zlang_statement_array_declaration_ ||
                _local_k->type_name_ != NULL) {
                continue;
            }
            _local_k->type_name_ = _shape_k->type_name_;
            _local_k->rank_ = _shape_k->rank_;
            for (uint32_t _axis = 0U; _axis < _shape_k->rank_; ++_axis) {
                _local_k->extents_[_axis] = _shape_k->extents_[_axis];
            }
            _local_k->capacity_ = _shape_k->capacity_;
            _local_k->has_explicit_capacity_ = true;
            _local_k->is_inferred_ = true;
            _local_k->use_canonical_type_ = true;
        }
    }
    return true;
}

static const char *
zlang_parser_store_substituted_name(zlang_parser_t *parser, const char *type_name,
                                    const zlang_ast_statement_t *declaration,
                                    const zlang_generic_application_t *application) {
    char _substituted_k[ZLANG_GENERIC_NAME_CAPACITY];
    if (!zlang_generic_resolve_type(type_name, declaration, application, _substituted_k,
                                    sizeof(_substituted_k))) {
        zlang_parser_unsupported(parser, "generic type substitution failed");
        return NULL;
    }
    const size_t _length_k = strlen(_substituted_k) + 1U;
    if (_length_k >= parser->lexer_.scratch_capacity_ - parser->lexer_.scratch_length_) {
        zlang_parser_unsupported(parser, "scratch buffer too small");
        return NULL;
    }
    char *const _stored_k = parser->lexer_.scratch_ + parser->lexer_.scratch_length_;
    memcpy(_stored_k, _substituted_k, _length_k);
    parser->lexer_.scratch_length_ += _length_k;
    return _stored_k;
}

static const zlang_ast_statement_t *
zlang_parser_find_generic_declaration(const zlang_parser_t *parser, const char *name,
                                      bool is_function) {
    for (size_t _index = 0U; _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &parser->statements_[_index];
        const bool _matches_k = is_function ? _statement_k->kind_ == zlang_statement_function_
                                            : _statement_k->kind_ == zlang_statement_struct_;
        if (!_matches_k || !_statement_k->is_generic_ || _statement_k->name_ == NULL ||
            strcmp(_statement_k->name_, name) != 0) {
            continue;
        }
        return _statement_k;
    }
    return NULL;
}

static bool zlang_parser_instantiate_method(zlang_parser_t *parser,
                                            const zlang_ast_statement_t *method,
                                            const zlang_ast_statement_t *declaration,
                                            const zlang_generic_application_t *application) {
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t _copy_k = *method;
    _copy_k.owner_name_ = application->name_;
    _copy_k.is_generic_ = false;
    _copy_k.generic_parameter_count_ = 0U;
    for (size_t _slot = 0U; _slot < ZLANG_GENERIC_PARAMETER_CAPACITY; ++_slot) {
        _copy_k.generic_parameters_[_slot] = NULL;
    }
    if (method->is_constructor_ || method->is_static_) {
        zlang_parser_unsupported(parser,
                                 "generic struct constructors and static methods are unsupported");
        return false;
    }
    if (!method->is_array_return_ && method->type_name_ != NULL) {
        const char *const _return_k = zlang_parser_store_substituted_name(
            parser, method->type_name_, declaration, application);
        if (_return_k == NULL) {
            return false;
        }
        _copy_k.type_name_ = _return_k;
    }
    const size_t _parameter_start_k = parser->parameter_count_;
    const size_t _parameter_end_k = method->parameter_start_ + method->parameter_count_;
    for (size_t _index = method->parameter_start_;
         _index < _parameter_end_k && _index < parser->parameter_capacity_; ++_index) {
        if (parser->parameter_count_ >= parser->parameter_capacity_) {
            zlang_parser_unsupported(parser, "parameter capacity exceeded");
            return false;
        }
        zlang_parameter_t _parameter_k = parser->parameters_[_index];
        if (_parameter_k.type_name_ != NULL) {
            const char *const _type_k = zlang_parser_store_substituted_name(
                parser, _parameter_k.type_name_, declaration, application);
            if (_type_k == NULL) {
                return false;
            }
            _parameter_k.type_name_ = _type_k;
        }
        parser->parameters_[parser->parameter_count_++] = _parameter_k;
    }
    _copy_k.parameter_start_ = _parameter_start_k;
    _copy_k.parameter_count_ = parser->parameter_count_ - _parameter_start_k;
    const size_t _body_start_k = parser->statement_count_;
    const size_t _end_k = method->body_start_ + method->body_count_;
    for (size_t _index = method->body_start_; _index < _end_k && _index < parser->statement_count_;
         ++_index) {
        const zlang_ast_statement_t *const _body_k = &parser->statements_[_index];
        if (_body_k->kind_ == zlang_statement_function_ || _body_k->body_count_ > 0U ||
            _body_k->else_count_ > 0U) {
            zlang_parser_unsupported(parser,
                                     "nested constructs in generic methods are unsupported");
            return false;
        }
        const size_t _body_copy_k = zlang_parser_add_statement(parser);
        if (_body_copy_k == (size_t)-1) {
            return false;
        }
        parser->statements_[_body_copy_k] = *_body_k;
        if (_body_k->type_name_ != NULL) {
            const char *const _type_k = zlang_parser_store_substituted_name(
                parser, _body_k->type_name_, declaration, application);
            if (_type_k == NULL) {
                return false;
            }
            parser->statements_[_body_copy_k].type_name_ = _type_k;
        }
    }
    _copy_k.body_start_ = _body_start_k;
    _copy_k.body_count_ = parser->statement_count_ - _body_start_k;
    parser->statements_[_statement_k] = _copy_k;
    return true;
}

static bool zlang_parser_instantiate_struct(zlang_parser_t *parser,
                                            const zlang_generic_application_t *application,
                                            const zlang_ast_statement_t *declaration) {
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t _copy_k = *declaration;
    _copy_k.name_ = application->name_;
    _copy_k.base_name_ = NULL;
    _copy_k.uses_count_ = 0U;
    _copy_k.is_generic_ = false;
    _copy_k.generic_parameter_count_ = 0U;
    for (size_t _slot = 0U; _slot < 4U; ++_slot) {
        _copy_k.uses_names_[_slot] = NULL;
        _copy_k.generic_parameters_[_slot] = NULL;
    }
    const size_t _body_start_k = parser->statement_count_;
    const size_t _end_k = declaration->body_start_ + declaration->body_count_;
    for (size_t _index = declaration->body_start_;
         _index < _end_k && _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _field_k = &parser->statements_[_index];
        if (_field_k->kind_ == zlang_statement_function_) {
            if (!zlang_parser_instantiate_method(parser, _field_k, declaration, application)) {
                return false;
            }
            _index = _field_k->body_start_ + _field_k->body_count_;
            continue;
        }
        const size_t _field_copy_k = zlang_parser_add_statement(parser);
        if (_field_copy_k == (size_t)-1) {
            return false;
        }
        parser->statements_[_field_copy_k] = *_field_k;
        if (_field_k->type_name_ != NULL) {
            const char *const _type_k = zlang_parser_store_substituted_name(
                parser, _field_k->type_name_, declaration, application);
            if (_type_k == NULL) {
                return false;
            }
            parser->statements_[_field_copy_k].type_name_ = _type_k;
        }
    }
    _copy_k.body_start_ = _body_start_k;
    _copy_k.body_count_ = parser->statement_count_ - _body_start_k;
    parser->statements_[_statement_k] = _copy_k;
    return true;
}

static bool zlang_parser_instantiate_function(zlang_parser_t *parser,
                                              const zlang_generic_application_t *application,
                                              const zlang_ast_statement_t *declaration) {
    const size_t _statement_k = zlang_parser_add_statement(parser);
    if (_statement_k == (size_t)-1) {
        return false;
    }
    zlang_ast_statement_t _copy_k = *declaration;
    _copy_k.name_ = application->name_;
    _copy_k.is_generic_ = false;
    _copy_k.generic_parameter_count_ = 0U;
    _copy_k.is_main_ = false;
    _copy_k.owner_name_ = NULL;
    for (size_t _slot = 0U; _slot < ZLANG_GENERIC_PARAMETER_CAPACITY; ++_slot) {
        _copy_k.generic_parameters_[_slot] = NULL;
    }
    if (!declaration->is_array_return_ && declaration->type_name_ != NULL) {
        const char *const _return_k = zlang_parser_store_substituted_name(
            parser, declaration->type_name_, declaration, application);
        if (_return_k == NULL) {
            return false;
        }
        _copy_k.type_name_ = _return_k;
    }
    const size_t _parameter_start_k = parser->parameter_count_;
    const size_t _parameter_end_k = declaration->parameter_start_ + declaration->parameter_count_;
    for (size_t _index = declaration->parameter_start_;
         _index < _parameter_end_k && _index < parser->parameter_capacity_; ++_index) {
        if (parser->parameter_count_ >= parser->parameter_capacity_) {
            zlang_parser_unsupported(parser, "parameter capacity exceeded");
            return false;
        }
        zlang_parameter_t _parameter_k = parser->parameters_[_index];
        if (_parameter_k.type_name_ != NULL) {
            const char *const _type_k = zlang_parser_store_substituted_name(
                parser, _parameter_k.type_name_, declaration, application);
            if (_type_k == NULL) {
                return false;
            }
            _parameter_k.type_name_ = _type_k;
        }
        parser->parameters_[parser->parameter_count_++] = _parameter_k;
    }
    _copy_k.parameter_start_ = _parameter_start_k;
    _copy_k.parameter_count_ = parser->parameter_count_ - _parameter_start_k;
    const size_t _body_start_k = parser->statement_count_;
    const size_t _end_k = declaration->body_start_ + declaration->body_count_;
    for (size_t _index = declaration->body_start_;
         _index < _end_k && _index < parser->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _body_k = &parser->statements_[_index];
        if (_body_k->kind_ == zlang_statement_function_ || _body_k->body_count_ > 0U ||
            _body_k->else_count_ > 0U) {
            zlang_parser_unsupported(parser,
                                     "nested constructs in generic functions are unsupported");
            return false;
        }
        const size_t _body_copy_k = zlang_parser_add_statement(parser);
        if (_body_copy_k == (size_t)-1) {
            return false;
        }
        parser->statements_[_body_copy_k] = *_body_k;
        if (_body_k->type_name_ != NULL) {
            const char *const _type_k = zlang_parser_store_substituted_name(
                parser, _body_k->type_name_, declaration, application);
            if (_type_k == NULL) {
                return false;
            }
            parser->statements_[_body_copy_k].type_name_ = _type_k;
        }
    }
    _copy_k.body_start_ = _body_start_k;
    _copy_k.body_count_ = parser->statement_count_ - _body_start_k;
    parser->statements_[_statement_k] = _copy_k;
    return true;
}

static bool zlang_parser_instantiate_generics(zlang_parser_t *parser) {
    const size_t _application_count_k = parser->generic_application_count_;
    for (size_t _index = 0U; _index < _application_count_k; ++_index) {
        const zlang_generic_application_t _application_k = parser->generic_applications_[_index];
        const zlang_ast_statement_t *const _declaration_k = zlang_parser_find_generic_declaration(
            parser, _application_k.base_name_, _application_k.is_function_);
        if (_declaration_k == NULL ||
            _application_k.argument_count_ != _declaration_k->generic_parameter_count_) {
            continue;
        }
        const bool _ok_k =
            _application_k.is_function_
                ? zlang_parser_instantiate_function(parser, &_application_k, _declaration_k)
                : zlang_parser_instantiate_struct(parser, &_application_k, _declaration_k);
        if (!_ok_k) {
            return false;
        }
    }
    return true;
}

static bool zlang_parser_is_loop_kind(zlang_statement_kind_t kind) {
    return kind == zlang_statement_while_ || kind == zlang_statement_do_while_ ||
           kind == zlang_statement_for_ || kind == zlang_statement_foreach_ ||
           kind == zlang_statement_repeat_;
}

static bool zlang_parser_link_labeled_loops(zlang_parser_t *parser) {
    for (size_t _index = 0U; _index < parser->statement_count_; ++_index) {
        zlang_ast_statement_t *const _label_k = &parser->statements_[_index];
        if (_label_k->kind_ != zlang_statement_label_ || _index + 1U >= parser->statement_count_) {
            continue;
        }
        zlang_ast_statement_t *const _loop_k = &parser->statements_[_index + 1U];
        if (!zlang_parser_is_loop_kind(_loop_k->kind_)) {
            continue;
        }
        _label_k->body_start_ = _index + 1U;
        _label_k->body_count_ = 1U;
        _loop_k->base_name_ = _label_k->name_;
    }
    return true;
}

bool zlang_parse(zlang_parser_t *parser, const char *source, char *scratch, size_t scratch_capacity,
                 zlang_parse_result_t *result) {
    parser->token_count_ = 0U;
    parser->expression_count_ = 0U;
    parser->statement_count_ = 0U;
    parser->parameter_count_ = 0U;
    parser->string_count_ = 0U;
    parser->generic_application_count_ = 0U;
    parser->active_generic_parameter_count_ = 0U;
    parser->position_ = 0U;
    parser->switch_depth_ = 0U;
    parser->parsing_for_init_ = false;
    parser->parsing_struct_field_ = false;
    parser->failed_ = false;

    zlang_lexer_init(&parser->lexer_, source, scratch, scratch_capacity, parser->lexer_.comments_,
                     parser->lexer_.comment_capacity_);
    if (!zlang_lex(&parser->lexer_, parser->tokens_, parser->token_capacity_, &parser->token_count_,
                   parser->diagnostics_)) {
        return false;
    }

    while (zlang_parser_current(parser)->kind_ != zlang_token_end_of_file_) {
        const zlang_token_kind_t _kind_k = zlang_parser_current(parser)->kind_;
        if (_kind_k == zlang_token_recursive_) {
            zlang_parser_advance(parser);
            if (zlang_parser_current(parser)->kind_ != zlang_token_function_ ||
                !zlang_parse_function(parser, NULL, false, false, true)) {
                return false;
            }
            continue;
        }
        if (zlang_parser_starts_label(parser)) {
            if (!zlang_parse_label(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_jump_) {
            if (!zlang_parse_jump(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_switch_) {
            if (!zlang_parse_switch(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_synchronized_) {
            if (!zlang_parse_lock_statement(parser, zlang_statement_synchronized_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_unique_lock_) {
            if (!zlang_parse_lock_statement(parser, zlang_statement_unique_lock_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_shared_lock_) {
            if (!zlang_parse_lock_statement(parser, zlang_statement_shared_lock_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_identifier_ &&
                   parser->position_ + 1U < parser->token_count_ &&
                   parser->tokens_[parser->position_ + 1U].kind_ == zlang_token_left_paren_ &&
                   zlang_parser_has_concurrent_import(parser,
                                                      parser->tokens_[parser->position_].text_) &&
                   strcmp(parser->tokens_[parser->position_].text_, "join") == 0) {
            const zlang_token_t *const _join_token_k = &parser->tokens_[parser->position_];
            zlang_parser_advance(parser);
            size_t _arguments_k[ZLANG_CALL_ARGUMENT_CAPACITY];
            size_t _argument_count_k = 0U;
            if (!zlang_parse_call_arguments(parser, _arguments_k, &_argument_count_k,
                                            ZLANG_CALL_ARGUMENT_CAPACITY) ||
                _argument_count_k != 1U) {
                return false;
            }
            const size_t _statement_k = zlang_parser_add_statement(parser);
            if (_statement_k == (size_t)-1) {
                return false;
            }
            zlang_ast_statement_t *const _join_k = &parser->statements_[_statement_k];
            memset(_join_k, 0, sizeof(*_join_k));
            _join_k->kind_ = zlang_statement_join_;
            _join_k->expression_ = _arguments_k[0U];
            _join_k->initializer_statement_ = ZLANG_NO_STATEMENT;
            _join_k->update_expression_ = ZLANG_NO_EXPRESSION;
            _join_k->body_start_ = ZLANG_NO_STATEMENT;
            _join_k->else_start_ = ZLANG_NO_STATEMENT;
            _join_k->line_ = _join_token_k->line_;
            _join_k->column_ = _join_token_k->column_;
        } else if (_kind_k == zlang_token_join_) {
            if (!zlang_parse_join(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_do_) {
            if (!zlang_parse_do_while(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_struct_) {
            if (!zlang_parse_struct(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_trait_) {
            if (!zlang_parse_trait(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_interface_) {
            if (!zlang_parse_interface(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_enum_) {
            if (!zlang_parse_enum(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_variant_) {
            if (!zlang_parse_variant(parser)) {
                return false;
            }
        } else if (zlang_parser_starts_declaration(parser)) {
            if (!zlang_parse_declaration(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_if_) {
            if (!zlang_parse_if(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_while_) {
            if (!zlang_parse_simple_block_statement(parser, zlang_statement_while_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_repeat_) {
            if (!zlang_parse_simple_block_statement(parser, zlang_statement_repeat_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_for_) {
            if (!zlang_parse_for(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_foreach_) {
            if (!zlang_parse_foreach(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_function_) {
            if (!zlang_parse_function(parser, NULL, false, false, false)) {
                return false;
            }
        } else if (_kind_k == zlang_token_import_) {
            if (!zlang_parse_import(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_return_) {
            if (!zlang_parse_return(parser)) {
                return false;
            }
        } else if (_kind_k == zlang_token_break_) {
            if (!zlang_parse_jump_statement(parser, zlang_statement_break_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_continue_) {
            if (!zlang_parse_jump_statement(parser, zlang_statement_continue_)) {
                return false;
            }
        } else if (_kind_k == zlang_token_left_brace_) {
            const size_t _block_k = zlang_parser_add_statement(parser);
            if (_block_k == (size_t)-1) {
                return false;
            }
            parser->statements_[_block_k].kind_ = zlang_statement_block_;
            const size_t _body_start_k = parser->statement_count_;
            if (!zlang_parse_block(parser, _block_k)) { // NOLINT(misc-no-recursion)
                return false;
            }
            parser->statements_[_block_k].body_start_ = _body_start_k;
            parser->statements_[_block_k].body_count_ = parser->statement_count_ - _body_start_k;
        } else {
            const size_t _statement_k = zlang_parser_add_statement(parser);
            if (_statement_k == (size_t)-1) {
                return false;
            }
            parser->statements_[_statement_k].kind_ = zlang_statement_expression_;
            parser->statements_[_statement_k].line_ = zlang_parser_current(parser)->line_;
            parser->statements_[_statement_k].column_ = zlang_parser_current(parser)->column_;
            if (!zlang_parse_expression(parser, &parser->statements_[_statement_k].expression_)) {
                return false;
            }
            if (!zlang_parser_expect(parser, zlang_token_semicolon_,
                                     "expected ';' after expression")) {
                return false;
            }
        }
    }

    if (parser->failed_) {
        return false;
    }

    memset(&result->program_, 0, sizeof(result->program_));
    result->program_.statements_ = parser->statements_;
    result->program_.statement_count_ = parser->statement_count_;
    result->program_.expressions_ = parser->expressions_;
    result->program_.expression_count_ = parser->expression_count_;
    result->program_.parameters_ = parser->parameters_;
    result->program_.parameter_count_ = parser->parameter_count_;
    if (!zlang_parser_link_labeled_loops(parser) || !zlang_parser_instantiate_generics(parser)) {
        return false;
    }
    result->program_.statements_ = parser->statements_;
    result->program_.statement_count_ = parser->statement_count_;
    result->program_.parameters_ = parser->parameters_;
    result->program_.parameter_count_ = parser->parameter_count_;
    if (!zlang_infer_array_shapes(&result->program_, parser->diagnostics_) ||
        !zlang_infer_foreach_shapes(&result->program_, parser->diagnostics_) ||
        !zlang_infer_function_array_shapes(&result->program_, parser->diagnostics_)) {
        return false;
    }

    result->token_count_ = parser->token_count_;
    result->program_.statements_ = parser->statements_;
    result->program_.statement_count_ = parser->statement_count_;
    result->program_.expressions_ = parser->expressions_;
    result->program_.expression_count_ = parser->expression_count_;
    result->program_.parameters_ = parser->parameters_;
    result->program_.parameter_count_ = parser->parameter_count_;
    memcpy(result->program_.generic_applications_, parser->generic_applications_,
           sizeof(result->program_.generic_applications_));
    result->program_.generic_application_count_ = parser->generic_application_count_;
    result->program_.comments_ = parser->lexer_.comments_;
    result->program_.comment_count_ = parser->lexer_.comment_count_;
    return true;
}
