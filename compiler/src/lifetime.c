#include "zlang/compiler/lifetime.h"

#include "zlang/compiler/ownership.h"

#include <string.h>

void zlang_lifetime_plan_init(zlang_lifetime_plan_t *plan) {
    if (plan == NULL) {
        return;
    }
    memset(plan, 0, sizeof(*plan));
    plan->cfg_edges_complete_ = true;
}

static const char *zlang_lifetime_identifier(const zlang_program_t *program, size_t index) {
    if (index == ZLANG_NO_EXPRESSION || index >= program->expression_count_ ||
        program->expressions_[index].kind_ != zlang_expression_identifier_) {
        return NULL;
    }
    return program->expressions_[index].name_;
}

static void zlang_lifetime_scope_range(const zlang_program_t *program, size_t index,
                                       size_t function_start, size_t function_end, size_t *start,
                                       size_t *end) {
    *start = function_start;
    *end = function_end;
    for (size_t _candidate = 0U; _candidate < program->statement_count_; ++_candidate) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_candidate];
        if (_statement_k->body_count_ == 0U || index <= _candidate) {
            continue;
        }
        const size_t _body_end_k = _statement_k->body_start_ + _statement_k->body_count_;
        if (index >= _statement_k->body_start_ && index < _body_end_k &&
            _statement_k->body_start_ >= *start && _body_end_k <= *end) {
            *start = _statement_k->body_start_;
            *end = _body_end_k;
        }
    }
}

/* Appends an owner without deduplicating: a struct with two owning fields needs two entries that
   share the declaration name. */
static bool zlang_lifetime_append_owner(zlang_lifetime_plan_t *plan, const char *name,
                                        const zlang_ast_statement_t *declaration,
                                        const zlang_ast_statement_t *function,
                                        size_t declaration_index, size_t scope_start,
                                        size_t scope_end, uint32_t mask) {
    if (name == NULL || plan->owner_count_ >= ZLANG_LIFETIME_MAX_OWNERS) {
        return false;
    }
    plan->owners_[plan->owner_count_].name_ = name;
    plan->owners_[plan->owner_count_].field_name_ = NULL;
    plan->owners_[plan->owner_count_].declaration_ = declaration;
    plan->owners_[plan->owner_count_].function_ = function;
    plan->owners_[plan->owner_count_].declaration_index_ = declaration_index;
    plan->owners_[plan->owner_count_].scope_start_ = scope_start;
    plan->owners_[plan->owner_count_].scope_end_ = scope_end;
    plan->owners_[plan->owner_count_].mask_ = mask;
    plan->owners_[plan->owner_count_].transferred_ = false;
    plan->owners_[plan->owner_count_].is_element_heap_ = false;
    plan->owners_[plan->owner_count_].is_shared_ = false;
    plan->owners_[plan->owner_count_].is_weak_ = false;
    plan->owners_[plan->owner_count_].native_transferred_ = false;
    ++plan->owner_count_;
    return true;
}

static bool zlang_lifetime_add_owner(zlang_lifetime_plan_t *plan, const char *name,
                                     const zlang_ast_statement_t *declaration,
                                     const zlang_ast_statement_t *function,
                                     size_t declaration_index, size_t scope_start, size_t scope_end,
                                     uint32_t mask) {
    if (name == NULL) {
        return false;
    }
    for (size_t _index = 0U; _index < plan->owner_count_; ++_index) {
        if (plan->owners_[_index].field_name_ == NULL && plan->owners_[_index].mask_ == mask &&
            strcmp(plan->owners_[_index].name_, name) == 0) {
            return true;
        }
    }
    return zlang_lifetime_append_owner(plan, name, declaration, function, declaration_index,
                                       scope_start, scope_end, mask);
}

static bool zlang_lifetime_add_field_owner(zlang_lifetime_plan_t *plan, const char *name,
                                           const char *field_name,
                                           const zlang_ast_statement_t *declaration,
                                           const zlang_ast_statement_t *function,
                                           size_t declaration_index, size_t scope_start,
                                           size_t scope_end, uint32_t mask) {
    if (name == NULL || field_name == NULL || plan->owner_count_ >= ZLANG_LIFETIME_MAX_OWNERS) {
        return false;
    }
    for (size_t _index = 0U; _index < plan->owner_count_; ++_index) {
        if (plan->owners_[_index].mask_ == mask && plan->owners_[_index].field_name_ != NULL &&
            strcmp(plan->owners_[_index].name_, name) == 0 &&
            strcmp(plan->owners_[_index].field_name_, field_name) == 0) {
            return true;
        }
    }
    if (!zlang_lifetime_append_owner(plan, name, declaration, function, declaration_index,
                                     scope_start, scope_end, mask)) {
        return false;
    }
    plan->owners_[plan->owner_count_ - 1U].field_name_ = field_name;
    return true;
}

static size_t zlang_lifetime_find_owner(const zlang_lifetime_plan_t *plan, uint32_t mask,
                                        const char *name) {
    if (name == NULL) {
        return plan->owner_count_;
    }
    for (size_t _index = 0U; _index < plan->owner_count_; ++_index) {
        if (plan->owners_[_index].mask_ == mask && strcmp(plan->owners_[_index].name_, name) == 0) {
            return _index;
        }
    }
    return plan->owner_count_;
}

static bool zlang_lifetime_add_release(zlang_lifetime_plan_t *plan,
                                       const zlang_ast_statement_t *statement, size_t owner_index,
                                       bool is_fallthrough, uint32_t mask) {
    if (plan->release_count_ >= ZLANG_LIFETIME_MAX_ACTIONS) {
        return false;
    }
    for (size_t _index = 0U; _index < plan->release_count_; ++_index) {
        const zlang_lifetime_release_t *const _existing_k = &plan->releases_[_index];
        if (_existing_k->statement_ == statement && _existing_k->owner_index_ == owner_index &&
            _existing_k->is_fallthrough_ == is_fallthrough && _existing_k->mask_ == mask) {
            return true;
        }
    }
    plan->releases_[plan->release_count_].statement_ = statement;
    plan->releases_[plan->release_count_].owner_index_ = owner_index;
    plan->releases_[plan->release_count_].is_fallthrough_ = is_fallthrough;
    plan->releases_[plan->release_count_].mask_ = mask;
    plan->releases_[plan->release_count_].block_id_ = 0U;
    plan->releases_[plan->release_count_].value_id_ = 0U;
    ++plan->release_count_;
    return true;
}

bool zlang_lifetime_add_release_action(zlang_lifetime_plan_t *plan,
                                       const zlang_ast_statement_t *statement, size_t owner_index,
                                       bool is_fallthrough, uint32_t mask, uint32_t block_id,
                                       uint32_t value_id) {
    if (!zlang_lifetime_add_release(plan, statement, owner_index, is_fallthrough, mask)) {
        return false;
    }
    zlang_lifetime_release_t *const _release_k = &plan->releases_[plan->release_count_ - 1U];
    _release_k->block_id_ = block_id;
    _release_k->value_id_ = value_id;
    return true;
}

// NOLINTNEXTLINE(misc-no-recursion)
static void zlang_lifetime_mark_transfers(const zlang_program_t *program,
                                          zlang_lifetime_plan_t *plan, uint32_t mask,
                                          size_t expression, uint32_t depth) {
    if (depth > 16U || expression == ZLANG_NO_EXPRESSION ||
        expression >= program->expression_count_) {
        return;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[expression];
    if (_expression_k->kind_ == zlang_expression_field_assignment_ &&
        _expression_k->is_move_assignment_) {
        const char *const _source_k = zlang_lifetime_identifier(program, _expression_k->right_);
        const size_t _owner_k = zlang_lifetime_find_owner(plan, mask, _source_k);
        if (_owner_k < plan->owner_count_) {
            plan->owners_[_owner_k].transferred_ = true;
        }
    }
    if (_expression_k->kind_ == zlang_expression_call_ ||
        _expression_k->kind_ == zlang_expression_spawn_ ||
        _expression_k->kind_ == zlang_expression_post_ ||
        _expression_k->kind_ == zlang_expression_timer_) {
        const size_t _argument_start_k = (_expression_k->kind_ == zlang_expression_post_ ||
                                          _expression_k->kind_ == zlang_expression_timer_)
                                             ? 2U
                                             : 0U;
        for (size_t _argument = _argument_start_k;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            if (!_expression_k->argument_is_move_[_argument]) {
                continue;
            }
            const char *const _name_k =
                zlang_lifetime_identifier(program, _expression_k->argument_indices_[_argument]);
            const size_t _owner_k = zlang_lifetime_find_owner(plan, mask, _name_k);
            if (_owner_k < plan->owner_count_) {
                plan->owners_[_owner_k].transferred_ = true;
            }
        }
    }
    zlang_lifetime_mark_transfers(program, plan, mask, _expression_k->left_, depth + 1U);
    zlang_lifetime_mark_transfers(program, plan, mask, _expression_k->right_, depth + 1U);
    for (size_t _argument = 0U;
         _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
         ++_argument) {
        zlang_lifetime_mark_transfers(program, plan, mask,
                                      _expression_k->argument_indices_[_argument], depth + 1U);
    }
}

static size_t zlang_lifetime_collect_masks(const zlang_program_t *program,
                                           const zlang_ast_statement_t *function, uint32_t *masks,
                                           size_t capacity) {
    size_t _count_k = 0U;
    if (capacity > 0U) {
        masks[_count_k++] = 0U;
    }
    for (size_t _index = 0U; _index < program->expression_count_; ++_index) {
        const zlang_ast_expression_t *const _expression_k = &program->expressions_[_index];
        const bool _async_call_k = _expression_k->kind_ == zlang_expression_post_ ||
                                   _expression_k->kind_ == zlang_expression_timer_;
        const char *_target_name_k = _expression_k->name_;
        size_t _argument_start_k = 0U;
        if (_async_call_k) {
            if (_expression_k->argument_count_ < 2U ||
                _expression_k->argument_indices_[1] >= program->expression_count_) {
                continue;
            }
            const zlang_ast_expression_t *const _task_k =
                &program->expressions_[_expression_k->argument_indices_[1]];
            if (_task_k->kind_ != zlang_expression_identifier_) {
                continue;
            }
            _target_name_k = _task_k->name_;
            _argument_start_k = 2U;
        }
        if ((_expression_k->kind_ != zlang_expression_call_ &&
             _expression_k->kind_ != zlang_expression_spawn_ && !_async_call_k) ||
            function->name_ == NULL || _target_name_k == NULL ||
            strcmp(_target_name_k, function->name_) != 0 || _count_k >= capacity) {
            continue;
        }
        uint32_t _mask_k = 0U;
        for (size_t _argument = _argument_start_k;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            if (_expression_k->argument_is_move_[_argument]) {
                _mask_k |= (uint32_t)1U << (uint32_t)(_argument - _argument_start_k);
            }
        }
        bool _seen_k = false;
        for (size_t _seen = 0U; _seen < _count_k; ++_seen) {
            if (masks[_seen] == _mask_k) {
                _seen_k = true;
                break;
            }
        }
        if (!_seen_k) {
            masks[_count_k++] = _mask_k;
        }
    }
    return _count_k;
}

static const zlang_ast_statement_t *zlang_lifetime_find_struct(const zlang_program_t *program,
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

static uint32_t zlang_lifetime_mask_bit(size_t index) {
    return index < 32U ? (uint32_t)1U << (uint32_t)index : 0U;
}

static bool zlang_lifetime_plan_variant(const zlang_program_t *program, zlang_lifetime_plan_t *plan,
                                        const zlang_ast_statement_t *function, uint32_t mask) {
    const size_t _end_k = function->body_start_ + function->body_count_;
    const size_t _parameter_end_k = function->parameter_start_ + function->parameter_count_;
    for (size_t _index = function->parameter_start_;
         _index < _parameter_end_k && _index < program->parameter_count_; ++_index) {
        if ((mask & zlang_lifetime_mask_bit(_index - function->parameter_start_)) != 0U) {
            if (!zlang_lifetime_add_owner(plan, program->parameters_[_index].name_, function,
                                          function, function->body_start_, function->body_start_,
                                          function->body_start_ + function->body_count_, mask)) {
                return false;
            }
        }
    }
    for (size_t _index = function->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if ((_statement_k->kind_ == zlang_statement_declaration_ ||
             _statement_k->kind_ == zlang_statement_array_declaration_) &&
            (_statement_k->storage_ == zlang_storage_kind_heap_ ||
             _statement_k->is_element_heap_)) {
            const char *const _moved_k =
                _statement_k->is_move_expression_
                    ? zlang_lifetime_identifier(program, _statement_k->expression_)
                    : NULL;
            const size_t _source_k = zlang_lifetime_find_owner(plan, mask, _moved_k);
            if (_moved_k != NULL && _source_k < plan->owner_count_) {
                plan->owners_[_source_k].name_ = _statement_k->name_;
                plan->owners_[_source_k].field_name_ = NULL;
                plan->owners_[_source_k].declaration_ = _statement_k;
                plan->owners_[_source_k].function_ = function;
                plan->owners_[_source_k].declaration_index_ = _index;
                plan->owners_[_source_k].transferred_ = false;
            } else {
                size_t _scope_start_k = 0U;
                size_t _scope_end_k = 0U;
                zlang_lifetime_scope_range(program, _index, function->body_start_,
                                           function->body_start_ + function->body_count_,
                                           &_scope_start_k, &_scope_end_k);
                if (!zlang_lifetime_add_owner(plan, _statement_k->name_, _statement_k, function,
                                              _index, _scope_start_k, _scope_end_k, mask)) {
                    return false;
                }
                if (_statement_k->is_element_heap_) {
                    plan->owners_[plan->owner_count_ - 1U].is_element_heap_ = true;
                }
                plan->owners_[plan->owner_count_ - 1U].is_shared_ =
                    _statement_k->is_shared_heap_ || _statement_k->is_element_shared_heap_;
                plan->owners_[plan->owner_count_ - 1U].is_weak_ = _statement_k->is_weak_heap_;
            }
        }
        /* An upgrade envelope owns the strong reference it carries; the release drops `value_`. */
        if (_statement_k->kind_ == zlang_statement_declaration_ &&
            _statement_k->type_name_ != NULL &&
            strncmp(_statement_k->type_name_, "result_type<shared ",
                    sizeof("result_type<shared ") - 1U) == 0) {
            size_t _scope_start_k = 0U;
            size_t _scope_end_k = 0U;
            zlang_lifetime_scope_range(program, _index, function->body_start_,
                                       function->body_start_ + function->body_count_,
                                       &_scope_start_k, &_scope_end_k);
            if (!zlang_lifetime_add_field_owner(plan, _statement_k->name_, "value_", _statement_k,
                                                function, _index, _scope_start_k, _scope_end_k,
                                                mask)) {
                return false;
            }
            plan->owners_[plan->owner_count_ - 1U].is_shared_ = true;
        }
        /* A shared aggregate owns its fields through the generated destructor, which runs when the
           last strong owner drops. A weak handle owns nothing: its fields belong to the pointee.
           Only `unique heap` aggregates release their fields statically here. */
        if (_statement_k->kind_ == zlang_statement_declaration_ && !_statement_k->is_shared_heap_ &&
            !_statement_k->is_weak_heap_) {
            const zlang_ast_statement_t *const _struct_k =
                zlang_lifetime_find_struct(program, _statement_k->type_name_);
            if (_struct_k != NULL) {
                const size_t _field_end_k = _struct_k->body_start_ + _struct_k->body_count_;
                for (size_t _field = _struct_k->body_start_;
                     _field < _field_end_k && _field < program->statement_count_; ++_field) {
                    const zlang_ast_statement_t *const _field_k = &program->statements_[_field];
                    if (_field_k->kind_ != zlang_statement_declaration_ ||
                        _field_k->storage_ != zlang_storage_kind_heap_) {
                        continue;
                    }
                    if (!zlang_lifetime_add_field_owner(
                            plan, _statement_k->name_, _field_k->name_, _statement_k, function,
                            _index, function->body_start_,
                            function->body_start_ + function->body_count_, mask)) {
                        return false;
                    }
                    /* A weak field releases its weak count, not the payload. */
                    plan->owners_[plan->owner_count_ - 1U].is_weak_ = _field_k->is_weak_heap_;
                    plan->owners_[plan->owner_count_ - 1U].is_shared_ = _field_k->is_shared_heap_;
                }
            }
        }
        zlang_lifetime_mark_transfers(program, plan, mask, _statement_k->expression_, 0U);
        zlang_lifetime_mark_transfers(program, plan, mask, _statement_k->update_expression_, 0U);
    }
    return true;
}

static void zlang_lifetime_collect_specializations(const zlang_program_t *program,
                                                   zlang_lifetime_plan_t *plan) {
    for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
        const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_owner];
        const zlang_ast_statement_t *const _declaration_k = _owner_k->declaration_;
        if (_declaration_k == NULL || _owner_k->function_ == NULL ||
            plan->specialization_key_count_ >= ZLANG_LIFETIME_MAX_SPECIALIZATIONS) {
            continue;
        }
        zlang_lifetime_specialization_key_t _key_k;
        memset(&_key_k, 0, sizeof(_key_k));
        _key_k.function_ = _owner_k->function_->name_;
        _key_k.mask_ = _owner_k->mask_;
        _key_k.type_ = _declaration_k->type_name_;
        _key_k.outer_storage_ = (uint8_t)_declaration_k->storage_;
        _key_k.element_storage_ = _declaration_k->is_element_heap_ ? 4U : 1U;
        _key_k.rank_ = _declaration_k->rank_;
        for (size_t _axis = 0U; _axis < ZLANG_ARRAY_MAX_RANK; ++_axis) {
            _key_k.extents_[_axis] = _declaration_k->extents_[_axis];
        }
        _key_k.result_category_ = (uint8_t)_owner_k->function_->result_category_;
        _key_k.line_ = _declaration_k->line_;
        /* Compare the rendered key, not the underlying pointers: the certificate records text,
           and the same function can reach this table through two declarations. */
        char _candidate_k[512];
        if (!zlang_lifetime_specialization_key_text(&_key_k, _candidate_k, sizeof(_candidate_k))) {
            continue;
        }
        bool _seen_k = false;
        for (size_t _index = 0U; _index < plan->specialization_key_count_; ++_index) {
            char _existing_text_k[512];
            if (zlang_lifetime_specialization_key_text(&plan->specialization_keys_[_index],
                                                       _existing_text_k,
                                                       sizeof(_existing_text_k)) &&
                strcmp(_existing_text_k, _candidate_k) == 0) {
                _seen_k = true;
                break;
            }
        }
        if (!_seen_k) {
            plan->specialization_keys_[plan->specialization_key_count_++] = _key_k;
        }
    }
    (void)program;
}

bool zlang_plan_lifetime(const zlang_program_t *program, zlang_lifetime_plan_t *plan,
                         zlang_diagnostics_t *diagnostics) {
    if (program == NULL || plan == NULL) {
        return false;
    }
    zlang_lifetime_plan_init(plan);
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_function_ || _statement_k->is_extern_) {
            continue;
        }
        uint32_t _masks_k[32];
        const size_t _mask_count_k = zlang_lifetime_collect_masks(
            program, _statement_k, _masks_k, sizeof(_masks_k) / sizeof(_masks_k[0]));
        for (size_t _variant = 0U; _variant < _mask_count_k; ++_variant) {
            if (!zlang_lifetime_plan_variant(program, plan, _statement_k, _masks_k[_variant])) {
                return false;
            }
        }
    }
    zlang_ownership_result_t _ownership_k;
    if (!zlang_analyze_ownership(program, plan, &_ownership_k, diagnostics)) {
        return false;
    }
    zlang_lifetime_collect_specializations(program, plan);
    return true;
}

size_t zlang_lifetime_release_count(const zlang_lifetime_plan_t *plan,
                                    const zlang_ast_statement_t *statement, bool is_fallthrough,
                                    uint32_t move_mask) {
    if (plan == NULL || statement == NULL) {
        return 0U;
    }
    size_t _count_k = 0U;
    for (size_t _index = 0U; _index < plan->release_count_; ++_index) {
        const zlang_lifetime_release_t *const _release_k = &plan->releases_[_index];
        if (_release_k->statement_ == statement && _release_k->is_fallthrough_ == is_fallthrough &&
            _release_k->mask_ == move_mask) {
            ++_count_k;
        }
    }
    return _count_k;
}

const char *zlang_lifetime_release_name(const zlang_lifetime_plan_t *plan,
                                        const zlang_ast_statement_t *statement, bool is_fallthrough,
                                        uint32_t move_mask, size_t index) {
    if (plan == NULL || statement == NULL) {
        return NULL;
    }
    size_t _seen_k = 0U;
    for (size_t _release = 0U; _release < plan->release_count_; ++_release) {
        const zlang_lifetime_release_t *const _entry_k = &plan->releases_[_release];
        if (_entry_k->statement_ != statement || _entry_k->is_fallthrough_ != is_fallthrough ||
            _entry_k->mask_ != move_mask) {
            continue;
        }
        if (_seen_k == index && _entry_k->owner_index_ < plan->owner_count_) {
            return plan->owners_[_entry_k->owner_index_].name_;
        }
        ++_seen_k;
    }
    return NULL;
}

const char *zlang_lifetime_release_field_name(const zlang_lifetime_plan_t *plan,
                                              const zlang_ast_statement_t *statement,
                                              bool is_fallthrough, uint32_t move_mask,
                                              size_t index) {
    if (plan == NULL || statement == NULL) {
        return NULL;
    }
    size_t _seen_k = 0U;
    for (size_t _release = 0U; _release < plan->release_count_; ++_release) {
        const zlang_lifetime_release_t *const _entry_k = &plan->releases_[_release];
        if (_entry_k->statement_ != statement || _entry_k->is_fallthrough_ != is_fallthrough ||
            _entry_k->mask_ != move_mask) {
            continue;
        }
        if (_seen_k == index && _entry_k->owner_index_ < plan->owner_count_) {
            return plan->owners_[_entry_k->owner_index_].field_name_;
        }
        ++_seen_k;
    }
    return NULL;
}

bool zlang_lifetime_release_is_element_heap(const zlang_lifetime_plan_t *plan,
                                            const zlang_ast_statement_t *statement,
                                            bool is_fallthrough, uint32_t move_mask, size_t index) {
    if (plan == NULL || statement == NULL) {
        return false;
    }
    size_t _seen_k = 0U;
    for (size_t _release = 0U; _release < plan->release_count_; ++_release) {
        const zlang_lifetime_release_t *const _entry_k = &plan->releases_[_release];
        if (_entry_k->statement_ != statement || _entry_k->is_fallthrough_ != is_fallthrough ||
            _entry_k->mask_ != move_mask) {
            continue;
        }
        if (_seen_k == index && _entry_k->owner_index_ < plan->owner_count_) {
            return plan->owners_[_entry_k->owner_index_].is_element_heap_;
        }
        ++_seen_k;
    }
    return false;
}

/* Releases are addressed by their ordinal among the releases attached to one statement, the same
   way `zlang_lifetime_release_name` resolves them. */
static const zlang_lifetime_owner_t *
zlang_lifetime_release_owner(const zlang_lifetime_plan_t *plan,
                             const zlang_ast_statement_t *statement, bool is_fallthrough,
                             uint32_t move_mask, size_t index) {
    if (plan == NULL || statement == NULL) {
        return NULL;
    }
    size_t _seen_k = 0U;
    for (size_t _release = 0U; _release < plan->release_count_; ++_release) {
        const zlang_lifetime_release_t *const _entry_k = &plan->releases_[_release];
        if (_entry_k->statement_ != statement || _entry_k->is_fallthrough_ != is_fallthrough ||
            _entry_k->mask_ != move_mask) {
            continue;
        }
        if (_seen_k == index && _entry_k->owner_index_ < plan->owner_count_) {
            return &plan->owners_[_entry_k->owner_index_];
        }
        ++_seen_k;
    }
    return NULL;
}

bool zlang_lifetime_release_is_shared(const zlang_lifetime_plan_t *plan,
                                      const zlang_ast_statement_t *statement, bool is_fallthrough,
                                      uint32_t move_mask, size_t index) {
    const zlang_lifetime_owner_t *const _owner_k =
        zlang_lifetime_release_owner(plan, statement, is_fallthrough, move_mask, index);
    return _owner_k != NULL && _owner_k->is_shared_;
}

bool zlang_lifetime_release_is_weak(const zlang_lifetime_plan_t *plan,
                                    const zlang_ast_statement_t *statement, bool is_fallthrough,
                                    uint32_t move_mask, size_t index) {
    const zlang_lifetime_owner_t *const _owner_k =
        zlang_lifetime_release_owner(plan, statement, is_fallthrough, move_mask, index);
    return _owner_k != NULL && _owner_k->is_weak_;
}

bool zlang_lifetime_specialization_key_text(const zlang_lifetime_specialization_key_t *key,
                                            char *output, size_t capacity) {
    if (key == NULL || output == NULL || capacity < 128U) {
        return false;
    }
    const int _written_k =
        snprintf(output, capacity, "%s|%u|%s|%u|%u|%u|%u,%u|%u",
                 key->function_ != NULL ? key->function_ : "", key->mask_,
                 key->type_ != NULL ? key->type_ : "", key->outer_storage_, key->element_storage_,
                 key->rank_, key->extents_[0U], key->extents_[1U], key->result_category_);
    return _written_k >= 0 && (size_t)_written_k < capacity;
}

void zlang_lifetime_dump(const zlang_lifetime_plan_t *plan, FILE *stream) {
    if (plan == NULL || stream == NULL) {
        return;
    }
    (void)fprintf(stream, "# lifetime owners\n");
    for (size_t _index = 0U; _index < plan->owner_count_; ++_index) {
        const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_index];
        (void)fprintf(stream,
                      "owner %zu name=%s field=%s function=%s scope=%zu..%zu mask=%u "
                      "transferred=%d elements=%d\n",
                      _index, _owner_k->name_,
                      _owner_k->field_name_ != NULL ? _owner_k->field_name_ : "(none)",
                      _owner_k->function_ != NULL && _owner_k->function_->name_ != NULL
                          ? _owner_k->function_->name_
                          : "(none)",
                      _owner_k->scope_start_, _owner_k->scope_end_, _owner_k->mask_,
                      (int)_owner_k->transferred_, (int)_owner_k->is_element_heap_);
    }
    (void)fprintf(stream, "# lifetime releases\n");
    for (size_t _index = 0U; _index < plan->release_count_; ++_index) {
        const zlang_lifetime_release_t *const _release_k = &plan->releases_[_index];
        (void)fprintf(stream,
                      "release %zu owner=%zu line=%u fallthrough=%d mask=%u block=%u value=%u\n",
                      _index, _release_k->owner_index_,
                      _release_k->statement_ != NULL ? _release_k->statement_->line_ : 0U,
                      (int)_release_k->is_fallthrough_, _release_k->mask_, _release_k->block_id_,
                      _release_k->value_id_);
    }
}

void zlang_lifetime_dump_json(const zlang_lifetime_plan_t *plan, FILE *stream) {
    if (plan == NULL || stream == NULL) {
        return;
    }
    (void)fprintf(stream, "{\n  \"owners\": [\n");
    for (size_t _index = 0U; _index < plan->owner_count_; ++_index) {
        const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_index];
        (void)fprintf(stream,
                      "    {\"id\": %u, \"name\": \"%s\", \"field\": \"%s\", \"function\": \"%s\", "
                      "\"scope\": [%zu, %zu], \"mask\": %u, \"transferred\": %d, "
                      "\"element_heap\": %d, \"domain\": %d, \"native\": %d}%s\n",
                      _owner_k->id_, _owner_k->name_,
                      _owner_k->field_name_ != NULL ? _owner_k->field_name_ : "",
                      _owner_k->function_ != NULL && _owner_k->function_->name_ != NULL
                          ? _owner_k->function_->name_
                          : "",
                      _owner_k->scope_start_, _owner_k->scope_end_, _owner_k->mask_,
                      (int)_owner_k->transferred_, (int)_owner_k->is_element_heap_,
                      (int)_owner_k->domain_, (int)_owner_k->native_transferred_,
                      _index + 1U < plan->owner_count_ ? "," : "");
    }
    (void)fprintf(stream, "  ], \"releases\": [\n");
    for (size_t _index = 0U; _index < plan->release_count_; ++_index) {
        const zlang_lifetime_release_t *const _release_k = &plan->releases_[_index];
        (void)fprintf(stream,
                      "    {\"owner\": %zu, \"line\": %u, \"fallthrough\": %d, \"mask\": %u, "
                      "\"block\": %u, \"value\": %u}%s\n",
                      _release_k->owner_index_,
                      _release_k->statement_ != NULL ? _release_k->statement_->line_ : 0U,
                      (int)_release_k->is_fallthrough_, _release_k->mask_, _release_k->block_id_,
                      _release_k->value_id_, _index + 1U < plan->release_count_ ? "," : "");
    }
    (void)fprintf(stream, "  ], \"summaries\": [\n");
    for (size_t _index = 0U; _index < plan->summary_count_; ++_index) {
        const zlang_lifetime_summary_t *const _summary_k = &plan->summaries_[_index];
        (void)fprintf(stream,
                      "    {\"function\": \"%s\", \"mask\": %u, \"consumed\": %u, "
                      "\"returned\": %u, \"borrowed\": %u, \"native_escape\": %d, "
                      "\"valid\": %d}%s\n",
                      _summary_k->function_ != NULL && _summary_k->function_->name_ != NULL
                          ? _summary_k->function_->name_
                          : "",
                      _summary_k->mask_, _summary_k->consumed_, _summary_k->returned_,
                      _summary_k->borrowed_, (int)_summary_k->escapes_native_,
                      (int)_summary_k->valid_, _index + 1U < plan->summary_count_ ? "," : "");
    }
    (void)fprintf(stream, "  ], \"specializations\": [\n");
    for (size_t _index = 0U; _index < plan->specialization_key_count_; ++_index) {
        const zlang_lifetime_specialization_key_t *const _key_k =
            &plan->specialization_keys_[_index];
        char _key_text_k[512];
        const bool _key_ok_k =
            zlang_lifetime_specialization_key_text(_key_k, _key_text_k, sizeof(_key_text_k));
        (void)fprintf(stream,
                      "    {\"function\": \"%s\", \"mask\": %u, \"type\": \"%s\", "
                      "\"outer\": %u, \"element\": %u, \"rank\": %u, \"category\": %u, "
                      "\"line\": %u, \"key\": \"%s\"}%s\n",
                      _key_k->function_ != NULL ? _key_k->function_ : "", _key_k->mask_,
                      _key_k->type_ != NULL ? _key_k->type_ : "", _key_k->outer_storage_,
                      _key_k->element_storage_, _key_k->rank_, _key_k->result_category_,
                      _key_k->line_, _key_ok_k ? _key_text_k : "",
                      _index + 1U < plan->specialization_key_count_ ? "," : "");
    }
    (void)fprintf(stream,
                  "  ], \"cfg\": {\"nodes\": %zu, \"edges\": %zu, "
                  "\"postdominators\": %zu, \"exits\": %zu}\n}\n",
                  plan->cfg_node_count_, plan->cfg_edge_count_, plan->postdominator_count_,
                  plan->exit_count_);
}
