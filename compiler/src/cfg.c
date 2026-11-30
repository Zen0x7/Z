#include "zlang/compiler/cfg.h"

#include <string.h>

void zlang_cfg_init(zlang_cfg_t *cfg) {
    if (cfg != NULL) {
        memset(cfg, 0, sizeof(*cfg));
    }
}

bool zlang_cfg_set_node_count(zlang_cfg_t *cfg, size_t node_count) {
    if (cfg == NULL || node_count > ZLANG_CFG_MAX_NODES) {
        return false;
    }
    cfg->node_count_ = node_count;
    return true;
}

bool zlang_cfg_add_edge(zlang_cfg_t *cfg, size_t from, size_t to) {
    if (cfg == NULL || from >= cfg->node_count_ || to >= cfg->node_count_ ||
        cfg->edge_count_ >= ZLANG_CFG_MAX_EDGES) {
        return false;
    }
    cfg->edges_[cfg->edge_count_][0U] = from;
    cfg->edges_[cfg->edge_count_][1U] = to;
    ++cfg->edge_count_;
    return true;
}

size_t zlang_cfg_successor_count(const zlang_cfg_t *cfg, size_t node) {
    size_t _count_k = 0U;
    if (cfg == NULL || node >= cfg->node_count_) {
        return 0U;
    }
    for (size_t _index_k = 0U; _index_k < cfg->edge_count_; ++_index_k) {
        if (cfg->edges_[_index_k][0U] == node) {
            ++_count_k;
        }
    }
    return _count_k;
}

size_t zlang_cfg_successor(const zlang_cfg_t *cfg, size_t node, size_t index) {
    size_t _seen_k = 0U;
    if (cfg == NULL || node >= cfg->node_count_) {
        return ZLANG_CFG_MAX_NODES;
    }
    for (size_t _edge_k = 0U; _edge_k < cfg->edge_count_; ++_edge_k) {
        if (cfg->edges_[_edge_k][0U] != node) {
            continue;
        }
        if (_seen_k == index) {
            return cfg->edges_[_edge_k][1U];
        }
        ++_seen_k;
    }
    return ZLANG_CFG_MAX_NODES;
}

bool zlang_cfg_reachable(const zlang_cfg_t *cfg, size_t start, bool *visited, size_t capacity) {
    if (cfg == NULL || visited == NULL || capacity < cfg->node_count_ ||
        start >= cfg->node_count_) {
        return false;
    }
    memset(visited, 0, capacity * sizeof(bool));
    size_t _stack_k[ZLANG_CFG_MAX_NODES];
    size_t _stack_count_k = 0U;
    _stack_k[_stack_count_k++] = start;
    visited[start] = true;
    while (_stack_count_k > 0U) {
        const size_t _node_k = _stack_k[--_stack_count_k];
        const size_t _count_k = zlang_cfg_successor_count(cfg, _node_k);
        for (size_t _index_k = 0U; _index_k < _count_k; ++_index_k) {
            const size_t _next_k = zlang_cfg_successor(cfg, _node_k, _index_k);
            if (_next_k >= cfg->node_count_ || visited[_next_k]) {
                continue;
            }
            visited[_next_k] = true;
            if (_stack_count_k < ZLANG_CFG_MAX_NODES) {
                _stack_k[_stack_count_k++] = _next_k;
            }
        }
    }
    return true;
}

bool zlang_cfg_postdominators(const zlang_cfg_t *cfg, const bool *reachable,
                              uint64_t postdominators[][ZLANG_CFG_WORDS]) {
    if (cfg == NULL || postdominators == NULL || cfg->node_count_ > ZLANG_CFG_MAX_NODES) {
        return false;
    }
    for (size_t _node_k = 0U; _node_k < cfg->node_count_; ++_node_k) {
        zlang_bitset_clear(postdominators[_node_k]);
        if (!reachable || !reachable[_node_k]) {
            for (size_t _word_k = 0U; _word_k < ZLANG_CFG_WORDS; ++_word_k) {
                postdominators[_node_k][_word_k] = UINT64_MAX;
            }
            if (ZLANG_CFG_MAX_NODES % 64U != 0U) {
                const size_t _last_k = ZLANG_CFG_WORDS - 1U;
                postdominators[_node_k][_last_k] &=
                    ((uint64_t)1U << (ZLANG_CFG_MAX_NODES % 64U)) - 1U;
            }
        } else {
            zlang_bitset_set(postdominators[_node_k], _node_k);
        }
    }
    bool _changed_k = true;
    while (_changed_k) {
        _changed_k = false;
        for (size_t _node_k = 0U; _node_k < cfg->node_count_; ++_node_k) {
            if (!reachable || !reachable[_node_k] ||
                zlang_cfg_successor_count(cfg, _node_k) == 0U) {
                continue;
            }
            uint64_t _intersection_k[ZLANG_CFG_WORDS];
            for (size_t _word_k = 0U; _word_k < ZLANG_CFG_WORDS; ++_word_k) {
                _intersection_k[_word_k] = UINT64_MAX;
            }
            const size_t _count_k = zlang_cfg_successor_count(cfg, _node_k);
            for (size_t _index_k = 0U; _index_k < _count_k; ++_index_k) {
                const size_t _next_k = zlang_cfg_successor(cfg, _node_k, _index_k);
                if (_next_k >= cfg->node_count_) {
                    continue;
                }
                zlang_bitset_intersect(_intersection_k, postdominators[_next_k]);
            }
            zlang_bitset_set(_intersection_k, _node_k);
            if (!zlang_bitset_equal(_intersection_k, postdominators[_node_k])) {
                memcpy(postdominators[_node_k], _intersection_k, sizeof(_intersection_k));
                _changed_k = true;
            }
        }
    }
    return true;
}

bool zlang_cfg_dominators(const zlang_cfg_t *cfg, const bool *reachable,
                          uint64_t dominators[][ZLANG_CFG_WORDS]) {
    if (cfg == NULL || dominators == NULL || cfg->node_count_ > ZLANG_CFG_MAX_NODES) {
        return false;
    }
    zlang_cfg_t _reversed_k;
    zlang_cfg_init(&_reversed_k);
    if (!zlang_cfg_set_node_count(&_reversed_k, cfg->node_count_)) {
        return false;
    }
    for (size_t _edge_k = 0U; _edge_k < cfg->edge_count_; ++_edge_k) {
        if (!zlang_cfg_add_edge(&_reversed_k, cfg->edges_[_edge_k][1U], cfg->edges_[_edge_k][0U])) {
            return false;
        }
    }
    return zlang_cfg_postdominators(&_reversed_k, reachable, dominators);
}

void zlang_bitset_clear(uint64_t *bits) {
    if (bits != NULL) {
        memset(bits, 0, ZLANG_CFG_WORDS * sizeof(uint64_t));
    }
}

void zlang_bitset_set(uint64_t *bits, size_t index) {
    if (bits != NULL && index < ZLANG_CFG_MAX_NODES) {
        bits[index / 64U] |= (uint64_t)1U << (index % 64U);
    }
}

void zlang_bitset_clear_bit(uint64_t *bits, size_t index) {
    if (bits != NULL && index < ZLANG_CFG_MAX_NODES) {
        bits[index / 64U] &= ~((uint64_t)1U << (index % 64U));
    }
}

bool zlang_bitset_has(const uint64_t *bits, size_t index) {
    return bits != NULL && index < ZLANG_CFG_MAX_NODES &&
           (bits[index / 64U] & ((uint64_t)1U << (index % 64U))) != 0U;
}

void zlang_bitset_union(uint64_t *target, const uint64_t *source) {
    if (target == NULL || source == NULL) {
        return;
    }
    for (size_t _word_k = 0U; _word_k < ZLANG_CFG_WORDS; ++_word_k) {
        target[_word_k] |= source[_word_k];
    }
}

void zlang_bitset_intersect(uint64_t *target, const uint64_t *source) {
    if (target == NULL || source == NULL) {
        return;
    }
    for (size_t _word_k = 0U; _word_k < ZLANG_CFG_WORDS; ++_word_k) {
        target[_word_k] &= source[_word_k];
    }
}

bool zlang_bitset_equal(const uint64_t *left, const uint64_t *right) {
    if (left == NULL || right == NULL) {
        return left == right;
    }
    for (size_t _word_k = 0U; _word_k < ZLANG_CFG_WORDS; ++_word_k) {
        if (left[_word_k] != right[_word_k]) {
            return false;
        }
    }
    return true;
}

size_t zlang_bitset_count(const uint64_t *bits) {
    size_t _count_k = 0U;
    if (bits == NULL) {
        return 0U;
    }
    for (size_t _word_k = 0U; _word_k < ZLANG_CFG_WORDS; ++_word_k) {
        uint64_t _value_k = bits[_word_k];
        while (_value_k != 0U) {
            _value_k &= _value_k - 1U;
            ++_count_k;
        }
    }
    return _count_k;
}
