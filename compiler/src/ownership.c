#include "zlang/compiler/ownership.h"

#include "zlang/compiler/cfg.h"
#include "zlang/compiler/lifetime.h"

#include <string.h>

#define ZLANG_OWNERSHIP_WORDS 8U

typedef struct zlang_ownership_state_t {
    uint64_t live_[ZLANG_OWNERSHIP_WORDS];
    uint64_t moved_[ZLANG_OWNERSHIP_WORDS];
    uint64_t released_[ZLANG_OWNERSHIP_WORDS];
} zlang_ownership_state_t;

static void zlang_ownership_state_merge(zlang_ownership_state_t *target,
                                        const zlang_ownership_state_t *source) {
    for (size_t _word = 0U; _word < ZLANG_OWNERSHIP_WORDS; ++_word) {
        target->live_[_word] |= source->live_[_word];
        target->moved_[_word] |= source->moved_[_word];
        target->released_[_word] |= source->released_[_word];
    }
}

static bool zlang_ownership_state_equal(const zlang_ownership_state_t *left,
                                        const zlang_ownership_state_t *right) {
    for (size_t _word = 0U; _word < ZLANG_OWNERSHIP_WORDS; ++_word) {
        if (left->live_[_word] != right->live_[_word] ||
            left->moved_[_word] != right->moved_[_word] ||
            left->released_[_word] != right->released_[_word]) {
            return false;
        }
    }
    return true;
}

static void zlang_ownership_set(uint64_t *bits, size_t owner) {
    if (owner / 64U < ZLANG_OWNERSHIP_WORDS) {
        bits[owner / 64U] |= (uint64_t)1U << (owner % 64U);
    }
}

static void zlang_ownership_clear(uint64_t *bits, size_t owner) {
    if (owner / 64U < ZLANG_OWNERSHIP_WORDS) {
        bits[owner / 64U] &= ~((uint64_t)1U << (owner % 64U));
    }
}

static bool zlang_ownership_has(const uint64_t *bits, size_t owner) {
    return owner / 64U < ZLANG_OWNERSHIP_WORDS &&
           (bits[owner / 64U] & ((uint64_t)1U << (owner % 64U))) != 0U;
}

static uint32_t zlang_ownership_mask_bit(size_t index) {
    return index < 32U ? (uint32_t)1U << (uint32_t)index : 0U;
}
static uint32_t zlang_ownership_call_mask(const zlang_ast_expression_t *expression) {
    uint32_t _mask_k = 0U;
    for (size_t _argument = 0U;
         _argument < expression->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
         ++_argument) {
        if (expression->argument_is_move_[_argument]) {
            _mask_k |= zlang_ownership_mask_bit(_argument);
        }
    }
    return _mask_k;
}

static const char *zlang_ownership_identifier(const zlang_program_t *program, size_t index) {
    if (index == ZLANG_NO_EXPRESSION || index >= program->expression_count_ ||
        program->expressions_[index].kind_ != zlang_expression_identifier_) {
        return NULL;
    }
    return program->expressions_[index].name_;
}

static size_t zlang_ownership_find_owner(const zlang_lifetime_plan_t *plan,
                                         const zlang_ast_statement_t *function, uint32_t mask,
                                         const char *name, const char *field_name) {
    if (name == NULL) {
        return plan->owner_count_;
    }
    for (size_t _index = 0U; _index < plan->owner_count_; ++_index) {
        const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_index];
        if (_owner_k->function_ != function || _owner_k->mask_ != mask ||
            strcmp(_owner_k->name_, name) != 0) {
            continue;
        }
        if ((field_name == NULL && _owner_k->field_name_ == NULL) ||
            (field_name != NULL && _owner_k->field_name_ != NULL &&
             strcmp(_owner_k->field_name_, field_name) == 0)) {
            return _index;
        }
    }
    return plan->owner_count_;
}

static const zlang_ast_statement_t *zlang_ownership_find_function(const zlang_program_t *program,
                                                                  const char *name) {
    if (name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_function_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static size_t zlang_ownership_next_after(const zlang_program_t *program, size_t parent,
                                         size_t end) {
    const zlang_ast_statement_t *const _statement_k = &program->statements_[parent];
    size_t _next_k = parent + 1U;
    if (_statement_k->body_start_ != ZLANG_NO_STATEMENT && _statement_k->body_count_ > 0U &&
        _statement_k->body_start_ >= _next_k) {
        _next_k = _statement_k->body_start_ + _statement_k->body_count_;
    }
    if (_statement_k->else_start_ != ZLANG_NO_STATEMENT && _statement_k->else_count_ > 0U &&
        _statement_k->else_start_ >= _next_k) {
        _next_k = _statement_k->else_start_ + _statement_k->else_count_;
    }
    return _next_k < end ? _next_k : end;
}

static bool zlang_ownership_is_loop(const zlang_ast_statement_t *statement) {
    return statement->kind_ == zlang_statement_while_ ||
           statement->kind_ == zlang_statement_do_while_ ||
           statement->kind_ == zlang_statement_for_ ||
           statement->kind_ == zlang_statement_foreach_ ||
           statement->kind_ == zlang_statement_repeat_;
}

static size_t zlang_ownership_successors(const zlang_program_t *program, size_t index, size_t end,
                                         size_t *successors, size_t capacity) {
    const zlang_ast_statement_t *const _statement_k = &program->statements_[index];
    if (_statement_k->kind_ == zlang_statement_return_ ||
        _statement_k->kind_ == zlang_statement_jump_ ||
        _statement_k->kind_ == zlang_statement_break_ ||
        _statement_k->kind_ == zlang_statement_continue_) {
        successors[0] = end;
        return 1U;
    }
    if (_statement_k->body_start_ != ZLANG_NO_STATEMENT && _statement_k->body_count_ > 0U &&
        _statement_k->body_start_ > index && _statement_k->body_start_ < end) {
        successors[0] = _statement_k->body_start_;
        if (_statement_k->else_start_ != ZLANG_NO_STATEMENT && _statement_k->else_count_ > 0U &&
            _statement_k->else_start_ < end) {
            successors[1] = _statement_k->else_start_;
        } else {
            const size_t _body_end_k = _statement_k->body_start_ + _statement_k->body_count_;
            successors[1] = _body_end_k < end ? _body_end_k : end;
        }
        return 2U;
    }
    size_t _parent_k = ZLANG_NO_STATEMENT;
    bool _in_else_k = false;
    for (size_t _candidate = 0U; _candidate < index && _candidate < program->statement_count_;
         ++_candidate) {
        const zlang_ast_statement_t *const _candidate_k = &program->statements_[_candidate];
        const size_t _body_end_k = _candidate_k->body_start_ + _candidate_k->body_count_;
        const size_t _else_end_k = _candidate_k->else_start_ + _candidate_k->else_count_;
        const bool _in_body_k =
            _candidate_k->body_start_ != ZLANG_NO_STATEMENT && _candidate_k->body_count_ > 0U &&
            index >= _candidate_k->body_start_ && index < _body_end_k && _body_end_k <= end;
        const bool _candidate_in_else_k =
            _candidate_k->else_start_ != ZLANG_NO_STATEMENT && _candidate_k->else_count_ > 0U &&
            index >= _candidate_k->else_start_ && index < _else_end_k && _else_end_k <= end;
        if (_in_body_k || _candidate_in_else_k) {
            _parent_k = _candidate;
            _in_else_k = _candidate_in_else_k;
        }
    }
    if (_parent_k != ZLANG_NO_STATEMENT) {
        const zlang_ast_statement_t *const _parent_statement_k = &program->statements_[_parent_k];
        const size_t _body_end_k =
            _parent_statement_k->body_start_ + _parent_statement_k->body_count_;
        const size_t _else_end_k =
            _parent_statement_k->else_start_ + _parent_statement_k->else_count_;
        if (!_in_else_k && _parent_statement_k->else_start_ != ZLANG_NO_STATEMENT &&
            _parent_statement_k->else_count_ > 0U && _body_end_k == index + 1U) {
            successors[0] = _parent_statement_k->else_start_;
            return 1U;
        }
        if ((!_in_else_k && _body_end_k == index + 1U) ||
            (_in_else_k && _else_end_k == index + 1U)) {
            size_t _count_k = 0U;
            if (!_in_else_k && zlang_ownership_is_loop(_parent_statement_k) && capacity > 1U) {
                successors[_count_k++] = _parent_k;
            }
            successors[_count_k++] = zlang_ownership_next_after(program, _parent_k, end) < end
                                         ? zlang_ownership_next_after(program, _parent_k, end)
                                         : end;
            return _count_k;
        }
    }
    successors[0] = index + 1U < end ? index + 1U : end;
    return 1U;
}

static bool zlang_ownership_has_release(const zlang_lifetime_plan_t *plan,
                                        const zlang_ast_statement_t *statement, uint32_t mask,
                                        size_t owner) {
    for (size_t _index = 0U; _index < plan->release_count_; ++_index) {
        const zlang_lifetime_release_t *const _release_k = &plan->releases_[_index];
        if (_release_k->statement_ == statement && _release_k->mask_ == mask &&
            _release_k->owner_index_ == owner) {
            return true;
        }
    }
    return false;
}

static size_t zlang_ownership_statement_index(const zlang_program_t *program,
                                              const zlang_ast_statement_t *statement) {
    if (statement == NULL || statement < program->statements_) {
        return program->statement_count_;
    }
    const size_t _index_k = (size_t)(statement - program->statements_);
    return _index_k < program->statement_count_ ? _index_k : program->statement_count_;
}

// NOLINTNEXTLINE(misc-no-recursion)
static void zlang_ownership_expression_transfer(const zlang_program_t *program,
                                                zlang_lifetime_plan_t *plan,
                                                const zlang_ast_statement_t *function,
                                                uint32_t mask, const zlang_ast_statement_t *owner,
                                                size_t expression, zlang_ownership_state_t *state,
                                                zlang_diagnostics_t *diagnostics, bool *valid) {
    if (expression >= program->expression_count_) {
        return;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[expression];
    const char *const _source_k = zlang_ownership_identifier(program, _expression_k->right_);
    const bool _move_k = _expression_k->is_move_assignment_;
    if (_move_k && (_expression_k->kind_ == zlang_expression_assignment_ ||
                    _expression_k->kind_ == zlang_expression_index_assignment_ ||
                    _expression_k->kind_ == zlang_expression_field_assignment_)) {
        const size_t _owner_k = zlang_ownership_find_owner(plan, function, mask, _source_k, NULL);
        if (_owner_k < plan->owner_count_) {
            zlang_ownership_set(state->moved_, _owner_k);
        }
    }
    if (_expression_k->kind_ == zlang_expression_call_ ||
        _expression_k->kind_ == zlang_expression_spawn_) {
        const zlang_ast_statement_t *const _callee_k =
            zlang_ownership_find_function(program, _expression_k->name_);
        const uint32_t _callee_mask_k = zlang_ownership_call_mask(_expression_k);
        const zlang_lifetime_summary_t *_summary_k = NULL;
        if (_callee_k != NULL) {
            for (size_t _summary = 0U; _summary < plan->summary_count_; ++_summary) {
                if (plan->summaries_[_summary].function_ == _callee_k &&
                    plan->summaries_[_summary].mask_ == _callee_mask_k) {
                    _summary_k = &plan->summaries_[_summary];
                    break;
                }
            }
        }
        for (size_t _argument = 0U;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            if (!_expression_k->argument_is_move_[_argument]) {
                continue;
            }
            const char *const _name_k =
                zlang_ownership_identifier(program, _expression_k->argument_indices_[_argument]);
            const size_t _owner_k = zlang_ownership_find_owner(plan, function, mask, _name_k, NULL);
            if (_owner_k < plan->owner_count_) {
                zlang_ownership_set(state->moved_, _owner_k);
                if (_callee_k != NULL && _callee_k->is_extern_) {
                    zlang_ownership_clear(state->live_, _owner_k);
                    plan->owners_[_owner_k].native_transferred_ = true;
                }
            }
            if (_callee_k != NULL && _callee_k->is_extern_) {
                /* Native move transfers ownership; the native release callback owns cleanup. */
            } else if (_callee_k != NULL &&
                       (_summary_k == NULL ||
                        (_summary_k->consumed_ & zlang_ownership_mask_bit(_argument)) == 0U)) {
                (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_OWNERSHIP_ESCAPE,
                                            _expression_k->line_, _expression_k->column_,
                                            "callee has no ownership summary for this move");
                *valid = false;
            }
        }
    }
    zlang_ownership_expression_transfer(program, plan, function, mask, owner, _expression_k->left_,
                                        state, diagnostics, valid);
    zlang_ownership_expression_transfer(program, plan, function, mask, owner, _expression_k->right_,
                                        state, diagnostics, valid);
}

static zlang_lifetime_summary_t *zlang_ownership_find_summary(zlang_lifetime_plan_t *plan,
                                                              const zlang_ast_statement_t *function,
                                                              uint32_t mask) {
    for (size_t _index = 0U; _index < plan->summary_count_; ++_index) {
        if (plan->summaries_[_index].function_ == function &&
            plan->summaries_[_index].mask_ == mask) {
            return &plan->summaries_[_index];
        }
    }
    return NULL;
}

static void zlang_ownership_check_recursion(const zlang_program_t *program,
                                            zlang_diagnostics_t *diagnostics) {
    for (size_t _function = 0U; _function < program->statement_count_; ++_function) {
        const zlang_ast_statement_t *const _function_k = &program->statements_[_function];
        if (_function_k->kind_ != zlang_statement_function_ || _function_k->is_extern_ ||
            _function_k->is_recursive_ || _function_k->name_ == NULL) {
            continue;
        }
        const size_t _end_k = _function_k->body_start_ + _function_k->body_count_;
        for (size_t _index = _function_k->body_start_;
             _index < _end_k && _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
            if (_statement_k->expression_ >= program->expression_count_) {
                continue;
            }
            const zlang_ast_expression_t *const _expression_k =
                &program->expressions_[_statement_k->expression_];
            if (_expression_k->kind_ == zlang_expression_call_ && _expression_k->name_ != NULL &&
                strcmp(_expression_k->name_, _function_k->name_) == 0) {
                (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_RECURSIVE_REQUIRED,
                                            _statement_k->line_, _statement_k->column_,
                                            "recursion requires the recursive annotation");
                return;
            }
        }
    }
}

static bool zlang_ownership_build_summary(const zlang_program_t *program,
                                          zlang_lifetime_plan_t *plan,
                                          const zlang_ast_statement_t *function, uint32_t mask) {
    (void)program;
    if (plan->summary_count_ >= ZLANG_OWNERSHIP_MAX_BASIC_BLOCKS) {
        return false;
    }
    zlang_lifetime_summary_t *const _summary_k = &plan->summaries_[plan->summary_count_++];
    memset(_summary_k, 0, sizeof(*_summary_k));
    _summary_k->function_ = function;
    _summary_k->mask_ = mask;
    _summary_k->consumed_ = mask;
    const size_t _parameter_end_k = function->parameter_start_ + function->parameter_count_;
    for (size_t _parameter = function->parameter_start_;
         _parameter < _parameter_end_k && _parameter < program->parameter_count_; ++_parameter) {
        if (program->parameters_[_parameter].is_reference_) {
            _summary_k->borrowed_ |=
                zlang_ownership_mask_bit(_parameter - function->parameter_start_);
        }
    }
    _summary_k->valid_ = true;
    const size_t _end_k = function->body_start_ + function->body_count_;
    for (size_t _index = function->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        const char *const _callee_k = _statement_k->expression_ < program->expression_count_
                                          ? program->expressions_[_statement_k->expression_].name_
                                          : NULL;
        const zlang_ast_statement_t *const _target_k =
            zlang_ownership_find_function(program, _callee_k);
        if (_target_k != NULL && _target_k->is_extern_) {
            _summary_k->escapes_native_ = true;
        }
    }
    for (size_t _index = function->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_return_ && _statement_k->is_move_expression_) {
            const char *const _name_k =
                zlang_ownership_identifier(program, _statement_k->expression_);
            const size_t _return_parameter_end_k =
                function->parameter_start_ + function->parameter_count_;
            for (size_t _parameter = function->parameter_start_;
                 _parameter < _return_parameter_end_k && _parameter < program->parameter_count_;
                 ++_parameter) {
                if (_name_k != NULL &&
                    strcmp(_name_k, program->parameters_[_parameter].name_) == 0) {
                    _summary_k->returned_ |=
                        zlang_ownership_mask_bit(_parameter - function->parameter_start_);
                }
            }
        }
    }
    return true;
}

static bool zlang_ownership_ends_with_return(const zlang_ast_statement_t *function,
                                             const zlang_program_t *program, size_t end) {
    return function->body_count_ > 0U && end > 0U && end <= program->statement_count_ &&
           program->statements_[end - 1U].kind_ == zlang_statement_return_;
}

// NOLINTNEXTLINE(misc-no-recursion)
static void zlang_ownership_apply_call_summary(const zlang_program_t *program,
                                               zlang_lifetime_plan_t *plan,
                                               zlang_lifetime_summary_t *caller,
                                               const zlang_ast_statement_t *function,
                                               size_t expression, size_t depth, bool *changed) {
    if (depth > 16U || expression >= program->expression_count_) {
        return;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[expression];
    if (_expression_k->kind_ == zlang_expression_call_ && _expression_k->name_ != NULL) {
        const zlang_ast_statement_t *const _callee_k =
            zlang_ownership_find_function(program, _expression_k->name_);
        if (_callee_k != NULL) {
            const uint32_t _callee_mask_k = zlang_ownership_call_mask(_expression_k);
            const zlang_lifetime_summary_t *const _found_summary_k =
                zlang_ownership_find_summary(plan, _callee_k, _callee_mask_k);
            if (_found_summary_k != NULL) {
                const zlang_lifetime_summary_t _callee_summary_k = *_found_summary_k;
                if (_callee_summary_k.escapes_native_ && !caller->escapes_native_) {
                    caller->escapes_native_ = true;
                    *changed = true;
                }
                for (size_t _argument = 0U; _argument < _expression_k->argument_count_ &&
                                            _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
                     ++_argument) {
                    const char *const _actual_k = zlang_ownership_identifier(
                        program, _expression_k->argument_indices_[_argument]);
                    if (_actual_k == NULL) {
                        continue;
                    }
                    size_t _caller_parameter_k = program->parameter_count_;
                    const size_t _parameter_end_k =
                        function->parameter_start_ + function->parameter_count_;
                    for (size_t _parameter = function->parameter_start_;
                         _parameter < _parameter_end_k && _parameter < program->parameter_count_;
                         ++_parameter) {
                        if (strcmp(program->parameters_[_parameter].name_, _actual_k) == 0) {
                            _caller_parameter_k = _parameter;
                            break;
                        }
                    }
                    if (_caller_parameter_k >= program->parameter_count_) {
                        continue;
                    }
                    const uint32_t _bit_k = zlang_ownership_mask_bit(_argument);
                    const uint32_t _caller_bit_k =
                        zlang_ownership_mask_bit(_caller_parameter_k - function->parameter_start_);
                    if ((_callee_summary_k.returned_ & _bit_k) != 0U &&
                        (caller->returned_ & _caller_bit_k) == 0U) {
                        caller->returned_ |= _caller_bit_k;
                        *changed = true;
                    }
                    if ((_callee_summary_k.borrowed_ & _bit_k) != 0U &&
                        (caller->borrowed_ & _caller_bit_k) == 0U) {
                        caller->borrowed_ |= _caller_bit_k;
                        *changed = true;
                    }
                }
            }
        }
    }
    zlang_ownership_apply_call_summary(program, plan, caller, function, _expression_k->left_,
                                       depth + 1U, changed);
    zlang_ownership_apply_call_summary(program, plan, caller, function, _expression_k->right_,
                                       depth + 1U, changed);
    for (size_t _argument = 0U;
         _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
         ++_argument) {
        zlang_ownership_apply_call_summary(program, plan, caller, function,
                                           _expression_k->argument_indices_[_argument], depth + 1U,
                                           changed);
    }
}

static void zlang_ownership_propagate_summaries(const zlang_program_t *program,
                                                zlang_lifetime_plan_t *plan) {
    bool _changed_k = true;
    while (_changed_k) {
        _changed_k = false;
        for (size_t _summary = 0U; _summary < plan->summary_count_; ++_summary) {
            zlang_lifetime_summary_t *const _caller_k = &plan->summaries_[_summary];
            const zlang_ast_statement_t *const _function_k = _caller_k->function_;
            if (_function_k == NULL) {
                continue;
            }
            const size_t _end_k = _function_k->body_start_ + _function_k->body_count_;
            for (size_t _index = _function_k->body_start_;
                 _index < _end_k && _index < program->statement_count_; ++_index) {
                const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
                zlang_ownership_apply_call_summary(program, plan, _caller_k, _function_k,
                                                   _statement_k->expression_, 0U, &_changed_k);
                zlang_ownership_apply_call_summary(program, plan, _caller_k, _function_k,
                                                   _statement_k->update_expression_, 0U,
                                                   &_changed_k);
                for (size_t _initializer = 0U; _initializer < _statement_k->initializer_count_;
                     ++_initializer) {
                    zlang_ownership_apply_call_summary(
                        program, plan, _caller_k, _function_k,
                        _statement_k->initializer_start_ + _initializer, 0U, &_changed_k);
                }
            }
        }
    }
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_ownership_expression_has_identifier(const zlang_program_t *program,
                                                      size_t expression, const char *name,
                                                      size_t depth) {
    if (expression >= program->expression_count_ || depth > 16U || name == NULL) {
        return false;
    }
    const zlang_ast_expression_t *const _expression_k = &program->expressions_[expression];
    if (_expression_k->kind_ == zlang_expression_identifier_ && _expression_k->name_ != NULL &&
        strcmp(_expression_k->name_, name) == 0) {
        return true;
    }
    /* `value.field` and `value.method()` reference the receiver through `base_name_`. */
    if (_expression_k->base_name_ != NULL && strcmp(_expression_k->base_name_, name) == 0) {
        return true;
    }
    if (zlang_ownership_expression_has_identifier(program, _expression_k->left_, name,
                                                  depth + 1U) ||
        zlang_ownership_expression_has_identifier(program, _expression_k->right_, name,
                                                  depth + 1U)) {
        return true;
    }
    for (size_t _argument = 0U;
         _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
         ++_argument) {
        if (zlang_ownership_expression_has_identifier(
                program, _expression_k->argument_indices_[_argument], name, depth + 1U)) {
            return true;
        }
    }
    return false;
}

/* A weak handle observes its strong owner, so the owner must not be released before the weak handle
   is used: `upgrade` after an early release would fail for a handle the program still observes. */
/* An early release is only provable when the owner cannot be observed after it. A call in the same
 scope may hand the handle to a callee that upgrades a weak reference or stores it, so a function
 that calls anything keeps its releases at the exits. */
static bool zlang_ownership_function_calls_anything(const zlang_program_t *program,
                                                    const zlang_ast_statement_t *function) {
    const size_t _end_k = function->body_start_ + function->body_count_;
    for (size_t _index = function->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->expression_ >= program->expression_count_) {
            continue;
        }
        const zlang_ast_expression_t *const _expression_k =
            &program->expressions_[_statement_k->expression_];
        if (_expression_k->kind_ == zlang_expression_call_ ||
            _expression_k->kind_ == zlang_expression_method_call_ ||
            _expression_k->kind_ == zlang_expression_spawn_ ||
            _expression_k->kind_ == zlang_expression_post_) {
            return true;
        }
    }
    return false;
}

static bool zlang_ownership_owner_observed_by_weak(const zlang_program_t *program,
                                                   const zlang_ast_statement_t *function,
                                                   const char *name) {
    if (function == NULL || name == NULL) {
        return false;
    }
    const size_t _end_k = function->body_start_ + function->body_count_;
    for (size_t _index = function->body_start_;
         _index < _end_k && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->expression_ >= program->expression_count_) {
            continue;
        }
        const zlang_ast_expression_t *const _source_k =
            &program->expressions_[_statement_k->expression_];
        if (_statement_k->is_weak_heap_) {
            if ((_source_k->kind_ == zlang_expression_identifier_ && _source_k->name_ != NULL &&
                 strcmp(_source_k->name_, name) == 0) ||
                (_source_k->base_name_ != NULL && strcmp(_source_k->base_name_, name) == 0)) {
                return true;
            }
            continue;
        }
        /* `holder.field = owner` stores a reference that a later `upgrade` observes. */
        if (_source_k->kind_ == zlang_expression_field_assignment_ &&
            _source_k->right_ < program->expression_count_) {
            const zlang_ast_expression_t *const _value_k =
                &program->expressions_[_source_k->right_];
            if (_value_k->kind_ == zlang_expression_identifier_ && _value_k->name_ != NULL &&
                strcmp(_value_k->name_, name) == 0) {
                return true;
            }
        }
    }
    return false;
}

static bool zlang_ownership_owner_used_from(const zlang_program_t *program, const char *name,
                                            size_t start, size_t end) {
    if (name == NULL) {
        return false;
    }
    for (size_t _index = start; _index < end && _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (zlang_ownership_expression_has_identifier(program, _statement_k->expression_, name,
                                                      0U) ||
            zlang_ownership_expression_has_identifier(program, _statement_k->update_expression_,
                                                      name, 0U)) {
            return true;
        }
        for (size_t _initializer = 0U; _initializer < _statement_k->initializer_count_;
             ++_initializer) {
            if (zlang_ownership_expression_has_identifier(
                    program, _statement_k->initializer_start_ + _initializer, name, 0U)) {
                return true;
            }
        }
    }
    return false;
}

static bool zlang_ownership_analyze_variant(const zlang_program_t *program,
                                            zlang_lifetime_plan_t *plan,
                                            zlang_ownership_result_t *result,
                                            const zlang_ast_statement_t *function, uint32_t mask,
                                            zlang_diagnostics_t *diagnostics) {
    zlang_ownership_state_t _entry_k;
    memset(&_entry_k, 0, sizeof(_entry_k));
    const size_t _end_k = function->body_start_ + function->body_count_;
    const size_t _parameter_end_k = function->parameter_start_ + function->parameter_count_;
    for (size_t _parameter = function->parameter_start_;
         _parameter < _parameter_end_k && _parameter < program->parameter_count_; ++_parameter) {
        if ((mask & zlang_ownership_mask_bit(_parameter - function->parameter_start_)) == 0U) {
            continue;
        }
        const size_t _owner_k = zlang_ownership_find_owner(
            plan, function, mask, program->parameters_[_parameter].name_, NULL);
        if (_owner_k < plan->owner_count_) {
            zlang_ownership_set(_entry_k.live_, _owner_k);
            plan->owners_[_owner_k].is_parameter_ = true;
            /* The declaration already said which reference the callee owns, so the release uses
               the matching runtime function. */
            const zlang_ownership_kind_t _kind_k = program->parameters_[_parameter].ownership_;
            plan->owners_[_owner_k].is_shared_ = _kind_k == zlang_ownership_shared_;
            plan->owners_[_owner_k].is_weak_ = _kind_k == zlang_ownership_weak_;
        }
    }
    const size_t _nodes_k = _end_k - function->body_start_ + 1U;
    if (_nodes_k > ZLANG_OWNERSHIP_MAX_NODES) {
        (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_SPECIALIZATION_LIMIT,
                                    function->line_, function->column_,
                                    "function body exceeds ownership CFG capacity");
        return false;
    }
    zlang_ownership_state_t _in_k[ZLANG_OWNERSHIP_MAX_NODES];
    zlang_ownership_state_t _out_k[ZLANG_OWNERSHIP_MAX_NODES];
    bool _reachable_k[ZLANG_OWNERSHIP_MAX_NODES];
    memset(_in_k, 0, sizeof(_in_k));
    memset(_out_k, 0, sizeof(_out_k));
    memset(_reachable_k, 0, sizeof(_reachable_k));
    if (function->body_count_ > 0U) {
        _reachable_k[0] = true;
        _in_k[0] = _entry_k;
    }
    size_t _iterations_k = 0U;
    bool _changed_k = true;
    while (_changed_k && ++_iterations_k <= _nodes_k + 1U) {
        _changed_k = false;
        for (size_t _node = 0U; _node < _nodes_k; ++_node) {
            if (!_reachable_k[_node]) {
                continue;
            }
            zlang_ownership_state_t _next_k = _in_k[_node];
            const size_t _index_k = function->body_start_ + _node;
            if (_node + 1U < _nodes_k) {
                const zlang_ast_statement_t *const _statement_k = &program->statements_[_index_k];
                if ((_statement_k->kind_ == zlang_statement_declaration_ ||
                     _statement_k->kind_ == zlang_statement_array_declaration_) &&
                    (_statement_k->storage_ == zlang_storage_kind_heap_ ||
                     _statement_k->is_element_heap_)) {
                    const size_t _owner_k =
                        zlang_ownership_find_owner(plan, function, mask, _statement_k->name_, NULL);
                    if (_owner_k < plan->owner_count_) {
                        zlang_ownership_set(_next_k.live_, _owner_k);
                        zlang_ownership_clear(_next_k.moved_, _owner_k);
                        zlang_ownership_clear(_next_k.released_, _owner_k);
                    }
                }
                if (_statement_k->kind_ == zlang_statement_declaration_) {
                    for (size_t _field_owner = 0U; _field_owner < plan->owner_count_;
                         ++_field_owner) {
                        const zlang_lifetime_owner_t *const _field_k = &plan->owners_[_field_owner];
                        if (_field_k->function_ == function && _field_k->mask_ == mask &&
                            _field_k->field_name_ != NULL &&
                            _field_k->declaration_ == _statement_k) {
                            zlang_ownership_set(_next_k.live_, _field_owner);
                            zlang_ownership_clear(_next_k.moved_, _field_owner);
                            zlang_ownership_clear(_next_k.released_, _field_owner);
                        }
                    }
                }
                zlang_ownership_expression_transfer(program, plan, function, mask, _statement_k,
                                                    _statement_k->expression_, &_next_k,
                                                    diagnostics, &result->valid_);
                zlang_ownership_expression_transfer(program, plan, function, mask, _statement_k,
                                                    _statement_k->update_expression_, &_next_k,
                                                    diagnostics, &result->valid_);
                for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
                    if (plan->owners_[_owner].function_ != function ||
                        plan->owners_[_owner].mask_ != mask ||
                        !zlang_ownership_has_release(plan, _statement_k, mask, _owner)) {
                        continue;
                    }
                    if (zlang_ownership_has(_next_k.released_, _owner)) {
                        (void)zlang_diagnostics_add(diagnostics,
                                                    ZLANG_DIAGNOSTIC_OWNERSHIP_DOUBLE_RELEASE,
                                                    _statement_k->line_, _statement_k->column_,
                                                    "heap owner would be released twice");
                        result->valid_ = false;
                    } else {
                        zlang_ownership_set(_next_k.released_, _owner);
                        zlang_ownership_clear(_next_k.live_, _owner);
                    }
                }
                if (_statement_k->kind_ == zlang_statement_return_ &&
                    _statement_k->is_move_expression_) {
                    const char *const _moved_name_k =
                        zlang_ownership_identifier(program, _statement_k->expression_);
                    const size_t _moved_owner_k =
                        zlang_ownership_find_owner(plan, function, mask, _moved_name_k, NULL);
                    if (_moved_owner_k < plan->owner_count_) {
                        zlang_ownership_clear(_next_k.live_, _moved_owner_k);
                        zlang_ownership_set(_next_k.moved_, _moved_owner_k);
                    }
                }
                if (!zlang_ownership_state_equal(&_next_k, &_out_k[_node])) {
                    _out_k[_node] = _next_k;
                    _changed_k = true;
                }
                const size_t _abs_k = function->body_start_ + _node;
                size_t _successors_k[2] = {0U, 0U};
                const size_t _successor_count_k =
                    zlang_ownership_successors(program, _abs_k, _end_k, _successors_k,
                                               sizeof(_successors_k) / sizeof(_successors_k[0]));
                for (size_t _edge = 0U; _edge < _successor_count_k; ++_edge) {
                    const size_t _successor_k = _successors_k[_edge] >= function->body_start_ &&
                                                        _successors_k[_edge] <= _end_k
                                                    ? _successors_k[_edge] - function->body_start_
                                                    : _nodes_k - 1U;
                    if (_successor_k >= _nodes_k) {
                        continue;
                    }
                    zlang_ownership_state_t _merged_k = _in_k[_successor_k];
                    zlang_ownership_state_merge(&_merged_k, &_out_k[_node]);
                    _reachable_k[_successor_k] = true;
                    if (!zlang_ownership_state_equal(&_merged_k, &_in_k[_successor_k])) {
                        _in_k[_successor_k] = _merged_k;
                        _changed_k = true;
                    }
                }
            } else {
                zlang_ownership_state_t _merged_k = _in_k[_node];
                zlang_ownership_state_merge(&_merged_k, &_out_k[_node]);
                _in_k[_node] = _merged_k;
                if (!zlang_ownership_state_equal(&_merged_k, &_out_k[_node])) {
                    _out_k[_node] = _merged_k;
                    _changed_k = true;
                }
            }
        }
    }
    zlang_cfg_t _cfg_k;
    zlang_cfg_init(&_cfg_k);
    if (!zlang_cfg_set_node_count(&_cfg_k, _nodes_k)) {
        return false;
    }
    for (size_t _node = 0U; _node + 1U < _nodes_k; ++_node) {
        const size_t _abs_k = function->body_start_ + _node;
        size_t _successors_k[2U] = {0U, 0U};
        const size_t _successor_count_k =
            zlang_ownership_successors(program, _abs_k, _end_k, _successors_k, 2U);
        for (size_t _edge = 0U; _edge < _successor_count_k; ++_edge) {
            const size_t _successor_k =
                _successors_k[_edge] >= function->body_start_ && _successors_k[_edge] <= _end_k
                    ? _successors_k[_edge] - function->body_start_
                    : _nodes_k - 1U;
            if (_successor_k < _nodes_k && !zlang_cfg_add_edge(&_cfg_k, _node, _successor_k)) {
                return false;
            }
        }
    }
    uint64_t _postdom_k[ZLANG_CFG_MAX_NODES][ZLANG_CFG_WORDS];
    memset(_postdom_k, 0, sizeof(_postdom_k));
    if (!zlang_cfg_postdominators(&_cfg_k, _reachable_k, _postdom_k)) {
        return false;
    }
    uint64_t _dominators_k[ZLANG_CFG_MAX_NODES][ZLANG_CFG_WORDS];
    memset(_dominators_k, 0, sizeof(_dominators_k));
    if (!zlang_cfg_dominators(&_cfg_k, _reachable_k, _dominators_k)) {
        return false;
    }

    for (size_t _node = 0U; _node < _nodes_k; ++_node) {
        plan->postdominator_count_ += zlang_bitset_count(_postdom_k[_node]);
    }
    const bool _ends_with_return_k = zlang_ownership_ends_with_return(function, program, _end_k);
    for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
        const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_owner];
        if (_owner_k->function_ != function || _owner_k->mask_ != mask ||
            _owner_k->native_transferred_) {
            continue;
        }
        size_t _exits_k[ZLANG_OWNERSHIP_MAX_NODES];
        size_t _exit_count_k = 0U;
        for (size_t _node = 0U; _node + 1U < _nodes_k; ++_node) {
            const size_t _index_k = function->body_start_ + _node;
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_index_k];
            const bool _exit_statement_k = _statement_k->kind_ == zlang_statement_return_ ||
                                           _statement_k->kind_ == zlang_statement_jump_ ||
                                           _statement_k->kind_ == zlang_statement_break_ ||
                                           _statement_k->kind_ == zlang_statement_continue_;
            if (!_exit_statement_k || _index_k < _owner_k->scope_start_ ||
                _index_k >= _owner_k->scope_end_ || _owner_k->declaration_index_ > _index_k ||
                !zlang_ownership_has(_out_k[_node].live_, _owner)) {
                continue;
            }
            if (_statement_k->kind_ == zlang_statement_return_ &&
                _statement_k->is_move_expression_) {
                const char *const _moved_k =
                    zlang_ownership_identifier(program, _statement_k->expression_);
                if (_moved_k != NULL && _owner_k->name_ != NULL &&
                    strcmp(_owner_k->name_, _moved_k) == 0) {
                    continue;
                }
            }
            if (_exit_count_k < ZLANG_OWNERSHIP_MAX_NODES) {
                _exits_k[_exit_count_k++] = _node;
            }
        }
        size_t _common_k = ZLANG_OWNERSHIP_MAX_NODES;
        if (_exit_count_k > 1U) {
            for (size_t _candidate = 0U; _candidate + 1U < _nodes_k; ++_candidate) {
                const size_t _index_k = function->body_start_ + _candidate;
                const zlang_ast_statement_t *const _candidate_k = &program->statements_[_index_k];
                const bool _candidate_exit_k = _candidate_k->kind_ == zlang_statement_return_ ||
                                               _candidate_k->kind_ == zlang_statement_jump_ ||
                                               _candidate_k->kind_ == zlang_statement_break_ ||
                                               _candidate_k->kind_ == zlang_statement_continue_;
                if (_candidate_exit_k || _index_k <= _owner_k->declaration_index_ ||
                    _index_k >= _owner_k->scope_end_ || !_reachable_k[_candidate] ||
                    !zlang_ownership_has(_in_k[_candidate].live_, _owner) ||
                    zlang_ownership_has(_in_k[_candidate].released_, _owner) ||
                    _owner_k->field_name_ != NULL ||
                    zlang_ownership_owner_observed_by_weak(program, function, _owner_k->name_) ||
                    zlang_ownership_function_calls_anything(program, function) ||
                    zlang_ownership_owner_used_from(program, _owner_k->name_, _index_k,
                                                    _owner_k->scope_end_)) {
                    continue;
                }
                bool _dominates_k = true;
                for (size_t _exit = 0U; _exit < _exit_count_k; ++_exit) {
                    if (!zlang_bitset_has(_dominators_k[_exits_k[_exit]], _candidate)) {
                        _dominates_k = false;
                        break;
                    }
                }
                if (_dominates_k) {
                    _common_k = _candidate;
                    break;
                }
            }
        }
        bool _common_added_k = false;
        if (_common_k < ZLANG_OWNERSHIP_MAX_NODES) {
            const size_t _index_k = function->body_start_ + _common_k;
            const bool _added_k = zlang_lifetime_add_release_action(
                plan, &program->statements_[_index_k], _owner, false, mask,
                (uint32_t)_common_k + 1U, _owner_k->id_);
            if (!_added_k) {
                result->valid_ = false;
            } else {
                _common_added_k = true;
            }
        } else {
            for (size_t _exit = 0U; _exit < _exit_count_k; ++_exit) {
                const size_t _node_k = _exits_k[_exit];
                const zlang_ast_statement_t *const _statement_k =
                    &program->statements_[function->body_start_ + _node_k];
                plan->exit_count_++;
                if (!zlang_lifetime_add_release_action(plan, _statement_k, _owner, false, mask,
                                                       (uint32_t)_node_k + 1U, _owner_k->id_)) {
                    result->valid_ = false;
                }
            }
        }
        if (!_common_added_k && _owner_k->scope_end_ < _end_k) {
            const size_t _node_k = _owner_k->scope_end_ - 1U - function->body_start_;
            if (_node_k < _nodes_k) {
                const zlang_ast_statement_t *const _statement_k =
                    &program->statements_[_owner_k->scope_end_ - 1U];
                const bool _already_k =
                    zlang_ownership_has_release(plan, _statement_k, mask, _owner);
                if (!_already_k &&
                    !zlang_lifetime_add_release_action(plan, _statement_k, _owner, false, mask,
                                                       (uint32_t)_node_k + 1U, _owner_k->id_)) {
                    result->valid_ = false;
                }
            }
        }
    }
    if (!_ends_with_return_k) {
        for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
            const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_owner];
            if (_owner_k->function_ != function || _owner_k->mask_ != mask ||
                _owner_k->native_transferred_ || _owner_k->scope_end_ != _end_k ||
                !zlang_ownership_has(_in_k[_nodes_k - 1U].live_, _owner)) {
                continue;
            }
            if (!zlang_lifetime_add_release_action(plan, function, _owner, true, mask,
                                                   (uint32_t)_nodes_k, _owner_k->id_)) {
                result->valid_ = false;
            }
        }
    }
    for (size_t _node = 0U; _node + 1U < _nodes_k; ++_node) {
        const size_t _index_k = function->body_start_ + _node;
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index_k];
        if (_statement_k->kind_ != zlang_statement_return_) {
            continue;
        }
        for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
            /* An owner whose scope ended before this statement cannot leak here: its release
               lives inside that scope, which does not dominate a return outside it. */
            if (plan->owners_[_owner].function_ != function ||
                plan->owners_[_owner].mask_ != mask || plan->owners_[_owner].native_transferred_ ||
                plan->owners_[_owner].scope_end_ <= _index_k ||
                !zlang_ownership_has(_out_k[_node].live_, _owner) ||
                zlang_ownership_has_release(plan, _statement_k, mask, _owner)) {
                continue;
            }
            bool _dominated_by_release_k = false;
            for (size_t _release = 0U; _release < plan->release_count_; ++_release) {
                const zlang_lifetime_release_t *const _release_k = &plan->releases_[_release];
                if (_release_k->owner_index_ != _owner || _release_k->mask_ != mask) {
                    continue;
                }
                const size_t _release_index_k =
                    zlang_ownership_statement_index(program, _release_k->statement_);
                if (_release_index_k >= function->body_start_ && _release_index_k < _end_k &&
                    zlang_bitset_has(_dominators_k[_node],
                                     _release_index_k - function->body_start_)) {
                    _dominated_by_release_k = true;
                    break;
                }
            }
            if (_dominated_by_release_k) {
                continue;
            }
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_OWNERSHIP_LEAK,
                                        _statement_k->line_, _statement_k->column_,
                                        "heap owner would leak on this return");
            result->valid_ = false;
        }
    }
    /* Record the CFG so the certificate can be re-derived independently. Node ids are
       offset by the variant base so every stored edge and release node is absolute. */
    for (size_t _edge_k = 0U; _edge_k < _cfg_k.edge_count_; ++_edge_k) {
        if (plan->cfg_edge_record_count_ >= ZLANG_LIFETIME_MAX_CFG_EDGES) {
            plan->cfg_edges_complete_ = false;
            break;
        }
        const size_t _from_k = plan->cfg_node_base_ + _cfg_k.edges_[_edge_k][0U];
        const size_t _to_k = plan->cfg_node_base_ + _cfg_k.edges_[_edge_k][1U];
        if (_from_k > UINT16_MAX || _to_k > UINT16_MAX) {
            plan->cfg_edges_complete_ = false;
            break;
        }
        plan->cfg_edges_[plan->cfg_edge_record_count_][0U] = (uint16_t)_from_k;
        plan->cfg_edges_[plan->cfg_edge_record_count_][1U] = (uint16_t)_to_k;
        ++plan->cfg_edge_record_count_;
    }
    plan->cfg_node_base_ += _nodes_k;
    result->node_count_ += _nodes_k;
    result->edge_count_ += _nodes_k;
    plan->cfg_node_count_ += _nodes_k;
    plan->cfg_edge_count_ += _nodes_k;
    return result->valid_;
}

static const char *zlang_ownership_declaration_type(const zlang_program_t *program,
                                                    const char *name) {
    if (name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if ((_statement_k->kind_ == zlang_statement_declaration_ ||
             _statement_k->kind_ == zlang_statement_array_declaration_) &&
            _statement_k->name_ != NULL && strcmp(_statement_k->name_, name) == 0) {
            return _statement_k->type_name_;
        }
    }
    return NULL;
}

static void zlang_ownership_assign_domains(const zlang_program_t *program,
                                           zlang_lifetime_plan_t *plan) {
    zlang_owner_domain_t _domains_k[ZLANG_LIFETIME_MAX_OWNERS];
    memset(_domains_k, 0, sizeof(_domains_k));
    for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
        const zlang_ast_expression_t *const _expression_k = &program->expressions_[_expression];
        const char *_target_name_k = NULL;
        zlang_owner_domain_t _domain_k = zlang_owner_domain_spawned_;
        if (_expression_k->kind_ == zlang_expression_spawn_) {
            _target_name_k = _expression_k->name_;
        } else if ((_expression_k->kind_ == zlang_expression_post_ ||
                    _expression_k->kind_ == zlang_expression_timer_) &&
                   _expression_k->argument_count_ > 1U &&
                   _expression_k->argument_indices_[1] < program->expression_count_) {
            const zlang_ast_expression_t *const _task_k =
                &program->expressions_[_expression_k->argument_indices_[1]];
            if (_task_k->kind_ == zlang_expression_identifier_) {
                _target_name_k = _task_k->name_;
            }
            const size_t _target_index_k =
                _expression_k->kind_ == zlang_expression_timer_ ? 3U : 0U;
            if (_expression_k->argument_count_ > _target_index_k &&
                _expression_k->argument_indices_[_target_index_k] < program->expression_count_) {
                const char *const _target_k = zlang_ownership_identifier(
                    program, _expression_k->argument_indices_[_target_index_k]);
                const char *const _type_k = zlang_ownership_declaration_type(program, _target_k);
                if (_type_k != NULL && strcmp(_type_k, "executor") == 0) {
                    _domain_k = zlang_owner_domain_executor_;
                } else if (_type_k != NULL && strcmp(_type_k, "strand") == 0) {
                    _domain_k = zlang_owner_domain_strand_;
                }
            }
        }
        if (_target_name_k == NULL) {
            continue;
        }
        const zlang_ast_statement_t *const _target_k =
            zlang_ownership_find_function(program, _target_name_k);
        if (_target_k == NULL) {
            continue;
        }
        for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
            if (plan->owners_[_owner].function_ == _target_k) {
                _domains_k[_owner] = _domain_k;
            }
        }
    }
    for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
        zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_owner];
        if (_owner_k->function_ != NULL && _owner_k->function_->is_extern_) {
            _owner_k->domain_ = zlang_owner_domain_native_;
        } else {
            _owner_k->domain_ = _domains_k[_owner];
        }
    }
}

static bool zlang_ownership_function_is_spawned(const zlang_program_t *program,
                                                const zlang_ast_statement_t *function) {
    for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
        const zlang_ast_expression_t *const _expression_k = &program->expressions_[_expression];
        const char *_target_name_k = NULL;
        if (_expression_k->kind_ == zlang_expression_spawn_) {
            _target_name_k = _expression_k->name_;
        } else if ((_expression_k->kind_ == zlang_expression_post_ ||
                    _expression_k->kind_ == zlang_expression_timer_) &&
                   _expression_k->argument_count_ > 1U &&
                   _expression_k->argument_indices_[1] < program->expression_count_) {
            const zlang_ast_expression_t *const _task_k =
                &program->expressions_[_expression_k->argument_indices_[1]];
            if (_task_k->kind_ == zlang_expression_identifier_) {
                _target_name_k = _task_k->name_;
            }
        }
        if (_target_name_k != NULL && function->name_ != NULL &&
            strcmp(_target_name_k, function->name_) == 0) {
            return true;
        }
    }
    return false;
}

static void zlang_ownership_mark_native_transfers(const zlang_program_t *program,
                                                  zlang_lifetime_plan_t *plan) {
    for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
        const zlang_ast_expression_t *const _expression_k = &program->expressions_[_expression];
        if (_expression_k->kind_ != zlang_expression_call_ || _expression_k->name_ == NULL) {
            continue;
        }
        const zlang_ast_statement_t *const _callee_k =
            zlang_ownership_find_function(program, _expression_k->name_);
        if (_callee_k == NULL || !_callee_k->is_extern_) {
            continue;
        }
        for (size_t _argument = 0U;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            if (!_expression_k->argument_is_move_[_argument]) {
                continue;
            }
            const char *const _name_k =
                zlang_ownership_identifier(program, _expression_k->argument_indices_[_argument]);
            for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
                if (plan->owners_[_owner].name_ != NULL && _name_k != NULL &&
                    strcmp(plan->owners_[_owner].name_, _name_k) == 0) {
                    plan->owners_[_owner].native_transferred_ = true;
                }
            }
        }
    }
}

static bool zlang_ownership_check_thread_borrows(const zlang_program_t *program,
                                                 const zlang_lifetime_plan_t *plan,
                                                 zlang_diagnostics_t *diagnostics) {
    for (size_t _expression = 0U; _expression < program->expression_count_; ++_expression) {
        const zlang_ast_expression_t *const _expression_k = &program->expressions_[_expression];
        const bool _async_k = _expression_k->kind_ == zlang_expression_call_ ||
                              _expression_k->kind_ == zlang_expression_spawn_ ||
                              _expression_k->kind_ == zlang_expression_post_ ||
                              _expression_k->kind_ == zlang_expression_timer_;
        if (!_async_k || _expression_k->name_ == NULL) {
            continue;
        }
        const zlang_ast_statement_t *const _callee_k =
            zlang_ownership_find_function(program, _expression_k->name_);
        if (_callee_k == NULL || !zlang_ownership_function_is_spawned(program, _callee_k)) {
            continue;
        }
        size_t _argument_start_k = 0U;
        if (_expression_k->kind_ == zlang_expression_post_) {
            _argument_start_k = 2U;
        } else if (_expression_k->kind_ == zlang_expression_timer_) {
            _argument_start_k = 3U;
        }
        for (size_t _argument = _argument_start_k;
             _argument < _expression_k->argument_count_ && _argument < ZLANG_CALL_ARGUMENT_CAPACITY;
             ++_argument) {
            if (_expression_k->argument_is_move_[_argument]) {
                continue;
            }
            const char *const _name_k =
                zlang_ownership_identifier(program, _expression_k->argument_indices_[_argument]);
            if (_name_k == NULL) {
                continue;
            }
            for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
                const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_owner];
                if (_owner_k->name_ != NULL && strcmp(_owner_k->name_, _name_k) == 0 &&
                    _owner_k->domain_ == zlang_owner_domain_main_) {
                    (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_OWNERSHIP_ESCAPE,
                                                _expression_k->line_, _expression_k->column_,
                                                "borrowed owner crosses into spawned domain");
                    return false;
                }
            }
        }
    }
    return true;
}

static const zlang_ast_statement_t *zlang_ownership_find_declaration(const zlang_program_t *program,
                                                                     const char *name) {
    if (name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if ((_statement_k->kind_ == zlang_statement_declaration_ ||
             _statement_k->kind_ == zlang_statement_array_declaration_) &&
            _statement_k->name_ != NULL && strcmp(_statement_k->name_, name) == 0) {
            return _statement_k;
        }
    }
    return NULL;
}

static bool zlang_ownership_statement_reachable(const zlang_program_t *program, size_t start,
                                                size_t target, size_t end) {
    bool _visited_k[ZLANG_OWNERSHIP_MAX_NODES];
    memset(_visited_k, 0, sizeof(_visited_k));
    size_t _stack_k[ZLANG_OWNERSHIP_MAX_NODES];
    size_t _stack_count_k = 0U;
    if (start >= program->statement_count_ || target >= program->statement_count_) {
        return false;
    }
    _stack_k[_stack_count_k++] = start;
    _visited_k[start] = true;
    while (_stack_count_k > 0U) {
        const size_t _node_k = _stack_k[--_stack_count_k];
        if (_node_k == target) {
            return true;
        }
        size_t _successors_k[2U];
        const size_t _count_k =
            zlang_ownership_successors(program, _node_k, end, _successors_k,
                                       sizeof(_successors_k) / sizeof(_successors_k[0U]));
        for (size_t _index = 0U; _index < _count_k; ++_index) {
            const size_t _next_k = _successors_k[_index];
            if (_next_k >= program->statement_count_ || _next_k >= end || _visited_k[_next_k]) {
                continue;
            }
            _visited_k[_next_k] = true;
            if (_stack_count_k < ZLANG_OWNERSHIP_MAX_NODES) {
                _stack_k[_stack_count_k++] = _next_k;
            }
        }
    }
    return false;
}

static bool zlang_ownership_check_lock_order(const zlang_program_t *program,
                                             zlang_diagnostics_t *diagnostics) {
    bool _valid_k = true;
    for (size_t _function = 0U; _function < program->statement_count_; ++_function) {
        const zlang_ast_statement_t *const _function_k = &program->statements_[_function];
        if (_function_k->kind_ != zlang_statement_function_) {
            continue;
        }
        const size_t _end_k = _function_k->body_start_ + _function_k->body_count_;
        size_t _locks_k[ZLANG_OWNERSHIP_MAX_NODES];
        size_t _orders_k[ZLANG_OWNERSHIP_MAX_NODES];
        size_t _lock_count_k = 0U;
        for (size_t _index = _function_k->body_start_;
             _index < _end_k && _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
            const bool _lock_k = _statement_k->kind_ == zlang_statement_synchronized_ ||
                                 _statement_k->kind_ == zlang_statement_unique_lock_ ||
                                 _statement_k->kind_ == zlang_statement_shared_lock_;
            if (!_lock_k || _statement_k->expression_ >= program->expression_count_) {
                continue;
            }
            const zlang_ast_expression_t *const _mutex_k =
                &program->expressions_[_statement_k->expression_];
            const zlang_ast_statement_t *const _declaration_k =
                _mutex_k->kind_ == zlang_expression_identifier_
                    ? zlang_ownership_find_declaration(program, _mutex_k->name_)
                    : NULL;
            if (_declaration_k == NULL) {
                continue;
            }
            _locks_k[_lock_count_k] = _index;
            _orders_k[_lock_count_k] = (size_t)(_declaration_k - program->statements_);
            ++_lock_count_k;
        }
        for (size_t _outer = 0U; _outer < _lock_count_k; ++_outer) {
            const size_t _outer_index_k = _locks_k[_outer];
            for (size_t _inner = 0U; _inner < _lock_count_k; ++_inner) {
                if (_outer == _inner || _orders_k[_inner] > _orders_k[_outer]) {
                    continue;
                }
                const size_t _inner_index_k = _locks_k[_inner];
                if (!zlang_ownership_statement_reachable(program, _outer_index_k, _inner_index_k,
                                                         _end_k)) {
                    continue;
                }
                const zlang_ast_statement_t *const _outer_statement_k =
                    &program->statements_[_outer_index_k];
                const size_t _outer_scope_end_k =
                    _outer_statement_k->body_start_ + _outer_statement_k->body_count_;
                const bool _nested_k = _inner_index_k >= _outer_statement_k->body_start_ &&
                                       _inner_index_k < _outer_scope_end_k;
                if (!_nested_k && _orders_k[_inner] == _orders_k[_outer]) {
                    continue;
                }
                (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_INVALID_LOCK_ORDER,
                                            program->statements_[_inner_index_k].line_,
                                            program->statements_[_inner_index_k].column_,
                                            "nested lock order is not strictly increasing");
                _valid_k = false;
            }
        }
    }
    return _valid_k;
}

typedef struct zlang_ownership_weak_binding_t {
    const char *name_;
    size_t declaration_;
    size_t source_owner_;
    const zlang_ast_statement_t *function_;
} zlang_ownership_weak_binding_t;

static const zlang_ast_statement_t *
zlang_ownership_enclosing_function(const zlang_program_t *program, size_t index) {
    for (size_t _candidate = 0U; _candidate < program->statement_count_; ++_candidate) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_candidate];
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

static size_t zlang_ownership_shared_owner(const zlang_program_t *program,
                                           const zlang_lifetime_plan_t *plan,
                                           const zlang_ast_statement_t *function,
                                           const char *name) {
    if (name == NULL) {
        return plan->owner_count_;
    }
    for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
        const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_owner];
        if (_owner_k->function_ == function && _owner_k->name_ != NULL &&
            strcmp(_owner_k->name_, name) == 0 && _owner_k->is_shared_ &&
            _owner_k->declaration_index_ <=
                zlang_ownership_statement_index(program, _owner_k->declaration_)) {
            return _owner;
        }
    }
    return plan->owner_count_;
}

static bool zlang_ownership_weak_is_dangling(const zlang_program_t *program,
                                             const zlang_lifetime_plan_t *plan,
                                             const zlang_ownership_weak_binding_t *binding,
                                             size_t use) {
    const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[binding->source_owner_];
    if (use >= _owner_k->scope_end_) {
        return true;
    }
    for (size_t _release = 0U; _release < plan->release_count_; ++_release) {
        const zlang_lifetime_release_t *const _release_k = &plan->releases_[_release];
        if (_release_k->owner_index_ != binding->source_owner_) {
            continue;
        }
        const size_t _index_k = zlang_ownership_statement_index(program, _release_k->statement_);
        if (_index_k < use) {
            return true;
        }
    }
    return false;
}

static zlang_ownership_weak_binding_t *
zlang_ownership_find_weak_binding(zlang_ownership_weak_binding_t *bindings, size_t count,
                                  const zlang_ast_statement_t *function, const char *name) {
    if (function == NULL || name == NULL) {
        return NULL;
    }
    for (size_t _index = 0U; _index < count; ++_index) {
        if (bindings[_index].function_ == function && bindings[_index].name_ != NULL &&
            strcmp(bindings[_index].name_, name) == 0) {
            return &bindings[_index];
        }
    }
    return NULL;
}

static void zlang_ownership_check_weak_dangling(const zlang_program_t *program,
                                                const zlang_lifetime_plan_t *plan,
                                                zlang_diagnostics_t *diagnostics) {
    zlang_ownership_weak_binding_t _bindings_k[ZLANG_LIFETIME_MAX_OWNERS];
    size_t _binding_count_k = 0U;
    for (size_t _index = 0U;
         _index < program->statement_count_ && _binding_count_k < ZLANG_LIFETIME_MAX_OWNERS;
         ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_declaration_ || !_statement_k->is_weak_heap_ ||
            _statement_k->name_ == NULL) {
            continue;
        }
        const char *const _source_k =
            zlang_ownership_identifier(program, _statement_k->expression_);
        const zlang_ast_statement_t *const _function_k =
            zlang_ownership_enclosing_function(program, _index);
        const size_t _owner_k = zlang_ownership_shared_owner(program, plan, _function_k, _source_k);
        _bindings_k[_binding_count_k].name_ = _statement_k->name_;
        _bindings_k[_binding_count_k].declaration_ = _index;
        _bindings_k[_binding_count_k].source_owner_ = _owner_k;
        _bindings_k[_binding_count_k].function_ = _function_k;
        ++_binding_count_k;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        const zlang_ast_statement_t *const _function_k =
            zlang_ownership_enclosing_function(program, _index);
        if (_statement_k->expression_ < program->expression_count_) {
            const zlang_ast_expression_t *const _expression_k =
                &program->expressions_[_statement_k->expression_];
            if ((_expression_k->kind_ == zlang_expression_assignment_ ||
                 _expression_k->kind_ == zlang_expression_compound_assignment_) &&
                _expression_k->left_ < program->expression_count_) {
                const char *const _target_k =
                    zlang_ownership_identifier(program, _expression_k->left_);
                zlang_ownership_weak_binding_t *const _binding_k =
                    zlang_ownership_find_weak_binding(_bindings_k, _binding_count_k, _function_k,
                                                      _target_k);
                if (_binding_k != NULL) {
                    const char *const _source_k =
                        zlang_ownership_identifier(program, _expression_k->right_);
                    const size_t _owner_k =
                        zlang_ownership_shared_owner(program, plan, _function_k, _source_k);
                    if (_owner_k < plan->owner_count_) {
                        _binding_k->source_owner_ = _owner_k;
                    }
                }
            }
        }
        for (size_t _binding = 0U; _binding < _binding_count_k; ++_binding) {
            const zlang_ownership_weak_binding_t *const _binding_k = &_bindings_k[_binding];
            if (_binding_k->function_ != _function_k || _index <= _binding_k->declaration_ ||
                _binding_k->source_owner_ >= plan->owner_count_) {
                continue;
            }
            const bool _uses_k =
                zlang_ownership_expression_has_identifier(program, _statement_k->expression_,
                                                          _binding_k->name_, 0U) ||
                zlang_ownership_expression_has_identifier(program, _statement_k->update_expression_,
                                                          _binding_k->name_, 0U);
            if (!_uses_k || !zlang_ownership_weak_is_dangling(program, plan, _binding_k, _index)) {
                continue;
            }
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_WEAK_DANGLING,
                                        _statement_k->line_, _statement_k->column_,
                                        "weak heap handle is used after its shared owner");
            return;
        }
    }
}

static size_t zlang_ownership_find_struct(const zlang_program_t *program, const char *name) {
    if (name == NULL) {
        return program->statement_count_;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_struct_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _index;
        }
    }
    return program->statement_count_;
}

// NOLINTNEXTLINE(misc-no-recursion)
static bool zlang_ownership_cycle_from(const zlang_program_t *program, size_t struct_index,
                                       unsigned char *colors, zlang_diagnostics_t *diagnostics,
                                       size_t depth) {
    if (struct_index >= program->statement_count_ || depth > program->statement_count_) {
        return false;
    }
    colors[struct_index] = 1U;
    const zlang_ast_statement_t *const _struct_k = &program->statements_[struct_index];
    const size_t _end_k = _struct_k->body_start_ + _struct_k->body_count_;
    for (size_t _field = _struct_k->body_start_;
         _field < _end_k && _field < program->statement_count_; ++_field) {
        const zlang_ast_statement_t *const _field_k = &program->statements_[_field];
        if (!_field_k->is_shared_heap_ || _field_k->type_name_ == NULL) {
            continue;
        }
        const size_t _next_k = zlang_ownership_find_struct(program, _field_k->type_name_);
        if (_next_k >= program->statement_count_) {
            continue;
        }
        if (colors[_next_k] == 1U) {
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_SHARED_CYCLE, _field_k->line_,
                                        _field_k->column_, "shared heap ownership cycle");
            return true;
        }
        if (colors[_next_k] == 0U &&
            zlang_ownership_cycle_from(program, _next_k, colors, diagnostics, depth + 1U)) {
            return true;
        }
    }
    colors[struct_index] = 2U;
    return false;
}

static size_t zlang_ownership_lock_order_of(const zlang_program_t *program,
                                            const zlang_ast_statement_t *statement) {
    const bool _lock_k = statement->kind_ == zlang_statement_synchronized_ ||
                         statement->kind_ == zlang_statement_unique_lock_ ||
                         statement->kind_ == zlang_statement_shared_lock_;
    if (!_lock_k || statement->expression_ >= program->expression_count_) {
        return ZLANG_OWNERSHIP_MAX_NODES;
    }
    const zlang_ast_expression_t *const _mutex_k = &program->expressions_[statement->expression_];
    if (_mutex_k->kind_ != zlang_expression_identifier_) {
        return ZLANG_OWNERSHIP_MAX_NODES;
    }
    const zlang_ast_statement_t *const _declaration_k =
        zlang_ownership_find_declaration(program, _mutex_k->name_);
    if (_declaration_k == NULL) {
        return ZLANG_OWNERSHIP_MAX_NODES;
    }
    return (size_t)(_declaration_k - program->statements_);
}

static size_t zlang_ownership_function_index(const zlang_program_t *program, const char *name) {
    if (name == NULL) {
        return ZLANG_OWNERSHIP_MAX_NODES;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ == zlang_statement_function_ && _statement_k->name_ != NULL &&
            strcmp(_statement_k->name_, name) == 0) {
            return _index;
        }
    }
    return ZLANG_OWNERSHIP_MAX_NODES;
}

/* Smallest declaration order among the mutexes a function acquires, transitively through
   direct calls. ZLANG_OWNERSHIP_MAX_NODES means the function never locks. */
static void zlang_ownership_collect_lock_orders(const zlang_program_t *program, size_t *orders) {
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _function_k = &program->statements_[_index];
        orders[_index] = ZLANG_OWNERSHIP_MAX_NODES;
        if (_function_k->kind_ != zlang_statement_function_) {
            continue;
        }
        const size_t _end_k = _function_k->body_start_ + _function_k->body_count_;
        for (size_t _body = _function_k->body_start_;
             _body < _end_k && _body < program->statement_count_; ++_body) {
            const size_t _order_k =
                zlang_ownership_lock_order_of(program, &program->statements_[_body]);
            if (_order_k < orders[_index]) {
                orders[_index] = _order_k;
            }
        }
    }
    bool _changed_k = true;
    size_t _rounds_k = 0U;
    while (_changed_k && _rounds_k++ <= program->statement_count_) {
        _changed_k = false;
        for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _function_k = &program->statements_[_index];
            if (_function_k->kind_ != zlang_statement_function_ || orders[_index] == 0U) {
                continue;
            }
            const size_t _end_k = _function_k->body_start_ + _function_k->body_count_;
            for (size_t _body = _function_k->body_start_;
                 _body < _end_k && _body < program->statement_count_; ++_body) {
                const zlang_ast_statement_t *const _candidate_k = &program->statements_[_body];
                if (_candidate_k->expression_ >= program->expression_count_) {
                    continue;
                }
                const zlang_ast_expression_t *const _call_k =
                    &program->expressions_[_candidate_k->expression_];
                if (_call_k->kind_ != zlang_expression_call_) {
                    continue;
                }
                const size_t _callee_k = zlang_ownership_function_index(program, _call_k->name_);
                if (_callee_k < program->statement_count_ && orders[_callee_k] < orders[_index]) {
                    orders[_index] = orders[_callee_k];
                    _changed_k = true;
                }
            }
        }
    }
}

/* A lock region that calls a function acquiring a mutex of lower declaration order inverts the
   global lock order, even when the two acquisitions happen in different functions. */
static bool zlang_ownership_check_call_lock_order(const zlang_program_t *program,
                                                  zlang_diagnostics_t *diagnostics) {
    size_t _orders_k[ZLANG_OWNERSHIP_MAX_NODES];
    if (program->statement_count_ > ZLANG_OWNERSHIP_MAX_NODES) {
        return true;
    }
    zlang_ownership_collect_lock_orders(program, _orders_k);
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _lock_k = &program->statements_[_index];
        const size_t _held_k = zlang_ownership_lock_order_of(program, _lock_k);
        if (_held_k >= ZLANG_OWNERSHIP_MAX_NODES) {
            continue;
        }
        const size_t _end_k = _lock_k->body_start_ + _lock_k->body_count_;
        for (size_t _body = _lock_k->body_start_;
             _body < _end_k && _body < program->statement_count_; ++_body) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_body];
            if (_statement_k->expression_ >= program->expression_count_) {
                continue;
            }
            const zlang_ast_expression_t *const _call_k =
                &program->expressions_[_statement_k->expression_];
            if (_call_k->kind_ != zlang_expression_call_) {
                continue;
            }
            const size_t _callee_k = zlang_ownership_function_index(program, _call_k->name_);
            if (_callee_k >= program->statement_count_) {
                continue;
            }
            /* `_orders_k` holds the lowest declaration order the callee acquires, transitively.
               Holding `_held_k` and then acquiring anything at or below it inverts the global
               order; acquiring only higher orders keeps the discipline. */
            const size_t _callee_order_k = _orders_k[_callee_k];
            if (_callee_order_k >= ZLANG_OWNERSHIP_MAX_NODES || _callee_order_k > _held_k) {
                continue;
            }
            (void)zlang_diagnostics_add(diagnostics, ZLANG_DIAGNOSTIC_INVALID_LOCK_ORDER,
                                        _statement_k->line_, _statement_k->column_,
                                        "nested lock order is not strictly increasing");
            return false;
        }
    }
    return true;
}

static void zlang_ownership_check_shared_cycles(const zlang_program_t *program,
                                                zlang_diagnostics_t *diagnostics) {
    unsigned char _colors_k[ZLANG_OWNERSHIP_MAX_NODES];
    memset(_colors_k, 0, sizeof(_colors_k));
    if (program->statement_count_ > ZLANG_OWNERSHIP_MAX_NODES) {
        return;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_struct_ || _colors_k[_index] != 0U) {
            continue;
        }
        if (zlang_ownership_cycle_from(program, _index, _colors_k, diagnostics, 0U)) {
            return;
        }
    }
}

bool zlang_analyze_ownership(const zlang_program_t *program, zlang_lifetime_plan_t *plan,
                             zlang_ownership_result_t *result, zlang_diagnostics_t *diagnostics) {
    if (program == NULL || plan == NULL || result == NULL) {
        return false;
    }
    memset(result, 0, sizeof(*result));
    result->valid_ = true;
    plan->release_count_ = 0U;
    zlang_ownership_assign_domains(program, plan);
    zlang_ownership_mark_native_transfers(program, plan);
    if (!zlang_ownership_check_thread_borrows(program, plan, diagnostics)) {
        result->valid_ = false;
    }
    if (!zlang_ownership_check_lock_order(program, diagnostics) ||
        !zlang_ownership_check_call_lock_order(program, diagnostics)) {
        result->valid_ = false;
    }
    zlang_ownership_check_shared_cycles(program, diagnostics);
    zlang_ownership_check_weak_dangling(program, plan, diagnostics);
    zlang_ownership_check_recursion(program, diagnostics);
    if (zlang_diagnostics_contains(diagnostics, ZLANG_DIAGNOSTIC_SHARED_CYCLE) ||
        zlang_diagnostics_contains(diagnostics, ZLANG_DIAGNOSTIC_RECURSIVE_REQUIRED)) {
        result->valid_ = false;
    }
    for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
        plan->owners_[_owner].id_ = (uint32_t)_owner + 1U;
        plan->owners_[_owner].transferred_to_ = 0U;
    }
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_function_ || _statement_k->is_extern_) {
            continue;
        }
        uint32_t _masks_k[32];
        size_t _mask_count_k = 0U;
        for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
            if (plan->owners_[_owner].function_ != _statement_k) {
                continue;
            }
            bool _seen_k = false;
            for (size_t _mask = 0U; _mask < _mask_count_k; ++_mask) {
                if (_masks_k[_mask] == plan->owners_[_owner].mask_) {
                    _seen_k = true;
                    break;
                }
            }
            if (!_seen_k && _mask_count_k < 32U) {
                _masks_k[_mask_count_k++] = plan->owners_[_owner].mask_;
            }
        }
        if (_mask_count_k == 0U) {
            _masks_k[_mask_count_k++] = 0U;
        }
        for (size_t _variant = 0U; _variant < _mask_count_k; ++_variant) {
            if (!zlang_ownership_build_summary(program, plan, _statement_k, _masks_k[_variant])) {
                return false;
            }
        }
    }
    zlang_ownership_propagate_summaries(program, plan);
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_function_ || _statement_k->is_extern_) {
            continue;
        }
        uint32_t _masks_k[32];
        size_t _mask_count_k = 0U;
        for (size_t _owner = 0U; _owner < plan->owner_count_; ++_owner) {
            if (plan->owners_[_owner].function_ != _statement_k) {
                continue;
            }
            bool _seen_k = false;
            for (size_t _mask = 0U; _mask < _mask_count_k; ++_mask) {
                if (_masks_k[_mask] == plan->owners_[_owner].mask_) {
                    _seen_k = true;
                    break;
                }
            }
            if (!_seen_k && _mask_count_k < 32U) {
                _masks_k[_mask_count_k++] = plan->owners_[_owner].mask_;
            }
        }
        if (_mask_count_k == 0U) {
            _masks_k[_mask_count_k++] = 0U;
        }
        for (size_t _variant = 0U; _variant < _mask_count_k; ++_variant) {
            if (!zlang_ownership_analyze_variant(program, plan, result, _statement_k,
                                                 _masks_k[_variant], diagnostics)) {
                result->valid_ = false;
            }
        }
    }
    return result->valid_;
}
