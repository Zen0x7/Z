/** @file
 * @brief Small CFG and bitset solver used by ownership analysis.
 */

#ifndef ZLANG_COMPILER_CFG_H
#define ZLANG_COMPILER_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZLANG_CFG_MAX_NODES 1024U
#define ZLANG_CFG_MAX_EDGES 4096U
#define ZLANG_CFG_WORDS ((ZLANG_CFG_MAX_NODES + 63U) / 64U)

typedef struct zlang_cfg_t {
    size_t node_count_;
    size_t edge_count_;
    size_t edges_[ZLANG_CFG_MAX_EDGES][2U];
} zlang_cfg_t;

void zlang_cfg_init(zlang_cfg_t *cfg);
bool zlang_cfg_set_node_count(zlang_cfg_t *cfg, size_t node_count);
bool zlang_cfg_add_edge(zlang_cfg_t *cfg, size_t from, size_t to);
size_t zlang_cfg_successor_count(const zlang_cfg_t *cfg, size_t node);
size_t zlang_cfg_successor(const zlang_cfg_t *cfg, size_t node, size_t index);
bool zlang_cfg_reachable(const zlang_cfg_t *cfg, size_t start, bool *visited, size_t capacity);
bool zlang_cfg_postdominators(const zlang_cfg_t *cfg, const bool *reachable,
                              uint64_t postdominators[][ZLANG_CFG_WORDS]);
bool zlang_cfg_dominators(const zlang_cfg_t *cfg, const bool *reachable,
                          uint64_t dominators[][ZLANG_CFG_WORDS]);

void zlang_bitset_clear(uint64_t *bits);
void zlang_bitset_set(uint64_t *bits, size_t index);
void zlang_bitset_clear_bit(uint64_t *bits, size_t index);
bool zlang_bitset_has(const uint64_t *bits, size_t index);
void zlang_bitset_union(uint64_t *target, const uint64_t *source);
void zlang_bitset_intersect(uint64_t *target, const uint64_t *source);
bool zlang_bitset_equal(const uint64_t *left, const uint64_t *right);
size_t zlang_bitset_count(const uint64_t *bits);

#endif
