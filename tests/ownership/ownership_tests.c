#include "zlang/compiler/cfg.h"
#include "zlang/testing/testing.h"

#include <string.h>

#define ZLANG_TEST_CASE(name) static void name(zlang_test_context_t *const context);
#include "test_cases.h"
#undef ZLANG_TEST_CASE

static void bitset_from_indices(uint64_t *bits, const size_t *indices, size_t count) {
    zlang_bitset_clear(bits);
    for (size_t _index_k = 0U; _index_k < count; ++_index_k) {
        zlang_bitset_set(bits, indices[_index_k]);
    }
}

static void bitset_is(zlang_test_context_t *const context, const uint64_t *bits, size_t index,
                      bool expected) {
    ZLANG_CHECK(context, zlang_bitset_has(bits, index) == expected);
}

static void bitset_union_is_commutative(zlang_test_context_t *const context) {
    const size_t _left_indices_k[] = {1U, 4U, 9U};
    const size_t _right_indices_k[] = {4U, 7U};
    uint64_t _left_k[ZLANG_CFG_WORDS];
    uint64_t _right_k[ZLANG_CFG_WORDS];
    uint64_t _first_k[ZLANG_CFG_WORDS];
    uint64_t _second_k[ZLANG_CFG_WORDS];
    bitset_from_indices(_left_k, _left_indices_k, 3U);
    bitset_from_indices(_right_k, _right_indices_k, 2U);
    memcpy(_first_k, _left_k, sizeof(_first_k));
    zlang_bitset_union(_first_k, _right_k);
    memcpy(_second_k, _right_k, sizeof(_second_k));
    zlang_bitset_union(_second_k, _left_k);
    ZLANG_CHECK(context, zlang_bitset_equal(_first_k, _second_k));
}

static void bitset_union_is_associative(zlang_test_context_t *const context) {
    const size_t _a_indices_k[] = {1U};
    const size_t _b_indices_k[] = {5U};
    const size_t _c_indices_k[] = {9U};
    uint64_t _a_k[ZLANG_CFG_WORDS];
    uint64_t _b_k[ZLANG_CFG_WORDS];
    uint64_t _c_k[ZLANG_CFG_WORDS];
    uint64_t _left_k[ZLANG_CFG_WORDS];
    uint64_t _right_k[ZLANG_CFG_WORDS];
    bitset_from_indices(_a_k, _a_indices_k, 1U);
    bitset_from_indices(_b_k, _b_indices_k, 1U);
    bitset_from_indices(_c_k, _c_indices_k, 1U);
    memcpy(_left_k, _a_k, sizeof(_left_k));
    zlang_bitset_union(_left_k, _b_k);
    zlang_bitset_union(_left_k, _c_k);
    memcpy(_right_k, _b_k, sizeof(_right_k));
    zlang_bitset_union(_right_k, _c_k);
    zlang_bitset_union(_right_k, _a_k);
    ZLANG_CHECK(context, zlang_bitset_equal(_left_k, _right_k));
}

static void bitset_union_is_idempotent(zlang_test_context_t *const context) {
    const size_t _indices_k[] = {2U, 6U};
    uint64_t _bits_k[ZLANG_CFG_WORDS];
    uint64_t _first_k[ZLANG_CFG_WORDS];
    bitset_from_indices(_bits_k, _indices_k, 2U);
    memcpy(_first_k, _bits_k, sizeof(_first_k));
    zlang_bitset_union(_first_k, _bits_k);
    ZLANG_CHECK(context, zlang_bitset_equal(_first_k, _bits_k));
}

static void bitset_intersect_is_commutative(zlang_test_context_t *const context) {
    const size_t _left_indices_k[] = {1U, 4U, 9U};
    const size_t _right_indices_k[] = {4U, 7U};
    uint64_t _left_k[ZLANG_CFG_WORDS];
    uint64_t _right_k[ZLANG_CFG_WORDS];
    uint64_t _first_k[ZLANG_CFG_WORDS];
    uint64_t _second_k[ZLANG_CFG_WORDS];
    bitset_from_indices(_left_k, _left_indices_k, 3U);
    bitset_from_indices(_right_k, _right_indices_k, 2U);
    memcpy(_first_k, _left_k, sizeof(_first_k));
    zlang_bitset_intersect(_first_k, _right_k);
    memcpy(_second_k, _right_k, sizeof(_second_k));
    zlang_bitset_intersect(_second_k, _left_k);
    ZLANG_CHECK(context, zlang_bitset_equal(_first_k, _second_k));
}

static void cfg_reachability_handles_branch(zlang_test_context_t *const context) {
    zlang_cfg_t _cfg_k;
    bool _visited_k[ZLANG_CFG_MAX_NODES];
    zlang_cfg_init(&_cfg_k);
    ZLANG_CHECK(context, zlang_cfg_set_node_count(&_cfg_k, 4U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 1U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 2U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 1U, 3U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 2U, 3U));
    ZLANG_CHECK(context, zlang_cfg_reachable(&_cfg_k, 0U, _visited_k, ZLANG_CFG_MAX_NODES));
    ZLANG_CHECK(context, _visited_k[0U] && _visited_k[1U] && _visited_k[2U] && _visited_k[3U]);
}

static void cfg_reachability_terminates_on_cycle(zlang_test_context_t *const context) {
    zlang_cfg_t _cfg_k;
    bool _visited_k[ZLANG_CFG_MAX_NODES];
    zlang_cfg_init(&_cfg_k);
    ZLANG_CHECK(context, zlang_cfg_set_node_count(&_cfg_k, 3U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 1U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 1U, 2U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 2U, 0U));
    ZLANG_CHECK(context, zlang_cfg_reachable(&_cfg_k, 0U, _visited_k, ZLANG_CFG_MAX_NODES));
    ZLANG_CHECK(context, _visited_k[0U] && _visited_k[1U] && _visited_k[2U]);
}

static void cfg_postdominators_include_exit(zlang_test_context_t *const context) {
    zlang_cfg_t _cfg_k;
    bool _reachable_k[ZLANG_CFG_MAX_NODES];
    uint64_t _postdominators_k[ZLANG_CFG_MAX_NODES][ZLANG_CFG_WORDS];
    memset(_reachable_k, 0, sizeof(_reachable_k));
    zlang_cfg_init(&_cfg_k);
    ZLANG_CHECK(context, zlang_cfg_set_node_count(&_cfg_k, 3U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 1U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 1U, 2U));
    ZLANG_CHECK(context, zlang_cfg_reachable(&_cfg_k, 0U, _reachable_k, ZLANG_CFG_MAX_NODES));
    ZLANG_CHECK(context, zlang_cfg_postdominators(&_cfg_k, _reachable_k, _postdominators_k));
    ZLANG_CHECK(context, zlang_bitset_has(_postdominators_k[0U], 2U));
    ZLANG_CHECK(context, zlang_bitset_has(_postdominators_k[1U], 2U));
    ZLANG_CHECK(context, zlang_bitset_has(_postdominators_k[2U], 2U));
}

static void cfg_postdominators_branch_merge(zlang_test_context_t *const context) {
    zlang_cfg_t _cfg_k;
    bool _reachable_k[ZLANG_CFG_MAX_NODES];
    uint64_t _postdominators_k[ZLANG_CFG_MAX_NODES][ZLANG_CFG_WORDS];
    memset(_reachable_k, 0, sizeof(_reachable_k));
    zlang_cfg_init(&_cfg_k);
    ZLANG_CHECK(context, zlang_cfg_set_node_count(&_cfg_k, 4U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 1U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 2U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 1U, 3U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 2U, 3U));
    ZLANG_CHECK(context, zlang_cfg_reachable(&_cfg_k, 0U, _reachable_k, ZLANG_CFG_MAX_NODES));
    ZLANG_CHECK(context, zlang_cfg_postdominators(&_cfg_k, _reachable_k, _postdominators_k));
    ZLANG_CHECK(context, zlang_bitset_has(_postdominators_k[0U], 3U));
    ZLANG_CHECK(context, !zlang_bitset_has(_postdominators_k[0U], 1U));
    bitset_is(context, _postdominators_k[3U], 3U, true);
}

static void cfg_postdominators_cycle_terminates(zlang_test_context_t *const context) {
    zlang_cfg_t _cfg_k;
    bool _reachable_k[ZLANG_CFG_MAX_NODES];
    uint64_t _postdominators_k[ZLANG_CFG_MAX_NODES][ZLANG_CFG_WORDS];
    memset(_reachable_k, 0, sizeof(_reachable_k));
    zlang_cfg_init(&_cfg_k);
    ZLANG_CHECK(context, zlang_cfg_set_node_count(&_cfg_k, 3U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 1U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 1U, 2U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 2U, 1U));
    ZLANG_CHECK(context, zlang_cfg_reachable(&_cfg_k, 0U, _reachable_k, ZLANG_CFG_MAX_NODES));
    ZLANG_CHECK(context, zlang_cfg_postdominators(&_cfg_k, _reachable_k, _postdominators_k));
    ZLANG_CHECK(context, zlang_bitset_count(_postdominators_k[0U]) > 0U);
}

static void cfg_dominators_chain(zlang_test_context_t *const context) {
    zlang_cfg_t _cfg_k;
    bool _reachable_k[ZLANG_CFG_MAX_NODES];
    uint64_t _dominators_k[ZLANG_CFG_MAX_NODES][ZLANG_CFG_WORDS];
    memset(_reachable_k, 0, sizeof(_reachable_k));
    zlang_cfg_init(&_cfg_k);
    ZLANG_CHECK(context, zlang_cfg_set_node_count(&_cfg_k, 3U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 1U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 1U, 2U));
    ZLANG_CHECK(context, zlang_cfg_reachable(&_cfg_k, 0U, _reachable_k, ZLANG_CFG_MAX_NODES));
    ZLANG_CHECK(context, zlang_cfg_dominators(&_cfg_k, _reachable_k, _dominators_k));
    bitset_is(context, _dominators_k[0U], 0U, true);
    bitset_is(context, _dominators_k[1U], 0U, true);
    bitset_is(context, _dominators_k[2U], 1U, true);
    bitset_is(context, _dominators_k[2U], 0U, true);
}

static void cfg_dominators_branch_merge(zlang_test_context_t *const context) {
    zlang_cfg_t _cfg_k;
    bool _reachable_k[ZLANG_CFG_MAX_NODES];
    uint64_t _dominators_k[ZLANG_CFG_MAX_NODES][ZLANG_CFG_WORDS];
    memset(_reachable_k, 0, sizeof(_reachable_k));
    zlang_cfg_init(&_cfg_k);
    ZLANG_CHECK(context, zlang_cfg_set_node_count(&_cfg_k, 4U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 1U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 0U, 2U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 1U, 3U));
    ZLANG_CHECK(context, zlang_cfg_add_edge(&_cfg_k, 2U, 3U));
    ZLANG_CHECK(context, zlang_cfg_reachable(&_cfg_k, 0U, _reachable_k, ZLANG_CFG_MAX_NODES));
    ZLANG_CHECK(context, zlang_cfg_dominators(&_cfg_k, _reachable_k, _dominators_k));
    bitset_is(context, _dominators_k[3U], 0U, true);
    bitset_is(context, _dominators_k[3U], 1U, false);
    bitset_is(context, _dominators_k[3U], 2U, false);
}

#define ZLANG_TEST_CASE(name) {#name, name},
static const zlang_test_case_t cases_k[] = {
#include "test_cases.h"
};
#undef ZLANG_TEST_CASE

int main(const int argc, char **const argv) {
    return zlang_test_main(argc, argv, "zlang.ownership", cases_k,
                           sizeof(cases_k) / sizeof(cases_k[0]));
}
