/** @file
 * @brief Static ownership and cleanup planning API.
 */

#ifndef ZLANG_COMPILER_LIFETIME_H
#define ZLANG_COMPILER_LIFETIME_H

#include "zlang/compiler/ast.h"
#include "zlang/compiler/diagnostics.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#define ZLANG_LIFETIME_MAX_OWNERS 512U
#define ZLANG_LIFETIME_MAX_ACTIONS 1024U

/* The lifetime plan records which heap handles are released at each exit point.
   It performs no allocation and emits no C; the emitter consumes it. */

typedef struct zlang_lifetime_owner_t {
    const char *name_;
    const char *field_name_;
    const zlang_ast_statement_t *declaration_;
    const zlang_ast_statement_t *function_;
    size_t declaration_index_;
    size_t scope_start_;
    size_t scope_end_;
    uint32_t mask_;
    bool transferred_;
    bool is_element_heap_;
} zlang_lifetime_owner_t;

typedef struct zlang_lifetime_release_t {
    const zlang_ast_statement_t *statement_;
    size_t owner_index_;
    bool is_fallthrough_;
    uint32_t mask_;
} zlang_lifetime_release_t;

typedef struct zlang_lifetime_plan_t {
    zlang_lifetime_owner_t owners_[ZLANG_LIFETIME_MAX_OWNERS];
    size_t owner_count_;
    zlang_lifetime_release_t releases_[ZLANG_LIFETIME_MAX_ACTIONS];
    size_t release_count_;
} zlang_lifetime_plan_t;

void zlang_lifetime_plan_init(zlang_lifetime_plan_t *plan);

bool zlang_plan_lifetime(const zlang_program_t *program, zlang_lifetime_plan_t *plan);

size_t zlang_lifetime_release_count(const zlang_lifetime_plan_t *plan,
                                    const zlang_ast_statement_t *statement, bool is_fallthrough,
                                    uint32_t move_mask);

const char *zlang_lifetime_release_name(const zlang_lifetime_plan_t *plan,
                                        const zlang_ast_statement_t *statement, bool is_fallthrough,
                                        uint32_t move_mask, size_t index);

void zlang_lifetime_dump(const zlang_lifetime_plan_t *plan, FILE *stream);

bool zlang_lifetime_release_is_element_heap(const zlang_lifetime_plan_t *plan,
                                            const zlang_ast_statement_t *statement,
                                            bool is_fallthrough, uint32_t move_mask, size_t index);

const char *zlang_lifetime_release_field_name(const zlang_lifetime_plan_t *plan,
                                              const zlang_ast_statement_t *statement,
                                              bool is_fallthrough, uint32_t move_mask,
                                              size_t index);

#endif /* ZLANG_COMPILER_LIFETIME_H */
