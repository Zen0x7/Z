/** @file
 * @brief Compile-time storage placement for Zlang declarations.
 */

#include "zlang/compiler/planner.h"
#include "zlang/compiler/generics.h"
#include "zlang/compiler/stdlib.h"

#include <string.h>

void zlang_memory_plan_init(zlang_memory_plan_t *plan, zlang_memory_plan_entry_t *entries,
                            size_t capacity, uint32_t stack_limit,
                            zlang_diagnostics_t *diagnostics) {
    plan->entries_ = entries;
    plan->capacity_ = capacity;
    plan->count_ = 0U;
    plan->stack_limit_ = stack_limit;
    plan->diagnostics_ = diagnostics;
}

static const zlang_ast_statement_t *zlang_find_struct(const zlang_program_t *program,
                                                      const char *name) {
    if (name == NULL) {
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

static const zlang_ast_statement_t *zlang_find_variant(const zlang_program_t *program,
                                                       const char *name) {
    if (name == NULL) {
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

static const zlang_ast_statement_t *zlang_find_enum(const zlang_program_t *program,
                                                    const char *name) {
    if (name == NULL) {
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

static bool zlang_struct_has_descendant(const zlang_program_t *program, const char *name);

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_element_size(const zlang_program_t *program, const char *type_name,
                               uint32_t depth, uint32_t *size) {
    if (type_name == NULL || size == NULL || depth > 8U) {
        return false;
    }
    if (strcmp(type_name, "int32") == 0 || strcmp(type_name, "uint32") == 0 ||
        strcmp(type_name, "float") == 0) {
        *size = 4U;
        return true;
    }
    if (strcmp(type_name, "int64") == 0 || strcmp(type_name, "uint64") == 0 ||
        strcmp(type_name, "double") == 0) {
        *size = 8U;
        return true;
    }
    if (strcmp(type_name, "boolean") == 0) {
        *size = 1U;
        return true;
    }
    if (strcmp(type_name, "mutex") == 0) {
        *size = 8U;
        return true;
    }
    if (strcmp(type_name, "shared_mutex") == 0) {
        *size = 16U;
        return true;
    }
    if (strcmp(type_name, "thread") == 0) {
        *size = 32U;
        return true;
    }
    if (strcmp(type_name, "executor") == 0 || strcmp(type_name, "strand") == 0 ||
        strcmp(type_name, "work_guard") == 0 || strcmp(type_name, "timer") == 0) {
        *size = sizeof(void *);
        return true;
    }
    if (strncmp(type_name, "atomic_", 7U) == 0) {
        *size = strcmp(type_name, "atomic_int64") == 0 || strcmp(type_name, "atomic_uint64") == 0
                    ? 8U
                    : 4U;
        return true;
    }
    if (strcmp(type_name, "string") == 0) {
        *size = (uint32_t)(sizeof(void *) + sizeof(uint32_t));
        return true;
    }
    if (zlang_std_is_view_type(type_name)) {
        *size = (uint32_t)(sizeof(void *) + sizeof(uint32_t) + sizeof(size_t));
        return true;
    }
    if (zlang_find_enum(program, type_name) != NULL) {
        *size = 4U;
        return true;
    }
    if (strcmp(type_name, "status_code") == 0) {
        *size = 4U;
        return true;
    }
    if (strcmp(type_name, "stream") == 0) {
        *size = (uint32_t)(sizeof(void *) + sizeof(uint32_t));
        return true;
    }
    const zlang_std_result_t *const _result_k = zlang_std_find_result(type_name);
    if (_result_k != NULL) {
        uint32_t _total_k = (uint32_t)(sizeof(void *) + (sizeof(uint32_t) * 2U));
        if (strcmp(_result_k->value_type_, "void") != 0) {
            uint32_t _value_size_k = 0U;
            if (!zlang_element_size(program, _result_k->value_type_, depth + 1U, &_value_size_k) ||
                _total_k > UINT32_MAX - _value_size_k) {
                return false;
            }
            _total_k += _value_size_k;
        }
        *size = _total_k;
        return true;
    }
    const zlang_generic_application_t *const _application_k =
        zlang_generic_find_application(program, type_name);
    if (_application_k != NULL && _application_k->base_name_ != NULL &&
        strcmp(_application_k->base_name_, "result_type") == 0 &&
        _application_k->argument_count_ == 2U && _application_k->arguments_[1] != NULL &&
        strcmp(_application_k->arguments_[1], "status_code") == 0) {
        uint32_t _total_k = (uint32_t)(sizeof(void *) + (sizeof(uint32_t) * 2U));
        /* A handle payload is one pointer: `zlang_std_result_handle_status_t`. */
        if (strncmp(_application_k->arguments_[0], "shared ", sizeof("shared ") - 1U) == 0) {
            *size = (uint32_t)((sizeof(void *) * 2U) + (sizeof(uint32_t) * 2U));
            return true;
        }
        uint32_t _value_size_k = 0U;
        if (!zlang_element_size(program, _application_k->arguments_[0], depth + 1U,
                                &_value_size_k) ||
            _total_k > UINT32_MAX - _value_size_k) {
            return false;
        }
        *size = _total_k + _value_size_k;
        return true;
    }
    const zlang_ast_statement_t *const _variant_k = zlang_find_variant(program, type_name);
    if (_variant_k != NULL) {
        uint32_t _payload_k = 0U;
        const size_t _end_k = _variant_k->body_start_ + _variant_k->body_count_;
        for (size_t _index = _variant_k->body_start_;
             _index < _end_k && _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _constructor_k = &program->statements_[_index];
            if (_constructor_k->kind_ != zlang_statement_variant_constructor_) {
                continue;
            }
            const size_t _payload_end_k =
                _constructor_k->parameter_start_ + _constructor_k->parameter_count_;
            for (size_t _field = _constructor_k->parameter_start_;
                 _field < _payload_end_k && _field < program->parameter_count_; ++_field) {
                uint32_t _field_size_k = 0U;
                if (!zlang_element_size(program, program->parameters_[_field].type_name_,
                                        depth + 1U, &_field_size_k)) {
                    return false;
                }
                if (_field_size_k > _payload_k) {
                    _payload_k = _field_size_k;
                }
            }
        }
        *size = 4U + _payload_k;
        return true;
    }
    const zlang_ast_statement_t *const _record_k = zlang_find_struct(program, type_name);
    if (_record_k == NULL) {
        return false;
    }
    uint32_t _total_k = 0U;
    if (_record_k->base_name_ != NULL) {
        uint32_t _base_size_k = 0U;
        if (!zlang_element_size(program, _record_k->base_name_, depth + 1U, &_base_size_k) ||
            _total_k > UINT32_MAX - _base_size_k) {
            return false;
        }
        _total_k = _base_size_k;
    } else if (zlang_struct_has_descendant(program, type_name)) {
        const uint32_t _hidden_size_k = (uint32_t)(sizeof(void *) + sizeof(uint32_t));
        _total_k += _hidden_size_k;
    }
    const size_t _end_k = _record_k->body_start_ + _record_k->body_count_;
    for (size_t _index = _record_k->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _field_k = &program->statements_[_index];
        if (_field_k->kind_ == zlang_statement_function_ ||
            zlang_statement_in_method(program, _record_k, _index)) {
            continue;
        }
        uint32_t _field_size_k = 0U;
        if (_field_k->is_weak_heap_) {
            _field_size_k = (uint32_t)sizeof(void *);
        } else if (!zlang_element_size(program, _field_k->type_name_, depth + 1U, &_field_size_k)) {
            return false;
        }
        if (_field_k->kind_ == zlang_statement_array_declaration_) {
            if (_field_size_k == 0U || _field_k->capacity_ > UINT32_MAX / _field_size_k) {
                return false;
            }
            _field_size_k *= _field_k->capacity_;
        }
        if (_total_k > UINT32_MAX - _field_size_k) {
            return false;
        }
        _total_k += _field_size_k;
    }
    *size = _total_k;
    return true;
}

static bool zlang_struct_has_descendant(const zlang_program_t *program, const char *name) {
    if (name == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_struct_ && _statement_k->base_name_ != NULL &&
            strcmp(_statement_k->base_name_, name) == 0) {
            return true;
        }
    }
    return false;
}

static bool zlang_is_declaration(const zlang_ast_statement_t *statement) {
    return statement->kind_ == zlang_statement_declaration_ ||
           statement->kind_ == zlang_statement_array_declaration_;
}

static bool zlang_declaration_size(const zlang_program_t *program,
                                   const zlang_ast_statement_t *statement, uint32_t *size) {
    uint32_t _element_size_k = 0U;
    if (!zlang_element_size(program, statement->type_name_, 0U, &_element_size_k) ||
        _element_size_k == 0U) {
        return false;
    }

    if (statement->kind_ == zlang_statement_declaration_) {
        if (strcmp(statement->type_name_, "string") == 0 && statement->has_explicit_capacity_) {
            if (statement->capacity_ > UINT32_MAX - _element_size_k - 1U) {
                return false;
            }
            *size = _element_size_k + statement->capacity_ + 1U;
            return true;
        }
        *size = _element_size_k;
        return true;
    }

    if (statement->capacity_ == 0U) {
        return false;
    }
    if (statement->is_element_heap_) {
        if (statement->capacity_ > UINT32_MAX / (uint32_t)sizeof(void *)) {
            return false;
        }
        *size = statement->capacity_ * (uint32_t)sizeof(void *);
        return true;
    }
    if (statement->has_element_capacity_) {
        const uint32_t _view_size_k = (uint32_t)(sizeof(void *) + sizeof(uint32_t));
        if (statement->element_capacity_ == UINT32_MAX ||
            statement->element_capacity_ > UINT32_MAX - _view_size_k - 1U) {
            return false;
        }
        const uint32_t _element_k = statement->element_capacity_ + 1U + _view_size_k;
        if (statement->capacity_ > UINT32_MAX / _element_k) {
            return false;
        }
        *size = _element_k * statement->capacity_;
        return true;
    }
    if (statement->capacity_ > UINT32_MAX / _element_size_k) {
        return false;
    }
    *size = _element_size_k * statement->capacity_;
    return true;
}

static bool zlang_statement_inside_generic_template(const zlang_program_t *program, size_t index) {
    for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
        const zlang_ast_statement_t *const _owner_k = &program->statements_[_statement];
        if (!_owner_k->is_generic_ || _owner_k->body_count_ == 0U) {
            continue;
        }
        const size_t _end_k = _owner_k->body_start_ + _owner_k->body_count_;
        if (index >= _owner_k->body_start_ && index < _end_k) {
            return true;
        }
    }
    return false;
}

bool zlang_plan_memory(const zlang_program_t *program, zlang_memory_plan_t *plan) {
    plan->count_ = 0U;

    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->is_generic_ || zlang_statement_inside_generic_template(program, _index) ||
            !zlang_is_declaration(_statement_k)) {
            continue;
        }
        if (plan->count_ >= plan->capacity_) {
            return false;
        }

        zlang_memory_plan_entry_t *const _entry_k = &plan->entries_[plan->count_];
        if (!zlang_declaration_size(program, _statement_k, &_entry_k->size_)) {
            return false;
        }
        _entry_k->statement_ = _statement_k;
        if (_statement_k->storage_ == zlang_storage_kind_stack_ &&
            _entry_k->size_ > plan->stack_limit_ && plan->diagnostics_ != NULL) {
            (void)zlang_diagnostics_add(plan->diagnostics_, ZLANG_DIAGNOSTIC_STACK_OVERFLOW,
                                        _statement_k->line_, _statement_k->column_,
                                        "stack declaration exceeds the stack limit");
            return false;
        }
        if (_statement_k->storage_ == zlang_storage_kind_static_ ||
            _statement_k->storage_ == zlang_storage_kind_identified_ ||
            (_statement_k->storage_ == zlang_storage_kind_unspecified_ &&
             _entry_k->size_ > plan->stack_limit_)) {
            _entry_k->storage_ = zlang_storage_static_;
        } else {
            _entry_k->storage_ = zlang_storage_automatic_;
        }
        ++plan->count_;
    }
    return true;
}

zlang_storage_t zlang_plan_storage_for(const zlang_memory_plan_t *plan,
                                       const zlang_ast_statement_t *statement) {
    for (size_t _index = 0U; _index < plan->count_; ++_index) {
        if (plan->entries_[_index].statement_ == statement) {
            return plan->entries_[_index].storage_;
        }
    }
    return zlang_storage_automatic_;
}

uint32_t zlang_planner_type_size(const zlang_program_t *program, const char *type_name) {
    uint32_t _size_k = 0U;
    return zlang_element_size(program, type_name, 0U, &_size_k) ? _size_k : 0U;
}
