#ifndef ZLANG_STANDARD_STRINGS_STRINGS_H
#define ZLANG_STANDARD_STRINGS_STRINGS_H

#include "zlang/detail/inline.h"
#include "zlang/standard/result/result.h"

#if defined(ZLANG_STD_STRINGS_COMPARE)
ZLANG_STATIC_INLINE zlang_std_result_i32_status_t zlang_std_strings_compare(zlang_string_t left,
                                                                            zlang_string_t right) {
    ZLANG_STD_TIMING_BEGIN();
    return ZLANG_STD_TIMED_CALL(i32, zlang_std_result_i32(zlang_std_status_success_,
                                                          zlang_string_equal_compare(left, right)));
}
#endif

#if defined(ZLANG_STD_STRINGS_CONTAINS)
ZLANG_STATIC_INLINE zlang_std_result_bool_status_t zlang_std_strings_contains(zlang_string_t value,
                                                                              zlang_string_t part) {
    ZLANG_STD_TIMING_BEGIN();
    if ((value.data_ == NULL && value.length_ != 0U) ||
        (part.data_ == NULL && part.length_ != 0U)) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    if (part.length_ == 0U) {
        return ZLANG_STD_TIMED_CALL(bool, zlang_std_result_bool(zlang_std_status_success_, true));
    }
    if (part.length_ > value.length_) {
        return ZLANG_STD_TIMED_CALL(bool, zlang_std_result_bool(zlang_std_status_success_, false));
    }
    for (uint32_t _index = 0U; _index + part.length_ <= value.length_; ++_index) {
        bool _found_k = true;
        for (uint32_t _offset = 0U; _offset < part.length_; ++_offset) {
            if (value.data_[_index + _offset] != part.data_[_offset]) {
                _found_k = false;
                break;
            }
        }
        if (_found_k) {
            return ZLANG_STD_TIMED_CALL(bool,
                                        zlang_std_result_bool(zlang_std_status_success_, true));
        }
    }
    return ZLANG_STD_TIMED_CALL(bool, zlang_std_result_bool(zlang_std_status_success_, false));
}
#endif

#if defined(ZLANG_STD_STRINGS_STARTS_WITH)
ZLANG_STATIC_INLINE zlang_std_result_bool_status_t
zlang_std_strings_starts_with(zlang_string_t value, zlang_string_t prefix) {
    ZLANG_STD_TIMING_BEGIN();
    if ((value.data_ == NULL && value.length_ != 0U) ||
        (prefix.data_ == NULL && prefix.length_ != 0U)) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    if (prefix.length_ > value.length_) {
        return ZLANG_STD_TIMED_CALL(bool, zlang_std_result_bool(zlang_std_status_success_, false));
    }
    for (uint32_t _index = 0U; _index < prefix.length_; ++_index) {
        if (value.data_[_index] != prefix.data_[_index]) {
            return ZLANG_STD_TIMED_CALL(bool,
                                        zlang_std_result_bool(zlang_std_status_success_, false));
        }
    }
    return ZLANG_STD_TIMED_CALL(bool, zlang_std_result_bool(zlang_std_status_success_, true));
}
#endif

#endif /* ZLANG_STANDARD_STRINGS_STRINGS_H */

#if defined(ZLANG_STD_STRINGS_PARSE_INT32)
ZLANG_STATIC_INLINE zlang_std_result_i32_status_t
zlang_std_strings_parse_int32(zlang_string_t value) {
    ZLANG_STD_TIMING_BEGIN();
    if (value.data_ == NULL || value.length_ == 0U) {
        return ZLANG_STD_TIMED_CALL(i32,
                                    zlang_std_result_i32(zlang_std_status_invalid_argument_, 0));
    }
    size_t _index_k = 0U;
    bool _negative_k = false;
    if (value.data_[_index_k] == '-') {
        _negative_k = true;
        ++_index_k;
    }
    if (_index_k >= value.length_) {
        return ZLANG_STD_TIMED_CALL(i32,
                                    zlang_std_result_i32(zlang_std_status_invalid_argument_, 0));
    }
    const uint64_t _limit_k = _negative_k ? (uint64_t)INT32_MAX + 1U : (uint64_t)INT32_MAX;
    uint64_t _magnitude_k = 0U;
    for (; _index_k < value.length_; ++_index_k) {
        const char _character_k = value.data_[_index_k];
        if (_character_k < '0' || _character_k > '9') {
            return ZLANG_STD_TIMED_CALL(
                i32, zlang_std_result_i32(zlang_std_status_invalid_argument_, 0));
        }
        const uint64_t _digit_k = (uint64_t)(_character_k - '0');
        if (_magnitude_k > (_limit_k - _digit_k) / 10U) {
            return ZLANG_STD_TIMED_CALL(
                i32, zlang_std_result_i32(zlang_std_status_invalid_argument_, 0));
        }
        _magnitude_k = _magnitude_k * 10U + _digit_k;
    }
    const int64_t _signed_k = _negative_k ? -(int64_t)_magnitude_k : (int64_t)_magnitude_k;
    if (_signed_k < (int64_t)INT32_MIN || _signed_k > (int64_t)INT32_MAX) {
        return ZLANG_STD_TIMED_CALL(i32,
                                    zlang_std_result_i32(zlang_std_status_invalid_argument_, 0));
    }
    return ZLANG_STD_TIMED_CALL(
        i32, zlang_std_result_i32(zlang_std_status_success_, (int32_t)_signed_k));
}
#endif

#if defined(ZLANG_STD_STRINGS_FORMAT_INT32)
ZLANG_STATIC_INLINE zlang_std_result_i32_status_t zlang_std_strings_format_int32(
    int32_t value, zlang_string_t *destination, char *storage, uint32_t capacity) {
    ZLANG_STD_TIMING_BEGIN();
    if (destination == NULL || storage == NULL || capacity == 0U) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
        return ZLANG_STD_TIMED_CALL(i32,
                                    zlang_std_result_i32(zlang_std_status_invalid_argument_, 0));
    }
    char _digits_k[11];
    size_t _count_k = 0U;
    const bool _negative_k = value < 0;
    int64_t _magnitude_k = _negative_k ? -(int64_t)value : (int64_t)value;
    do {
        _digits_k[_count_k++] = (char)('0' + (char)(_magnitude_k % 10));
        _magnitude_k /= 10;
    } while (_magnitude_k != 0);
    const size_t _length_k = _count_k + (_negative_k ? 1U : 0U);
    if (_length_k + 1U > capacity) {
        return ZLANG_STD_TIMED_CALL(
            i32, zlang_std_result_i32(zlang_std_status_capacity_, (int32_t)_length_k));
    }
    size_t _offset_k = 0U;
    if (_negative_k) {
        storage[_offset_k++] = '-';
    }
    while (_count_k > 0U) {
        storage[_offset_k++] = _digits_k[--_count_k];
    }
    storage[_offset_k] = '\0';
    destination->data_ = storage;
    destination->length_ = (uint32_t)_offset_k;
    return ZLANG_STD_TIMED_CALL(
        i32, zlang_std_result_i32(zlang_std_status_success_, (int32_t)_offset_k));
}
#endif
