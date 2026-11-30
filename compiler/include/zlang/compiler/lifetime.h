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
#define ZLANG_LIFETIME_MAX_SPECIALIZATIONS 64U
#define ZLANG_LIFETIME_MAX_CFG_EDGES 1024U

/* The lifetime plan records which heap handles are released at each exit point.
   It performs no allocation and emits no C; the emitter consumes it. */

typedef enum zlang_owner_domain_t {
    zlang_owner_domain_main_,
    zlang_owner_domain_spawned_,
    zlang_owner_domain_native_,
    zlang_owner_domain_executor_,
    zlang_owner_domain_strand_
} zlang_owner_domain_t;

typedef struct zlang_lifetime_summary_t {
    const zlang_ast_statement_t *function_;
    uint32_t mask_;
    uint32_t consumed_;
    uint32_t returned_;
    uint32_t borrowed_;
    bool escapes_native_;
    bool valid_;
} zlang_lifetime_summary_t;

typedef struct zlang_lifetime_owner_t {
    uint32_t id_;
    zlang_owner_domain_t domain_;
    uint32_t transferred_to_;
    bool is_parameter_;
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
    bool is_shared_;
    bool is_weak_;
    bool native_transferred_;
} zlang_lifetime_owner_t;

typedef struct zlang_lifetime_release_t {
    const zlang_ast_statement_t *statement_;
    size_t owner_index_;
    bool is_fallthrough_;
    uint32_t mask_;
    uint32_t block_id_;
    uint32_t value_id_;
} zlang_lifetime_release_t;

typedef struct zlang_lifetime_specialization_key_t {
    const char *function_;
    uint32_t mask_;
    const char *type_;
    uint8_t outer_storage_;
    uint8_t element_storage_;
    uint32_t rank_;
    uint32_t extents_[ZLANG_ARRAY_MAX_RANK];
    uint8_t result_category_;
    uint32_t line_;
} zlang_lifetime_specialization_key_t;

typedef struct zlang_lifetime_plan_t {
    zlang_lifetime_owner_t owners_[ZLANG_LIFETIME_MAX_OWNERS];
    size_t owner_count_;
    zlang_lifetime_release_t releases_[ZLANG_LIFETIME_MAX_ACTIONS];
    size_t release_count_;
    zlang_lifetime_summary_t summaries_[64U];
    size_t summary_count_;
    size_t cfg_node_count_;
    size_t cfg_edge_count_;
    size_t postdominator_count_;
    size_t exit_count_;
    zlang_lifetime_specialization_key_t specialization_keys_[ZLANG_LIFETIME_MAX_SPECIALIZATIONS];
    size_t specialization_key_count_;
    /* Call-graph-free CFG edges of the analyzed variants, as (from, to) node pairs. The
       certificate verifier rebuilds reachability and dominance from these. */
    uint16_t cfg_edges_[ZLANG_LIFETIME_MAX_CFG_EDGES][2U];
    size_t cfg_edge_record_count_;
    size_t cfg_node_base_;
    uint16_t release_nodes_[ZLANG_LIFETIME_MAX_ACTIONS];
    bool cfg_edges_complete_;
} zlang_lifetime_plan_t;

void zlang_lifetime_plan_init(zlang_lifetime_plan_t *plan);

bool zlang_lifetime_add_release_action(zlang_lifetime_plan_t *plan,
                                       const zlang_ast_statement_t *statement, size_t owner_index,
                                       bool is_fallthrough, uint32_t mask, uint32_t block_id,
                                       uint32_t value_id);

bool zlang_plan_lifetime(const zlang_program_t *program, zlang_lifetime_plan_t *plan,
                         zlang_diagnostics_t *diagnostics);

size_t zlang_lifetime_release_count(const zlang_lifetime_plan_t *plan,
                                    const zlang_ast_statement_t *statement, bool is_fallthrough,
                                    uint32_t move_mask);

const char *zlang_lifetime_release_name(const zlang_lifetime_plan_t *plan,
                                        const zlang_ast_statement_t *statement, bool is_fallthrough,
                                        uint32_t move_mask, size_t index);

void zlang_lifetime_dump(const zlang_lifetime_plan_t *plan, FILE *stream);
void zlang_lifetime_dump_json(const zlang_lifetime_plan_t *plan, FILE *stream);

bool zlang_lifetime_release_is_element_heap(const zlang_lifetime_plan_t *plan,
                                            const zlang_ast_statement_t *statement,
                                            bool is_fallthrough, uint32_t move_mask, size_t index);

const char *zlang_lifetime_release_field_name(const zlang_lifetime_plan_t *plan,
                                              const zlang_ast_statement_t *statement,
                                              bool is_fallthrough, uint32_t move_mask,
                                              size_t index);

bool zlang_lifetime_specialization_key_text(const zlang_lifetime_specialization_key_t *key,
                                            char *output, size_t capacity);

bool zlang_lifetime_release_is_shared(const zlang_lifetime_plan_t *plan,
                                      const zlang_ast_statement_t *statement, bool is_fallthrough,
                                      uint32_t move_mask, size_t index);

/* A weak handle releases its weak count, not the payload. */
bool zlang_lifetime_release_is_weak(const zlang_lifetime_plan_t *plan,
                                    const zlang_ast_statement_t *statement, bool is_fallthrough,
                                    uint32_t move_mask, size_t index);

#endif /* ZLANG_COMPILER_LIFETIME_H */
