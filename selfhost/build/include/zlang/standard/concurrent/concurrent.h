#ifndef ZLANG_STANDARD_CONCURRENT_CONCURRENT_H
#define ZLANG_STANDARD_CONCURRENT_CONCURRENT_H

#ifndef ZLANG_STD_RESULT
#define ZLANG_STD_RESULT
#endif

#include "zlang/runtime/runtime.h"

/** @file
 * @brief Result-returning wrappers for the concurrent standard domain.
 */

#if defined(ZLANG_STD_RESULT_TIMING)
#define ZLANG_STD_RESULT_CONCURRENT_TIME(tag, type)                                                \
    ZLANG_STATIC_INLINE uint64_t zlang_std_result_##tag##_time(type result) {                      \
        return result.elapsed_ns_;                                                                 \
    }
#else
#define ZLANG_STD_RESULT_CONCURRENT_TIME(tag, type)                                                \
    ZLANG_STATIC_INLINE uint64_t zlang_std_result_##tag##_time(type result) {                      \
        (void)result;                                                                              \
        return 0U;                                                                                 \
    }
#endif

ZLANG_STD_RESULT_CONCURRENT_TIME(executor, zlang_std_result_executor_status_t)
ZLANG_STD_RESULT_CONCURRENT_TIME(strand, zlang_std_result_strand_status_t)
ZLANG_STD_RESULT_CONCURRENT_TIME(work_guard, zlang_std_result_work_guard_status_t)
ZLANG_STD_RESULT_CONCURRENT_TIME(thread, zlang_std_result_thread_status_t)
ZLANG_STD_RESULT_CONCURRENT_TIME(timer, zlang_std_result_timer_status_t)

#undef ZLANG_STD_RESULT_CONCURRENT_TIME

#if defined(ZLANG_STD_RESULT_DUMP)
#define ZLANG_STD_RESULT_CONCURRENT_DUMP(tag, type)                                                \
    ZLANG_STATIC_INLINE zlang_string_t zlang_std_result_##tag##_dump(type *result) {               \
        if (result == NULL) {                                                                      \
            zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);                                               \
        }                                                                                          \
        const zlang_string_t _what_k = zlang_std_status_message(result->code_);                    \
        return zlang_std_result_dump_compose(result->code_, (zlang_string_t){"", 0U}, _what_k,     \
                                             ZLANG_STD_RESULT_DUMP_TIME(result),                   \
                                             result->dump_storage_);                               \
    }
#else
#define ZLANG_STD_RESULT_CONCURRENT_DUMP(tag, type)                                                \
    ZLANG_STATIC_INLINE zlang_string_t zlang_std_result_##tag##_dump(type *result) {               \
        (void)result;                                                                              \
        return (zlang_string_t){"", 0U};                                                           \
    }
#endif

ZLANG_STD_RESULT_CONCURRENT_DUMP(executor, zlang_std_result_executor_status_t)
ZLANG_STD_RESULT_CONCURRENT_DUMP(strand, zlang_std_result_strand_status_t)
ZLANG_STD_RESULT_CONCURRENT_DUMP(work_guard, zlang_std_result_work_guard_status_t)
ZLANG_STD_RESULT_CONCURRENT_DUMP(thread, zlang_std_result_thread_status_t)
ZLANG_STD_RESULT_CONCURRENT_DUMP(timer, zlang_std_result_timer_status_t)

#undef ZLANG_STD_RESULT_CONCURRENT_DUMP

#if defined(ZLANG_STD_CONCURRENT_EXECUTOR)
ZLANG_STATIC_INLINE zlang_std_result_executor_status_t zlang_std_concurrent_executor(void) {
    zlang_std_result_executor_status_t _result_k;
    _result_k.code_ = zlang_std_status_success_;
    _result_k.value_ = zlang_executor_create(0U);
    _result_k.what_ = zlang_std_status_message(_result_k.code_);
    ZLANG_STD_RESULT_TIME_INIT
    ZLANG_STD_RESULT_DUMP_INIT
    return _result_k;
}
#endif

#if defined(ZLANG_STD_CONCURRENT_STRAND)
ZLANG_STATIC_INLINE zlang_std_result_strand_status_t
zlang_std_concurrent_strand(zlang_executor_t *const executor) {
    zlang_std_result_strand_status_t _result_k;
    _result_k.code_ = zlang_std_status_success_;
    _result_k.value_ = zlang_strand_create(executor);
    _result_k.what_ = zlang_std_status_message(_result_k.code_);
    ZLANG_STD_RESULT_TIME_INIT
    ZLANG_STD_RESULT_DUMP_INIT
    return _result_k;
}
#endif

#if defined(ZLANG_STD_CONCURRENT_WORK_GUARD)
ZLANG_STATIC_INLINE zlang_std_result_work_guard_status_t zlang_std_concurrent_work_guard(void) {
    zlang_std_result_work_guard_status_t _result_k;
    _result_k.code_ = zlang_std_status_success_;
    _result_k.value_ = *zlang_work_guard_create();
    _result_k.what_ = zlang_std_status_message(_result_k.code_);
    ZLANG_STD_RESULT_TIME_INIT
    ZLANG_STD_RESULT_DUMP_INIT
    return _result_k;
}
#endif

#if defined(ZLANG_STD_CONCURRENT_POST)
ZLANG_STATIC_INLINE zlang_std_result_void_status_t zlang_std_concurrent_post(
    void *const target, const uint32_t kind, zlang_thread_entry_t entry, void *const context) {
    zlang_async_post(target, kind, entry, context);
    return zlang_std_result_void(zlang_std_status_success_);
}
#endif

#if defined(ZLANG_STD_CONCURRENT_TIMER)
ZLANG_STATIC_INLINE zlang_std_result_void_status_t
zlang_std_concurrent_timer(void *const target, const uint32_t kind, const uint32_t delay_ms,
                           zlang_thread_entry_t entry, void *const context) {
    zlang_async_timer(target, kind, delay_ms, entry, context);
    return zlang_std_result_void(zlang_std_status_success_);
}
#endif

#if defined(ZLANG_STD_CONCURRENT_SPAWN)
ZLANG_STATIC_INLINE zlang_std_result_thread_status_t
zlang_std_concurrent_spawn(zlang_thread_t thread) {
    zlang_std_result_thread_status_t _result_k;
    _result_k.code_ = zlang_std_status_success_;
    _result_k.value_ = thread;
    _result_k.what_ = zlang_std_status_message(_result_k.code_);
    ZLANG_STD_RESULT_TIME_INIT
    ZLANG_STD_RESULT_DUMP_INIT
    return _result_k;
}
#endif

#if defined(ZLANG_STD_CONCURRENT_JOIN)
ZLANG_STATIC_INLINE zlang_std_result_void_status_t
zlang_std_concurrent_join(zlang_thread_t *const thread) {
    zlang_thread_join(thread);
    return zlang_std_result_void(zlang_std_status_success_);
}
#endif

#endif
