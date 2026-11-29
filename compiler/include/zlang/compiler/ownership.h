/** @file
 * @brief CFG ownership proof and release planning API.
 */

#ifndef ZLANG_COMPILER_OWNERSHIP_H
#define ZLANG_COMPILER_OWNERSHIP_H

#include "zlang/compiler/ast.h"
#include "zlang/compiler/diagnostics.h"
#include "zlang/compiler/lifetime.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZLANG_OWNERSHIP_MAX_NODES 1024U
#define ZLANG_OWNERSHIP_MAX_EDGES 4096U
#define ZLANG_OWNERSHIP_MAX_BASIC_BLOCKS 64U

typedef struct zlang_ownership_result_t {
    size_t node_count_;
    size_t edge_count_;
    bool valid_;
} zlang_ownership_result_t;

bool zlang_analyze_ownership(const zlang_program_t *program, zlang_lifetime_plan_t *plan,
                             zlang_ownership_result_t *result, zlang_diagnostics_t *diagnostics);

#endif
