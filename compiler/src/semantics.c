/** @file
 * @brief Scope, binding, type and resource checks for Zlang.
 */

#include "zlang/compiler/semantics.h"
#include "zlang/compiler/generics.h"
#include "zlang/compiler/planner.h"
#include "zlang/compiler/stdlib.h"

#include <stdio.h>
#include <string.h>

static const char *zlang_semantic_std_domain(const char *specifier) {
    if (specifier == NULL) {
        return NULL;
    }
    const char *const _stdlib_prefix_k = "@stdlib/";
    const size_t _stdlib_prefix_length_k = strlen(_stdlib_prefix_k);
    if (strncmp(specifier, _stdlib_prefix_k, _stdlib_prefix_length_k) == 0) {
        return specifier + _stdlib_prefix_length_k;
    }
    const char *const _prefix_k = "@std/";
    const size_t _prefix_length_k = strlen(_prefix_k);
    return strncmp(specifier, _prefix_k, _prefix_length_k) == 0 ? specifier + _prefix_length_k
                                                                : NULL;
}

void zlang_semantic_context_init(zlang_semantic_context_t *context, zlang_symbol_t *symbols,
                                 size_t symbol_capacity, zlang_diagnostics_t *diagnostics,
                                 zlang_program_t *program) {
    context->symbols_ = symbols;
    context->symbol_capacity_ = symbol_capacity;
    context->symbol_count_ = 0U;
    context->scope_depth_ = 0U;
    context->loop_depth_ = 0U;
    context->switch_depth_ = 0U;
    context->current_return_type_ = NULL;
    context->expected_const_view_ = false;
    context->weak_binding_ = false;
    context->has_error_ = false;
    context->diagnostics_ = diagnostics;
    context->program_ = program;
    context->current_struct_ = NULL;
    context->current_function_ = NULL;
    context->current_generic_declaration_ = NULL;
    context->composed_index_ = 0U;
    memset(context->composed_, 0, sizeof(context->composed_));
}

static bool zlang_reject_value_cycle(zlang_semantic_context_t *context,
                                     const zlang_ast_statement_t *structure);
static void zlang_check_argument_shape(zlang_semantic_context_t *context,
                                       const zlang_ast_statement_t *statement,
                                       const zlang_parameter_t *parameter, size_t expression_index);
static void zlang_check_ownership_argument(zlang_semantic_context_t *context,
                                           const zlang_ast_statement_t *statement,
                                           const zlang_parameter_t *parameter,
                                           size_t expression_index, bool is_move);
static void zlang_check_literal_index(zlang_semantic_context_t *context,
                                      const zlang_ast_statement_t *statement,
                                      const zlang_symbol_t *target, size_t expression_index);
static zlang_symbol_t *zlang_check_moved_argument(zlang_semantic_context_t *context,
                                                  const zlang_ast_statement_t *statement,
                                                  size_t expression_index,
                                                  const char *moved_names[], size_t *moved_count);

static zlang_symbol_t *zlang_find_mutable_symbol(zlang_semantic_context_t *context,
                                                 const char *name) {
    if (name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < context->symbol_count_; ++_index) {
        zlang_symbol_t *const _symbol_k = &context->symbols_[_index];
        if (strcmp(_symbol_k->name_, name) == 0) {
            return _symbol_k;
        }
    }
    return NULL;
}

static const zlang_symbol_t *zlang_find_symbol(const zlang_semantic_context_t *context,
                                               const char *name) {
    if (name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < context->symbol_count_; ++_index) {
        const zlang_symbol_t *const _symbol_k = &context->symbols_[_index];
        if (strcmp(_symbol_k->name_, name) == 0) {
            return _symbol_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_labelled_loop(const zlang_program_t *program,
                                                        const char *name);

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_expression_equal(const zlang_program_t *program, size_t left, size_t right);

static const zlang_ast_statement_t *zlang_enclosing_function(const zlang_program_t *program,
                                                             size_t index) {
    for (size_t _owner = 0U; _owner < program->statement_count_; ++_owner) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_owner];
        if (_statement_k->kind_ != zlang_statement_function_) {
            continue;
        }
        const size_t _end_k = _statement_k->body_start_ + _statement_k->body_count_;
        if (index >= _statement_k->body_start_ && index < _end_k) {
            return _statement_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_label(const zlang_program_t *program,
                                                     const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_label_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_variant(const zlang_program_t *program,
                                                       const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_variant_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *
zlang_find_variant_constructor(const zlang_program_t *program, const char *name,
                               const zlang_ast_statement_t **variant) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_variant_constructor_ ||
            _statement_k->name_ == NULL || strcmp(_statement_k->name_, name) != 0) {
            continue;
        }
        if (variant != NULL) {
            *variant = zlang_find_variant(program, _statement_k->owner_name_);
        }
        return _statement_k;
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_struct(const zlang_program_t *program,
                                                      const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_struct_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_interface(const zlang_program_t *program,
                                                         const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_interface_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_field(const zlang_program_t *program,
                                                     const zlang_ast_statement_t *structure,
                                                     const char *name);

static const zlang_ast_statement_t *
zlang_find_constraint_field(const zlang_semantic_context_t *context, const char *parameter_name,
                            const char *field_name) {
    if (context->current_generic_declaration_ == NULL || parameter_name == NULL ||
        field_name == NULL) {
        return NULL;
    }
    size_t _parameter_k = 0U;
    if (!zlang_generic_parameter_index(context->current_generic_declaration_, parameter_name,
                                       &_parameter_k)) {
        return NULL;
    }
    for (size_t _constraint = 0U;
         _constraint <
         context->current_generic_declaration_->generic_constraint_counts_[_parameter_k];
         ++_constraint) {
        const zlang_ast_statement_t *const _interface_k = zlang_find_interface(
            context->program_, context->current_generic_declaration_
                                   ->generic_constraint_names_[_parameter_k][_constraint]);
        if (_interface_k == NULL) {
            continue;
        }
        const zlang_ast_statement_t *const _field_k =
            zlang_find_field(context->program_, _interface_k, field_name);
        if (_field_k != NULL) {
            return _field_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *
zlang_find_constraint_method(const zlang_semantic_context_t *context, const char *parameter_name,
                             const char *method_name) {
    if (context->current_generic_declaration_ == NULL || parameter_name == NULL ||
        method_name == NULL) {
        return NULL;
    }
    size_t _parameter_k = 0U;
    if (!zlang_generic_parameter_index(context->current_generic_declaration_, parameter_name,
                                       &_parameter_k)) {
        return NULL;
    }
    for (size_t _constraint = 0U;
         _constraint <
         context->current_generic_declaration_->generic_constraint_counts_[_parameter_k];
         ++_constraint) {
        const zlang_ast_statement_t *const _interface_k = zlang_find_interface(
            context->program_, context->current_generic_declaration_
                                   ->generic_constraint_names_[_parameter_k][_constraint]);
        if (_interface_k == NULL) {
            continue;
        }
        const size_t _end_k = _interface_k->body_start_ + _interface_k->body_count_;
        for (size_t _index = _interface_k->body_start_;
             _index < _end_k && _index < context->program_->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _method_k = &context->program_->statements_[_index];
            if (_method_k->kind_ == zlang_statement_function_ && _method_k->name_ != NULL &&
                strcmp(_method_k->name_, method_name) == 0) {
                return _method_k;
            }
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_trait(const zlang_program_t *program,
                                                     const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_trait_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_enum(const zlang_program_t *program,
                                                    const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_enum_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static bool zlang_validate_generic_declaration(zlang_semantic_context_t *context,
                                               const zlang_ast_statement_t *statement);

static const zlang_ast_statement_t *zlang_find_struct_method(const zlang_program_t *program,
                                                             const char *struct_name,
                                                             const char *method_name);

static const char *zlang_generic_result_payload(const zlang_program_t *program,
                                                const char *record_name);

#define ZLANG_SEMANTIC_COMPOSED_CAPACITY 8U

static const char *zlang_semantic_compose(zlang_semantic_context_t *context, const char *prefix,
                                          const char *name, const char *suffix) {
    if (context == NULL || prefix == NULL || name == NULL || suffix == NULL) {
        return NULL;
    }
    char *const _slot_k =
        context->composed_[context->composed_index_ % ZLANG_SEMANTIC_COMPOSED_CAPACITY];
    ++context->composed_index_;
    const int _written_k =
        snprintf(_slot_k, ZLANG_GENERIC_NAME_CAPACITY, "%s%s%s", prefix, name, suffix);
    if (_written_k < 0 || (size_t)_written_k >= ZLANG_GENERIC_NAME_CAPACITY) {
        return NULL;
    }
    return _slot_k;
}

/* `shared Node` names the handle type an upgrade returns; the element type follows the qualifier.
 */
static const char handle_qualifier_k[] = "shared ";

static const char *zlang_semantic_handle_element(const char *name) {
    const size_t _qualifier_k = sizeof(handle_qualifier_k) - 1U;
    if (name == NULL || strncmp(name, handle_qualifier_k, _qualifier_k) != 0 ||
        name[_qualifier_k] == '\0') {
        return NULL;
    }
    return name + _qualifier_k;
}

static bool zlang_method_signature_matches(const zlang_ast_statement_t *left,
                                           const zlang_ast_statement_t *right,
                                           const zlang_program_t *program) {
    if (left == NULL || right == NULL || left->parameter_count_ != right->parameter_count_ ||
        strcmp(left->type_name_, right->type_name_) != 0 || left->is_static_ != right->is_static_ ||
        left->is_constructor_ != right->is_constructor_) {
        return false;
    }
    for (size_t _index = 0U; _index < left->parameter_count_; ++_index) {
        if (strcmp(program->parameters_[left->parameter_start_ + _index].type_name_,
                   program->parameters_[right->parameter_start_ + _index].type_name_) != 0) {
            return false;
        }
    }
    return true;
}

static bool zlang_inherited_method_mismatch(const zlang_program_t *program,
                                            const zlang_ast_statement_t *structure,
                                            const zlang_ast_statement_t *method) {
    if (structure->base_name_ == NULL || method->is_constructor_) {
        return false;
    }
    const zlang_ast_statement_t *const _base_k = zlang_find_struct(program, structure->base_name_);
    const zlang_ast_statement_t *const _inherited_k =
        zlang_find_struct_method(program, _base_k != NULL ? _base_k->name_ : NULL, method->name_);
    return _inherited_k != NULL && !zlang_method_signature_matches(method, _inherited_k, program);
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_has_inherited_method(const zlang_program_t *program,
                                       const zlang_ast_statement_t *structure,
                                       const char *method_name) {
    if (structure == NULL || structure->base_name_ == NULL || method_name == NULL) {
        return false;
    }
    const zlang_ast_statement_t *const _base_k = zlang_find_struct(program, structure->base_name_);
    if (_base_k == NULL) {
        return false;
    }
    return zlang_find_struct_method(program, _base_k->name_, method_name) != NULL ||
           zlang_has_inherited_method(program, _base_k, method_name);
}

static const zlang_ast_statement_t *zlang_find_owner_method(const zlang_program_t *program,
                                                            const char *owner_name,
                                                            const char *method_name) {
    const zlang_ast_statement_t *const _owner_k = zlang_find_struct(program, owner_name) != NULL
                                                      ? zlang_find_struct(program, owner_name)
                                                      : zlang_find_trait(program, owner_name);
    if (_owner_k == NULL || method_name == NULL) {
        return NULL;
    }
    const size_t _end_k = _owner_k->body_start_ + _owner_k->body_count_;
    for (size_t _index = _owner_k->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _member_k = &program->statements_[_index];
        if (_member_k->kind_ == zlang_statement_function_ && _member_k->name_ != NULL &&
            strcmp(_member_k->name_, method_name) == 0) {
            return _member_k;
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_struct_method(const zlang_program_t *program,
                                                             const char *struct_name,
                                                             const char *method_name) {
    const zlang_ast_statement_t *const _structure_k = zlang_find_struct(program, struct_name);
    if (_structure_k == NULL || method_name == NULL) {
        return NULL;
    }
    const size_t _end_k = _structure_k->body_start_ + _structure_k->body_count_;
    for (size_t _index = _structure_k->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _member_k = &program->statements_[_index];
        if (_member_k->kind_ == zlang_statement_function_ && _member_k->name_ != NULL &&
            strcmp(_member_k->name_, method_name) == 0) {
            return _member_k;
        }
    }
    return NULL;
}

// NOLINTNEXTLINE(misc-no-recursion)
static const zlang_ast_statement_t *zlang_find_struct_method_any(const zlang_program_t *program,
                                                                 const char *struct_name,
                                                                 const char *method_name) {
    const zlang_ast_statement_t *const _structure_k = zlang_find_struct(program, struct_name);
    if (_structure_k == NULL || method_name == NULL) {
        return NULL;
    }
    const zlang_ast_statement_t *const _own_k =
        zlang_find_struct_method(program, struct_name, method_name);
    if (_own_k != NULL) {
        return _own_k;
    }
    for (size_t _trait = 0U; _trait < _structure_k->uses_count_; ++_trait) {
        const zlang_ast_statement_t *const _trait_k =
            zlang_find_trait(program, _structure_k->uses_names_[_trait]);
        if (_trait_k == NULL) {
            continue;
        }
        const zlang_ast_statement_t *const _method_k =
            zlang_find_owner_method(program, _trait_k->name_, method_name);
        if (_method_k != NULL) {
            return _method_k;
        }
    }
    if (_structure_k->base_name_ != NULL) {
        return zlang_find_struct_method_any(program, _structure_k->base_name_, method_name);
    }
    return NULL;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_type_matches(const char *expected, const char *actual);

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_is_ancestor(const zlang_program_t *program, const char *base_name,
                              const char *derived_name, uint32_t depth) {
    if (base_name == NULL || derived_name == NULL || depth > 16U) {
        return false;
    }
    if (strcmp(base_name, derived_name) == 0) {
        return true;
    }
    const zlang_ast_statement_t *const _derived_k = zlang_find_struct(program, derived_name);
    if (_derived_k == NULL || _derived_k->base_name_ == NULL) {
        return false;
    }
    return zlang_is_ancestor(program, base_name, _derived_k->base_name_, depth + 1U);
}

static bool zlang_type_accepts(const zlang_program_t *program, const char *expected,
                               const char *actual) {
    return zlang_type_matches(expected, actual) || zlang_is_ancestor(program, expected, actual, 0U);
}

static bool zlang_is_user_type(const zlang_program_t *program, const char *name) {
    const zlang_ast_statement_t *const _structure_k = zlang_find_struct(program, name);
    if (_structure_k != NULL) {
        /* A generic struct needs type arguments; the bare name would reach the planner without a
           layout, which is a user error rather than an internal failure. */
        if (_structure_k->is_generic_ && strchr(name, '<') == NULL) {
            return false;
        }
        return true;
    }
    return zlang_find_enum(program, name) != NULL || zlang_find_variant(program, name) != NULL;
}

static bool zlang_is_builtin_type(const char *name) {
    if (zlang_std_is_view_type(name)) {
        return true;
    }
    return name != NULL && (strcmp(name, "int32") == 0 || strcmp(name, "uint32") == 0 ||
                            strcmp(name, "int64") == 0 || strcmp(name, "uint64") == 0 ||
                            strcmp(name, "float") == 0 || strcmp(name, "double") == 0 ||
                            strcmp(name, "boolean") == 0 || strcmp(name, "string") == 0 ||
                            strcmp(name, "arguments") == 0 || zlang_std_is_native_type(name) ||
                            strcmp(name, "mutex") == 0 || strcmp(name, "shared_mutex") == 0 ||
                            strcmp(name, "thread") == 0 || strcmp(name, "executor") == 0 ||
                            strcmp(name, "strand") == 0 || strcmp(name, "work_guard") == 0 ||
                            strcmp(name, "timer") == 0 || strncmp(name, "atomic_", 7U) == 0);
}

static bool zlang_is_numeric_type(const char *name);

static bool zlang_is_variant_payload_type(const zlang_program_t *program, const char *name) {
    if (name == NULL || zlang_std_is_view_type(name) || zlang_std_find_result(name) != NULL) {
        return false;
    }
    return zlang_is_numeric_type(name) || strcmp(name, "boolean") == 0 ||
           strcmp(name, "status_code") == 0 || zlang_find_enum(program, name) != NULL;
}

static bool zlang_is_numeric_type(const char *name) {
    return name != NULL && (strcmp(name, "int32") == 0 || strcmp(name, "uint32") == 0 ||
                            strcmp(name, "int64") == 0 || strcmp(name, "uint64") == 0 ||
                            strcmp(name, "float") == 0 || strcmp(name, "double") == 0);
}

static bool zlang_is_integral_type(const char *name) {
    return name != NULL && (strcmp(name, "int32") == 0 || strcmp(name, "uint32") == 0 ||
                            strcmp(name, "int64") == 0 || strcmp(name, "uint64") == 0);
}

/* A struct with a `unique heap` field owns a move-only handle, so the value is move-only too. */
static bool zlang_struct_has_unique_fields(const zlang_program_t *program, const char *type_name) {
    const zlang_ast_statement_t *const _structure_k = zlang_find_struct(program, type_name);
    if (_structure_k == NULL) {
        return false;
    }
    const size_t _end_k = _structure_k->body_start_ + _structure_k->body_count_;
    for (size_t _field = _structure_k->body_start_;
         _field < _end_k && _field < program->statement_count_; ++_field) {
        const zlang_ast_statement_t *const _field_k = &program->statements_[_field];
        if (_field_k->kind_ == zlang_statement_declaration_ &&
            _field_k->storage_ == zlang_storage_kind_heap_ && _field_k->is_unique_heap_) {
            return true;
        }
    }
    return false;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_is_known_type(const zlang_semantic_context_t *context, const char *name) {
    if (zlang_is_builtin_type(name) || zlang_is_user_type(context->program_, name)) {
        return true;
    }
    if (context->current_generic_declaration_ != NULL &&
        zlang_generic_parameter_index(context->current_generic_declaration_, name, NULL)) {
        return true;
    }
    const char *const _handle_element_k = zlang_semantic_handle_element(name);
    if (_handle_element_k != NULL) {
        return zlang_is_known_type(context, _handle_element_k) ||
               zlang_is_user_type(context->program_, _handle_element_k);
    }
    if (name == NULL || strchr(name, '<') == NULL) {
        return false;
    }
    if (zlang_std_find_result(name) != NULL ||
        zlang_generic_result_payload(context->program_, name) != NULL) {
        return true;
    }
    const zlang_generic_application_t *const _application_k =
        zlang_generic_find_application(context->program_, name);
    if (_application_k == NULL) {
        return false;
    }
    const zlang_ast_statement_t *const _declaration_k = zlang_generic_find_declaration(
        context->program_, _application_k->base_name_, _application_k->is_function_);
    if (_declaration_k == NULL ||
        _application_k->argument_count_ != _declaration_k->generic_parameter_count_) {
        return false;
    }
    for (size_t _index = 0U; _index < _application_k->argument_count_; ++_index) {
        const char *const _argument_k = _application_k->arguments_[_index];
        if (!zlang_is_builtin_type(_argument_k) &&
            !zlang_is_user_type(context->program_, _argument_k)) {
            return false;
        }
    }
    return true;
}

static bool zlang_is_enum_type(const zlang_program_t *program, const char *name) {
    return zlang_find_enum(program, name) != NULL;
}

static const zlang_ast_statement_t *zlang_find_enum_owner(const zlang_program_t *program,
                                                          const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_enum_) {
            continue;
        }
        const size_t _end_k = _statement_k->initializer_start_ + _statement_k->initializer_count_;
        for (size_t _item = _statement_k->initializer_start_;
             _item < _end_k && _item < program->expression_count_; ++_item) {
            const zlang_ast_expression_t *const _item_k = &program->expressions_[_item];
            if (_item_k->kind_ == zlang_expression_enum_item_ && _item_k->name_ != NULL &&
                strcmp(_item_k->name_, name) == 0) {
                return _statement_k;
            }
        }
    }
    return NULL;
}

static const zlang_ast_statement_t *zlang_find_field_local(const zlang_program_t *program,
                                                           const zlang_ast_statement_t *structure,
                                                           const char *name) {
    if (structure == NULL || name == NULL) {
        return NULL;
    }
    const size_t _end_k = structure->body_start_ + structure->body_count_;
    for (size_t _index = structure->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _field_k = &program->statements_[_index];
        if ((_field_k->kind_ == zlang_statement_declaration_ ||
             _field_k->kind_ == zlang_statement_array_declaration_) &&
            _field_k->name_ != NULL && strcmp(_field_k->name_, name) == 0) {
            return _field_k;
        }
    }
    return NULL;
}

// NOLINTNEXTLINE(misc-no-recursion)
static const zlang_ast_statement_t *zlang_find_field(const zlang_program_t *program,
                                                     const zlang_ast_statement_t *structure,
                                                     const char *name) {
    if (structure == NULL || name == NULL) {
        return NULL;
    }
    const zlang_ast_statement_t *const _local_k = zlang_find_field_local(program, structure, name);
    if (_local_k != NULL) {
        return _local_k;
    }
    if (structure->base_name_ == NULL) {
        return NULL;
    }
    return zlang_find_field(program, zlang_find_struct(program, structure->base_name_), name);
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_struct_has_cycle(const zlang_program_t *program, const char *name,
                                   uint32_t depth) {
    if (name == NULL || depth > 16U) {
        return true;
    }
    const zlang_ast_statement_t *const _structure_k = zlang_find_struct(program, name);
    if (_structure_k == NULL) {
        return false;
    }
    if (_structure_k->base_name_ == NULL) {
        return false;
    }
    if (strcmp(_structure_k->base_name_, name) == 0) {
        return true;
    }
    return zlang_struct_has_cycle(program, _structure_k->base_name_, depth + 1U);
}

static bool zlang_report(zlang_semantic_context_t *context, uint16_t code,
                         const zlang_ast_statement_t *statement, const char *message) {
    context->has_error_ = true;
    (void)zlang_diagnostics_add(context->diagnostics_, code, statement->line_, statement->column_,
                                message);
    return false;
}

static void zlang_report_warning(zlang_semantic_context_t *context, uint16_t code,
                                 const zlang_ast_statement_t *statement, const char *message) {
    (void)zlang_diagnostics_add_warning(context->diagnostics_, code, statement->line_,
                                        statement->column_, message);
}

static bool zlang_report_expression(zlang_semantic_context_t *context, uint16_t code,
                                    size_t expression_index, const zlang_ast_statement_t *statement,
                                    const char *message) {
    const zlang_ast_expression_t *const _expression_k =
        expression_index < context->program_->expression_count_
            ? &context->program_->expressions_[expression_index]
            : NULL;
    const uint32_t _line_k = _expression_k != NULL ? _expression_k->line_ : statement->line_;
    const uint32_t _column_k = _expression_k != NULL ? _expression_k->column_ : statement->column_;

    context->has_error_ = true;
    (void)zlang_diagnostics_add(context->diagnostics_, code, _line_k, _column_k, message);
    return false;
}

static bool zlang_statement_in_program(const zlang_program_t *program,
                                       const zlang_ast_statement_t *statement) {
    if (program == NULL || statement == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        if (&program->statements_[_index] == statement) {
            return true;
        }
    }
    return false;
}

static bool zlang_add_symbol(zlang_semantic_context_t *context,
                             const zlang_ast_statement_t *statement, uint32_t capacity,
                             bool is_array, bool is_function) {
    const zlang_symbol_t *const _existing_k = zlang_find_symbol(context, statement->name_);
    if (_existing_k != NULL) {
        return zlang_report(context,
                            _existing_k->scope_depth_ == context->scope_depth_
                                ? ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION
                                : ZLANG_DIAGNOSTIC_SHADOWED_DECLARATION,
                            statement,
                            _existing_k->scope_depth_ == context->scope_depth_
                                ? "declaration redefines an existing name in this scope"
                                : "declaration shadows a visible name");
    }
    if (context->symbol_count_ >= context->symbol_capacity_) {
        return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                            "symbol table capacity exceeded");
    }
    zlang_symbol_t *const _symbol_k = &context->symbols_[context->symbol_count_++];
    memset(_symbol_k, 0, sizeof(*_symbol_k));
    _symbol_k->name_ = statement->name_;
    _symbol_k->type_name_ = statement->type_name_;
    if (statement->type_name_ != NULL) {
        (void)zlang_std_view_element_type(statement->type_name_, _symbol_k->view_element_,
                                          sizeof(_symbol_k->view_element_));
    }
    _symbol_k->declaration_ =
        zlang_statement_in_program(context->program_, statement) ? statement : NULL;
    _symbol_k->capacity_ = capacity;
    _symbol_k->rank_ = statement->rank_;
    memset(_symbol_k->extents_, 0, sizeof(_symbol_k->extents_));
    for (uint32_t _axis = 0U; _axis < statement->rank_ && _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
        _symbol_k->extents_[_axis] = statement->extents_[_axis];
    }
    _symbol_k->scope_depth_ = context->scope_depth_;
    _symbol_k->parameter_start_ = statement->parameter_start_;
    _symbol_k->parameter_count_ = statement->parameter_count_;
    _symbol_k->is_sequence_ = is_array;
    _symbol_k->is_element_heap_ = statement->is_element_heap_;
    _symbol_k->is_function_ = is_function;
    _symbol_k->has_explicit_capacity_ = statement->has_explicit_capacity_;
    _symbol_k->is_mutated_ = false;
    _symbol_k->is_const_ = statement->is_const_;
    _symbol_k->is_reference_ = false;
    _symbol_k->is_moved_ = false;
    _symbol_k->is_joined_ = false;
    _symbol_k->is_weak_heap_ = statement->is_weak_heap_;
    return true;
}

static bool zlang_add_function_symbol(zlang_semantic_context_t *context,
                                      const zlang_ast_statement_t *statement) {
    const zlang_symbol_t *const _existing_k = zlang_find_symbol(context, statement->name_);
    if (_existing_k != NULL && _existing_k->is_function_ &&
        _existing_k->scope_depth_ == context->scope_depth_) {
        return true;
    }
    return zlang_add_symbol(context, statement, 0U, false, true);
}

static void zlang_mark_mutated(zlang_semantic_context_t *context, const char *name) {
    zlang_symbol_t *const _symbol_k = zlang_find_mutable_symbol(context, name);
    if (_symbol_k != NULL) {
        _symbol_k->is_mutated_ = true;
    }
}

static bool zlang_type_matches(const char *expected, const char *actual) {
    return expected != NULL && actual != NULL && strcmp(expected, actual) == 0;
}

static bool zlang_is_small_value_type(const zlang_semantic_context_t *context,
                                      const char *type_name) {
    return type_name != NULL &&
           (zlang_is_builtin_type(type_name) || zlang_is_enum_type(context->program_, type_name));
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_is_literal_string(const zlang_program_t *program,
                                    size_t index) { // NOLINT(misc-no-recursion)
    if (index == ZLANG_NO_EXPRESSION || index >= program->expression_count_) {
        return false;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[index];
    if (_expression_k->kind_ == zlang_expression_string_literal_) {
        return true;
    }
    if (_expression_k->kind_ != zlang_expression_string_concat_) {
        return false;
    }
    return zlang_is_literal_string(program, _expression_k->left_) &&
           zlang_is_literal_string(program, _expression_k->right_);
}

static const zlang_ast_statement_t *zlang_find_declaration_statement(const zlang_program_t *program,
                                                                     const char *name);

static const char *zlang_analyze_expression(zlang_semantic_context_t *context, size_t index,
                                            const zlang_ast_statement_t *statement);

static bool zlang_resolve_auto_declaration(zlang_semantic_context_t *context,
                                           const zlang_ast_statement_t *statement);

/* Expression trees are bounded by the caller-owned expression array. */
static bool zlang_expression_is_lvalue(const zlang_semantic_context_t *context, size_t index,
                                       bool *is_const) {
    if (index == ZLANG_NO_EXPRESSION || index >= context->program_->expression_count_) {
        return false;
    }
    const zlang_ast_expression_t *const _expression_k = &context->program_->expressions_[index];
    const char *_name_k = NULL;
    if (_expression_k->kind_ == zlang_expression_identifier_ ||
        _expression_k->kind_ == zlang_expression_index_) {
        _name_k = _expression_k->name_;
    } else if (_expression_k->kind_ == zlang_expression_field_ &&
               _expression_k->base_name_ != NULL) {
        _name_k = _expression_k->base_name_;
    }
    if (_name_k == NULL) {
        return false;
    }
    const zlang_symbol_t *const _symbol_k = zlang_find_symbol(context, _name_k);
    if (_symbol_k == NULL || _symbol_k->is_function_) {
        return false;
    }
    if (is_const != NULL) {
        *is_const = _symbol_k->is_const_;
    }
    return true;
}

static const char *zlang_generic_result_payload(const zlang_program_t *program,
                                                const char *record_name) {
    const zlang_generic_application_t *const _application_k =
        record_name != NULL ? zlang_generic_find_application(program, record_name) : NULL;
    if (_application_k == NULL || _application_k->base_name_ == NULL ||
        strcmp(_application_k->base_name_, "result_type") != 0 ||
        _application_k->argument_count_ != 2U || _application_k->arguments_[1] == NULL ||
        strcmp(_application_k->arguments_[1], "status_code") != 0) {
        return NULL;
    }
    const char *const _payload_k = _application_k->arguments_[0];
    /* A handle payload carries ownership instead of a value, so it needs no dump() method. */
    const char *const _handle_payload_k = zlang_semantic_handle_element(_payload_k);
    if (_handle_payload_k != NULL && (zlang_find_struct(program, _handle_payload_k) != NULL ||
                                      zlang_find_variant(program, _handle_payload_k) != NULL)) {
        return _payload_k;
    }
    const zlang_ast_statement_t *const _payload_struct_k = zlang_find_struct(program, _payload_k);
    if (_payload_struct_k == NULL) {
        return NULL;
    }
    const zlang_ast_statement_t *const _dump_k =
        zlang_find_struct_method_any(program, _payload_k, "dump");
    if (_dump_k == NULL || _dump_k->parameter_count_ != 0U || _dump_k->is_static_ ||
        _dump_k->type_name_ == NULL || strcmp(_dump_k->type_name_, "string") != 0) {
        return NULL;
    }
    return _payload_k;
}

static const char *zlang_native_result_field_type(const zlang_program_t *program,
                                                  const char *record_name, const char *field_name) {
    const char *const _payload_k = zlang_generic_result_payload(program, record_name);
    if (_payload_k != NULL) {
        if (strcmp(field_name, "code") == 0) {
            return "status_code";
        }
        if (strcmp(field_name, "value") == 0) {
            return _payload_k;
        }
        if (strcmp(field_name, "what") == 0) {
            return "string";
        }
        return NULL;
    }
    const zlang_std_result_t *const _result_k = zlang_std_find_result(record_name);
    return zlang_std_native_result_field_type(_result_k, field_name);
}

static const char *
// NOLINTNEXTLINE(misc-no-recursion, readability-function-size)
zlang_analyze_expression(zlang_semantic_context_t *context, size_t index,
                         const zlang_ast_statement_t *statement) { // NOLINT(misc-no-recursion)
    if (index == ZLANG_NO_EXPRESSION || index >= context->program_->expression_count_) {
        return NULL;
    }
    const zlang_ast_expression_t *const _expression_k = &context->program_->expressions_[index];
    switch (_expression_k->kind_) {
    case zlang_expression_integer_literal_:
        if (_expression_k->is_int64_) {
            return "int64";
        }
        if (_expression_k->is_uint64_) {
            return "uint64";
        }
        return _expression_k->is_unsigned_ ? "uint32" : "int32";
    case zlang_expression_float_literal_:
        return _expression_k->is_float_ ? "float" : "double";
    case zlang_expression_conversion_: {
        const char *const _source_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const bool _enum_source_k = zlang_is_enum_type(context->program_, _source_k);
        const bool _integer_target_k = zlang_type_matches("int32", _expression_k->name_) ||
                                       zlang_type_matches("uint32", _expression_k->name_) ||
                                       zlang_type_matches("int64", _expression_k->name_) ||
                                       zlang_type_matches("uint64", _expression_k->name_);
        if ((!zlang_is_numeric_type(_source_k) && !(_enum_source_k && _integer_target_k)) ||
            !zlang_is_numeric_type(_expression_k->name_)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "conversion requires a numeric operand and target");
            return NULL;
        }
        return _expression_k->name_;
    }
    case zlang_expression_range_: {
        const char *const _start_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _end_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_type_matches("uint32", _start_k) || !zlang_type_matches("uint32", _end_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "range endpoints must be uint32");
            return NULL;
        }
        return "uint32_range";
    }
    case zlang_expression_wildcard_:
        return NULL;
    case zlang_expression_match_: {
        const char *const _selector_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const zlang_ast_statement_t *const _selector_variant_k =
            zlang_find_variant(context->program_, _selector_k);
        const size_t _count_k = _expression_k->argument_count_;
        bool _has_wildcard_k = false;
        const char *_result_k = NULL;
        size_t _patterns_k[32];
        size_t _pattern_count_k = 0U;
        const char *_covered_k[4] = {NULL};
        size_t _covered_count_k = 0U;
        bool _valid_k = _selector_k != NULL && _count_k >= 2U && (_count_k % 2U) == 0U;
        for (size_t _arm = 0U; _valid_k && _arm < _count_k; _arm += 2U) {
            const size_t _pattern_index_k = _expression_k->argument_indices_[_arm];
            const size_t _value_index_k = _expression_k->argument_indices_[_arm + 1U];
            const zlang_ast_expression_t *const _pattern_k =
                _pattern_index_k < context->program_->expression_count_
                    ? &context->program_->expressions_[_pattern_index_k]
                    : NULL;
            const bool _arm_wildcard_k =
                _pattern_k != NULL && _pattern_k->kind_ == zlang_expression_wildcard_;
            _has_wildcard_k = _has_wildcard_k || _arm_wildcard_k;
            if (!_arm_wildcard_k) {
                bool _duplicate_k = false;
                for (size_t _pattern = 0U; _pattern < _pattern_count_k; ++_pattern) {
                    if (zlang_expression_equal(context->program_, _patterns_k[_pattern],
                                               _pattern_index_k)) {
                        _duplicate_k = true;
                        break;
                    }
                }
                if (_duplicate_k) {
                    _valid_k = false;
                    (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION,
                                                  _pattern_index_k, statement,
                                                  "match pattern is declared twice");
                    break;
                }
                if (_pattern_count_k < sizeof(_patterns_k) / sizeof(_patterns_k[0])) {
                    _patterns_k[_pattern_count_k++] = _pattern_index_k;
                }
            }
            const bool _variant_pattern_k =
                _pattern_k != NULL && _pattern_k->kind_ == zlang_expression_variant_pattern_;
            const char *_pattern_type_k = _selector_k;
            const size_t _scope_start_k = context->symbol_count_;
            const size_t _scope_depth_k = context->scope_depth_;
            if (_variant_pattern_k) {
                const zlang_ast_statement_t *_variant_k = NULL;
                const zlang_ast_statement_t *const _constructor_k = zlang_find_variant_constructor(
                    context->program_, _pattern_k->name_, &_variant_k);
                if (_constructor_k == NULL || _variant_k == NULL ||
                    strcmp(_variant_k->name_, _selector_k) != 0 ||
                    _pattern_k->argument_count_ != _constructor_k->parameter_count_) {
                    _valid_k = false;
                    (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                  _pattern_index_k, statement,
                                                  "variant pattern does not match the selector");
                    break;
                }
                for (size_t _covered = 0U; _covered < _covered_count_k; ++_covered) {
                    if (_covered_k[_covered] != NULL && _constructor_k->name_ != NULL &&
                        strcmp(_covered_k[_covered], _constructor_k->name_) == 0) {
                        _valid_k = false;
                        (void)zlang_report_expression(
                            context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, _pattern_index_k,
                            statement, "variant pattern is declared twice");
                        break;
                    }
                }
                if (!_valid_k) {
                    break;
                }
                if (_covered_count_k < sizeof(_covered_k) / sizeof(_covered_k[0])) {
                    _covered_k[_covered_count_k++] = _constructor_k->name_;
                }
                ++context->scope_depth_;
                for (size_t _binding = 0U; _binding < _pattern_k->argument_count_; ++_binding) {
                    const zlang_ast_expression_t *const _binding_k =
                        &context->program_->expressions_[_pattern_k->argument_indices_[_binding]];
                    const zlang_parameter_t *const _payload_k =
                        &context->program_
                             ->parameters_[_constructor_k->parameter_start_ + _binding];
                    zlang_ast_statement_t _binding_statement_k = {0};
                    _binding_statement_k.kind_ = zlang_statement_declaration_;
                    _binding_statement_k.type_name_ = _payload_k->type_name_;
                    _binding_statement_k.name_ = _binding_k->name_;
                    _binding_statement_k.line_ = _binding_k->line_;
                    _binding_statement_k.column_ = _binding_k->column_;
                    if (!zlang_add_symbol(context, &_binding_statement_k, 0U, false, false)) {
                        _valid_k = false;
                        break;
                    }
                }
            } else if (!_arm_wildcard_k) {
                _pattern_type_k = zlang_analyze_expression(context, _pattern_index_k, statement);
            }
            const char *const _value_type_k =
                _valid_k ? zlang_analyze_expression(context, _value_index_k, statement) : NULL;
            context->symbol_count_ = _scope_start_k;
            context->scope_depth_ = _scope_depth_k;
            _valid_k = _valid_k && _pattern_type_k != NULL &&
                       zlang_type_matches(_selector_k, _pattern_type_k) && _value_type_k != NULL &&
                       (_result_k == NULL || zlang_type_matches(_result_k, _value_type_k));
            if (_result_k == NULL) {
                _result_k = _value_type_k;
            }
        }
        bool _exhaustive_k = _selector_variant_k != NULL;
        if (_exhaustive_k) {
            const size_t _end_k =
                _selector_variant_k->body_start_ + _selector_variant_k->body_count_;
            for (size_t _constructor = _selector_variant_k->body_start_;
                 _constructor < _end_k && _constructor < context->program_->statement_count_;
                 ++_constructor) {
                const zlang_ast_statement_t *const _constructor_k =
                    &context->program_->statements_[_constructor];
                if (_constructor_k->kind_ != zlang_statement_variant_constructor_) {
                    continue;
                }
                bool _found_k = false;
                for (size_t _covered = 0U; _covered < _covered_count_k; ++_covered) {
                    if (_covered_k[_covered] != NULL && _constructor_k->name_ != NULL &&
                        strcmp(_covered_k[_covered], _constructor_k->name_) == 0) {
                        _found_k = true;
                        break;
                    }
                }
                if (!_found_k) {
                    _exhaustive_k = false;
                    break;
                }
            }
        }
        if (!_valid_k || (!_has_wildcard_k && !_exhaustive_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_NON_EXHAUSTIVE_MATCH, index,
                                          statement,
                                          "match requires a default arm or full variant "
                                          "coverage");
            return NULL;
        }
        if (_has_wildcard_k && !_exhaustive_k && _selector_variant_k != NULL) {
            (void)zlang_diagnostics_add_warning(
                context->diagnostics_, ZLANG_DIAGNOSTIC_DEFAULT_HIDES_VARIANTS, statement->line_,
                statement->column_, "default hides unhandled variants");
        }
        for (size_t _arm = 0U; _arm + 2U < _count_k; _arm += 2U) {
            const zlang_ast_expression_t *const _pattern_k =
                &context->program_->expressions_[_expression_k->argument_indices_[_arm]];
            if (_pattern_k->kind_ == zlang_expression_wildcard_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT,
                                              _expression_k->argument_indices_[_arm], statement,
                                              "default must be the final match arm");
                return NULL;
            }
        }
        return _result_k;
    }
    case zlang_expression_ternary_: {
        const char *const _condition_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _then_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        const char *const _else_k =
            _expression_k->argument_count_ == 1U
                ? zlang_analyze_expression(context, _expression_k->argument_indices_[0], statement)
                : NULL;
        if (!zlang_type_matches("boolean", _condition_k) || _then_k == NULL ||
            !zlang_type_matches(_then_k, _else_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "ternary branches must have the same type");
            return NULL;
        }
        return _then_k;
    }
    case zlang_expression_boolean_literal_:
        return "boolean";
    case zlang_expression_string_literal_:
        return "string";
    case zlang_expression_identifier_: {
        const zlang_symbol_t *const _symbol_k = zlang_find_symbol(context, _expression_k->name_);
        if (_symbol_k != NULL) {
            /* weak_ptr semantics: the payload may already be gone, so the handle is only usable
               through `upgrade()`. */
            if (_symbol_k->is_weak_heap_ && !context->weak_binding_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_WEAK_DANGLING, index,
                                              statement,
                                              "a weak handle can only be read through upgrade()");
                return NULL;
            }
            if (_symbol_k->is_moved_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                              statement, "use of a moved value");
                return NULL;
            }
            if (_symbol_k->declaration_ != NULL &&
                _symbol_k->declaration_->kind_ == zlang_statement_import_) {
                return NULL;
            }
            if (_symbol_k->is_const_ && zlang_std_is_view_type(_symbol_k->type_name_)) {
                zlang_ast_expression_t *const _mutable_k = &context->program_->expressions_[index];
                _mutable_k->is_const_view_ = true;
            }
            return _symbol_k->type_name_;
        }
        if (context->current_struct_ != NULL) {
            const zlang_ast_statement_t *const _field_k =
                zlang_find_field(context->program_, context->current_struct_, _expression_k->name_);
            if (_field_k != NULL) {
                return _field_k->type_name_;
            }
        }
        if (zlang_std_is_status_constant(_expression_k->name_)) {
            return "status_code";
        }
        if (zlang_std_is_stream_constant(_expression_k->name_)) {
            return "stream";
        }
        if (zlang_std_is_stream_constant(_expression_k->name_)) {
            return "stream";
        }
        const zlang_ast_statement_t *const _enum_k =
            zlang_find_enum_owner(context->program_, _expression_k->name_);
        if (_enum_k != NULL) {
            return _enum_k->name_;
        }
        (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                      statement, "expression refers to an undeclared identifier");
        return NULL;
    }
    case zlang_expression_add_: {
        const char *const _left_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _right_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_is_numeric_type(_left_k) || !zlang_type_matches(_left_k, _right_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "arithmetic requires two matching numeric operands");
            return NULL;
        }
        return _left_k;
    }
    case zlang_expression_negative_: {
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const bool _signed_k =
            zlang_type_matches("int32", _actual_k) || zlang_type_matches("int64", _actual_k) ||
            zlang_type_matches("float", _actual_k) || zlang_type_matches("double", _actual_k);
        if (!_signed_k) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "unary negation requires a signed numeric operand");
            return NULL;
        }
        return _actual_k;
    }
    case zlang_expression_bit_and_:
    case zlang_expression_bit_or_:
    case zlang_expression_bit_xor_: {
        const char *const _left_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _right_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_is_integral_type(_left_k) || !zlang_type_matches(_left_k, _right_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "bitwise operators require matching integral operands");
            return NULL;
        }
        return _left_k;
    }
    case zlang_expression_bit_not_: {
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        if (!zlang_is_integral_type(_actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "bitwise negation requires an integral operand");
            return NULL;
        }
        return _actual_k;
    }
    case zlang_expression_shift_left_:
    case zlang_expression_shift_right_: {
        const char *const _left_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _right_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_is_integral_type(_left_k) || !zlang_type_matches("uint32", _right_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "shift requires an integral value and uint32 count");
            return NULL;
        }
        return _left_k;
    }
    case zlang_expression_sub_:
    case zlang_expression_mul_:
    case zlang_expression_div_:
    case zlang_expression_mod_: {
        const char *const _left_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _right_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (_expression_k->kind_ == zlang_expression_mod_ && !zlang_is_integral_type(_left_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "modulo requires integral operands");
            return NULL;
        }
        const bool _numeric_k = zlang_is_numeric_type(_left_k);
        if (!_numeric_k || !zlang_type_matches(_left_k, _right_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "arithmetic requires two matching numeric operands");
            return NULL;
        }
        return _left_k;
    }
    case zlang_expression_compound_assignment_: {
        const zlang_ast_expression_t *const _target_k =
            _expression_k->left_ < context->program_->expression_count_
                ? &context->program_->expressions_[_expression_k->left_]
                : NULL;
        const zlang_symbol_t *const _symbol_k =
            _target_k != NULL && _target_k->kind_ == zlang_expression_identifier_
                ? zlang_find_symbol(context, _target_k->name_)
                : NULL;
        if (_symbol_k == NULL && _target_k != NULL && context->current_struct_ != NULL &&
            _target_k->kind_ == zlang_expression_identifier_ &&
            zlang_find_field(context->program_, context->current_struct_, _target_k->name_) !=
                NULL) {
            const zlang_ast_statement_t *const _field_k =
                zlang_find_field(context->program_, context->current_struct_, _target_k->name_);
            const char *const _actual_k =
                zlang_analyze_expression(context, _expression_k->right_, statement);
            if (!zlang_type_matches(_field_k->type_name_, _actual_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement,
                                              "compound assignment requires a matching field type");
                return NULL;
            }
            return _actual_k;
        }
        if (_symbol_k == NULL) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement,
                                          "compound assignment target is not a declared scalar");
            return NULL;
        }
        if (_symbol_k->is_const_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "cannot assign to a const declaration");
            return NULL;
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (_expression_k->operator_ == zlang_expression_mod_ &&
            !zlang_is_integral_type(_symbol_k->type_name_)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "modulo requires an integral target");
            return NULL;
        }
        const bool _numeric_k = zlang_is_numeric_type(_symbol_k->type_name_);
        if (!_numeric_k || !zlang_type_matches(_symbol_k->type_name_, _actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "compound assignment requires a matching numeric type");
            return NULL;
        }
        zlang_mark_mutated(context, _symbol_k->name_);
        return _actual_k;
    }
    case zlang_expression_length_: {
        const zlang_symbol_t *const _target_k = zlang_find_symbol(context, _expression_k->name_);
        if (_target_k == NULL || !_target_k->is_sequence_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "length target is not a declared array");
            return NULL;
        }
        return "uint32";
    }
    case zlang_expression_equal_:
    case zlang_expression_less_:
    case zlang_expression_greater_:
    case zlang_expression_less_equal_:
    case zlang_expression_greater_equal_:
    case zlang_expression_not_equal_: {
        const char *const _left_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _right_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_type_matches(_left_k, _right_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "comparison requires two operands of the same type");
            return NULL;
        }
        const bool _ordering_k = _expression_k->kind_ != zlang_expression_equal_ &&
                                 _expression_k->kind_ != zlang_expression_not_equal_;
        const bool _comparable_k =
            zlang_is_numeric_type(_left_k) || zlang_type_matches("boolean", _left_k) ||
            zlang_type_matches("string", _left_k) || zlang_is_enum_type(context->program_, _left_k);
        if (!_comparable_k || (_ordering_k && zlang_type_matches("string", _left_k))) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "unsupported comparison operand type");
            return NULL;
        }
        return "boolean";
    }
    case zlang_expression_not_: {
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        if (!zlang_type_matches("boolean", _actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "logical negation requires a boolean operand");
            return NULL;
        }
        return "boolean";
    }
    case zlang_expression_and_:
    case zlang_expression_or_: {
        const char *const _left_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _right_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_type_matches("boolean", _left_k) || !zlang_type_matches("boolean", _right_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "logical operators require boolean operands");
            return NULL;
        }
        return "boolean";
    }
    case zlang_expression_string_concat_: {
        const char *const _left_k =
            zlang_analyze_expression(context, _expression_k->left_, statement);
        const char *const _right_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_type_matches("string", _left_k) || !zlang_type_matches("string", _right_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "string concatenation requires string operands");
            return NULL;
        }
        return "string";
    }
    case zlang_expression_view_: {
        bool _ok_k = _expression_k->argument_count_ == 3U;
        const zlang_ast_expression_t *const _source_k =
            _expression_k->argument_indices_[0] < context->program_->expression_count_
                ? &context->program_->expressions_[_expression_k->argument_indices_[0]]
                : NULL;
        const zlang_symbol_t *const _source_symbol_k =
            _source_k != NULL && _source_k->kind_ == zlang_expression_identifier_
                ? zlang_find_symbol(context, _source_k->name_)
                : NULL;
        if (_source_symbol_k == NULL || !_source_symbol_k->is_sequence_ ||
            _source_symbol_k->rank_ != 1U ||
            (_source_symbol_k->is_const_ && !context->expected_const_view_)) {
            _ok_k = false;
        }
        for (size_t _argument = 1U; _argument < 3U && _ok_k; ++_argument) {
            const char *const _type_k = zlang_analyze_expression(
                context, _expression_k->argument_indices_[_argument], statement);
            _ok_k = zlang_type_matches("uint32", _type_k);
        }
        if (!_ok_k) {
            (void)zlang_report_expression(
                context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                "to_view requires a mutable array and uint32 offset/count");
            return NULL;
        }
        zlang_ast_expression_t *const _mutable_k = &context->program_->expressions_[index];
        const int _written_k =
            snprintf(_mutable_k->inferred_type_name_, sizeof(_mutable_k->inferred_type_name_),
                     "view<%s>", _source_symbol_k->type_name_);
        if (_written_k < 0 || (size_t)_written_k >= sizeof(_mutable_k->inferred_type_name_)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "view type name is too long");
            return NULL;
        }
        _mutable_k->resolved_type_name_ = _mutable_k->inferred_type_name_;
        _mutable_k->is_const_view_ = _source_symbol_k->is_const_ || context->expected_const_view_;
        _mutable_k->view_source_storage_ = _source_symbol_k->declaration_ != NULL
                                               ? _source_symbol_k->declaration_->storage_
                                               : zlang_storage_kind_unspecified_;
        return _mutable_k->resolved_type_name_;
    }
    case zlang_expression_assignment_: {
        const zlang_ast_expression_t *const _target_k =
            _expression_k->left_ < context->program_->expression_count_
                ? &context->program_->expressions_[_expression_k->left_]
                : NULL;
        const zlang_symbol_t *const _symbol_k =
            _target_k != NULL ? zlang_find_symbol(context, _target_k->name_) : NULL;
        const zlang_ast_statement_t *_field_k = NULL;
        const bool _field_target_k =
            _target_k != NULL && _symbol_k == NULL && context->current_struct_ != NULL &&
            _target_k->kind_ == zlang_expression_identifier_ &&
            zlang_find_field(context->program_, context->current_struct_, _target_k->name_) != NULL;
        if (_field_target_k) {
            _field_k =
                zlang_find_field(context->program_, context->current_struct_, _target_k->name_);
            const char *const _actual_k =
                zlang_analyze_expression(context, _expression_k->right_, statement);
            if (!zlang_type_matches(_field_k->type_name_, _actual_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement,
                                              "field value does not match the declared field type");
                return NULL;
            }
            return _actual_k;
        }
        if (_target_k == NULL || _target_k->kind_ != zlang_expression_identifier_ ||
            _symbol_k == NULL) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement,
                                          "assignment target is not a declared identifier");
            return NULL;
        }
        if (_symbol_k->is_const_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "cannot assign to a const declaration");
            return NULL;
        }
        const zlang_ast_expression_t *const _value_k =
            _expression_k->right_ < context->program_->expression_count_
                ? &context->program_->expressions_[_expression_k->right_]
                : NULL;
        if (strcmp(_symbol_k->type_name_, "string") == 0 && _value_k != NULL &&
            _value_k->kind_ == zlang_expression_string_concat_ &&
            !_symbol_k->has_explicit_capacity_ &&
            !zlang_is_literal_string(context->program_, _expression_k->right_)) {
            (void)zlang_report_expression(
                context, ZLANG_DIAGNOSTIC_STRING_CAPACITY_REQUIRED, index, statement,
                "concatenation with a variable requires an explicit string capacity");
            return NULL;
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_type_accepts(context->program_, _symbol_k->type_name_, _actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "assignment value does not match the declared type");
            return NULL;
        }
        if (_symbol_k->is_sequence_) {
            const zlang_symbol_t *const _value_symbol_k =
                _value_k != NULL && _value_k->kind_ == zlang_expression_identifier_
                    ? zlang_find_symbol(context, _value_k->name_)
                    : NULL;
            if (_value_symbol_k == NULL || !_value_symbol_k->is_sequence_ ||
                _value_symbol_k->rank_ != _symbol_k->rank_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement,
                                              "whole-array copy requires the same array shape");
                return NULL;
            }
            for (uint32_t _axis = 0U; _axis < _symbol_k->rank_; ++_axis) {
                if (_symbol_k->extents_[_axis] != _value_symbol_k->extents_[_axis]) {
                    (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                                  statement,
                                                  "whole-array copy requires the same array shape");
                    return NULL;
                }
            }
        }
        zlang_mark_mutated(context, _symbol_k->name_);
        zlang_symbol_t *const _mutable_symbol_k =
            zlang_find_mutable_symbol(context, _symbol_k->name_);
        if (_mutable_symbol_k != NULL) {
            _mutable_symbol_k->is_moved_ = false;
        }
        return _actual_k;
    }
    case zlang_expression_index_assignment_: {
        const zlang_ast_expression_t *const _target_k =
            _expression_k->left_ < context->program_->expression_count_
                ? &context->program_->expressions_[_expression_k->left_]
                : NULL;
        const zlang_symbol_t *const _symbol_k =
            _target_k != NULL && _target_k->kind_ == zlang_expression_index_
                ? zlang_find_symbol(context, _target_k->name_)
                : NULL;
        const bool _is_view_k = _symbol_k != NULL && _symbol_k->view_element_[0] != '\0';
        if (_symbol_k == NULL || (!_symbol_k->is_sequence_ && !_is_view_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement,
                                          "index assignment target is not a declared array");
            return NULL;
        }
        if (_symbol_k->is_const_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "cannot assign to a const array");
            return NULL;
        }
        (void)zlang_analyze_expression(context, _target_k->right_, statement);
        if (!_is_view_k) {
            zlang_check_literal_index(context, statement, _symbol_k, _target_k->right_);
        }
        zlang_symbol_t *_moved_slot_source_k = NULL;
        if (_expression_k->is_move_assignment_) {
            const zlang_ast_expression_t *const _value_k =
                _expression_k->right_ < context->program_->expression_count_
                    ? &context->program_->expressions_[_expression_k->right_]
                    : NULL;
            _moved_slot_source_k =
                _value_k != NULL && _value_k->kind_ == zlang_expression_identifier_
                    ? zlang_find_mutable_symbol(context, _value_k->name_)
                    : NULL;
            if (!_symbol_k->is_element_heap_ || _moved_slot_source_k == NULL ||
                _moved_slot_source_k->is_const_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, index,
                                              statement,
                                              "move index assignment requires an owning slot");
            }
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (_moved_slot_source_k != NULL) {
            _moved_slot_source_k->is_moved_ = true;
        }
        const char *const _expected_k =
            _is_view_k ? _symbol_k->view_element_ : _symbol_k->type_name_;
        if (!zlang_type_matches(_expected_k, _actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "indexed value does not match the array element type");
            return NULL;
        }
        zlang_mark_mutated(context, _symbol_k->name_);
        return _actual_k;
    }
    case zlang_expression_append_call_: {
        const zlang_symbol_t *const _target_k = zlang_find_symbol(context, _expression_k->name_);
        if (_target_k == NULL || !_target_k->is_sequence_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "append target is not a declared array");
            return NULL;
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (!zlang_type_matches(_target_k->type_name_, _actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "appended value does not match the array element type");
            return NULL;
        }
        zlang_mark_mutated(context, _target_k->name_);
        return "void";
    }
    case zlang_expression_field_: {
        const char *_record_name_k = NULL;
        if (_expression_k->base_name_ != NULL) {
            const zlang_symbol_t *const _base_k =
                zlang_find_symbol(context, _expression_k->base_name_);
            if (_base_k != NULL && _base_k->is_moved_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                              statement, "use of a moved value");
                return NULL;
            }
            _record_name_k = _base_k != NULL ? _base_k->type_name_ : NULL;
        } else {
            _record_name_k = zlang_analyze_expression(context, _expression_k->left_, statement);
        }
        const char *const _native_field_k =
            zlang_native_result_field_type(context->program_, _record_name_k, _expression_k->name_);
        const zlang_ast_statement_t *const _record_k =
            _native_field_k != NULL ? NULL : zlang_find_struct(context->program_, _record_name_k);
        const zlang_ast_statement_t *_field_k =
            _native_field_k != NULL
                ? NULL
                : zlang_find_field(context->program_, _record_k, _expression_k->name_);
        if (_native_field_k == NULL && _field_k == NULL && _expression_k->base_name_ != NULL) {
            const zlang_symbol_t *const _base_symbol_k =
                zlang_find_symbol(context, _expression_k->base_name_);
            if (_base_symbol_k != NULL) {
                _field_k = zlang_find_constraint_field(context, _base_symbol_k->type_name_,
                                                       _expression_k->name_);
            }
        }
        if (_native_field_k == NULL && _field_k == NULL) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "field is not declared on the struct");
            return NULL;
        }
        if (_native_field_k == NULL && _field_k->is_weak_heap_ && !context->weak_binding_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_WEAK_DANGLING, index, statement,
                                          "a weak handle can only be read through upgrade()");
            return NULL;
        }
        if (_native_field_k == NULL && _field_k->kind_ == zlang_statement_array_declaration_ &&
            _expression_k->argument_count_ > 0U) {
            if (_expression_k->argument_count_ != _field_k->rank_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement, "array field index rank mismatch");
                return NULL;
            }
            for (size_t _axis = 0U; _axis < _expression_k->argument_count_; ++_axis) {
                (void)zlang_analyze_expression(context, _expression_k->argument_indices_[_axis],
                                               statement);
            }
        }
        return _native_field_k != NULL ? _native_field_k : _field_k->type_name_;
    }
    case zlang_expression_field_assignment_: {
        const zlang_ast_expression_t *const _target_k =
            _expression_k->left_ < context->program_->expression_count_
                ? &context->program_->expressions_[_expression_k->left_]
                : NULL;
        if (_target_k == NULL || _target_k->kind_ != zlang_expression_field_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement,
                                          "field assignment target is not a field access");
            return NULL;
        }
        const char *_record_name_k = NULL;
        if (_target_k->base_name_ != NULL) {
            const zlang_symbol_t *const _base_k = zlang_find_symbol(context, _target_k->base_name_);
            _record_name_k = _base_k != NULL ? _base_k->type_name_ : NULL;
        } else {
            _record_name_k = zlang_analyze_expression(context, _target_k->left_, statement);
        }
        const char *const _native_field_k =
            zlang_native_result_field_type(context->program_, _record_name_k, _target_k->name_);
        const zlang_ast_statement_t *const _record_k =
            _native_field_k != NULL ? NULL : zlang_find_struct(context->program_, _record_name_k);
        const zlang_ast_statement_t *_field_k =
            _native_field_k != NULL
                ? NULL
                : zlang_find_field(context->program_, _record_k, _target_k->name_);
        if (_native_field_k == NULL && _field_k == NULL && _target_k->base_name_ != NULL) {
            const zlang_symbol_t *const _base_symbol_k =
                zlang_find_symbol(context, _target_k->base_name_);
            if (_base_symbol_k != NULL) {
                _field_k = zlang_find_constraint_field(context, _base_symbol_k->type_name_,
                                                       _target_k->name_);
            }
        }
        if (_native_field_k == NULL && _field_k == NULL) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "field is not declared on the struct");
            return NULL;
        }
        if (_native_field_k == NULL && _field_k->kind_ == zlang_statement_array_declaration_ &&
            _target_k->argument_count_ > 0U) {
            if (_target_k->argument_count_ != _field_k->rank_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement, "array field index rank mismatch");
                return NULL;
            }
            for (size_t _axis = 0U; _axis < _target_k->argument_count_; ++_axis) {
                (void)zlang_analyze_expression(context, _target_k->argument_indices_[_axis],
                                               statement);
            }
        }
        zlang_symbol_t *_moved_field_source_k = NULL;
        if (_expression_k->is_move_assignment_) {
            const zlang_ast_expression_t *const _value_k =
                _expression_k->right_ < context->program_->expression_count_
                    ? &context->program_->expressions_[_expression_k->right_]
                    : NULL;
            _moved_field_source_k =
                _value_k != NULL && _value_k->kind_ == zlang_expression_identifier_
                    ? zlang_find_mutable_symbol(context, _value_k->name_)
                    : NULL;
            if (_field_k == NULL || _field_k->storage_ != zlang_storage_kind_heap_ ||
                _moved_field_source_k == NULL || !_moved_field_source_k->is_heap_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, index,
                                              statement,
                                              "move field assignment requires a heap handle");
            }
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_k->right_, statement);
        if (_moved_field_source_k != NULL) {
            _moved_field_source_k->is_moved_ = true;
        }
        const char *const _field_type_k =
            _native_field_k != NULL ? _native_field_k : _field_k->type_name_;
        if (!zlang_type_matches(_field_type_k, _actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "field value does not match the declared field type");
            return NULL;
        }
        if (_target_k->base_name_ != NULL) {
            const zlang_symbol_t *const _base_symbol_k =
                zlang_find_symbol(context, _target_k->base_name_);
            if (_base_symbol_k != NULL && _base_symbol_k->is_const_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement,
                                              "cannot assign to a field of a const value");
                return NULL;
            }
            if (_base_symbol_k != NULL) {
                zlang_symbol_t *const _mutable_base_k =
                    zlang_find_mutable_symbol(context, _base_symbol_k->name_);
                if (_mutable_base_k != NULL) {
                    _mutable_base_k->is_moved_ = false;
                }
                if (_base_symbol_k->is_sequence_ || _base_symbol_k->is_reference_) {
                    zlang_mark_mutated(context, _base_symbol_k->name_);
                }
            }
        } else if (_target_k->left_ < context->program_->expression_count_) {
            const zlang_ast_expression_t *const _base_k =
                &context->program_->expressions_[_target_k->left_];
            if (_base_k->kind_ == zlang_expression_index_) {
                const zlang_symbol_t *const _base_symbol_k =
                    zlang_find_symbol(context, _base_k->name_);
                if (_base_symbol_k != NULL && _base_symbol_k->is_sequence_) {
                    zlang_mark_mutated(context, _base_symbol_k->name_);
                }
            }
        }
        return _actual_k;
    }
    case zlang_expression_index_: {
        const zlang_symbol_t *const _target_k = zlang_find_symbol(context, _expression_k->name_);
        const bool _is_view_k = _target_k != NULL && _target_k->view_element_[0] != '\0';
        const bool _is_string_k = _target_k != NULL && !_target_k->is_sequence_ &&
                                  strcmp(_target_k->type_name_, "string") == 0;
        if (_is_view_k) {
            (void)zlang_analyze_expression(context, _expression_k->right_, statement);
            return _target_k->view_element_;
        }
        if (_target_k == NULL || (!_target_k->is_sequence_ && !_is_string_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement,
                                          "index target is not a declared array or string");
            return NULL;
        }
        (void)zlang_analyze_expression(context, _expression_k->right_, statement);
        zlang_check_literal_index(context, statement, _target_k, _expression_k->right_);
        return _is_string_k ? "uint32" : _target_k->type_name_;
    }
    case zlang_expression_variant_construct_: {
        const zlang_ast_statement_t *_variant_k = NULL;
        const zlang_ast_statement_t *const _constructor_k =
            zlang_find_variant_constructor(context->program_, _expression_k->name_, &_variant_k);
        if (_constructor_k == NULL || _variant_k == NULL ||
            _expression_k->argument_count_ != _constructor_k->parameter_count_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "variant constructor is not declared");
            return NULL;
        }
        for (size_t _argument = 0U;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            const zlang_parameter_t *const _parameter_k =
                &context->program_->parameters_[_constructor_k->parameter_start_ + _argument];
            const char *const _actual_k = zlang_analyze_expression(
                context, _expression_k->argument_indices_[_argument], statement);
            if (!zlang_type_matches(_parameter_k->type_name_, _actual_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _expression_k->argument_indices_[_argument],
                                              statement,
                                              "variant payload does not match the field type");
            }
        }
        return _variant_k->name_;
    }
    case zlang_expression_construct_: {
        const zlang_ast_statement_t *const _structure_k =
            zlang_find_struct(context->program_, _expression_k->name_);
        const zlang_ast_statement_t *const _constructor_k =
            zlang_find_struct_method(context->program_, _expression_k->name_, "constructor");
        if (_structure_k == NULL || _constructor_k == NULL) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "struct has no constructor");
            return NULL;
        }
        for (size_t _argument = 0U;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            (void)zlang_analyze_expression(context, _expression_k->argument_indices_[_argument],
                                           statement);
        }
        return _expression_k->name_;
    }
    case zlang_expression_method_call_: {
        const char *_struct_name_k = NULL;
        bool _static_k = false;
        const zlang_symbol_t *const _base_k = zlang_find_symbol(context, _expression_k->base_name_);
        if (_base_k == NULL && _expression_k->base_name_ != NULL &&
            strcmp(_expression_k->base_name_, "self") == 0 &&
            ((context->current_function_ != NULL && context->current_function_->is_static_) ||
             context->current_function_ == NULL)) {
            (void)zlang_report_expression(
                context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index, statement,
                "self is not available in a static function or top-level expression");
            return NULL;
        }
        if (_base_k != NULL) {
            _struct_name_k = _base_k->type_name_;
        } else if (zlang_find_struct(context->program_, _expression_k->base_name_) != NULL) {
            _struct_name_k = _expression_k->base_name_;
            _static_k = true;
        }
        if (_base_k != NULL && _base_k->is_weak_heap_ &&
            strcmp(_expression_k->name_, "upgrade") == 0 && _expression_k->argument_count_ == 0U) {
            return zlang_semantic_compose(context, "result_type<shared ", _base_k->type_name_,
                                          ",status_code>");
        }
        const bool _async_method_k =
            _struct_name_k != NULL &&
            (strcmp(_struct_name_k, "executor") == 0 || strcmp(_struct_name_k, "strand") == 0 ||
             strcmp(_struct_name_k, "work_guard") == 0 || strcmp(_struct_name_k, "timer") == 0 ||
             strcmp(_struct_name_k, "thread") == 0);
        if (_async_method_k) {
            const bool _run_k = strcmp(_expression_k->name_, "run") == 0;
            const bool _stop_k = strcmp(_expression_k->name_, "stop") == 0;
            const bool _keep_k = strcmp(_expression_k->name_, "keep") == 0;
            const bool _join_method_k = strcmp(_expression_k->name_, "join") == 0;
            const bool _valid_k = ((_run_k || _stop_k) && strcmp(_struct_name_k, "executor") == 0 &&
                                   _expression_k->argument_count_ == 0U) ||
                                  (_keep_k && strcmp(_struct_name_k, "work_guard") == 0 &&
                                   _expression_k->argument_count_ == 1U) ||
                                  (_join_method_k && strcmp(_struct_name_k, "thread") == 0 &&
                                   _expression_k->argument_count_ == 0U);
            if (!_valid_k) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                              statement, "async method is not declared");
                return NULL;
            }
            for (size_t _argument = 0U; _argument < _expression_k->argument_count_ &&
                                        _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
                 ++_argument) {
                (void)zlang_analyze_expression(context, _expression_k->argument_indices_[_argument],
                                               statement);
            }
            if (_join_method_k) {
                zlang_symbol_t *const _base_symbol_k =
                    zlang_find_mutable_symbol(context, _expression_k->base_name_);
                if (_base_symbol_k != NULL) {
                    _base_symbol_k->is_joined_ = true;
                }
            }
            return _keep_k ? "void" : _struct_name_k;
        }
        if (_struct_name_k != NULL && strncmp(_struct_name_k, "atomic_", 7U) == 0) {
            const bool _load_k = strcmp(_expression_k->name_, "load") == 0;
            const bool _exchange_k = strcmp(_expression_k->name_, "exchange") == 0;
            const bool _store_k = strcmp(_expression_k->name_, "store") == 0;
            const bool _compare_k = strcmp(_expression_k->name_, "compare_exchange") == 0;
            size_t _expected_k = 0U;
            if (_compare_k) {
                _expected_k = 3U;
            } else if (_load_k) {
                _expected_k = 1U;
            } else if (_store_k || _exchange_k) {
                _expected_k = 2U;
            }
            if (_expected_k == 0U || _expression_k->argument_count_ != _expected_k) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                              statement, "atomic method is not declared");
                return NULL;
            }
            size_t _value_count_k = 0U;
            if (_compare_k) {
                _value_count_k = 2U;
            } else if (_store_k || _exchange_k) {
                _value_count_k = 1U;
            }
            for (size_t _argument = 0U; _argument < _value_count_k; ++_argument) {
                (void)zlang_analyze_expression(context, _expression_k->argument_indices_[_argument],
                                               statement);
            }
            return _load_k || _exchange_k ? &_struct_name_k[7U] : "boolean";
        }
        const zlang_std_result_t *const _native_result_k =
            _struct_name_k != NULL ? zlang_std_find_result(_struct_name_k) : NULL;
        const char *const _generic_payload_k =
            zlang_generic_result_payload(context->program_, _struct_name_k);
        if (_native_result_k != NULL || _generic_payload_k != NULL) {
            const char *_method_type_k = NULL;
            if (_native_result_k != NULL) {
                _method_type_k =
                    zlang_std_native_result_method_type(_native_result_k, _expression_k->name_);
            } else if (strcmp(_expression_k->name_, "is_ok") == 0) {
                _method_type_k = "boolean";
            } else if (strcmp(_expression_k->name_, "get") == 0) {
                const char *const _handle_element_k =
                    zlang_semantic_handle_element(_generic_payload_k);
                _method_type_k = _handle_element_k != NULL ? _handle_element_k : _generic_payload_k;
            } else if (strcmp(_expression_k->name_, "message") == 0 ||
                       strcmp(_expression_k->name_, "dump") == 0) {
                _method_type_k = "string";
            } else if (strcmp(_expression_k->name_, "time") == 0) {
                _method_type_k = "uint64";
            }
            if (_expression_k->argument_count_ != 0U || _method_type_k == NULL) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                              statement, "result method is not declared");
                return NULL;
            }
            return _method_type_k;
        }
        const zlang_ast_statement_t *const _method_k =
            zlang_find_struct_method_any(context->program_, _struct_name_k, _expression_k->name_);
        const zlang_ast_statement_t *const _constraint_method_k =
            _method_k == NULL && _struct_name_k != NULL
                ? zlang_find_constraint_method(context, _struct_name_k, _expression_k->name_)
                : NULL;
        if (_constraint_method_k != NULL) {
            for (size_t _argument = 0U; _argument < _expression_k->argument_count_ &&
                                        _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
                 ++_argument) {
                (void)zlang_analyze_expression(context, _expression_k->argument_indices_[_argument],
                                               statement);
            }
            return _constraint_method_k->type_name_;
        }
        if (_struct_name_k == NULL || _method_k == NULL || _method_k->is_static_ != _static_k) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "method is not declared on the struct");
            return NULL;
        }
        for (size_t _argument = 0U;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            (void)zlang_analyze_expression(context, _expression_k->argument_indices_[_argument],
                                           statement);
        }
        return _method_k->type_name_;
    }
    case zlang_expression_executor_: {
        if (_expression_k->argument_count_ > 1U) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN, index,
                                          statement, "executor takes at most one worker count");
            return NULL;
        }
        if (_expression_k->argument_count_ == 1U) {
            const char *const _count_k =
                zlang_analyze_expression(context, _expression_k->argument_indices_[0], statement);
            if (!zlang_type_matches("uint32", _count_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement, "executor worker count must be uint32");
            }
        }
        return "result_type<executor,status_code>";
    }
    case zlang_expression_strand_:
    case zlang_expression_make_strand_: {
        if (_expression_k->argument_count_ != 1U ||
            _expression_k->argument_indices_[0] >= context->program_->expression_count_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN, index,
                                          statement, "make_strand requires one executor");
            return NULL;
        }
        const char *const _executor_k =
            zlang_analyze_expression(context, _expression_k->argument_indices_[0], statement);
        if (!zlang_type_matches("executor", _executor_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "make_strand requires an executor");
        }
        return "result_type<strand,status_code>";
    }
    case zlang_expression_work_guard_: {
        if (_expression_k->argument_count_ != 0U) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN, index,
                                          statement, "work_guard takes no arguments");
            return NULL;
        }
        return "result_type<work_guard,status_code>";
    }
    case zlang_expression_timer_:
    case zlang_expression_post_: {
        const bool _timer_k = _expression_k->kind_ == zlang_expression_timer_;
        const char *const _first_k =
            _expression_k->argument_count_ > 0U &&
                    _expression_k->argument_indices_[0] < context->program_->expression_count_
                ? zlang_analyze_expression(context, _expression_k->argument_indices_[0], statement)
                : NULL;
        const bool _timer_target_k = _timer_k && zlang_type_matches("executor", _first_k);
        const size_t _first_task_k = _timer_target_k ? 2U : 1U;
        if (_expression_k->argument_count_ < _first_task_k + 1U ||
            _expression_k->argument_indices_[_first_task_k] >=
                context->program_->expression_count_) {
            (void)zlang_report_expression(
                context, ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN, index, statement,
                _timer_k ? "after requires duration and task" : "post requires target and task");
            return NULL;
        }
        if (_timer_k) {
            const size_t _delay_index_k = _timer_target_k ? 1U : 0U;
            const char *const _delay_k = zlang_analyze_expression(
                context, _expression_k->argument_indices_[_delay_index_k], statement);
            if (!zlang_type_matches("uint32", _delay_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement, "timer delay must be uint32");
            }
        } else {
            const char *const _target_k =
                zlang_analyze_expression(context, _expression_k->argument_indices_[0], statement);
            if (!zlang_type_matches("executor", _target_k) &&
                !zlang_type_matches("strand", _target_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement, "post requires an executor or strand");
            }
        }
        const zlang_ast_expression_t *const _task_k =
            &context->program_->expressions_[_expression_k->argument_indices_[_first_task_k]];
        const char *_task_name_k = NULL;
        if (_task_k->kind_ == zlang_expression_identifier_) {
            const zlang_ast_statement_t *const _function_k =
                zlang_find_declaration_statement(context->program_, _task_k->name_);
            if (_function_k != NULL && _function_k->kind_ == zlang_statement_function_) {
                _task_name_k = _task_k->name_;
            }
        }
        if (_task_name_k == NULL) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "async target is not a declared function");
            return NULL;
        }
        const zlang_ast_statement_t *const _function_k =
            zlang_find_declaration_statement(context->program_, _task_name_k);
        const size_t _count_k = _expression_k->argument_count_ - (_first_task_k + 1U);
        if (_count_k != _function_k->parameter_count_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "async argument count does not match the declaration");
        }
        const size_t _limit_k =
            _count_k < _function_k->parameter_count_ ? _count_k : _function_k->parameter_count_;
        for (size_t _argument = 0U; _argument < _limit_k; ++_argument) {
            const zlang_parameter_t *const _parameter_k =
                &context->program_->parameters_[_function_k->parameter_start_ + _argument];
            const size_t _argument_index_k =
                _expression_k->argument_indices_[_first_task_k + 1U + _argument];
            const bool _moved_k = _expression_k->argument_is_move_[_first_task_k + 1U + _argument];
            const char *const _parameter_type_k = _parameter_k->type_name_;
            const bool _handle_parameter_k =
                _parameter_type_k != NULL && (strcmp(_parameter_type_k, "executor") == 0 ||
                                              strcmp(_parameter_type_k, "strand") == 0 ||
                                              strcmp(_parameter_type_k, "work_guard") == 0 ||
                                              strcmp(_parameter_type_k, "thread") == 0 ||
                                              strcmp(_parameter_type_k, "timer") == 0);
            if ((_parameter_k->is_reference_ && !_handle_parameter_k) || _parameter_k->is_array_ ||
                _parameter_k->is_view_ ||
                (_parameter_type_k != NULL && strcmp(_parameter_type_k, "string") == 0)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN,
                                              _argument_index_k, statement,
                                              "async arguments must be owned scalar values");
                continue;
            }
            zlang_symbol_t *_moved_symbol_k = NULL;
            if (_moved_k) {
                const zlang_ast_expression_t *const _argument_k =
                    _argument_index_k < context->program_->expression_count_
                        ? &context->program_->expressions_[_argument_index_k]
                        : NULL;
                _moved_symbol_k =
                    _argument_k != NULL && _argument_k->kind_ == zlang_expression_identifier_
                        ? zlang_find_mutable_symbol(context, _argument_k->name_)
                        : NULL;
                if (_moved_symbol_k == NULL || !_moved_symbol_k->is_heap_) {
                    (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE,
                                                  _argument_index_k, statement,
                                                  "moved async argument must be a heap handle");
                } else {
                    _moved_symbol_k->is_moved_ = true;
                }
            }
            const char *const _actual_k =
                zlang_analyze_expression(context, _argument_index_k, statement);
            if (!zlang_type_accepts(context->program_, _parameter_k->type_name_, _actual_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _argument_index_k, statement,
                                              "async argument does not match the parameter type");
            }
        }
        return "result_type<void,status_code>";
    }
    case zlang_expression_spawn_: {
        const zlang_symbol_t *_function_k = zlang_find_symbol(context, _expression_k->name_);
        const zlang_ast_statement_t *_target_k =
            _function_k != NULL && _function_k->declaration_ != NULL &&
                    _function_k->declaration_->kind_ == zlang_statement_function_
                ? _function_k->declaration_
                : NULL;
        if (_target_k == NULL || _target_k->is_extern_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "spawn target is not a declared function");
            return NULL;
        }
        if (_expression_k->argument_count_ != _target_k->parameter_count_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "spawn argument count does not match the declaration");
        }
        const size_t _limit_k = _expression_k->argument_count_ < _target_k->parameter_count_
                                    ? _expression_k->argument_count_
                                    : _target_k->parameter_count_;
        for (size_t _argument = 0U; _argument < _limit_k; ++_argument) {
            const zlang_parameter_t *const _parameter_k =
                &context->program_->parameters_[_target_k->parameter_start_ + _argument];
            const size_t _argument_index_k = _expression_k->argument_indices_[_argument];
            const bool _moved_k = _expression_k->argument_is_move_[_argument];
            const char *const _parameter_type_k = _parameter_k->type_name_;
            const bool _handle_parameter_k =
                _parameter_type_k != NULL && (strcmp(_parameter_type_k, "executor") == 0 ||
                                              strcmp(_parameter_type_k, "strand") == 0 ||
                                              strcmp(_parameter_type_k, "work_guard") == 0 ||
                                              strcmp(_parameter_type_k, "thread") == 0 ||
                                              strcmp(_parameter_type_k, "timer") == 0);
            if ((_parameter_k->is_reference_ && !_handle_parameter_k) || _parameter_k->is_array_ ||
                _parameter_k->is_view_ ||
                (_parameter_type_k != NULL && strcmp(_parameter_type_k, "string") == 0)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN,
                                              _argument_index_k, statement,
                                              "spawn arguments must be owned scalar values");
                continue;
            }
            zlang_symbol_t *_moved_symbol_k = NULL;
            if (_moved_k) {
                const zlang_ast_expression_t *const _argument_expression_k =
                    _argument_index_k < context->program_->expression_count_
                        ? &context->program_->expressions_[_argument_index_k]
                        : NULL;
                _moved_symbol_k =
                    _argument_expression_k != NULL &&
                            _argument_expression_k->kind_ == zlang_expression_identifier_
                        ? zlang_find_mutable_symbol(context, _argument_expression_k->name_)
                        : NULL;
                if (_moved_symbol_k == NULL || !_moved_symbol_k->is_heap_) {
                    (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE,
                                                  _argument_index_k, statement,
                                                  "moved spawn argument must be a heap handle");
                } else {
                    _moved_symbol_k->is_moved_ = true;
                }
            }
            const char *const _actual_k =
                zlang_analyze_expression(context, _argument_index_k, statement);
            if (!zlang_type_accepts(context->program_, _parameter_k->type_name_, _actual_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _argument_index_k, statement,
                                              "spawn argument does not match the parameter type");
            }
        }
        return "result_type<thread,status_code>";
    }
    case zlang_expression_call_: {
        const zlang_symbol_t *_function_k = zlang_find_symbol(context, _expression_k->name_);
        const bool _imported_k = _function_k != NULL && _function_k->declaration_ != NULL &&
                                 _function_k->declaration_->kind_ == zlang_statement_import_;
        if (!_imported_k && (_function_k == NULL || !_function_k->is_function_)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, index,
                                          statement, "call target is not a declared function");
            return NULL;
        }
        if (!_imported_k && _function_k != NULL && _function_k->declaration_ != NULL) {
            zlang_ast_expression_t *const _call_expression_k =
                &context->program_->expressions_[index];
            _call_expression_k->is_reference_result_ =
                _function_k->declaration_->result_category_ == zlang_result_category_reference_;
            _call_expression_k->is_clone_result_ =
                _function_k->declaration_->result_category_ == zlang_result_category_clone_;
            _call_expression_k->is_move_result_ =
                _function_k->declaration_->result_category_ == zlang_result_category_value_;
        }
        if (_imported_k) {
            const char *_argument_types_k[ZLANG_STD_MAX_PARAMETERS] = {NULL};
            const size_t _argument_count_k =
                _expression_k->argument_count_ < ZLANG_STD_MAX_PARAMETERS
                    ? _expression_k->argument_count_
                    : ZLANG_STD_MAX_PARAMETERS;
            for (size_t _argument = 0U; _argument < _argument_count_k; ++_argument) {
                const size_t _argument_index_k = _expression_k->argument_indices_[_argument];
                _argument_types_k[_argument] =
                    zlang_analyze_expression(context, _argument_index_k, statement);
                if (_argument_types_k[_argument] != NULL &&
                    _argument_index_k < context->program_->expression_count_) {
                    zlang_ast_expression_t *const _argument_expression_k =
                        &context->program_->expressions_[_argument_index_k];
                    _argument_expression_k->resolved_type_name_ = _argument_types_k[_argument];
                }
            }
            const zlang_std_function_t *const _std_k = zlang_std_resolve_by_name(
                _expression_k->name_, _argument_types_k, _argument_count_k);
            if (_std_k == NULL) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                              statement,
                                              "no standard overload matches the argument types");
                return NULL;
            }
            size_t _destination_parameter_k = ZLANG_CALL_ARGUMENT_CAPACITY;
            for (size_t _parameter = 0U; _parameter < _std_k->parameter_count_; ++_parameter) {
                if (!_std_k->parameter_is_reference_[_parameter] ||
                    _std_k->parameter_is_const_[_parameter] ||
                    _std_k->parameter_types_[_parameter] == NULL ||
                    strcmp(_std_k->parameter_types_[_parameter], "string") != 0) {
                    continue;
                }
                _destination_parameter_k = _parameter;
                break;
            }
            const bool _needs_bounded_destination_k =
                _destination_parameter_k < ZLANG_CALL_ARGUMENT_CAPACITY &&
                _destination_parameter_k < _expression_k->argument_count_ &&
                strcmp(_std_k->domain_, "io") == 0 &&
                (strcmp(_std_k->name_, "read") == 0 || strcmp(_std_k->name_, "read_line") == 0);
            if (_needs_bounded_destination_k) {
                const size_t _argument_index_k =
                    _expression_k->argument_indices_[_destination_parameter_k];
                const zlang_ast_expression_t *const _argument_expression_k =
                    _argument_index_k < context->program_->expression_count_
                        ? &context->program_->expressions_[_argument_index_k]
                        : NULL;
                const zlang_symbol_t *const _destination_k =
                    _argument_expression_k != NULL &&
                            _argument_expression_k->kind_ == zlang_expression_identifier_
                        ? zlang_find_symbol(context, _argument_expression_k->name_)
                        : NULL;
                if (_destination_k == NULL || !_destination_k->has_explicit_capacity_ ||
                    _destination_k->is_const_ || _destination_k->capacity_ == 0U) {
                    (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index,
                                                  statement,
                                                  "read requires a mutable bounded string");
                    return NULL;
                }
            }
            return _std_k->return_type_;
        }
        if (_expression_k->argument_count_ != _function_k->parameter_count_) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, index, statement,
                                          "call argument count does not match the declaration");
        }
        const size_t _argument_limit_k =
            _expression_k->argument_count_ < ZLANG_CALL_ARGUMENT_CAPACITY
                ? _expression_k->argument_count_
                : ZLANG_CALL_ARGUMENT_CAPACITY;
        const size_t _count_k = _argument_limit_k < _function_k->parameter_count_
                                    ? _argument_limit_k
                                    : _function_k->parameter_count_;
        const char *_moved_names_k[ZLANG_CALL_ARGUMENT_CAPACITY];
        size_t _moved_name_count_k = 0U;
        for (size_t _argument = 0U; _argument < _count_k; ++_argument) {
            const size_t _expression_index_k = _expression_k->argument_indices_[_argument];
            const size_t _parameter_index_k = _function_k->parameter_start_ + _argument;
            if (_parameter_index_k >= context->program_->parameter_count_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _expression_index_k, statement,
                                              "call parameter table is incomplete");
                continue;
            }
            const zlang_parameter_t *const _parameter_k =
                &context->program_->parameters_[_parameter_index_k];
            const char *const _expected_k = _parameter_k->type_name_;
            const bool _previous_const_view_k = context->expected_const_view_;
            context->expected_const_view_ =
                _parameter_k->is_const_ && zlang_std_is_view_type(_expected_k);
            zlang_symbol_t *_moved_argument_symbol_k = NULL;
            const bool _argument_is_move_k = _argument < ZLANG_CALL_ARGUMENT_CAPACITY &&
                                             _expression_k->argument_is_move_[_argument];
            if (_argument_is_move_k) {
                _moved_argument_symbol_k = zlang_check_moved_argument(
                    context, statement, _expression_index_k, _moved_names_k, &_moved_name_count_k);
            }
            bool _argument_is_const_k = false;
            if (_parameter_k->is_reference_ &&
                !zlang_expression_is_lvalue(context, _expression_index_k, &_argument_is_const_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _expression_index_k, statement,
                                              "reference argument must be an lvalue");
            } else if (_parameter_k->is_reference_ && !_parameter_k->is_const_ &&
                       _argument_is_const_k) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _expression_index_k, statement,
                                              "mutable reference cannot bind a const argument");
            }
            zlang_check_argument_shape(context, statement, _parameter_k, _expression_index_k);
            zlang_check_ownership_argument(context, statement, _parameter_k, _expression_index_k,
                                           _argument_is_move_k);
            const char *const _actual_k =
                zlang_analyze_expression(context, _expression_index_k, statement);
            context->expected_const_view_ = _previous_const_view_k;
            if (_moved_argument_symbol_k != NULL) {
                _moved_argument_symbol_k->is_moved_ = true;
            }
            const zlang_ast_expression_t *const _argument_k =
                _expression_index_k < context->program_->expression_count_
                    ? &context->program_->expressions_[_expression_index_k]
                    : NULL;
            if (_argument_k != NULL && _argument_k->is_const_view_ &&
                zlang_std_is_view_type(_expected_k) && !_parameter_k->is_const_) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _expression_index_k, statement,
                                              "const view cannot bind a mutable view parameter");
            }
            if (!zlang_type_accepts(context->program_, _expected_k, _actual_k)) {
                (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                              _expression_index_k, statement,
                                              "call argument does not match the parameter type");
            }
            /* A parameter that states its shape accepts exactly that shape. */
            if (_parameter_k->is_array_ && _parameter_k->has_explicit_extents_) {
                const zlang_ast_expression_t *const _shape_argument_k =
                    _expression_index_k < context->program_->expression_count_
                        ? &context->program_->expressions_[_expression_index_k]
                        : NULL;
                const zlang_symbol_t *const _shape_symbol_k =
                    _shape_argument_k != NULL &&
                            _shape_argument_k->kind_ == zlang_expression_identifier_
                        ? zlang_find_symbol(context, _shape_argument_k->name_)
                        : NULL;
                bool _shape_matches_k =
                    _shape_symbol_k != NULL && _shape_symbol_k->rank_ == _parameter_k->rank_;
                for (uint32_t _axis = 0U; _shape_matches_k && _axis < _parameter_k->rank_;
                     ++_axis) {
                    _shape_matches_k =
                        _shape_symbol_k->extents_[_axis] == _parameter_k->extents_[_axis];
                }
                /* The declared shape also fixes the element storage, so an element-heap array does
                   not bind a plain-element parameter. */
                if (_shape_matches_k && _shape_symbol_k != NULL &&
                    _shape_symbol_k->is_element_heap_) {
                    (void)zlang_report_expression(
                        context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, _expression_index_k, statement,
                        "an element heap array does not match a plain element parameter");
                } else if (!_shape_matches_k) {
                    (void)zlang_report_expression(
                        context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, _expression_index_k, statement,
                        "call argument shape does not match the parameter shape");
                }
            }
            /* A clone parameter copies its argument, which a move-only value cannot allow. */
            if (!_parameter_k->is_reference_ &&
                zlang_struct_has_unique_fields(context->program_, _expected_k) &&
                _expression_index_k < context->program_->expression_count_) {
                const zlang_ast_expression_t *const _copied_k =
                    &context->program_->expressions_[_expression_index_k];
                const bool _moved_argument_k = _argument < _expression_k->argument_count_ &&
                                               _expression_k->argument_is_move_[_argument];
                if (_copied_k->kind_ != zlang_expression_construct_ &&
                    _copied_k->kind_ != zlang_expression_call_ && !_moved_argument_k) {
                    (void)zlang_report_expression(
                        context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, _expression_index_k, statement,
                        "a struct with a unique field can only be built or moved, not copied");
                }
            }
        }
        return _function_k->type_name_;
    }
    default:
        return NULL;
    }
}

static bool zlang_analyze_initializers(zlang_semantic_context_t *context,
                                       const zlang_ast_statement_t *statement) {
    bool _result_k = true;
    for (size_t _index = 0U; _index < statement->initializer_count_; ++_index) {
        const size_t _expression_index_k = statement->initializer_start_ + _index;
        const char *const _actual_k =
            zlang_analyze_expression(context, _expression_index_k, statement);
        if (!zlang_type_matches(statement->type_name_, _actual_k)) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                          _expression_index_k, statement,
                                          "initializer element does not match the array type");
            _result_k = false;
        }
    }
    return _result_k;
}

static bool zlang_statement_in_method(const zlang_program_t *program,
                                      const zlang_ast_statement_t *structure, size_t index) {
    const size_t _end_k = structure->body_start_ + structure->body_count_;
    for (size_t _member = structure->body_start_;
         _member < _end_k && _member < program->statement_count_; ++_member) {
        const zlang_ast_statement_t *const _member_k = &program->statements_[_member];
        if (_member_k->kind_ != zlang_statement_function_ || _member_k->body_count_ == 0U) {
            continue;
        }
        const size_t _method_end_k = _member_k->body_start_ + _member_k->body_count_;
        if (index >= _member_k->body_start_ && index < _method_end_k) {
            return true;
        }
    }
    return false;
}

static bool zlang_analyze_body(zlang_semantic_context_t *context, size_t start, size_t count);
// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_body_has_escape(const zlang_program_t *program, size_t start, size_t count,
                                  uint32_t depth) {
    if (program == NULL || depth > 8U) {
        return false;
    }
    const size_t _end_k = start + count;
    for (size_t _index = start; _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_return_ ||
            _statement_k->kind_ == zlang_statement_jump_ ||
            zlang_body_has_escape(program, _statement_k->body_start_, _statement_k->body_count_,
                                  depth + 1U) ||
            zlang_body_has_escape(program, _statement_k->else_start_, _statement_k->else_count_,
                                  depth + 1U)) {
            return true;
        }
    }
    return false;
}

/* Copying a value whose handle has a single owner is a downgrade the compiler refuses. */
static bool zlang_validate_declaration_copy(zlang_semantic_context_t *context,
                                            const zlang_ast_statement_t *statement) {
    if (statement->expression_ == ZLANG_NO_EXPRESSION ||
        statement->expression_ >= context->program_->expression_count_) {
        return true;
    }
    const zlang_ast_expression_t *const _source_k =
        &context->program_->expressions_[statement->expression_];
    if (statement->is_unique_heap_ && strcmp(statement->type_name_, "string") == 0 &&
        !statement->is_move_expression_) {
        const zlang_symbol_t *const _symbol_k = _source_k->kind_ == zlang_expression_identifier_
                                                    ? zlang_find_symbol(context, _source_k->name_)
                                                    : NULL;
        if (_symbol_k != NULL && _symbol_k->type_name_ != NULL &&
            strcmp(_symbol_k->type_name_, "string") == 0) {
            return zlang_report(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, statement,
                                "a unique heap string can only be built or moved, not copied");
        }
    }
    if (zlang_struct_has_unique_fields(context->program_, statement->type_name_)) {
        const bool _fresh_k = _source_k->kind_ == zlang_expression_construct_ ||
                              _source_k->kind_ == zlang_expression_call_;
        if (!_fresh_k && !statement->is_move_expression_) {
            return zlang_report(
                context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, statement,
                "a struct with a unique field can only be built or moved, not copied");
        }
    }
    return true;
}

/* Container and element carry storage and ownership independently; reject the shapes the block
   cannot release yet. */
/* A weak handle keeps a control block alive; `unique heap` has none, because it is the only owner.
   Binding a weak handle to a unique one would call the shared runtime on a plain block, which
   writes before the payload. */
static bool zlang_reject_weak_over_unique(zlang_semantic_context_t *context,
                                          const zlang_ast_statement_t *statement) {
    if (!statement->is_weak_heap_ || statement->expression_ == ZLANG_NO_EXPRESSION ||
        statement->expression_ >= context->program_->expression_count_) {
        return true;
    }
    const zlang_ast_expression_t *const _source_k =
        &context->program_->expressions_[statement->expression_];
    if (_source_k->kind_ != zlang_expression_identifier_ || _source_k->name_ == NULL) {
        return true;
    }
    const zlang_symbol_t *const _owner_k = zlang_find_symbol(context, _source_k->name_);
    if (_owner_k == NULL || !_owner_k->is_heap_ || _owner_k->is_weak_heap_) {
        return true;
    }
    const zlang_ast_statement_t *const _declaration_k = _owner_k->declaration_;
    if (_declaration_k == NULL || !_declaration_k->is_unique_heap_) {
        return true;
    }
    return zlang_report(context, ZLANG_DIAGNOSTIC_WEAK_DANGLING, statement,
                        "a weak handle needs a shared owner; a unique handle has no control block");
}

static bool zlang_validate_array_declaration(zlang_semantic_context_t *context,
                                             const zlang_ast_statement_t *statement) {
    /* A shared container owns its elements through the generated block destructor. */
    if (statement->is_weak_heap_ && statement->is_element_heap_) {
        return zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                            "a weak container cannot own heap elements");
    }
    if (statement->storage_ == zlang_storage_kind_heap_ &&
        statement->expression_ != ZLANG_NO_EXPRESSION &&
        statement->expression_ < context->program_->expression_count_ &&
        context->program_->expressions_[statement->expression_].kind_ ==
            zlang_expression_identifier_ &&
        !statement->is_shared_heap_ && !statement->is_move_expression_) {
        return zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                            "a unique heap array is built in place and cannot be copied");
    }
    return true;
}

/* The walker is one arm per statement kind by design; the shape and move checks it used to inline
   live in named helpers. */
// NOLINTNEXTLINE(misc-no-recursion,readability-function-size)
static bool zlang_analyze_statement(zlang_semantic_context_t *context,
                                    const zlang_ast_statement_t *statement) {
    bool _result_k = true;
    switch (statement->kind_) {
    case zlang_statement_variant_: {
        if (statement->body_count_ == 0U || statement->body_count_ > 4U) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "variant requires between one and four constructors");
            break;
        }
        const size_t _end_k = statement->body_start_ + statement->body_count_;
        for (size_t _index = statement->body_start_;
             _index < _end_k && _index < context->program_->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _constructor_k =
                &context->program_->statements_[_index];
            if (_constructor_k->kind_ != zlang_statement_variant_constructor_ ||
                _constructor_k->owner_name_ == NULL ||
                strcmp(_constructor_k->owner_name_, statement->name_) != 0 ||
                _constructor_k->expression_ != _index - statement->body_start_ + 1U) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                         "variant constructor table is invalid");
                continue;
            }
            for (size_t _other = 0U; _other < _index; ++_other) {
                const zlang_ast_statement_t *const _previous_k =
                    &context->program_->statements_[_other];
                if (_previous_k->kind_ == zlang_statement_variant_constructor_ &&
                    _previous_k->name_ != NULL && _constructor_k->name_ != NULL &&
                    strcmp(_previous_k->name_, _constructor_k->name_) == 0) {
                    _result_k =
                        zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION,
                                     _constructor_k, "variant constructor is declared twice");
                }
            }
            const size_t _payload_end_k =
                _constructor_k->parameter_start_ + _constructor_k->parameter_count_;
            for (size_t _field = _constructor_k->parameter_start_;
                 _field < _payload_end_k && _field < context->program_->parameter_count_;
                 ++_field) {
                const zlang_parameter_t *const _payload_k = &context->program_->parameters_[_field];
                if (!zlang_is_variant_payload_type(context->program_, _payload_k->type_name_)) {
                    _result_k =
                        zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, _constructor_k,
                                     "variant payload must be a scalar or enum");
                    continue;
                }
                for (size_t _previous = _constructor_k->parameter_start_; _previous < _field;
                     ++_previous) {
                    const zlang_parameter_t *const _previous_k =
                        &context->program_->parameters_[_previous];
                    if (_previous_k->name_ != NULL && _payload_k->name_ != NULL &&
                        strcmp(_previous_k->name_, _payload_k->name_) == 0) {
                        _result_k =
                            zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION,
                                         _constructor_k, "variant payload field is declared twice");
                    }
                }
            }
        }
        break;
    }
    case zlang_statement_struct_: {
        if (statement->is_extern_) {
            if (statement->header_name_ == NULL || statement->body_count_ == 0U ||
                statement->is_generic_ || statement->base_name_ != NULL ||
                statement->uses_count_ != 0U || statement->implements_count_ != 0U) {
                _result_k =
                    zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                 "extern struct requires fields and a header, without inheritance");
                break;
            }
            const size_t _end_k = statement->body_start_ + statement->body_count_;
            for (size_t _field = statement->body_start_;
                 _field < _end_k && _field < context->program_->statement_count_; ++_field) {
                const zlang_ast_statement_t *const _field_k =
                    &context->program_->statements_[_field];
                if (_field_k->kind_ != zlang_statement_declaration_ ||
                    !zlang_is_known_type(context, _field_k->type_name_) ||
                    _field_k->has_explicit_capacity_ || _field_k->has_element_capacity_ ||
                    _field_k->expression_ != ZLANG_NO_EXPRESSION ||
                    _field_k->initializer_count_ != 0U ||
                    (!zlang_is_variant_payload_type(context->program_, _field_k->type_name_) &&
                     strcmp(_field_k->type_name_, "string") != 0)) {
                    _result_k =
                        zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, _field_k,
                                     "extern struct fields must be plain scalar, enum or string "
                                     "fields");
                    continue;
                }
                for (size_t _previous = statement->body_start_; _previous < _field; ++_previous) {
                    const zlang_ast_statement_t *const _previous_k =
                        &context->program_->statements_[_previous];
                    if (_previous_k->kind_ == zlang_statement_declaration_ &&
                        _previous_k->name_ != NULL && _field_k->name_ != NULL &&
                        strcmp(_previous_k->name_, _field_k->name_) == 0) {
                        _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION,
                                                 _field_k, "extern struct field is declared twice");
                        break;
                    }
                }
            }
            break;
        }
        if (!zlang_validate_generic_declaration(context, statement)) {
            return false;
        }
        const zlang_ast_statement_t *const _previous_generic_k =
            context->current_generic_declaration_;
        if (statement->is_generic_) {
            context->current_generic_declaration_ = statement;
        }
        if (statement->base_name_ != NULL) {
            if (zlang_find_struct(context->program_, statement->base_name_) == NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                         "base struct is not declared");
            } else if (zlang_struct_has_cycle(context->program_, statement->name_, 0U)) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                         "cyclic struct inheritance");
            }
        }
        for (size_t _trait = 0U; _trait < statement->uses_count_; ++_trait) {
            const zlang_ast_statement_t *const _trait_k =
                zlang_find_trait(context->program_, statement->uses_names_[_trait]);
            if (_trait_k == NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                         "trait is not declared");
                continue;
            }
            for (size_t _requirement = 0U; _requirement < _trait_k->requires_count_;
                 ++_requirement) {
                const char *const _interface_name_k = _trait_k->requires_names_[_requirement];
                if (zlang_find_interface(context->program_, _interface_name_k) == NULL) {
                    continue;
                }
                bool _implemented_k = false;
                for (size_t _interface = 0U; _interface < statement->implements_count_;
                     ++_interface) {
                    if (statement->implements_names_[_interface] != NULL &&
                        strcmp(statement->implements_names_[_interface], _interface_name_k) == 0) {
                        _implemented_k = true;
                    }
                }
                if (!_implemented_k) {
                    _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                             "struct does not implement a required interface");
                }
            }
        }
        for (size_t _interface = 0U; _interface < statement->implements_count_; ++_interface) {
            const zlang_ast_statement_t *const _interface_k =
                zlang_find_interface(context->program_, statement->implements_names_[_interface]);
            if (_interface_k == NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                         "implemented interface is not declared");
                continue;
            }
            const size_t _interface_end_k = _interface_k->body_start_ + _interface_k->body_count_;
            for (size_t _member = _interface_k->body_start_;
                 _member < _interface_end_k && _member < context->program_->statement_count_;
                 ++_member) {
                const zlang_ast_statement_t *const _member_k =
                    &context->program_->statements_[_member];
                if (_member_k->kind_ == zlang_statement_declaration_) {
                    const zlang_ast_statement_t *const _field_k =
                        zlang_find_field(context->program_, statement, _member_k->name_);
                    if (_field_k == NULL ||
                        !zlang_type_matches(_member_k->type_name_, _field_k->type_name_)) {
                        _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                                 "struct does not satisfy interface fields");
                    }
                    continue;
                }
                if (_member_k->kind_ != zlang_statement_function_) {
                    continue;
                }
                const zlang_ast_statement_t *const _method_k = zlang_find_struct_method_any(
                    context->program_, statement->name_, _member_k->name_);
                if (_method_k == NULL ||
                    !zlang_method_signature_matches(_member_k, _method_k, context->program_)) {
                    _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                             "struct does not satisfy interface methods");
                }
            }
        }
        for (size_t _trait = 0U; _trait < statement->uses_count_; ++_trait) {
            const zlang_ast_statement_t *const _trait_k =
                zlang_find_trait(context->program_, statement->uses_names_[_trait]);
            if (_trait_k == NULL) {
                continue;
            }
            const size_t _trait_end_k = _trait_k->body_start_ + _trait_k->body_count_;
            for (size_t _index = _trait_k->body_start_;
                 _index < _trait_end_k && _index < context->program_->statement_count_; ++_index) {
                const zlang_ast_statement_t *const _method_k =
                    &context->program_->statements_[_index];
                if (_method_k->kind_ != zlang_statement_function_ || _method_k->name_ == NULL) {
                    continue;
                }
                if (zlang_has_inherited_method(context->program_, statement, _method_k->name_)) {
                    _result_k =
                        zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, _method_k,
                                     "trait method conflicts with an inherited method");
                }
                for (size_t _previous = 0U; _previous < _trait; ++_previous) {
                    const zlang_ast_statement_t *const _previous_trait_k =
                        zlang_find_trait(context->program_, statement->uses_names_[_previous]);
                    if (_previous_trait_k == NULL) {
                        continue;
                    }
                    const size_t _previous_end_k =
                        _previous_trait_k->body_start_ + _previous_trait_k->body_count_;
                    for (size_t _previous_index = _previous_trait_k->body_start_;
                         _previous_index < _previous_end_k &&
                         _previous_index < context->program_->statement_count_;
                         ++_previous_index) {
                        const zlang_ast_statement_t *const _previous_method_k =
                            &context->program_->statements_[_previous_index];
                        if (_previous_method_k->kind_ == zlang_statement_function_ &&
                            _previous_method_k->name_ != NULL &&
                            strcmp(_previous_method_k->name_, _method_k->name_) == 0) {
                            _result_k =
                                zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION,
                                             _method_k, "trait methods conflict with each other");
                        }
                    }
                }
            }
        }
        const size_t _end_k = statement->body_start_ + statement->body_count_;
        for (size_t _index = statement->body_start_;
             _index < _end_k && _index < context->program_->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _field_k = &context->program_->statements_[_index];
            if (zlang_statement_in_method(context->program_, statement, _index)) {
                continue;
            }
            if (_field_k->kind_ == zlang_statement_function_) {
                if (zlang_find_field(context->program_, statement, _field_k->name_) != NULL) {
                    _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION,
                                             _field_k, "method name conflicts with a field");
                }
                if (zlang_inherited_method_mismatch(context->program_, statement, _field_k)) {
                    _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, _field_k,
                                             "override signature does not match the base method");
                }
                continue;
            }
            const bool _is_array_field_k = _field_k->kind_ == zlang_statement_array_declaration_;
            if ((!_is_array_field_k && _field_k->kind_ != zlang_statement_declaration_) ||
                !zlang_is_known_type(context, _field_k->type_name_)) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, _field_k,
                                         "struct field has an unknown type");
                continue;
            }
            if (_is_array_field_k) {
                if (_field_k->rank_ == 0U || _field_k->capacity_ == 0U ||
                    strcmp(_field_k->type_name_, "string") == 0 ||
                    _field_k->expression_ != ZLANG_NO_EXPRESSION ||
                    _field_k->initializer_count_ != 0U) {
                    _result_k = zlang_report(
                        context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, _field_k,
                        "array fields need fixed non-string extents and no initializer");
                }
                continue;
            }
            if (_field_k->storage_ == zlang_storage_kind_heap_) {
                /* RAII kind is orthogonal to storage: `unique heap T`, `shared heap T` and
                   `weak heap T` are valid for scalars, enums, structs and variants. A string field
                   still needs the standalone heap string, which is not implemented. */
                const bool _aggregate_k =
                    zlang_find_struct(context->program_, _field_k->type_name_) != NULL ||
                    zlang_find_variant(context->program_, _field_k->type_name_) != NULL;
                if (_field_k->expression_ != ZLANG_NO_EXPRESSION || _field_k->is_const_ ||
                    (!_field_k->is_unique_heap_ && !_field_k->is_shared_heap_ &&
                     !_field_k->is_weak_heap_ && _aggregate_k)) {
                    _result_k =
                        zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, _field_k,
                                     "heap fields need unique, shared or weak ownership");
                    continue;
                }
                continue;
            }
            const bool _bounded_string_field_k =
                strcmp(_field_k->type_name_, "string") == 0 && _field_k->has_element_capacity_ &&
                _field_k->capacity_ > 0U && _field_k->expression_ == ZLANG_NO_EXPRESSION &&
                !_field_k->is_const_;
            if (_bounded_string_field_k) {
                continue;
            }
            if (strcmp(_field_k->type_name_, "string") == 0 ||
                _field_k->expression_ != ZLANG_NO_EXPRESSION || _field_k->is_const_) {
                _result_k = zlang_report(
                    context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, _field_k,
                    "struct fields must be plain scalar, enum, or bounded string declarations");
                continue;
            }
            const zlang_ast_statement_t *const _previous_k =
                zlang_find_field(context->program_, statement, _field_k->name_);
            if (_previous_k != NULL && _previous_k != _field_k) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, _field_k,
                                         "struct field is declared twice");
            }
        }
        const zlang_ast_statement_t *const _previous_struct_k = context->current_struct_;
        context->current_struct_ = statement;
        for (size_t _index = statement->body_start_;
             _index < _end_k && _index < context->program_->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _member_k = &context->program_->statements_[_index];
            if (_member_k->kind_ == zlang_statement_function_ &&
                !zlang_analyze_statement(context, _member_k)) {
                _result_k = false;
            }
        }
        for (size_t _trait = 0U; _trait < statement->uses_count_; ++_trait) {
            const zlang_ast_statement_t *const _trait_k =
                zlang_find_trait(context->program_, statement->uses_names_[_trait]);
            if (_trait_k == NULL) {
                continue;
            }
            const size_t _trait_end_k = _trait_k->body_start_ + _trait_k->body_count_;
            for (size_t _index = _trait_k->body_start_;
                 _index < _trait_end_k && _index < context->program_->statement_count_; ++_index) {
                const zlang_ast_statement_t *const _method_k =
                    &context->program_->statements_[_index];
                if (_method_k->kind_ == zlang_statement_function_ &&
                    !zlang_analyze_statement(context, _method_k)) {
                    _result_k = false;
                }
            }
        }
        context->current_struct_ = _previous_struct_k;
        context->current_generic_declaration_ = _previous_generic_k;
        break;
    }
    case zlang_statement_interface_: {
        const size_t _end_k = statement->body_start_ + statement->body_count_;
        for (size_t _member = statement->body_start_;
             _member < _end_k && _member < context->program_->statement_count_; ++_member) {
            const zlang_ast_statement_t *const _member_k = &context->program_->statements_[_member];
            if (_member_k->kind_ == zlang_statement_function_) {
                continue;
            }
            if (_member_k->kind_ != zlang_statement_declaration_ ||
                !zlang_is_known_type(context, _member_k->type_name_)) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, _member_k,
                                         "interface member has an unknown type");
            }
        }
        break;
    }
    case zlang_statement_enum_: {
        const size_t _end_k = statement->initializer_start_ + statement->initializer_count_;
        for (size_t _index = statement->initializer_start_;
             _index < _end_k && _index < context->program_->expression_count_; ++_index) {
            const zlang_ast_expression_t *const _item_k = &context->program_->expressions_[_index];
            if (_item_k->kind_ != zlang_expression_enum_item_ || _item_k->name_ == NULL) {
                _result_k =
                    zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, _index,
                                            statement, "enum value must be an identifier");
                continue;
            }
            if (zlang_find_enum_owner(context->program_, _item_k->name_) != statement) {
                _result_k =
                    zlang_report_expression(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, _index,
                                            statement, "enum value is declared twice");
            }
        }
        break;
    }
    case zlang_statement_declaration_: {
        if (statement->is_thread_local_ && statement->is_element_heap_) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_HEAP_CONTROL_FLOW, statement,
                                     "heap elements are not allowed in thread_local storage");
            break;
        }
        if (statement->storage_ == zlang_storage_kind_heap_) {
            if (context->current_function_ == NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                         "heap storage is valid only inside a function");
                break;
            }
            /* A heap string needs explicit capacity: the characters are the payload. */
            if (strcmp(statement->type_name_, "string") == 0 &&
                !statement->has_explicit_capacity_) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                         "a heap string needs an explicit capacity: string[N]");
                break;
            }
        }
        zlang_symbol_t *_moved_symbol_k = NULL;
        if (statement->is_move_expression_) {
            const zlang_ast_expression_t *const _source_k =
                statement->expression_ < context->program_->expression_count_
                    ? &context->program_->expressions_[statement->expression_]
                    : NULL;
            zlang_symbol_t *const _moved_k =
                _source_k != NULL && _source_k->kind_ == zlang_expression_identifier_
                    ? zlang_find_mutable_symbol(context, _source_k->name_)
                    : NULL;
            const bool _heap_move_k = statement->storage_ == zlang_storage_kind_heap_ &&
                                      _moved_k != NULL && _moved_k->declaration_ != NULL &&
                                      _moved_k->declaration_->storage_ == zlang_storage_kind_heap_;
            if (!_heap_move_k) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, statement,
                                         "move requires heap storage or a value return");
                break;
            }
            _moved_symbol_k = _moved_k;
        }
        if (!zlang_resolve_auto_declaration(context, statement)) {
            _result_k = false;
            break;
        }
        if (!zlang_is_known_type(context, statement->type_name_)) {
            const zlang_ast_statement_t *const _generic_k =
                zlang_find_struct(context->program_, statement->type_name_);
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                     _generic_k != NULL && _generic_k->is_generic_
                                         ? "generic type requires type arguments"
                                         : "declaration uses an unknown type");
            break;
        }
        if (!zlang_validate_declaration_copy(context, statement)) {
            _result_k = false;
            break;
        }
        const bool _previous_const_view_k = context->expected_const_view_;
        const bool _previous_weak_binding_k = context->weak_binding_;
        context->expected_const_view_ =
            statement->is_const_ && zlang_std_is_view_type(statement->type_name_);
        context->weak_binding_ = statement->is_weak_heap_;
        if (!zlang_reject_weak_over_unique(context, statement)) {
            _result_k = false;
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        context->expected_const_view_ = _previous_const_view_k;
        context->weak_binding_ = _previous_weak_binding_k;
        if (_moved_symbol_k != NULL) {
            _moved_symbol_k->is_moved_ = true;
        }
        const zlang_ast_expression_t *const _initializer_view_k =
            statement->expression_ < context->program_->expression_count_
                ? &context->program_->expressions_[statement->expression_]
                : NULL;
        if (_initializer_view_k != NULL && zlang_std_is_view_type(statement->type_name_) &&
            _initializer_view_k->view_source_storage_ == zlang_storage_kind_stack_ &&
            (statement->storage_ == zlang_storage_kind_static_ ||
             statement->storage_ == zlang_storage_kind_identified_)) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_VIEW_ESCAPE,
                                                statement->expression_, statement,
                                                "view would escape the storage it borrows");
        }
        if (_initializer_view_k != NULL && _initializer_view_k->is_move_result_ &&
            (statement->storage_ == zlang_storage_kind_static_ ||
             statement->storage_ == zlang_storage_kind_identified_)) {
            (void)zlang_diagnostics_add_warning(
                context->diagnostics_, ZLANG_DIAGNOSTIC_MOVE_DOWNGRADE, statement->line_,
                statement->column_, "move requested but storage change requires a copy");
        }
        if (_initializer_view_k != NULL && !statement->is_move_expression_ &&
            _initializer_view_k->kind_ == zlang_expression_identifier_ &&
            statement->storage_ != zlang_storage_kind_heap_) {
            const zlang_symbol_t *const _source_symbol_k =
                zlang_find_symbol(context, _initializer_view_k->name_);
            if (_source_symbol_k != NULL && _source_symbol_k->is_heap_) {
                (void)zlang_diagnostics_add_warning(
                    context->diagnostics_, ZLANG_DIAGNOSTIC_MOVE_DOWNGRADE, statement->line_,
                    statement->column_, "heap-to-storage downgrade copies the value");
            }
        }
        if (_initializer_view_k != NULL && _initializer_view_k->is_const_view_ &&
            zlang_std_is_view_type(statement->type_name_) && !statement->is_const_) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                statement->expression_, statement,
                                                "const view cannot initialize a mutable view");
        }
        if (statement->expression_ != ZLANG_NO_EXPRESSION &&
            !zlang_type_accepts(context->program_, statement->type_name_, _actual_k)) {
            _result_k = zlang_report_expression(
                context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement->expression_, statement,
                "initializer type does not match the declared type");
        }
        const zlang_ast_expression_t *const _initializer_k =
            statement->expression_ < context->program_->expression_count_
                ? &context->program_->expressions_[statement->expression_]
                : NULL;
        if (_result_k && strcmp(statement->type_name_, "string") == 0 && _initializer_k != NULL &&
            _initializer_k->kind_ == zlang_expression_string_concat_ &&
            !statement->has_explicit_capacity_ &&
            !zlang_is_literal_string(context->program_, statement->expression_)) {
            _result_k = zlang_report_expression(
                context, ZLANG_DIAGNOSTIC_STRING_CAPACITY_REQUIRED, statement->expression_,
                statement, "concatenation with a variable requires an explicit string capacity");
        }
        if (_result_k) {
            _result_k = zlang_add_symbol(context, statement, statement->capacity_, false, false);
            if (_result_k && statement->storage_ == zlang_storage_kind_heap_) {
                zlang_symbol_t *const _heap_symbol_k =
                    zlang_find_mutable_symbol(context, statement->name_);
                if (_heap_symbol_k != NULL) {
                    _heap_symbol_k->is_heap_ = true;
                }
            }
        }
        break;
    }
    case zlang_statement_array_declaration_: {
        if (statement->is_thread_local_ && statement->is_element_heap_) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_HEAP_CONTROL_FLOW, statement,
                                     "heap elements are not allowed in thread_local storage");
            break;
        }
        if (statement->storage_ == zlang_storage_kind_heap_) {
            if (context->current_function_ == NULL ||
                zlang_find_struct(context->program_, statement->type_name_) != NULL ||
                zlang_find_variant(context->program_, statement->type_name_) != NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                         "unique heap s require scalar, enum or string elements");
                break;
            }
        }
        if (!zlang_validate_array_declaration(context, statement)) {
            _result_k = false;
            break;
        }
        if (statement->is_move_expression_) {
            /* Moving a heap container transfers its block, so the target and the source must both
               be heap containers; a stack container is copied element by element. */
            const zlang_ast_expression_t *const _source_k =
                statement->expression_ < context->program_->expression_count_
                    ? &context->program_->expressions_[statement->expression_]
                    : NULL;
            const zlang_symbol_t *const _moved_k =
                _source_k != NULL && _source_k->kind_ == zlang_expression_identifier_
                    ? zlang_find_symbol(context, _source_k->name_)
                    : NULL;
            if (statement->storage_ != zlang_storage_kind_heap_ || _moved_k == NULL ||
                _moved_k->declaration_ == NULL || _moved_k->declaration_->rank_ == 0U ||
                _moved_k->declaration_->storage_ != zlang_storage_kind_heap_) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, statement,
                                         "move requires heap storage or a value return");
                break;
            }
        }
        if (!zlang_is_known_type(context, statement->type_name_)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                     "array uses an unknown element type");
            break;
        }
        if (statement->is_element_heap_ && !zlang_is_builtin_type(statement->type_name_) &&
            !zlang_is_enum_type(context->program_, statement->type_name_)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "owning array elements require a scalar or enum type");
            break;
        }
        if (zlang_find_struct(context->program_, statement->type_name_) != NULL &&
            statement->initializer_count_ > 0U) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "struct arrays do not support initializer lists");
            break;
        }
        if (statement->capacity_ == 0U ||
            (!statement->has_explicit_capacity_ && statement->initializer_count_ == 0U)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE, statement,
                                     "array declaration requires a capacity or an initializer");
            break;
        }
        if (strcmp(statement->type_name_, "string") == 0 &&
            (!statement->has_element_capacity_ || statement->element_capacity_ == 0U)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_STRING_CAPACITY_REQUIRED, statement,
                                     "string array elements require an explicit capacity");
            break;
        }
        if (statement->initializer_count_ > statement->capacity_) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_INITIALIZER_TOO_LONG, statement,
                                     "initializer has more elements than the declared capacity");
            break;
        }
        if (!zlang_analyze_initializers(context, statement)) {
            _result_k = false;
            break;
        }
        _result_k = zlang_add_symbol(context, statement, statement->capacity_, true, false);
        if (_result_k && statement->storage_ == zlang_storage_kind_heap_) {
            zlang_symbol_t *const _heap_array_symbol_k =
                zlang_find_mutable_symbol(context, statement->name_);
            if (_heap_array_symbol_k != NULL) {
                _heap_array_symbol_k->is_heap_ = true;
            }
        }
        break;
    }
    case zlang_statement_expression_:
        (void)zlang_analyze_expression(context, statement->expression_, statement);
        break;
    case zlang_statement_return_: {
        if (context->current_return_type_ == NULL) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "return is only valid inside a function");
            break;
        }
        if (statement->expression_ == ZLANG_NO_EXPRESSION) {
            if (strcmp(context->current_return_type_, "void") != 0) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                         "a non-void function must return a value");
            }
            break;
        }
        const zlang_ast_statement_t *const _function_k = context->current_function_;
        if (_function_k != NULL && statement->is_move_expression_ &&
            _function_k->result_category_ != zlang_result_category_value_) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "move is invalid in clone or reference results");
            break;
        }
        if (_function_k != NULL && !statement->is_move_expression_ &&
            _function_k->result_category_ == zlang_result_category_value_) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "value result requires return move");
            break;
        }
        const zlang_ast_expression_t *const _return_expression_k =
            statement->expression_ < context->program_->expression_count_
                ? &context->program_->expressions_[statement->expression_]
                : NULL;
        /* Returning a value that owns a `unique` handle would copy it: build it at the return or
           move it explicitly. */
        if (_return_expression_k != NULL &&
            zlang_struct_has_unique_fields(context->program_, context->current_return_type_)) {
            const bool _fresh_k = _return_expression_k->kind_ == zlang_expression_construct_ ||
                                  _return_expression_k->kind_ == zlang_expression_call_;
            if (!_fresh_k && !statement->is_move_expression_) {
                _result_k = zlang_report(
                    context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, statement,
                    "a struct with a unique field can only be built or moved, not copied");
                break;
            }
        }
        if (_function_k != NULL &&
            _function_k->result_category_ == zlang_result_category_reference_) {
            bool _is_lvalue_k = zlang_expression_is_lvalue(context, statement->expression_, NULL);
            const zlang_ast_expression_t *const _return_k =
                statement->expression_ < context->program_->expression_count_
                    ? &context->program_->expressions_[statement->expression_]
                    : NULL;
            const zlang_symbol_t *const _return_symbol_k =
                _return_k != NULL && _return_k->kind_ == zlang_expression_identifier_
                    ? zlang_find_symbol(context, _return_k->name_)
                    : NULL;
            const bool _outlives_k =
                _return_symbol_k != NULL &&
                (_return_symbol_k->is_reference_ ||
                 (_return_symbol_k->declaration_ != NULL &&
                  (_return_symbol_k->declaration_->storage_ == zlang_storage_kind_static_ ||
                   _return_symbol_k->declaration_->storage_ == zlang_storage_kind_identified_)));
            if (!_is_lvalue_k || !_outlives_k) {
                _result_k = zlang_report_expression(
                    context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement->expression_, statement,
                    "reference result requires storage that outlives the call");
            }
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        if (_function_k != NULL && _return_expression_k != NULL &&
            zlang_std_is_view_type(context->current_return_type_) &&
            _return_expression_k->view_source_storage_ == zlang_storage_kind_stack_) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_VIEW_ESCAPE,
                                                statement->expression_, statement,
                                                "view result would escape the storage it borrows");
        }
        if (_function_k != NULL && statement->is_move_expression_ && _return_expression_k != NULL &&
            _return_expression_k->kind_ == zlang_expression_identifier_) {
            zlang_symbol_t *const _moved_k =
                zlang_find_mutable_symbol(context, _return_expression_k->name_);
            if (_moved_k != NULL) {
                const bool _persistent_source_k =
                    _moved_k->declaration_ != NULL &&
                    (_moved_k->declaration_->storage_ == zlang_storage_kind_static_ ||
                     _moved_k->declaration_->storage_ == zlang_storage_kind_identified_);
                if (_persistent_source_k) {
                    (void)zlang_diagnostics_add_warning(
                        context->diagnostics_, ZLANG_DIAGNOSTIC_MOVE_DOWNGRADE, statement->line_,
                        statement->column_, "move requested but storage change requires a copy");
                }
                _moved_k->is_moved_ = true;
            }
        }
        if (strcmp(context->current_return_type_, "void") == 0) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                statement->expression_, statement,
                                                "a void function cannot return a value");
        } else if (!zlang_type_accepts(context->program_, context->current_return_type_,
                                       _actual_k)) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                statement->expression_, statement,
                                                "return type does not match the function type");
        }
        break;
    }
    case zlang_statement_if_: {
        const char *const _actual_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        if (!zlang_type_matches("boolean", _actual_k)) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                statement->expression_, statement,
                                                "if condition must be boolean");
        }
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_) &&
                    _result_k;
        if (statement->else_count_ > 0U) {
            _result_k =
                zlang_analyze_body(context, statement->else_start_, statement->else_count_) &&
                _result_k;
        }
        break;
    }
    case zlang_statement_while_: {
        const char *const _actual_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        if (!zlang_type_matches("boolean", _actual_k)) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                statement->expression_, statement,
                                                "while condition must be boolean");
        }
        ++context->loop_depth_;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_) &&
                    _result_k;
        --context->loop_depth_;
        break;
    }
    case zlang_statement_for_: {
        const size_t _scope_start_k = context->symbol_count_;
        ++context->scope_depth_;
        if (statement->initializer_statement_ != ZLANG_NO_STATEMENT &&
            statement->initializer_statement_ < context->program_->statement_count_ &&
            !zlang_analyze_statement(
                context, &context->program_->statements_[statement->initializer_statement_])) {
            _result_k = false;
        }
        const char *const _actual_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        if (!zlang_type_matches("boolean", _actual_k)) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                statement->expression_, statement,
                                                "for condition must be boolean");
        }
        (void)zlang_analyze_expression(context, statement->update_expression_, statement);
        ++context->loop_depth_;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_) &&
                    _result_k;
        --context->loop_depth_;
        context->symbol_count_ = _scope_start_k;
        --context->scope_depth_;
        break;
    }
    case zlang_statement_repeat_: {
        const char *const _actual_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        if (!zlang_type_matches("uint32", _actual_k)) {
            _result_k = zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                                statement->expression_, statement,
                                                "repeat count must be uint32");
        }
        ++context->loop_depth_;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_) &&
                    _result_k;
        --context->loop_depth_;
        break;
    }
    case zlang_statement_join_: {
        const char *const _thread_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        if (!zlang_type_matches("thread", _thread_k)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                     "join requires a thread");
        }
        const zlang_ast_expression_t *const _thread_expression_k =
            statement->expression_ < context->program_->expression_count_
                ? &context->program_->expressions_[statement->expression_]
                : NULL;
        zlang_symbol_t *const _thread_symbol_k =
            _thread_expression_k != NULL &&
                    _thread_expression_k->kind_ == zlang_expression_identifier_
                ? zlang_find_mutable_symbol(context, _thread_expression_k->name_)
                : NULL;
        if (_thread_symbol_k == NULL || _thread_symbol_k->is_const_) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                     "join target is not a mutable thread");
        } else {
            _thread_symbol_k->is_joined_ = true;
        }
        break;
    }
    case zlang_statement_synchronized_:
    case zlang_statement_unique_lock_:
    case zlang_statement_shared_lock_: {
        const char *const _mutex_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        const bool _mutex_type_k = zlang_type_matches("mutex", _mutex_k);
        const bool _shared_type_k = zlang_type_matches("shared_mutex", _mutex_k);
        const bool _shared_lock_k = statement->kind_ == zlang_statement_shared_lock_;
        if ((_shared_lock_k && !_shared_type_k) ||
            (!_shared_lock_k && !_mutex_type_k && !_shared_type_k)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                     _shared_lock_k ? "shared_lock requires a shared_mutex"
                                                    : "lock statement requires a mutex");
        }
        if (zlang_body_has_escape(context->program_, statement->body_start_, statement->body_count_,
                                  0U)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "return and jump are not allowed inside a lock statement");
        }
        const size_t _scope_start_k = context->symbol_count_;
        ++context->scope_depth_;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_) &&
                    _result_k;
        context->symbol_count_ = _scope_start_k;
        --context->scope_depth_;
        break;
    }
    case zlang_statement_do_while_: {
        const char *const _condition_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        if (!zlang_type_matches("boolean", _condition_k)) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                     "do while condition must be boolean");
        }
        ++context->loop_depth_;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_) &&
                    _result_k;
        --context->loop_depth_;
        break;
    }
    case zlang_statement_break_:
        if (statement->name_ != NULL) {
            if (zlang_labelled_loop(context->program_, statement->name_) == NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                         "break label is not a labelled loop");
            }
        } else if (context->loop_depth_ == 0U && context->switch_depth_ == 0U) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "break is only valid inside a loop or switch");
        }
        break;
    case zlang_statement_continue_:
        if (statement->name_ != NULL) {
            if (zlang_labelled_loop(context->program_, statement->name_) == NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                         "continue label is not a labelled loop");
            }
        } else if (context->loop_depth_ == 0U) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "continue is only valid inside a loop");
        }
        break;
    case zlang_statement_switch_: {
        const char *const _selector_k =
            zlang_analyze_expression(context, statement->expression_, statement);
        const bool _selector_ok_k =
            _selector_k != NULL &&
            (zlang_is_integral_type(_selector_k) || zlang_type_matches("boolean", _selector_k) ||
             zlang_is_enum_type(context->program_, _selector_k));
        if (!_selector_ok_k) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                     "switch selector must be integral, boolean or enum");
        }
        size_t _default_count_k = 0U;
        size_t _case_count_k = 0U;
        size_t _cases_k[64];
        ++context->switch_depth_;
        const size_t _end_k = statement->body_start_ + statement->body_count_;
        for (size_t _clause = statement->body_start_;
             _clause < _end_k && _clause < context->program_->statement_count_; ++_clause) {
            const zlang_ast_statement_t *const _clause_k = &context->program_->statements_[_clause];
            if (_clause_k->kind_ == zlang_statement_default_) {
                ++_default_count_k;
            }
            if (_clause_k->kind_ == zlang_statement_case_ &&
                _clause_k->expression_ != ZLANG_NO_EXPRESSION) {
                const char *const _case_k =
                    zlang_analyze_expression(context, _clause_k->expression_, _clause_k);
                if (!_selector_ok_k || !zlang_type_matches(_selector_k, _case_k)) {
                    _result_k = zlang_report_expression(
                        context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, _clause_k->expression_, _clause_k,
                        "case type does not match the switch selector");
                }
                bool _duplicate_k = false;
                for (size_t _index = 0U; _index < _case_count_k; ++_index) {
                    if (zlang_expression_equal(context->program_, _cases_k[_index],
                                               _clause_k->expression_)) {
                        _duplicate_k = true;
                        break;
                    }
                }
                if (_duplicate_k) {
                    _result_k = zlang_report_expression(
                        context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, _clause_k->expression_,
                        _clause_k, "switch case is declared twice");
                } else if (_case_count_k < sizeof(_cases_k) / sizeof(_cases_k[0])) {
                    _cases_k[_case_count_k++] = _clause_k->expression_;
                }
            }
            _result_k =
                zlang_analyze_body(context, _clause_k->body_start_, _clause_k->body_count_) &&
                _result_k;
        }
        if (_default_count_k > 1U) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, statement,
                                     "switch has more than one default clause");
        }
        --context->switch_depth_;
        break;
    }
    case zlang_statement_case_:
    case zlang_statement_default_:
        break;
    case zlang_statement_foreach_: {
        const bool _range_kind_k = statement->expression_ != ZLANG_NO_EXPRESSION;
        const zlang_symbol_t *const _iterable_k =
            _range_kind_k ? NULL : zlang_find_symbol(context, statement->iterable_name_);
        if (_range_kind_k) {
            (void)zlang_analyze_expression(context, statement->expression_, statement);
        } else if (_iterable_k == NULL || !_iterable_k->is_sequence_) {
            return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                "foreach iterable refers to an undeclared array");
        }
        const size_t _scope_start_k = context->symbol_count_;
        ++context->scope_depth_;
        if (statement->foreach_rank_ > 1U) {
            for (uint32_t _axis = 0U;
                 _axis < statement->foreach_rank_ && _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
                const zlang_ast_statement_t _coordinate_k = {
                    .kind_ = zlang_statement_declaration_,
                    .type_name_ = "uint32",
                    .name_ = statement->foreach_names_[_axis],
                    .line_ = statement->line_,
                    .column_ = statement->column_,
                };
                if (!zlang_add_symbol(context, &_coordinate_k, 0U, false, false)) {
                    context->symbol_count_ = _scope_start_k;
                    --context->scope_depth_;
                    return false;
                }
            }
        } else if (statement->index_name_ != NULL) {
            const zlang_ast_statement_t _index_k = {
                .kind_ = zlang_statement_declaration_,
                .type_name_ = "uint32",
                .name_ = statement->index_name_,
                .line_ = statement->line_,
                .column_ = statement->column_,
            };
            if (!zlang_add_symbol(context, &_index_k, 0U, false, false)) {
                context->symbol_count_ = _scope_start_k;
                --context->scope_depth_;
                return false;
            }
        }
        if (statement->foreach_rank_ <= 1U) {
            const zlang_ast_statement_t _item_k = {
                .kind_ = zlang_statement_declaration_,
                .type_name_ = statement->type_name_,
                .name_ = statement->name_,
                .line_ = statement->line_,
                .column_ = statement->column_,
            };
            if (!zlang_add_symbol(context, &_item_k, 0U, false, false)) {
                context->symbol_count_ = _scope_start_k;
                --context->scope_depth_;
                return false;
            }
        }
        ++context->loop_depth_;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_);
        --context->loop_depth_;
        context->symbol_count_ = _scope_start_k;
        --context->scope_depth_;
        break;
    }
    case zlang_statement_function_: {
        if (!zlang_validate_generic_declaration(context, statement)) {
            return false;
        }
        if (statement->is_extern_) {
            if (statement->body_count_ != 0U || statement->is_main_ || statement->is_static_ ||
                statement->is_constructor_ || statement->owner_name_ != NULL) {
                return zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                    "extern declarations are top-level signatures only");
            }
            if (!zlang_is_known_type(context, statement->type_name_)) {
                return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                    "extern declaration uses an unknown return type");
            }
            for (size_t _index = 0U; _index < statement->parameter_count_; ++_index) {
                const zlang_parameter_t *const _parameter_k =
                    &context->program_->parameters_[statement->parameter_start_ + _index];
                if (!zlang_is_known_type(context, _parameter_k->type_name_)) {
                    return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                        "extern parameter uses an unknown type");
                }
            }
            return zlang_add_function_symbol(context, statement);
        }
        const bool _member_k = statement->owner_name_ != NULL;
        if (!_member_k && !zlang_add_function_symbol(context, statement)) {
            return false;
        }
        const size_t _scope_start_k = context->symbol_count_;
        ++context->scope_depth_;
        if (_member_k && !statement->is_static_) {
            zlang_ast_statement_t _self_statement_k = {0};
            _self_statement_k.kind_ = zlang_statement_declaration_;
            _self_statement_k.type_name_ =
                zlang_find_trait(context->program_, statement->owner_name_) != NULL &&
                        context->current_struct_ != NULL
                    ? context->current_struct_->name_
                    : statement->owner_name_;
            _self_statement_k.name_ = "self";
            if (!zlang_add_symbol(context, &_self_statement_k, 0U, false, false)) {
                context->symbol_count_ = _scope_start_k;
                --context->scope_depth_;
                return false;
            }
        }
        for (size_t _index = 0U; _index < statement->parameter_count_; ++_index) {
            if (statement->parameter_start_ + _index >= context->program_->parameter_count_) {
                --context->scope_depth_;
                return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                    "function parameter table is incomplete");
            }
            const zlang_parameter_t *const _parameter_k =
                &context->program_->parameters_[statement->parameter_start_ + _index];
            zlang_ast_statement_t _parameter_statement_k = {0};
            _parameter_statement_k.kind_ = zlang_statement_declaration_;
            _parameter_statement_k.type_name_ = _parameter_k->type_name_;
            _parameter_statement_k.name_ = _parameter_k->name_;
            _parameter_statement_k.line_ = _parameter_k->line_;
            _parameter_statement_k.column_ = _parameter_k->column_;
            _parameter_statement_k.is_const_ = _parameter_k->is_const_;
            /* An array parameter carries its shape, so the symbol must record it: forwarding a
               parameter is checked against the same shape as a local array. */
            _parameter_statement_k.rank_ = _parameter_k->rank_;
            for (uint32_t _axis = 0U; _axis < _parameter_k->rank_; ++_axis) {
                _parameter_statement_k.extents_[_axis] = _parameter_k->extents_[_axis];
            }
            if (!zlang_add_symbol(context, &_parameter_statement_k, 0U, false, false)) {
                context->symbol_count_ = _scope_start_k;
                --context->scope_depth_;
                return false;
            }
            zlang_symbol_t *const _parameter_symbol_k =
                zlang_find_mutable_symbol(context, _parameter_k->name_);
            if (_parameter_symbol_k != NULL) {
                _parameter_symbol_k->declaration_ = NULL;
                _parameter_symbol_k->is_reference_ = _parameter_k->is_reference_;
                /* A declared ownership makes the parameter a handle of that kind, so the checks
                   that apply to a local apply here too: a weak handle is read through `upgrade()`
                   and a heap parameter is an owner. */
                _parameter_symbol_k->is_heap_ = _parameter_k->ownership_ != zlang_ownership_none_;
                _parameter_symbol_k->is_weak_heap_ =
                    _parameter_k->ownership_ == zlang_ownership_weak_;
                if (_parameter_k->is_array_) {
                    uint32_t _capacity_k = 1U;
                    for (uint32_t _axis = 0U; _axis < _parameter_k->rank_; ++_axis) {
                        _capacity_k *= _parameter_k->extents_[_axis];
                    }
                    _parameter_symbol_k->is_sequence_ = true;
                    _parameter_symbol_k->capacity_ = _capacity_k;
                    _parameter_symbol_k->declaration_ = statement;
                }
            }
        }
        const char *const _previous_return_k = context->current_return_type_;
        const size_t _previous_loop_k = context->loop_depth_;
        const zlang_ast_statement_t *const _previous_function_k = context->current_function_;
        const zlang_ast_statement_t *const _previous_generic_k =
            context->current_generic_declaration_;
        if (statement->is_generic_) {
            context->current_generic_declaration_ = statement;
        }
        context->current_return_type_ = statement->is_constructor_ ? "void" : statement->type_name_;
        context->current_function_ = statement;
        context->loop_depth_ = 0U;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_);
        for (size_t _index = 0U; _index < statement->parameter_count_; ++_index) {
            const zlang_parameter_t *const _parameter_k =
                &context->program_->parameters_[statement->parameter_start_ + _index];
            const zlang_symbol_t *const _symbol_k = zlang_find_symbol(context, _parameter_k->name_);
            if (statement->is_main_ || !_parameter_k->is_reference_ || _symbol_k == NULL ||
                !zlang_is_small_value_type(context, _parameter_k->type_name_)) {
                continue;
            }
            if (_parameter_k->is_const_ || !_symbol_k->is_mutated_) {
                (void)zlang_diagnostics_add_warning(
                    context->diagnostics_, ZLANG_DIAGNOSTIC_UNNECESSARY_REFERENCE,
                    _parameter_k->line_, _parameter_k->column_,
                    _parameter_k->is_const_
                        ? "const reference to a small value type has no benefit; use const clone"
                        : "reference parameter is never mutated; use clone");
            }
        }
        context->current_return_type_ = _previous_return_k;
        context->current_function_ = _previous_function_k;
        context->loop_depth_ = _previous_loop_k;
        context->current_generic_declaration_ = _previous_generic_k;
        context->symbol_count_ = _scope_start_k;
        --context->scope_depth_;
        break;
    }
    case zlang_statement_block_: {
        const size_t _scope_start_k = context->symbol_count_;
        ++context->scope_depth_;
        _result_k = zlang_analyze_body(context, statement->body_start_, statement->body_count_);
        context->symbol_count_ = _scope_start_k;
        --context->scope_depth_;
        break;
    }
    default:
        break;
    }
    return _result_k;
}

static bool zlang_is_nested_in_range(const zlang_program_t *program, size_t index, size_t start,
                                     size_t count) {
    const size_t _end_k = start + count;
    for (size_t _owner = start; _owner < _end_k && _owner < program->statement_count_; ++_owner) {
        if (_owner == index) {
            continue;
        }
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_owner];
        if (index == _statement_k->initializer_statement_) {
            return true;
        }
        if (index >= _statement_k->body_start_ &&
            index < _statement_k->body_start_ + _statement_k->body_count_) {
            return true;
        }
        if (index >= _statement_k->else_start_ &&
            index < _statement_k->else_start_ + _statement_k->else_count_) {
            return true;
        }
    }
    return false;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_analyze_body(zlang_semantic_context_t *context, size_t start,
                               size_t count) { // NOLINT(misc-no-recursion)
    bool _result_k = true;
    for (size_t _index = 0U; _index < count; ++_index) {
        const size_t _statement_index_k = start + _index;
        if (_statement_index_k >= context->program_->statement_count_) {
            return false;
        }
        if (zlang_is_nested_in_range(context->program_, _statement_index_k, start, count)) {
            continue;
        }
        if (!zlang_analyze_statement(context,
                                     &context->program_->statements_[_statement_index_k])) {
            _result_k = false;
        }
    }
    return _result_k;
}

static bool zlang_is_nested(const zlang_program_t *program, size_t index) {
    for (size_t _owner = 0U; _owner < program->statement_count_; ++_owner) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_owner];
        if (index == _statement_k->initializer_statement_) {
            return true;
        }
        if (index >= _statement_k->body_start_ &&
            index < _statement_k->body_start_ + _statement_k->body_count_) {
            return true;
        }
        if (index >= _statement_k->else_start_ &&
            index < _statement_k->else_start_ + _statement_k->else_count_) {
            return true;
        }
    }
    return false;
}

static void zlang_report_unused_capacities(zlang_semantic_context_t *context) {
    for (size_t _index = 0U; _index < context->symbol_count_; ++_index) {
        const zlang_symbol_t *const _symbol_k = &context->symbols_[_index];
        if (_symbol_k->is_sequence_ && _symbol_k->has_explicit_capacity_ &&
            !_symbol_k->is_mutated_ && _symbol_k->declaration_ != NULL) {
            zlang_report_warning(context, ZLANG_DIAGNOSTIC_UNUSED_CAPACITY, _symbol_k->declaration_,
                                 "explicit array capacity is never mutated");
        }
    }
}

static bool zlang_is_concurrent_import(const zlang_ast_statement_t *statement) {
    return statement != NULL && statement->type_name_ != NULL &&
           strcmp(statement->type_name_, "@stdlib/concurrent") == 0;
}

static const char *zlang_concurrent_return_type(const char *name) {
    if (name == NULL) {
        return NULL;
    }
    if (strcmp(name, "thread") == 0) {
        return "result_type<thread,status_code>";
    }
    if (strcmp(name, "executor") == 0) {
        return "result_type<executor,status_code>";
    }
    if (strcmp(name, "strand") == 0 || strcmp(name, "make_strand") == 0) {
        return "result_type<strand,status_code>";
    }
    if (strcmp(name, "work_guard") == 0) {
        return "result_type<work_guard,status_code>";
    }
    if (strcmp(name, "timer") == 0) {
        return "result_type<timer,status_code>";
    }
    return "result_type<void,status_code>";
}

static bool zlang_register_imports(const zlang_program_t *program,
                                   zlang_semantic_context_t *context) {
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_import_) {
            continue;
        }
        if (zlang_is_nested(program, _index)) {
            return zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, _statement_k,
                                "imports are only valid at file scope");
        }
        const bool _concurrent_k = zlang_is_concurrent_import(_statement_k);
        const char *_return_type_k =
            _concurrent_k ? zlang_concurrent_return_type(_statement_k->name_) : NULL;
        const zlang_std_function_t *const _function_k =
            _concurrent_k ? NULL
                          : zlang_std_find(zlang_semantic_std_domain(_statement_k->type_name_),
                                           _statement_k->name_);
        if (!_concurrent_k && _function_k == NULL) {
            return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, _statement_k,
                                "standard function is not in the registry");
        }
        if (_concurrent_k && _return_type_k == NULL) {
            return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, _statement_k,
                                "unknown concurrent import");
        }
        const zlang_symbol_t *const _symbol_k =
            zlang_find_mutable_symbol(context, _statement_k->name_);
        if (_symbol_k != NULL) {
            if (_symbol_k->is_function_ && _symbol_k->declaration_ != NULL &&
                _symbol_k->declaration_->kind_ == zlang_statement_import_ &&
                strcmp(_symbol_k->declaration_->type_name_, _statement_k->type_name_) == 0) {
                continue;
            }
            return zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, _statement_k,
                                "imported name conflicts with another declaration");
        }
        if (context->symbol_count_ >= context->symbol_capacity_) {
            return zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, _statement_k,
                                "symbol table capacity exceeded");
        }
        zlang_symbol_t *const _entry_k = &context->symbols_[context->symbol_count_++];
        memset(_entry_k, 0, sizeof(*_entry_k));
        _entry_k->name_ = _statement_k->name_;
        _entry_k->type_name_ = _concurrent_k ? _return_type_k : _function_k->return_type_;
        _entry_k->declaration_ = _statement_k;
        _entry_k->scope_depth_ = context->scope_depth_;
        _entry_k->is_function_ = true;
    }
    return true;
}

static bool zlang_is_inferred_array_name(const zlang_program_t *program,
                                         const zlang_ast_statement_t *function, const char *name) {
    if (name == NULL) {
        return false;
    }
    const size_t _parameter_end_k = function->parameter_start_ + function->parameter_count_;
    for (size_t _index = function->parameter_start_;
         _index < _parameter_end_k && _index < program->parameter_count_; ++_index) {
        if (program->parameters_[_index].is_array_ &&
            strcmp(program->parameters_[_index].name_, name) == 0) {
            return true;
        }
    }
    const size_t _body_end_k = function->body_start_ + function->body_count_;
    for (size_t _index = function->body_start_;
         _index < _body_end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_array_declaration_ &&
            _statement_k->is_inferred_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return true;
        }
    }
    return false;
}

static bool zlang_validate_shape_index(const zlang_program_t *program, size_t index,
                                       const zlang_ast_statement_t *function,
                                       const zlang_inferred_shape_t *shape,
                                       zlang_diagnostics_t *diagnostics) {
    if (index == ZLANG_NO_EXPRESSION || index >= program->expression_count_) {
        return true;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[index];
    const zlang_ast_expression_t *_indexed_k = NULL;
    if (_expression_k->kind_ == zlang_expression_index_) {
        _indexed_k = _expression_k;
    } else if (_expression_k->kind_ == zlang_expression_index_assignment_ &&
               _expression_k->left_ < program->expression_count_) {
        _indexed_k = &program->expressions_[_expression_k->left_];
    }
    if (_indexed_k == NULL || _indexed_k->kind_ != zlang_expression_index_ ||
        !zlang_is_inferred_array_name(program, function, _indexed_k->name_)) {
        return true;
    }
    if (_indexed_k->argument_count_ == 0U || _indexed_k->argument_count_ > shape->rank_) {
        (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, _indexed_k->line_,
                                    _indexed_k->column_,
                                    "array index rank does not match inferred shape");
        return false;
    }
    for (size_t _axis = 0U; _axis < _indexed_k->argument_count_; ++_axis) {
        const size_t _argument_k = _indexed_k->argument_indices_[_axis];
        if (_argument_k >= program->expression_count_) {
            return false;
        }
        const zlang_ast_expression_t *const _argument_expression_k =
            &program->expressions_[_argument_k];
        if (_argument_expression_k->kind_ != zlang_expression_integer_literal_) {
            continue;
        }
        const int64_t _value_k =
            _argument_expression_k->is_unsigned_ || _argument_expression_k->is_uint64_
                ? (int64_t)_argument_expression_k->integer64_value_
                : (int64_t)_argument_expression_k->integer_value_;
        if (_value_k < 0 || (uint64_t)_value_k >= (uint64_t)shape->extents_[_axis]) {
            (void)zlang_diagnostics_add(
                diagnostics, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE, _argument_expression_k->line_,
                _argument_expression_k->column_, "literal index exceeds inferred array extent");
            return false;
        }
    }
    return true;
}

/* An index expression belongs to one function, so the walk starts at the statements of that
   function's body. Scanning every expression in the program would check a caller's index against
   another function's shape whenever both use the same parameter name. */
// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_validate_shape_tree(const zlang_program_t *program, size_t index,
                                      const zlang_ast_statement_t *function,
                                      const zlang_inferred_shape_t *shape,
                                      zlang_diagnostics_t *diagnostics, uint32_t depth) {
    if (index == ZLANG_NO_EXPRESSION || index >= program->expression_count_ || depth > 64U) {
        return true;
    }
    if (!zlang_validate_shape_index(program, index, function, shape, diagnostics)) {
        return false;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[index];
    if (!zlang_validate_shape_tree(program, _expression_k->left_, function, shape, diagnostics,
                                   depth + 1U) ||
        !zlang_validate_shape_tree(program, _expression_k->right_, function, shape, diagnostics,
                                   depth + 1U)) {
        return false;
    }
    for (size_t _argument = 0U;
         _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
         ++_argument) {
        if (!zlang_validate_shape_tree(program, _expression_k->argument_indices_[_argument],
                                       function, shape, diagnostics, depth + 1U)) {
            return false;
        }
    }
    return true;
}

static bool zlang_validate_inferred_shapes(const zlang_program_t *program,
                                           zlang_diagnostics_t *diagnostics) {
    for (size_t _shape = 0U; _shape < program->inferred_shape_count_; ++_shape) {
        const zlang_inferred_shape_t *const _shape_k = &program->inferred_shapes_[_shape];
        if (_shape_k->function_statement_ >= program->statement_count_) {
            return false;
        }
        const zlang_ast_statement_t *const _function_k =
            &program->statements_[_shape_k->function_statement_];
        const size_t _body_end_k = _function_k->body_start_ + _function_k->body_count_;
        for (size_t _statement = _function_k->body_start_;
             _statement < _body_end_k && _statement < program->statement_count_; ++_statement) {
            if (!zlang_validate_shape_tree(program, program->statements_[_statement].expression_,
                                           _function_k, _shape_k, diagnostics, 0U)) {
                return false;
            }
        }
    }
    return true;
}

static bool zlang_validate_generic_declaration(zlang_semantic_context_t *context,
                                               const zlang_ast_statement_t *statement) {
    bool _result_k = true;
    if (!statement->is_generic_ || statement->generic_parameter_count_ == 0U) {
        return true;
    }
    for (size_t _index = 0U; _index < statement->generic_parameter_count_; ++_index) {
        const char *const _parameter_k = statement->generic_parameters_[_index];
        if (_parameter_k == NULL) {
            continue;
        }
        for (size_t _other = 0U; _other < _index; ++_other) {
            const char *const _other_k = statement->generic_parameters_[_other];
            if (_other_k != NULL && strcmp(_parameter_k, _other_k) == 0) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, statement,
                                         "generic parameter is declared twice");
            }
        }
        for (size_t _constraint = 0U; _constraint < statement->generic_constraint_counts_[_index];
             ++_constraint) {
            const char *const _interface_k =
                statement->generic_constraint_names_[_index][_constraint];
            if (zlang_find_interface(context->program_, _interface_k) == NULL) {
                _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, statement,
                                         "generic constraint is not a declared interface");
            }
        }
    }
    if (statement->kind_ == zlang_statement_struct_) {
        if (statement->base_name_ != NULL || statement->uses_count_ > 0U) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "generic structs cannot inherit or use traits");
        }
    } else if (statement->kind_ == zlang_statement_function_) {
        if (statement->owner_name_ != NULL || statement->is_main_) {
            _result_k = zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                                     "generic methods and generic main are not supported");
        }
    }
    return _result_k;
}

static bool zlang_type_name_has_auto(const char *name) {
    return name != NULL && (strcmp(name, "auto") == 0 || strstr(name, "<auto") != NULL ||
                            strstr(name, ",auto") != NULL);
}

static bool zlang_generic_application_has_auto(const zlang_generic_application_t *application) {
    if (application == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < application->argument_count_; ++_index) {
        if (zlang_type_name_has_auto(application->arguments_[_index])) {
            return true;
        }
    }
    return false;
}

static bool zlang_resolve_auto_declaration(zlang_semantic_context_t *context,
                                           const zlang_ast_statement_t *statement) {
    if (!statement->is_auto_) {
        return true;
    }
    if (statement->expression_ == ZLANG_NO_EXPRESSION) {
        return zlang_report(context, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, statement,
                            "auto declaration requires an initializer");
    }
    const char *const _actual_k =
        zlang_analyze_expression(context, statement->expression_, statement);
    if (_actual_k == NULL || !zlang_is_known_type(context, _actual_k) ||
        zlang_type_name_has_auto(_actual_k)) {
        return zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                       statement->expression_, statement,
                                       "auto initializer has no resolvable type");
    }
    zlang_ast_statement_t *_mutable_k = NULL;
    for (size_t _index = 0U; _index < context->program_->statement_count_; ++_index) {
        if (&context->program_->statements_[_index] == statement) {
            _mutable_k = &context->program_->statements_[_index];
            break;
        }
    }
    if (_mutable_k == NULL) {
        return false;
    }
    if (strcmp(statement->type_name_, "auto") == 0) {
        const size_t _length_k = strlen(_actual_k);
        if (_length_k >= sizeof(_mutable_k->inferred_type_name_)) {
            return zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                                "inferred type name is too long");
        }
        memcpy(_mutable_k->inferred_type_name_, _actual_k, _length_k + 1U);
        _mutable_k->type_name_ = _mutable_k->inferred_type_name_;
        return true;
    }
    zlang_generic_name_t _declared_k;
    zlang_generic_name_t _resolved_k;
    if (!zlang_generic_parse_name(statement->type_name_, &_declared_k) ||
        !zlang_generic_parse_name(_actual_k, &_resolved_k) ||
        strcmp(_declared_k.base_name_, _resolved_k.base_name_) != 0 ||
        _declared_k.argument_count_ != _resolved_k.argument_count_) {
        return zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                            "auto generic argument cannot be inferred from the initializer");
    }
    const char *_arguments_k[ZLANG_GENERIC_PARAMETER_CAPACITY] = {0};
    for (size_t _index = 0U; _index < _declared_k.argument_count_; ++_index) {
        _arguments_k[_index] = strcmp(_declared_k.arguments_[_index], "auto") == 0
                                   ? _resolved_k.arguments_[_index]
                                   : _declared_k.arguments_[_index];
    }
    if (!zlang_generic_build_name(_declared_k.base_name_, _arguments_k, _declared_k.argument_count_,
                                  _mutable_k->inferred_type_name_,
                                  sizeof(_mutable_k->inferred_type_name_))) {
        return zlang_report(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, statement,
                            "inferred generic type name is too long");
    }
    _mutable_k->type_name_ = _mutable_k->inferred_type_name_;
    return true;
}

/* A by-value cycle has no C representation, and the planner would recurse until it gives up, so it
   is reported as a type error at the declaration. A handle field breaks the cycle. */
// NOLINTNEXTLINE(misc-no-recursion)
static const zlang_ast_statement_t *zlang_value_cycle_walk(const zlang_program_t *program,
                                                           const zlang_ast_statement_t *structure,
                                                           const char *target, uint32_t depth) {
    if (structure == NULL || depth > 64U) {
        return NULL;
    }
    const size_t _end_k = structure->body_start_ + structure->body_count_;
    for (size_t _field = structure->body_start_;
         _field < _end_k && _field < program->statement_count_; ++_field) {
        const zlang_ast_statement_t *const _field_k = &program->statements_[_field];
        if (_field_k->kind_ != zlang_statement_declaration_ ||
            _field_k->storage_ == zlang_storage_kind_heap_ || _field_k->type_name_ == NULL) {
            continue;
        }
        if (target != NULL && strcmp(_field_k->type_name_, target) == 0) {
            return _field_k;
        }
        const zlang_ast_statement_t *const _inner_k =
            zlang_find_struct(program, _field_k->type_name_);
        if (_inner_k != NULL && _inner_k != structure) {
            const zlang_ast_statement_t *const _hit_k =
                zlang_value_cycle_walk(program, _inner_k, target, depth + 1U);
            if (_hit_k != NULL) {
                return _hit_k;
            }
        }
    }
    return NULL;
}

static bool zlang_reject_value_cycle(zlang_semantic_context_t *context,
                                     const zlang_ast_statement_t *structure) {
    const zlang_ast_statement_t *const _hit_k =
        zlang_value_cycle_walk(context->program_, structure, structure->name_, 0U);
    if (_hit_k == NULL) {
        return true;
    }
    return zlang_report(context, ZLANG_DIAGNOSTIC_VALUE_CYCLE, _hit_k,
                        "a struct cannot contain itself by value; use a heap handle field");
}

/* A `stack` qualifier turns the stack limit into a contract on the signature, so an oversized
   parameter is rejected at the declaration instead of at every call site. */
static bool zlang_validate_stack_parameters(zlang_semantic_context_t *context) {
    const zlang_program_t *const _program_k = context->program_;
    bool _result_k = true;
    for (size_t _index = 0U; _index < _program_k->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &_program_k->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_function_ || _statement_k->is_extern_ ||
            zlang_is_nested(_program_k, _index)) {
            continue;
        }
        const size_t _end_k = _statement_k->parameter_start_ + _statement_k->parameter_count_;
        for (size_t _parameter = _statement_k->parameter_start_;
             _parameter < _end_k && _parameter < _program_k->parameter_count_; ++_parameter) {
            const zlang_parameter_t *const _parameter_k = &_program_k->parameters_[_parameter];
            if (_parameter_k->storage_ != zlang_storage_kind_stack_ || _parameter_k->is_array_ ||
                _parameter_k->type_name_ == NULL) {
                continue;
            }
            const uint32_t _size_k = zlang_planner_type_size(_program_k, _parameter_k->type_name_);
            if (_size_k > ZLANG_DEFAULT_STACK_LIMIT) {
                (void)zlang_diagnostics_add(context->diagnostics_, ZLANG_DIAGNOSTIC_STACK_OVERFLOW,
                                            _parameter_k->line_, _parameter_k->column_,
                                            "stack parameter exceeds the stack limit");
                _result_k = false;
            }
        }
    }
    return _result_k;
}

/* A parameter that states its shape accepts exactly that shape and element storage. */
static void zlang_check_argument_shape(zlang_semantic_context_t *context,
                                       const zlang_ast_statement_t *statement,
                                       const zlang_parameter_t *parameter,
                                       size_t expression_index) {
    if (!parameter->is_array_ || !parameter->has_explicit_extents_) {
        return;
    }
    const zlang_ast_expression_t *const _argument_k =
        expression_index < context->program_->expression_count_
            ? &context->program_->expressions_[expression_index]
            : NULL;
    const zlang_symbol_t *const _symbol_k =
        _argument_k != NULL && _argument_k->kind_ == zlang_expression_identifier_
            ? zlang_find_symbol(context, _argument_k->name_)
            : NULL;
    bool _matches_k = _symbol_k != NULL && _symbol_k->rank_ == parameter->rank_;
    for (uint32_t _axis = 0U; _matches_k && _axis < parameter->rank_; ++_axis) {
        _matches_k = _symbol_k->extents_[_axis] == parameter->extents_[_axis];
    }
    if (!_matches_k) {
        (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, expression_index,
                                      statement,
                                      "call argument shape does not match the parameter shape");
        return;
    }
    if (_symbol_k->is_element_heap_) {
        (void)zlang_report_expression(
            context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, expression_index, statement,
            "an element heap array does not match a plain element parameter");
    }
}

/* A `move` argument must be a heap handle, and moving the same handle twice in one call is an
   error: the second transfer would hand over a handle that no longer exists. */
static zlang_symbol_t *zlang_check_moved_argument(zlang_semantic_context_t *context,
                                                  const zlang_ast_statement_t *statement,
                                                  size_t expression_index,
                                                  const char *moved_names[], size_t *moved_count) {
    const zlang_ast_expression_t *const _argument_k =
        expression_index < context->program_->expression_count_
            ? &context->program_->expressions_[expression_index]
            : NULL;
    zlang_symbol_t *const _symbol_k =
        _argument_k != NULL && _argument_k->kind_ == zlang_expression_identifier_
            ? zlang_find_mutable_symbol(context, _argument_k->name_)
            : NULL;
    if (_symbol_k == NULL || !_symbol_k->is_heap_) {
        (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, expression_index,
                                      statement, "move argument must be a heap handle");
        return NULL;
    }
    for (size_t _seen = 0U; _seen < *moved_count; ++_seen) {
        if (strcmp(moved_names[_seen], _symbol_k->name_) == 0) {
            (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, expression_index,
                                          statement, "the same heap handle is moved twice");
            return _symbol_k;
        }
    }
    if (*moved_count < ZLANG_CALL_ARGUMENT_CAPACITY) {
        moved_names[(*moved_count)++] = _symbol_k->name_;
    }
    return _symbol_k;
}

/* An index written as a literal must fit the extent the declaration states. */
static void zlang_check_literal_index(zlang_semantic_context_t *context,
                                      const zlang_ast_statement_t *statement,
                                      const zlang_symbol_t *target, size_t expression_index) {
    if (target == NULL || !target->is_sequence_ || target->extents_[0] == 0U ||
        expression_index >= context->program_->expression_count_) {
        return;
    }
    const zlang_ast_expression_t *const _index_k =
        &context->program_->expressions_[expression_index];
    if (_index_k->kind_ != zlang_expression_integer_literal_) {
        return;
    }
    const int64_t _value_k = _index_k->is_unsigned_ || _index_k->is_uint64_
                                 ? (int64_t)_index_k->integer64_value_
                                 : (int64_t)_index_k->integer_value_;
    if (_value_k >= 0 && (uint64_t)_value_k < (uint64_t)target->extents_[0]) {
        return;
    }
    (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE, expression_index,
                                  statement, "literal index exceeds the declared array extent");
}

/* A weak parameter would be a weak handle the callee can only read through `upgrade()`, which needs
   the result envelope as a parameter type; until that is designed the declaration is refused. */
static bool zlang_reject_weak_parameters(zlang_semantic_context_t *context) {
    const zlang_program_t *const _program_k = context->program_;
    bool _result_k = true;
    for (size_t _index = 0U; _index < _program_k->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &_program_k->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_function_ || _statement_k->is_extern_) {
            continue;
        }
        const size_t _end_k = _statement_k->parameter_start_ + _statement_k->parameter_count_;
        for (size_t _parameter = _statement_k->parameter_start_;
             _parameter < _end_k && _parameter < _program_k->parameter_count_; ++_parameter) {
            const zlang_parameter_t *const _parameter_k = &_program_k->parameters_[_parameter];
            if (_parameter_k->ownership_ != zlang_ownership_weak_) {
                continue;
            }
            (void)zlang_diagnostics_add(
                context->diagnostics_, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, _parameter_k->line_,
                _parameter_k->column_,
                "a weak heap parameter is not implemented; take a shared heap parameter instead");
            _result_k = false;
        }
    }
    return _result_k;
}

/* A parameter that declares ownership takes exactly what the declaration says. */
static void zlang_check_ownership_argument(zlang_semantic_context_t *context,
                                           const zlang_ast_statement_t *statement,
                                           const zlang_parameter_t *parameter,
                                           size_t expression_index, bool is_move) {
    /* Without a declared ownership the parameter keeps the old behaviour: `move` is an optimisation
       the mask machinery already understands, so it stays legal. */
    if (parameter->ownership_ == zlang_ownership_none_) {
        return;
    }
    const zlang_ast_expression_t *const _argument_k =
        expression_index < context->program_->expression_count_
            ? &context->program_->expressions_[expression_index]
            : NULL;
    const zlang_symbol_t *const _symbol_k =
        _argument_k != NULL && _argument_k->kind_ == zlang_expression_identifier_
            ? zlang_find_symbol(context, _argument_k->name_)
            : NULL;
    if (_symbol_k == NULL || !_symbol_k->is_heap_) {
        (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_TYPE_MISMATCH, expression_index,
                                      statement, "a heap parameter needs a heap handle argument");
        return;
    }
    if (parameter->ownership_ == zlang_ownership_unique_ && !is_move) {
        (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, expression_index,
                                      statement,
                                      "a clone unique heap parameter takes ownership; pass move");
        return;
    }
    if (parameter->ownership_ == zlang_ownership_shared_ && is_move) {
        (void)zlang_report_expression(context, ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, expression_index,
                                      statement,
                                      "a shared heap parameter retains; do not move the handle");
    }
}

static bool zlang_validate_value_cycles(zlang_semantic_context_t *context) {
    const zlang_program_t *const _program_k = context->program_;
    bool _result_k = true;
    for (size_t _index = 0U; _index < _program_k->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &_program_k->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_struct_ || _statement_k->is_extern_ ||
            _statement_k->is_generic_ || zlang_is_nested(context->program_, _index)) {
            continue;
        }
        if (!zlang_reject_value_cycle(context, _statement_k)) {
            _result_k = false;
        }
    }
    return _result_k;
}

static bool zlang_validate_generic_applications(zlang_semantic_context_t *context) {
    const zlang_program_t *const _program_k = context->program_;
    bool _result_k = true;
    for (size_t _index = 0U; _index < _program_k->generic_application_count_; ++_index) {
        const zlang_generic_application_t *const _application_k =
            &_program_k->generic_applications_[_index];
        if (zlang_generic_application_has_auto(_application_k) ||
            zlang_std_find_result(_application_k->name_) != NULL ||
            zlang_generic_result_payload(_program_k, _application_k->name_) != NULL) {
            continue;
        }
        const zlang_ast_statement_t *const _declaration_k = zlang_generic_find_declaration(
            _program_k, _application_k->base_name_, _application_k->is_function_);
        if (_declaration_k == NULL) {
            (void)zlang_diagnostics_add(
                context->diagnostics_, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, _application_k->line_,
                _application_k->column_, "generic declaration is not defined");
            _result_k = false;
            continue;
        }
        if (_application_k->argument_count_ != _declaration_k->generic_parameter_count_) {
            (void)zlang_diagnostics_add(context->diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                                        _application_k->line_, _application_k->column_,
                                        "generic argument count does not match the declaration");
            _result_k = false;
            continue;
        }
        for (size_t _argument = 0U; _argument < _application_k->argument_count_; ++_argument) {
            const char *const _type_k = _application_k->arguments_[_argument];
            if (!zlang_is_builtin_type(_type_k) && !zlang_is_user_type(_program_k, _type_k)) {
                (void)zlang_diagnostics_add(context->diagnostics_,
                                            ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER,
                                            _application_k->line_, _application_k->column_,
                                            "generic argument is not a known type");
                _result_k = false;
                continue;
            }
            const zlang_ast_statement_t *const _structure_k =
                zlang_find_struct(_program_k, _type_k);
            for (size_t _constraint = 0U;
                 _constraint < _declaration_k->generic_constraint_counts_[_argument];
                 ++_constraint) {
                const char *const _interface_k =
                    _declaration_k->generic_constraint_names_[_argument][_constraint];
                bool _satisfied_k = false;
                if (_structure_k != NULL) {
                    for (size_t _implemented = 0U; _implemented < _structure_k->implements_count_;
                         ++_implemented) {
                        if (_structure_k->implements_names_[_implemented] != NULL &&
                            strcmp(_structure_k->implements_names_[_implemented], _interface_k) ==
                                0) {
                            _satisfied_k = true;
                            break;
                        }
                    }
                }
                if (!_satisfied_k) {
                    (void)zlang_diagnostics_add(
                        context->diagnostics_, ZLANG_DIAGNOSTIC_TYPE_MISMATCH,
                        _application_k->line_, _application_k->column_,
                        "generic argument does not implement a required interface");
                    _result_k = false;
                }
            }
        }
    }
    return _result_k;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_expression_equal(const zlang_program_t *program, size_t left, size_t right) {
    // cppcheck-suppress nullPointerRedundantCheck
    if (program == NULL || left == ZLANG_NO_EXPRESSION || right == ZLANG_NO_EXPRESSION ||
        left >= program->expression_count_ || right >= program->expression_count_) {
        return left == right;
    }
    const zlang_ast_expression_t *const _left_k = &program->expressions_[left];
    const zlang_ast_expression_t *const _right_k = &program->expressions_[right];
    // cppcheck-suppress knownConditionTrueFalse
    if (_left_k == NULL || _right_k == NULL) {
        return left == right;
    }
    if (_left_k->kind_ != _right_k->kind_ ||
        (_left_k->name_ != NULL && _right_k->name_ != NULL &&
         strcmp(_left_k->name_, _right_k->name_) != 0) ||
        _left_k->integer_value_ != _right_k->integer_value_ ||
        _left_k->integer64_value_ != _right_k->integer64_value_ ||
        _left_k->bool_value_ != _right_k->bool_value_ ||
        _left_k->is_unsigned_ != _right_k->is_unsigned_ ||
        _left_k->is_int64_ != _right_k->is_int64_ || _left_k->is_uint64_ != _right_k->is_uint64_ ||
        _left_k->operator_ != _right_k->operator_ ||
        _left_k->string_.length_ != _right_k->string_.length_ ||
        (_left_k->string_.data_ != NULL && _right_k->string_.data_ != NULL &&
         strcmp(_left_k->string_.data_, _right_k->string_.data_) != 0)) {
        return false;
    }
    if (_left_k->argument_count_ != _right_k->argument_count_ ||
        _left_k->argument_count_ > ZLANG_CALL_ARGUMENT_CAPACITY) {
        return false;
    }
    for (size_t _argument = 0U; _argument < _left_k->argument_count_; ++_argument) {
        if (!zlang_expression_equal(program, _left_k->argument_indices_[_argument],
                                    _right_k->argument_indices_[_argument])) {
            return false;
        }
    }
    return zlang_expression_equal(program, _left_k->left_, _right_k->left_) &&
           zlang_expression_equal(program, _left_k->right_, _right_k->right_);
}

static const zlang_ast_statement_t *zlang_labelled_loop(const zlang_program_t *program,
                                                        const char *name) {
    const zlang_ast_statement_t *const _label_k = zlang_find_label(program, name);
    if (_label_k == NULL || _label_k->body_count_ != 1U ||
        _label_k->body_start_ >= program->statement_count_) {
        return NULL;
    }
    const zlang_ast_statement_t *const _loop_k = &program->statements_[_label_k->body_start_];
    const bool _loop_kind_k =
        _loop_k->kind_ == zlang_statement_while_ || _loop_k->kind_ == zlang_statement_do_while_ ||
        _loop_k->kind_ == zlang_statement_for_ || _loop_k->kind_ == zlang_statement_foreach_ ||
        _loop_k->kind_ == zlang_statement_repeat_;
    return _loop_kind_k ? _loop_k : NULL;
}

static bool zlang_validate_jumps(const zlang_program_t *program, zlang_diagnostics_t *diagnostics) {
    bool _result_k = true;
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        const bool _jump_k = _statement_k->kind_ == zlang_statement_jump_ ||
                             ((_statement_k->kind_ == zlang_statement_break_ ||
                               _statement_k->kind_ == zlang_statement_continue_) &&
                              _statement_k->name_ != NULL);
        if (!_jump_k) {
            continue;
        }
        const zlang_ast_statement_t *const _label_k =
            zlang_find_label(program, _statement_k->name_);
        if (_label_k == NULL) {
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER,
                                        _statement_k->line_, _statement_k->column_,
                                        "jump target is not a declared label");
            _result_k = false;
            continue;
        }
        if (zlang_enclosing_function(program, _index) !=
            zlang_enclosing_function(program, (size_t)(_label_k - program->statements_))) {
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT,
                                        _statement_k->line_, _statement_k->column_,
                                        "jump target is outside the current function");
            _result_k = false;
        }
        if ((_statement_k->kind_ == zlang_statement_break_ ||
             _statement_k->kind_ == zlang_statement_continue_) &&
            zlang_labelled_loop(program, _statement_k->name_) == NULL) {
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT,
                                        _statement_k->line_, _statement_k->column_,
                                        "break/continue label is not attached to a loop");
            _result_k = false;
        }
    }
    return _result_k;
}

static const zlang_ast_statement_t *zlang_enclosing_loop(const zlang_program_t *program,
                                                         size_t index) {
    for (size_t _candidate = 0U; _candidate < program->statement_count_; ++_candidate) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_candidate];
        const bool _is_loop_k = _statement_k->kind_ == zlang_statement_while_ ||
                                _statement_k->kind_ == zlang_statement_do_while_ ||
                                _statement_k->kind_ == zlang_statement_for_ ||
                                _statement_k->kind_ == zlang_statement_foreach_ ||
                                _statement_k->kind_ == zlang_statement_repeat_;
        if (!_is_loop_k || index <= _candidate ||
            index >= _statement_k->body_start_ + _statement_k->body_count_) {
            continue;
        }
        return _statement_k;
    }
    return NULL;
}

static bool zlang_validate_heap_control_flow(const zlang_program_t *program,
                                             zlang_diagnostics_t *diagnostics) {
    bool _result_k = true;
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        size_t _target_k = ZLANG_NO_STATEMENT;
        if (_statement_k->kind_ == zlang_statement_jump_ ||
            ((_statement_k->kind_ == zlang_statement_break_ ||
              _statement_k->kind_ == zlang_statement_continue_) &&
             _statement_k->name_ != NULL)) {
            const zlang_ast_statement_t *const _label_k =
                zlang_find_label(program, _statement_k->name_);
            if (_label_k != NULL) {
                _target_k = (size_t)(_label_k - program->statements_);
            }
        } else if (_statement_k->kind_ == zlang_statement_continue_ &&
                   _statement_k->name_ == NULL) {
            const zlang_ast_statement_t *const _loop_k = zlang_enclosing_loop(program, _index);
            if (_loop_k != NULL) {
                _target_k = _loop_k->body_start_;
            }
        }
        if (_target_k == ZLANG_NO_STATEMENT || _target_k >= _index) {
            continue;
        }
        for (size_t _owner = _target_k; _owner < _index; ++_owner) {
            const zlang_ast_statement_t *const _owner_k = &program->statements_[_owner];
            const bool _is_heap_k = (_owner_k->kind_ == zlang_statement_declaration_ ||
                                     _owner_k->kind_ == zlang_statement_array_declaration_) &&
                                    _owner_k->storage_ == zlang_storage_kind_heap_;
            if (!_is_heap_k) {
                continue;
            }
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_HEAP_CONTROL_FLOW,
                                        _statement_k->line_, _statement_k->column_,
                                        "control flow re-enters heap storage lifetime");
            _result_k = false;
            break;
        }
    }
    return _result_k;
}

static bool zlang_validate_thread_handles(const zlang_program_t *program,
                                          zlang_diagnostics_t *diagnostics) {
    if (program == NULL || diagnostics == NULL) {
        return false;
    }
    bool _result_k = true;
    for (size_t _function = 0U; _function < program->statement_count_; ++_function) {
        const zlang_ast_statement_t *const _function_k = &program->statements_[_function];
        if (_function_k->kind_ != zlang_statement_function_) {
            continue;
        }
        const size_t _end_k = _function_k->body_start_ + _function_k->body_count_;
        for (size_t _index = _function_k->body_start_;
             _index < _end_k && _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
            if (_statement_k->kind_ != zlang_statement_declaration_ ||
                _statement_k->type_name_ == NULL ||
                strcmp(_statement_k->type_name_, "thread") != 0) {
                continue;
            }
            bool _joined_k = false;
            for (size_t _join = _index + 1U; _join < _end_k && _join < program->statement_count_;
                 ++_join) {
                const zlang_ast_statement_t *const _join_k = &program->statements_[_join];
                if (_join_k->kind_ != zlang_statement_join_ ||
                    _join_k->expression_ >= program->expression_count_) {
                    continue;
                }
                const zlang_ast_expression_t *const _join_expression_k =
                    &program->expressions_[_join_k->expression_];
                if (_join_expression_k->kind_ == zlang_expression_identifier_ &&
                    _join_expression_k->name_ != NULL && _statement_k->name_ != NULL &&
                    strcmp(_join_expression_k->name_, _statement_k->name_) == 0) {
                    _joined_k = true;
                    break;
                }
            }
            if (!_joined_k) {
                (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_UNJOINED_THREAD,
                                            _statement_k->line_, _statement_k->column_,
                                            "thread is never joined");
                _result_k = false;
            }
        }
    }
    return _result_k;
}

static const zlang_ast_statement_t *zlang_find_declaration_statement(const zlang_program_t *program,
                                                                     const char *name) {
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if ((_statement_k->kind_ == zlang_statement_declaration_ ||
             _statement_k->kind_ == zlang_statement_array_declaration_ ||
             _statement_k->kind_ == zlang_statement_function_) &&
            _statement_k->name_ != NULL && strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static bool zlang_validate_thread_domains(const zlang_program_t *program,
                                          zlang_diagnostics_t *diagnostics) {
    if (program == NULL || diagnostics == NULL) {
        return false;
    }
    bool _result_k = true;
    for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
        const zlang_ast_expression_t *const _spawn_k = &program->expressions_[_expression];
        if ((_spawn_k->kind_ != zlang_expression_spawn_ &&
             _spawn_k->kind_ != zlang_expression_timer_)) {
            continue;
        }
        const char *_task_name_k = NULL;
        if (_spawn_k->kind_ == zlang_expression_spawn_) {
            _task_name_k = _spawn_k->name_;
        } else if (_spawn_k->argument_count_ > 1U) {
            const zlang_ast_expression_t *const _task_k =
                &program->expressions_[_spawn_k->argument_indices_[1]];
            if (_task_k->kind_ == zlang_expression_identifier_) {
                _task_name_k = _task_k->name_;
            }
        }
        if (_task_name_k == NULL) {
            continue;
        }
        const zlang_ast_statement_t *const _target_k =
            zlang_find_declaration_statement(program, _task_name_k);
        if (_target_k == NULL || _target_k->kind_ != zlang_statement_function_) {
            continue;
        }
        const size_t _end_k = _target_k->body_start_ + _target_k->body_count_;
        for (size_t _index = _target_k->body_start_;
             _index < _end_k && _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
            if ((_statement_k->kind_ == zlang_statement_declaration_ ||
                 _statement_k->kind_ == zlang_statement_array_declaration_) &&
                (_statement_k->storage_ == zlang_storage_kind_static_ ||
                 _statement_k->storage_ == zlang_storage_kind_identified_)) {
                (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_OWNERSHIP_ESCAPE,
                                            _statement_k->line_, _statement_k->column_,
                                            "spawned function cannot access shared static storage");
                _result_k = false;
            }
        }
    }
    return _result_k;
}

static bool zlang_function_uses_shared_static(const zlang_program_t *program,
                                              const zlang_ast_statement_t *function) {
    if (function == NULL || program == NULL) {
        return false;
    }
    const size_t _end_k = function->body_start_ + function->body_count_;
    for (size_t _index_k = function->body_start_;
         _index_k < _end_k && _index_k < program->statement_count_; ++_index_k) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index_k];
        if ((_statement_k->kind_ == zlang_statement_declaration_ ||
             _statement_k->kind_ == zlang_statement_array_declaration_) &&
            (_statement_k->storage_ == zlang_storage_kind_static_ ||
             _statement_k->storage_ == zlang_storage_kind_identified_)) {
            return true;
        }
    }
    return false;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_expression_calls(const zlang_program_t *program, size_t index,
                                   const char *callee) {
    if (index == ZLANG_NO_EXPRESSION || index >= program->expression_count_ || callee == NULL) {
        return false;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[index];
    if (_expression_k->kind_ == zlang_expression_call_ && _expression_k->name_ != NULL &&
        strcmp(_expression_k->name_, callee) == 0) {
        return true;
    }
    if (zlang_expression_calls(program, _expression_k->left_, callee) ||
        zlang_expression_calls(program, _expression_k->right_, callee)) {
        return true;
    }
    for (size_t _argument_k = 0U;
         _argument_k < _expression_k->argument_count_ && _argument_k < ZLANG_CALL_ARGUMENT_CAPACITY;
         ++_argument_k) {
        if (zlang_expression_calls(program, _expression_k->argument_indices_[_argument_k],
                                   callee)) {
            return true;
        }
    }
    return false;
}

static bool zlang_function_calls(const zlang_program_t *program,
                                 const zlang_ast_statement_t *function, const char *callee) {
    if (program == NULL || function == NULL || callee == NULL) {
        return false;
    }
    const size_t _end_k = function->body_start_ + function->body_count_;
    for (size_t _index_k = function->body_start_;
         _index_k < _end_k && _index_k < program->statement_count_; ++_index_k) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index_k];
        if (zlang_expression_calls(program, _statement_k->expression_, callee) ||
            zlang_expression_calls(program, _statement_k->initializer_statement_, callee) ||
            zlang_expression_calls(program, _statement_k->update_expression_, callee)) {
            return true;
        }
        for (size_t _initializer_k = 0U; _initializer_k < _statement_k->initializer_count_;
             ++_initializer_k) {
            if (zlang_expression_calls(program, _statement_k->initializer_start_ + _initializer_k,
                                       callee)) {
                return true;
            }
        }
    }
    return false;
}

static void zlang_warn_shared_static_nesting(zlang_program_t *program,
                                             zlang_diagnostics_t *diagnostics) {
    for (size_t _index_k = 0U; _index_k < program->statement_count_; ++_index_k) {
        const zlang_ast_statement_t *const _function_k = &program->statements_[_index_k];
        if (_function_k->kind_ != zlang_statement_function_ ||
            !zlang_function_uses_shared_static(program, _function_k)) {
            continue;
        }
        for (size_t _candidate_index_k = 0U; _candidate_index_k < program->statement_count_;
             ++_candidate_index_k) {
            const zlang_ast_statement_t *const _candidate_k =
                &program->statements_[_candidate_index_k];
            if (_candidate_k != _function_k && _candidate_k->kind_ == zlang_statement_function_ &&
                _candidate_k->name_ != NULL &&
                zlang_function_uses_shared_static(program, _candidate_k) &&
                zlang_function_calls(program, _function_k, _candidate_k->name_)) {
                (void)zlang_diagnostics_add_warning(
                    diagnostics, ZLANG_DIAGNOSTIC_SHARED_STATIC_NESTING, _function_k->line_,
                    _function_k->column_, "nested call reuses shared static storage");
            }
        }
    }
}

bool zlang_analyze_program(zlang_program_t *program, zlang_semantic_context_t *context) {
    context->program_ = program;
    if (!zlang_register_imports(program, context) ||
        !zlang_validate_jumps(program, context->diagnostics_) ||
        !zlang_validate_heap_control_flow(program, context->diagnostics_) ||
        !zlang_validate_thread_handles(program, context->diagnostics_) ||
        !zlang_validate_thread_domains(program, context->diagnostics_) ||
        !zlang_validate_generic_applications(context) || !zlang_validate_value_cycles(context) ||
        !zlang_reject_weak_parameters(context) || !zlang_validate_stack_parameters(context) ||
        !zlang_validate_inferred_shapes(program, context->diagnostics_)) {
        return false;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_function_ && !zlang_is_nested(program, _index) &&
            !zlang_add_function_symbol(context, _statement_k)) {
            return false;
        }
    }
    bool _result_k = true;
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_import_ && !zlang_is_nested(program, _index) &&
            !zlang_analyze_statement(context, _statement_k)) {
            _result_k = false;
        }
    }
    zlang_report_unused_capacities(context);
    zlang_warn_shared_static_nesting(program, context->diagnostics_);
    return _result_k && !context->has_error_;
}
