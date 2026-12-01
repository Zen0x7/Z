#include "zlang/compiler/certificate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ZLANG_CERTIFICATE_MAX_MESSAGE 256U
#define ZLANG_CERTIFICATE_MAX_FIELD 256U

static bool zlang_certificate_set_message(char *message, size_t capacity, const char *text) {
    if (message == NULL || capacity == 0U || text == NULL) {
        return false;
    }
    const size_t _length_k = strlen(text);
    if (_length_k >= capacity) {
        return false;
    }
    memcpy(message, text, _length_k + 1U);
    return true;
}

static uint64_t zlang_certificate_rotl64(uint64_t value, unsigned shift) {
    const uint64_t _low_k = value & ((UINT64_MAX >> shift));
    return (_low_k << shift) | (value >> (64U - shift));
}

uint64_t zlang_certificate_hash(const char *bytes, size_t length) {
    uint64_t _hash_k = 0x811C9DC5ULL;
    for (size_t _index_k = 0U; _index_k < length; ++_index_k) {
        const uint64_t _byte_k = (uint64_t)(unsigned char)bytes[_index_k];
        _hash_k = zlang_certificate_rotl64(_hash_k ^ _byte_k, 7U) ^ (_byte_k << 17U);
    }
    return zlang_certificate_rotl64(_hash_k, 13U) ^ zlang_certificate_rotl64(_hash_k, 29U);
}

static bool zlang_certificate_escape(const char *value, char *output, size_t capacity) {
    if (value == NULL || output == NULL || capacity == 0U) {
        return false;
    }
    size_t _length_k = 0U;
    for (const char *_cursor_k = value; *_cursor_k != '\0'; ++_cursor_k) {
        const char _character_k = *_cursor_k;
        const char *_replacement_k = NULL;
        switch (_character_k) {
        case '"':
            _replacement_k = "\\\"";
            break;
        case '\\':
            _replacement_k = "\\\\";
            break;
        case '\n':
            _replacement_k = "\\n";
            break;
        case '\r':
            _replacement_k = "\\r";
            break;
        case '\t':
            _replacement_k = "\\t";
            break;
        default:
            break;
        }
        const size_t _written_k = _replacement_k != NULL ? strlen(_replacement_k) : 1U;
        if (_length_k + _written_k + 1U >= capacity) {
            return false;
        }
        if (_replacement_k != NULL) {
            memcpy(output + _length_k, _replacement_k, _written_k);
            _length_k += _written_k;
        } else {
            output[_length_k++] = _character_k;
        }
    }
    output[_length_k] = '\0';
    return true;
}

static bool zlang_certificate_write_string(FILE *stream, const char *value) {
    char _escaped_k[ZLANG_CERTIFICATE_MAX_FIELD];
    return zlang_certificate_escape(value, _escaped_k, sizeof(_escaped_k)) &&
           fputc('"', stream) != EOF && fputs(_escaped_k, stream) != EOF &&
           fputc('"', stream) != EOF;
}

static size_t zlang_certificate_count_releases(const char *c_source) {
    static const char *const markers_k[] = {"zlang_heap_release(", "zlang_shared_release("};
    size_t _count_k = 0U;
    for (size_t _marker = 0U; _marker < sizeof(markers_k) / sizeof(markers_k[0U]); ++_marker) {
        const char *_cursor_k = c_source;
        const size_t _length_k = strlen(markers_k[_marker]);
        while ((_cursor_k = strstr(_cursor_k, markers_k[_marker])) != NULL) {
            ++_count_k;
            _cursor_k += _length_k;
        }
    }
    return _count_k;
}

bool zlang_certificate_write(const char *path, const char *source_file, const char *c_source,
                             const zlang_lifetime_plan_t *plan, char *message, size_t capacity) {
    if (path == NULL || source_file == NULL || c_source == NULL || plan == NULL) {
        return false;
    }
    /* A unit whose heap declarations live outside a function (top-level statements that become the
       synthetic main) has no owners in the plan, so the certificate would claim completeness while
       the emitted C still releases. Refuse instead of proving nothing. */
    const size_t _emitted_k = zlang_certificate_count_releases(c_source);
    if (_emitted_k > 0U && plan->release_count_ == 0U) {
        (void)zlang_certificate_set_message(
            message, capacity,
            "the emitted C performs more heap releases than the lifetime plan describes; "
            "declare heap values inside a function to certify this unit");
        return false;
    }
    FILE *const _stream_k = fopen(path, "wb");
    if (_stream_k == NULL) {
        return false;
    }
    bool _ok_k = fprintf(_stream_k,
                         "{\n  \"schema\": %u,\n  \"toolchain\": ", ZLANG_CERTIFICATE_SCHEMA) >= 0;
    _ok_k = _ok_k && zlang_certificate_write_string(_stream_k, ZLANG_CERTIFICATE_TOOLCHAIN);
    _ok_k = _ok_k && fprintf(_stream_k, ",\n  \"language\": ") >= 0;
    _ok_k = _ok_k && zlang_certificate_write_string(_stream_k, ZLANG_CERTIFICATE_LANGUAGE);
    _ok_k = _ok_k && fprintf(_stream_k, ",\n  \"algorithm\": ") >= 0;
    _ok_k = _ok_k && zlang_certificate_write_string(_stream_k, ZLANG_CERTIFICATE_HASH_ALGORITHM);
    _ok_k = _ok_k &&
            fprintf(_stream_k,
                    ",\n  \"source_hash\": \"%016llx\",\n"
                    "  \"c_hash\": \"%016llx\",\n  \"owners\": [\n",
                    (unsigned long long)zlang_certificate_hash(source_file, strlen(source_file)),
                    (unsigned long long)zlang_certificate_hash(c_source, strlen(c_source))) >= 0;
    for (size_t _index_k = 0U; _ok_k && _index_k < plan->owner_count_; ++_index_k) {
        const zlang_lifetime_owner_t *const _owner_k = &plan->owners_[_index_k];
        _ok_k = fprintf(_stream_k, "    {\"id\": %u, \"owner\": %zu, \"field\": ", _owner_k->id_,
                        _index_k) >= 0;
        _ok_k = _ok_k && zlang_certificate_write_string(
                             _stream_k, _owner_k->field_name_ != NULL ? _owner_k->field_name_ : "");
        _ok_k = _ok_k && fprintf(_stream_k, ", \"function\": ") >= 0;
        _ok_k = _ok_k &&
                zlang_certificate_write_string(_stream_k, _owner_k->function_ != NULL &&
                                                                  _owner_k->function_->name_ != NULL
                                                              ? _owner_k->function_->name_
                                                              : "");
        _ok_k = _ok_k && fprintf(_stream_k, ", \"domain\": %d, \"shared\": %d, \"native\": %d}%s\n",
                                 (int)_owner_k->domain_, (int)_owner_k->is_shared_,
                                 (int)_owner_k->native_transferred_,
                                 _index_k + 1U < plan->owner_count_ ? "," : "") >= 0;
    }
    _ok_k = _ok_k && fprintf(_stream_k, "  ], \"releases\": [\n") >= 0;
    for (size_t _index_k = 0U; _ok_k && _index_k < plan->release_count_; ++_index_k) {
        const zlang_lifetime_release_t *const _release_k = &plan->releases_[_index_k];
        /* A release attached to a `return` is terminal: nothing is reachable after it, which the
           reachability check needs to know. */
        const int _terminal_k = _release_k->statement_ != NULL &&
                                        _release_k->statement_->kind_ == zlang_statement_return_
                                    ? 1
                                    : 0;
        _ok_k = fprintf(_stream_k,
                        "    {\"owner\": %zu, \"line\": %u, \"fallthrough\": %d, \"mask\": %u, "
                        "\"block\": %u, \"value\": %u, \"node\": %u, \"terminal\": %d}%s\n",
                        _release_k->owner_index_,
                        _release_k->statement_ != NULL ? _release_k->statement_->line_ : 0U,
                        (int)_release_k->is_fallthrough_, _release_k->mask_, _release_k->block_id_,
                        _release_k->value_id_, _release_k->block_id_, _terminal_k,
                        _index_k + 1U < plan->release_count_ ? "," : "") >= 0;
    }
    _ok_k = _ok_k && fprintf(_stream_k, "  ], \"summaries\": [\n") >= 0;
    for (size_t _index_k = 0U; _ok_k && _index_k < plan->summary_count_; ++_index_k) {
        const zlang_lifetime_summary_t *const _summary_k = &plan->summaries_[_index_k];
        _ok_k = fprintf(_stream_k, "    {\"function\": \"%s\", \"mask\": %u, \"valid\": %d}%s\n",
                        _summary_k->function_ != NULL && _summary_k->function_->name_ != NULL
                            ? _summary_k->function_->name_
                            : "",
                        _summary_k->mask_, (int)_summary_k->valid_,
                        _index_k + 1U < plan->summary_count_ ? "," : "") >= 0;
    }
    _ok_k = _ok_k && fprintf(_stream_k, "  ], \"specializations\": [\n") >= 0;
    for (size_t _index_k = 0U; _ok_k && _index_k < plan->specialization_key_count_; ++_index_k) {
        const zlang_lifetime_specialization_key_t *const _key_k =
            &plan->specialization_keys_[_index_k];
        char _key_text_k[512];
        const bool _key_ok_k =
            zlang_lifetime_specialization_key_text(_key_k, _key_text_k, sizeof(_key_text_k));
        _ok_k = _key_ok_k && fprintf(_stream_k, "    {\"key\": ") >= 0;
        _ok_k = _ok_k && zlang_certificate_write_string(_stream_k, _key_text_k);
        _ok_k = _ok_k && fprintf(_stream_k, "}%s\n",
                                 _index_k + 1U < plan->specialization_key_count_ ? "," : "") >= 0;
    }
    char _cfg[192];
    (void)snprintf(_cfg, sizeof(_cfg),
                   "  ], \"cfg\": {\"nodes\": %zu, \"edges\": %zu, \"postdominators\": %zu, "
                   "\"exits\": %zu, \"complete\": %d, \"pairs\": [",
                   plan->cfg_node_count_, plan->cfg_edge_count_, plan->postdominator_count_,
                   plan->exit_count_, (int)plan->cfg_edges_complete_);
    _ok_k = _ok_k && fputs(_cfg, _stream_k) != EOF;
    for (size_t _edge_k = 0U; _ok_k && _edge_k < plan->cfg_edge_record_count_; ++_edge_k) {
        _ok_k = fprintf(_stream_k, "%s[%u,%u]", _edge_k == 0U ? "" : ",",
                        (unsigned int)plan->cfg_edges_[_edge_k][0U],
                        (unsigned int)plan->cfg_edges_[_edge_k][1U]) >= 0;
    }
    _ok_k = _ok_k && fputs("]}\n}\n", _stream_k) != EOF;
    return fclose(_stream_k) == 0 && _ok_k;
}

static char *zlang_certificate_read_file(const char *path, size_t *length) {
    FILE *const _stream_k = fopen(path, "rb");
    if (_stream_k == NULL || length == NULL) {
        return NULL;
    }
    if (fseek(_stream_k, 0L, SEEK_END) != 0) {
        (void)fclose(_stream_k);
        return NULL;
    }
    const long _size_k = ftell(_stream_k);
    if (_size_k < 0 || fseek(_stream_k, 0L, SEEK_SET) != 0) {
        (void)fclose(_stream_k);
        return NULL;
    }
    char *const _buffer_k = (char *)malloc((size_t)_size_k + 1U);
    if (_buffer_k == NULL) {
        (void)fclose(_stream_k);
        return NULL;
    }
    const size_t _read_k = fread(_buffer_k, 1U, (size_t)_size_k, _stream_k);
    const bool _failed_k = ferror(_stream_k) != 0;
    (void)fclose(_stream_k);
    if (_failed_k || _read_k != (size_t)_size_k) {
        free(_buffer_k);
        return NULL;
    }
    _buffer_k[_read_k] = '\0';
    *length = _read_k;
    return _buffer_k;
}

static bool zlang_certificate_field_u64(const char *document, const char *name, uint64_t *value) {
    char _needle_k[ZLANG_CERTIFICATE_MAX_FIELD];
    const int _written_k = snprintf(_needle_k, sizeof(_needle_k), "\"%s\": ", name);
    if (_written_k < 0 || (size_t)_written_k >= sizeof(_needle_k)) {
        return false;
    }
    const char *_cursor_k = strstr(document, _needle_k);
    if (_cursor_k == NULL) {
        return false;
    }
    _cursor_k += strlen(_needle_k);
    uint64_t _parsed_k = 0U;
    size_t _digits_k = 0U;
    while (*_cursor_k >= '0' && *_cursor_k <= '9') {
        if (_parsed_k > (UINT64_MAX - (uint64_t)(*_cursor_k - '0')) / 10U) {
            return false;
        }
        _parsed_k = _parsed_k * 10U + (uint64_t)(*_cursor_k - '0');
        ++_cursor_k;
        ++_digits_k;
    }
    if (_digits_k == 0U || value == NULL) {
        return false;
    }
    *value = _parsed_k;
    return true;
}

static bool zlang_certificate_field_hex(const char *document, const char *name, uint64_t *value) {
    char _needle_k[ZLANG_CERTIFICATE_MAX_FIELD];
    const int _written_k = snprintf(_needle_k, sizeof(_needle_k), "\"%s\": \"", name);
    if (_written_k < 0 || (size_t)_written_k >= sizeof(_needle_k)) {
        return false;
    }
    const char *_cursor_k = strstr(document, _needle_k);
    if (_cursor_k == NULL) {
        return false;
    }
    _cursor_k += strlen(_needle_k);
    uint64_t _parsed_k = 0U;
    for (size_t _digit_k = 0U; _digit_k < 16U; ++_digit_k) {
        const char _character_k = _cursor_k[_digit_k];
        uint64_t _nibble_k = 0U;
        if (_character_k >= '0' && _character_k <= '9') {
            _nibble_k = (uint64_t)(_character_k - '0');
        } else if (_character_k >= 'a' && _character_k <= 'f') {
            _nibble_k = (uint64_t)(unsigned int)(_character_k - 'a' + 10);
        } else {
            return false;
        }
        _parsed_k = (_parsed_k << 4U) | _nibble_k;
    }
    if (_cursor_k[16U] != '"' || value == NULL) {
        return false;
    }
    *value = _parsed_k;
    return true;
}

static size_t zlang_certificate_count_key(const char *document, const char *key) {
    char _needle_k[ZLANG_CERTIFICATE_MAX_FIELD];
    const int _written_k = snprintf(_needle_k, sizeof(_needle_k), "\"%s\": ", key);
    if (_written_k < 0 || (size_t)_written_k >= sizeof(_needle_k)) {
        return 0U;
    }
    size_t _count_k = 0U;
    const char *_cursor_k = document;
    while ((_cursor_k = strstr(_cursor_k, _needle_k)) != NULL) {
        ++_count_k;
        _cursor_k += strlen(_needle_k);
    }
    return _count_k;
}

static bool zlang_certificate_ok_ids(const char *document, const char *key, size_t count,
                                     size_t limit) {
    char _needle_k[ZLANG_CERTIFICATE_MAX_FIELD];
    const int _written_k = snprintf(_needle_k, sizeof(_needle_k), "\"%s\": ", key);
    if (_written_k < 0 || (size_t)_written_k >= sizeof(_needle_k)) {
        return false;
    }
    bool _seen_k[ZLANG_LIFETIME_MAX_OWNERS];
    memset(_seen_k, 0, sizeof(_seen_k));
    size_t _count_k = 0U;
    const char *_cursor_k = document;
    while ((_cursor_k = strstr(_cursor_k, _needle_k)) != NULL) {
        _cursor_k += strlen(_needle_k);
        uint64_t _value_k = 0U;
        size_t _digits_k = 0U;
        while (*_cursor_k >= '0' && *_cursor_k <= '9') {
            _value_k = _value_k * 10U + (uint64_t)(*_cursor_k - '0');
            ++_cursor_k;
            ++_digits_k;
        }
        if (_digits_k == 0U || _value_k == 0U || _value_k >= limit ||
            _value_k >= ZLANG_LIFETIME_MAX_OWNERS || _seen_k[_value_k]) {
            return false;
        }
        _seen_k[_value_k] = true;
        ++_count_k;
    }
    return _count_k == count;
}

static bool zlang_certificate_ok_release_owners(const char *document, size_t owner_count,
                                                size_t release_count) {
    const char *_cursor_k = strstr(document, "\"releases\": [");
    if (_cursor_k == NULL) {
        return false;
    }
    size_t _count_k = 0U;
    _cursor_k = strstr(_cursor_k, "\"owner\": ");
    while (_cursor_k != NULL) {
        _cursor_k += strlen("\"owner\": ");
        uint64_t _value_k = 0U;
        size_t _digits_k = 0U;
        while (*_cursor_k >= '0' && *_cursor_k <= '9') {
            _value_k = _value_k * 10U + (uint64_t)(*_cursor_k - '0');
            ++_cursor_k;
            ++_digits_k;
        }
        if (_digits_k == 0U || _value_k >= owner_count) {
            return false;
        }
        ++_count_k;
        _cursor_k = strstr(_cursor_k, "\"owner\": ");
    }
    return _count_k == release_count;
}

static bool zlang_certificate_ok_values(const char *document, const char *key, size_t count,
                                        uint64_t limit) {
    char _needle_k[ZLANG_CERTIFICATE_MAX_FIELD];
    const int _written_k = snprintf(_needle_k, sizeof(_needle_k), "\"%s\": ", key);
    if (_written_k < 0 || (size_t)_written_k >= sizeof(_needle_k)) {
        return false;
    }
    size_t _count_k = 0U;
    const char *_cursor_k = document;
    while ((_cursor_k = strstr(_cursor_k, _needle_k)) != NULL) {
        _cursor_k += strlen(_needle_k);
        uint64_t _value_k = 0U;
        size_t _digits_k = 0U;
        while (*_cursor_k >= '0' && *_cursor_k <= '9') {
            _value_k = _value_k * 10U + (uint64_t)(*_cursor_k - '0');
            ++_cursor_k;
            ++_digits_k;
        }
        if (_digits_k == 0U || _value_k == 0U || _value_k > limit) {
            return false;
        }
        ++_count_k;
    }
    return _count_k == count;
}

static bool zlang_certificate_ok_summaries(const char *document, size_t count) {
    size_t _valid_k = 0U;
    const char *_cursor_k = document;
    while ((_cursor_k = strstr(_cursor_k, "\"valid\": ")) != NULL) {
        _cursor_k += strlen("\"valid\": ");
        if (*_cursor_k != '1') {
            return false;
        }
        ++_valid_k;
    }
    return _valid_k == count;
}

static bool zlang_certificate_ok_keys(const char *document, size_t count) {
    char _seen_k[64][160];
    size_t _seen_count_k = 0U;
    const char *_cursor_k = document;
    while ((_cursor_k = strstr(_cursor_k, "\"key\": \"")) != NULL) {
        _cursor_k += strlen("\"key\": \"");
        const char *const _end_k = strchr(_cursor_k, '"');
        if (_end_k == NULL || _seen_count_k >= 64U) {
            return false;
        }
        const size_t _length_k = (size_t)(_end_k - _cursor_k);
        if (_length_k == 0U || _length_k >= sizeof(_seen_k[0U])) {
            return false;
        }
        for (size_t _index_k = 0U; _index_k < _seen_count_k; ++_index_k) {
            if (strlen(_seen_k[_index_k]) == _length_k &&
                memcmp(_seen_k[_index_k], _cursor_k, _length_k) == 0) {
                return false;
            }
        }
        memcpy(_seen_k[_seen_count_k], _cursor_k, _length_k);
        _seen_k[_seen_count_k][_length_k] = '\0';
        ++_seen_count_k;
        _cursor_k = _end_k + 1U;
    }
    return _seen_count_k == count;
}

#define ZLANG_CERTIFICATE_MAX_PAIRS 640U
#define ZLANG_CERTIFICATE_MAX_RELEASE_NODES 256U

typedef struct zlang_certificate_cfg_t {
    uint16_t pairs_[ZLANG_CERTIFICATE_MAX_PAIRS][2U];
    size_t pair_count_;
    size_t node_count_;
    bool complete_;
} zlang_certificate_cfg_t;

static bool zlang_certificate_reachable(const zlang_certificate_cfg_t *cfg, size_t from,
                                        size_t to) {
    if (!cfg->complete_ || from >= cfg->node_count_ || to >= cfg->node_count_) {
        return false;
    }
    bool _seen_k[ZLANG_LIFETIME_MAX_CFG_EDGES];
    memset(_seen_k, 0, sizeof(_seen_k));
    size_t _stack_k[ZLANG_LIFETIME_MAX_CFG_EDGES];
    size_t _count_k = 0U;
    _stack_k[_count_k++] = from;
    _seen_k[from] = true;
    while (_count_k > 0U) {
        const size_t _node_k = _stack_k[--_count_k];
        if (_node_k == to) {
            return true;
        }
        for (size_t _pair_k = 0U; _pair_k < cfg->pair_count_; ++_pair_k) {
            if (cfg->pairs_[_pair_k][0U] != _node_k) {
                continue;
            }
            const size_t _next_k = cfg->pairs_[_pair_k][1U];
            if (_next_k >= cfg->node_count_ || _next_k >= ZLANG_LIFETIME_MAX_CFG_EDGES ||
                _seen_k[_next_k]) {
                continue;
            }
            _seen_k[_next_k] = true;
            _stack_k[_count_k++] = _next_k;
        }
    }
    return false;
}

static bool zlang_certificate_read_cfg(const char *document, zlang_certificate_cfg_t *cfg) {
    uint64_t _nodes_k = 0U;
    uint64_t _complete_k = 0U;
    /* An empty graph is valid: a program without heap owners has no nodes and no releases to prove.
       A graph that claims to be incomplete still fails closed below. */
    if (!zlang_certificate_field_u64(document, "nodes", &_nodes_k) ||
        !zlang_certificate_field_u64(document, "complete", &_complete_k) ||
        _nodes_k > ZLANG_LIFETIME_MAX_CFG_EDGES) {
        return false;
    }
    cfg->node_count_ = (size_t)_nodes_k;
    cfg->complete_ = _complete_k != 0U;
    cfg->pair_count_ = 0U;
    const char *_cursor_k = strstr(document, "\"pairs\": [");
    if (_cursor_k == NULL) {
        return false;
    }
    _cursor_k += strlen("\"pairs\": [");
    while (*_cursor_k == '[') {
        ++_cursor_k;
        uint64_t _from_k = 0U;
        uint64_t _to_k = 0U;
        size_t _digits_k = 0U;
        while (*_cursor_k >= '0' && *_cursor_k <= '9') {
            _from_k = _from_k * 10U + (uint64_t)(*_cursor_k - '0');
            ++_cursor_k;
            ++_digits_k;
        }
        if (_digits_k == 0U || *_cursor_k != ',') {
            return false;
        }
        ++_cursor_k;
        _digits_k = 0U;
        while (*_cursor_k >= '0' && *_cursor_k <= '9') {
            _to_k = _to_k * 10U + (uint64_t)(*_cursor_k - '0');
            ++_cursor_k;
            ++_digits_k;
        }
        if (_digits_k == 0U || *_cursor_k != ']' || _from_k >= _nodes_k || _to_k >= _nodes_k ||
            cfg->pair_count_ >= ZLANG_CERTIFICATE_MAX_PAIRS) {
            return false;
        }
        cfg->pairs_[cfg->pair_count_][0U] = (uint16_t)_from_k;
        cfg->pairs_[cfg->pair_count_][1U] = (uint16_t)_to_k;
        ++cfg->pair_count_;
        ++_cursor_k;
        if (*_cursor_k != ',') {
            break;
        }
        ++_cursor_k;
    }
    return true;
}

static bool zlang_certificate_read_release_nodes(const char *document, uint16_t *nodes,
                                                 size_t *count, size_t capacity) {
    const char *_cursor_k = strstr(document, "\"releases\": [");
    if (_cursor_k == NULL) {
        return false;
    }
    *count = 0U;
    _cursor_k = strstr(_cursor_k, "\"node\": ");
    while (_cursor_k != NULL) {
        _cursor_k += strlen("\"node\": ");
        uint64_t _node_k = 0U;
        size_t _digits_k = 0U;
        while (*_cursor_k >= '0' && *_cursor_k <= '9') {
            _node_k = _node_k * 10U + (uint64_t)(*_cursor_k - '0');
            ++_cursor_k;
            ++_digits_k;
        }
        if (_digits_k == 0U || _node_k > UINT16_MAX || *count >= capacity) {
            return false;
        }
        nodes[(*count)++] = (uint16_t)_node_k;
        _cursor_k = strstr(_cursor_k, "\"node\": ");
    }
    return true;
}

/* Marks the releases attached to a `return`: the reachability check must not continue past them. */
static bool zlang_certificate_read_release_terminals(const char *document, bool *terminals,
                                                     size_t *count, size_t capacity) {
    const char *_cursor_k = strstr(document, "\"releases\": [");
    if (_cursor_k == NULL) {
        return false;
    }
    *count = 0U;
    _cursor_k = strstr(_cursor_k, "\"terminal\": ");
    while (_cursor_k != NULL) {
        _cursor_k += strlen("\"terminal\": ");
        if (*_cursor_k != '0' && *_cursor_k != '1') {
            return false;
        }
        if (*count >= capacity) {
            return false;
        }
        terminals[(*count)++] = *_cursor_k == '1';
        _cursor_k = strstr(_cursor_k, "\"terminal\": ");
    }
    return true;
}

static bool zlang_certificate_read_release_owners(const char *document, size_t *owners,
                                                  size_t *count, size_t capacity) {
    const char *_cursor_k = strstr(document, "\"releases\": [");
    if (_cursor_k == NULL) {
        return false;
    }
    *count = 0U;
    _cursor_k = strstr(_cursor_k, "\"owner\": ");
    while (_cursor_k != NULL) {
        _cursor_k += strlen("\"owner\": ");
        uint64_t _owner_k = 0U;
        size_t _digits_k = 0U;
        while (*_cursor_k >= '0' && *_cursor_k <= '9') {
            _owner_k = _owner_k * 10U + (uint64_t)(*_cursor_k - '0');
            ++_cursor_k;
            ++_digits_k;
        }
        if (_digits_k == 0U || *count >= capacity) {
            return false;
        }
        owners[(*count)++] = (size_t)_owner_k;
        _cursor_k = strstr(_cursor_k, "\"owner\": ");
    }
    return true;
}

bool zlang_certificate_verify_buffers(const char *certificate, size_t certificate_length,
                                      const char *source, size_t source_length,
                                      const char *c_source, size_t c_length, char *message,
                                      size_t capacity) {
    if (!zlang_certificate_set_message(message, capacity, "certificate verification failed")) {
        return false;
    }
    if (certificate == NULL || source == NULL || c_source == NULL) {
        return false;
    }
    if (memchr(certificate, '\0', certificate_length) != NULL ||
        memchr(source, '\0', source_length) != NULL || memchr(c_source, '\0', c_length) != NULL) {
        (void)zlang_certificate_set_message(message, capacity, "certificate input is not text");
        return false;
    }
    const char *const _certificate_k = certificate;
    const char *const _source_k = source;
    const char *const _c_k = c_source;
    const size_t _source_length_k = source_length;
    const size_t _c_length_k = c_length;
    uint64_t _schema_k = 0U;
    uint64_t _source_hash_k = 0U;
    uint64_t _c_hash_k = 0U;
    uint64_t _nodes_k = 0U;
    uint64_t _edges_k = 0U;
    uint64_t _postdominators_k = 0U;
    uint64_t _exits_k = 0U;
    bool _valid_k =
        zlang_certificate_field_u64(_certificate_k, "schema", &_schema_k) &&
        _schema_k == ZLANG_CERTIFICATE_SCHEMA &&
        zlang_certificate_field_hex(_certificate_k, "source_hash", &_source_hash_k) &&
        zlang_certificate_field_hex(_certificate_k, "c_hash", &_c_hash_k) &&
        _source_hash_k == zlang_certificate_hash(_source_k, _source_length_k) &&
        _c_hash_k == zlang_certificate_hash(_c_k, _c_length_k) &&
        zlang_certificate_field_u64(_certificate_k, "nodes", &_nodes_k) &&
        zlang_certificate_field_u64(_certificate_k, "edges", &_edges_k) &&
        zlang_certificate_field_u64(_certificate_k, "postdominators", &_postdominators_k) &&
        zlang_certificate_field_u64(_certificate_k, "exits", &_exits_k) &&
        _nodes_k <= ZLANG_LIFETIME_MAX_ACTIONS && _exits_k <= _nodes_k;
    if (_valid_k) {
        const size_t _owner_count_k = zlang_certificate_count_key(_certificate_k, "id");
        const size_t _release_count_k = zlang_certificate_count_key(_certificate_k, "fallthrough");
        const size_t _summary_count_k = zlang_certificate_count_key(_certificate_k, "valid");
        const size_t _specialization_count_k = zlang_certificate_count_key(_certificate_k, "key");
        _valid_k =
            _owner_count_k <= ZLANG_LIFETIME_MAX_OWNERS &&
            _release_count_k <= ZLANG_LIFETIME_MAX_ACTIONS && _summary_count_k <= 64U &&
            _specialization_count_k <= ZLANG_LIFETIME_MAX_SPECIALIZATIONS &&
            zlang_certificate_ok_ids(_certificate_k, "id", _owner_count_k, _owner_count_k + 1U) &&
            zlang_certificate_ok_release_owners(_certificate_k, _owner_count_k, _release_count_k) &&
            zlang_certificate_ok_values(_certificate_k, "block", _release_count_k, _nodes_k) &&
            zlang_certificate_ok_values(_certificate_k, "value", _release_count_k,
                                        _owner_count_k) &&
            zlang_certificate_ok_summaries(_certificate_k, _summary_count_k) &&
            zlang_certificate_ok_keys(_certificate_k, _specialization_count_k);
    }
    bool _specific_reason_k = false;
    if (_valid_k) {
        /* Re-derive the control-flow graph from the certificate and prove that no execution
           path performs two releases of the same owner. */
        zlang_certificate_cfg_t _cfg_k;
        memset(&_cfg_k, 0, sizeof(_cfg_k));
        uint16_t _release_nodes_k[ZLANG_CERTIFICATE_MAX_RELEASE_NODES];
        size_t _release_node_count_k = 0U;
        size_t _release_owner_of_k[ZLANG_CERTIFICATE_MAX_RELEASE_NODES];
        size_t _release_owner_count_k = 0U;
        bool _release_terminal_k[ZLANG_CERTIFICATE_MAX_RELEASE_NODES] = {false};
        size_t _release_terminal_count_k = 0U;
        _valid_k = zlang_certificate_read_cfg(_certificate_k, &_cfg_k) &&
                   zlang_certificate_read_release_nodes(_certificate_k, _release_nodes_k,
                                                        &_release_node_count_k,
                                                        ZLANG_CERTIFICATE_MAX_RELEASE_NODES) &&
                   zlang_certificate_read_release_owners(_certificate_k, _release_owner_of_k,
                                                         &_release_owner_count_k,
                                                         ZLANG_CERTIFICATE_MAX_RELEASE_NODES) &&
                   zlang_certificate_read_release_terminals(_certificate_k, _release_terminal_k,
                                                            &_release_terminal_count_k,
                                                            ZLANG_CERTIFICATE_MAX_RELEASE_NODES) &&
                   _release_node_count_k == _release_owner_count_k &&
                   _release_terminal_count_k == _release_node_count_k;
        for (size_t _index_k = 0U; _valid_k && _index_k < _release_node_count_k; ++_index_k) {
            if (_release_nodes_k[_index_k] >= _cfg_k.node_count_) {
                _valid_k = false;
            }
        }
        for (size_t _left_k = 0U; _valid_k && _left_k < _release_node_count_k; ++_left_k) {
            for (size_t _right_k = 0U; _right_k < _release_node_count_k; ++_right_k) {
                if (_left_k == _right_k ||
                    _release_owner_of_k[_left_k] != _release_owner_of_k[_right_k]) {
                    continue;
                }
                /* A release attached to a `return` cannot reach anything: the function leaves. */
                if (!_release_terminal_k[_left_k] &&
                    zlang_certificate_reachable(&_cfg_k, _release_nodes_k[_left_k],
                                                _release_nodes_k[_right_k])) {
                    (void)zlang_certificate_set_message(message, capacity,
                                                        "certificate releases an owner twice on "
                                                        "one path");
                    _specific_reason_k = true;
                    _valid_k = false;
                    break;
                }
            }
        }
        if (_valid_k && !_cfg_k.complete_) {
            (void)zlang_certificate_set_message(message, capacity,
                                                "certificate control-flow graph is incomplete");
            _specific_reason_k = true;
            _valid_k = false;
        }
    }
    if (_valid_k) {
        return zlang_certificate_set_message(message, capacity, "certificate verified");
    }
    if (!_specific_reason_k) {
        (void)zlang_certificate_set_message(message, capacity, "certificate verification failed");
    }
    return false;
}

bool zlang_certificate_verify(const char *certificate_path, const char *source_path,
                              const char *c_path, char *message, size_t capacity) {
    if (!zlang_certificate_set_message(message, capacity, "certificate verification failed")) {
        return false;
    }
    size_t _certificate_length_k = 0U;
    char *const _certificate_k =
        zlang_certificate_read_file(certificate_path, &_certificate_length_k);
    size_t _source_length_k = 0U;
    char *const _source_k = zlang_certificate_read_file(source_path, &_source_length_k);
    size_t _c_length_k = 0U;
    char *const _c_k = zlang_certificate_read_file(c_path, &_c_length_k);
    if (_certificate_k == NULL || _source_k == NULL || _c_k == NULL) {
        free(_certificate_k);
        free(_source_k);
        free(_c_k);
        (void)zlang_certificate_set_message(message, capacity, "cannot read certificate input");
        return false;
    }
    const bool _valid_k =
        zlang_certificate_verify_buffers(_certificate_k, _certificate_length_k, _source_k,
                                         _source_length_k, _c_k, _c_length_k, message, capacity);
    free(_certificate_k);
    free(_source_k);
    free(_c_k);
    return _valid_k;
}
