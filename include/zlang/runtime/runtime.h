#ifndef ZLANG_RUNTIME_RUNTIME_H
#define ZLANG_RUNTIME_RUNTIME_H

#include "zlang/detail/inline.h"
#include "zlang/runtime/context.h"
#include "zlang/runtime/contract.h"

#include <limits.h>
#include <math.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <stdatomic.h>

/* Emitted per-type helpers (destructors, clone helpers) may be unused in a program that only
   declares the type; silence the warning without changing code generation. */
#if defined(__GNUC__) || defined(__clang__)
#define ZLANG_MAYBE_UNUSED __attribute__((unused))
#else
#define ZLANG_MAYBE_UNUSED
#endif
#include <time.h>

#ifndef ZLANG_ALLOCATE
#define ZLANG_ALLOCATE(size) malloc(size)
#endif

#ifndef ZLANG_RELEASE
#define ZLANG_RELEASE(pointer) free(pointer)
#endif

typedef _Atomic int32_t zlang_atomic_int32_t;
typedef _Atomic uint32_t zlang_atomic_uint32_t;
typedef _Atomic int64_t zlang_atomic_int64_t;
typedef _Atomic uint64_t zlang_atomic_uint64_t;

typedef struct zlang_mutex_t {
    atomic_flag flag_;
} zlang_mutex_t;

// clang-format off
#define ZLANG_MUTEX_INIT {ATOMIC_FLAG_INIT}
// clang-format on

ZLANG_STATIC_INLINE void zlang_mutex_init(zlang_mutex_t *mutex) {
    atomic_flag_clear(&mutex->flag_);
}

ZLANG_STATIC_INLINE void zlang_mutex_lock(zlang_mutex_t *mutex) {
    while (atomic_flag_test_and_set_explicit(&mutex->flag_, memory_order_acquire)) {
        /* spin */
    }
}

ZLANG_STATIC_INLINE void zlang_mutex_unlock(zlang_mutex_t *mutex) {
    atomic_flag_clear_explicit(&mutex->flag_, memory_order_release);
}

typedef struct zlang_shared_mutex_t {
    atomic_flag gate_;
    atomic_int state_;
} zlang_shared_mutex_t;

// clang-format off
#define ZLANG_SHARED_MUTEX_INIT {ATOMIC_FLAG_INIT, 0}
// clang-format on

ZLANG_STATIC_INLINE void zlang_shared_mutex_init(zlang_shared_mutex_t *mutex) {
    atomic_flag_clear(&mutex->gate_);
    atomic_init(&mutex->state_, 0);
}

ZLANG_STATIC_INLINE void zlang_shared_mutex_lock_unique(zlang_shared_mutex_t *mutex) {
    while (atomic_flag_test_and_set_explicit(&mutex->gate_, memory_order_acquire)) {
        /* spin */
    }
    while (atomic_load_explicit(&mutex->state_, memory_order_relaxed) != 0) {
        /* spin */
    }
    atomic_store_explicit(&mutex->state_, -1, memory_order_relaxed);
    atomic_flag_clear_explicit(&mutex->gate_, memory_order_release);
}

ZLANG_STATIC_INLINE void zlang_shared_mutex_unlock_unique(zlang_shared_mutex_t *mutex) {
    atomic_store_explicit(&mutex->state_, 0, memory_order_release);
}

ZLANG_STATIC_INLINE void zlang_shared_mutex_lock_shared(zlang_shared_mutex_t *mutex) {
    while (atomic_flag_test_and_set_explicit(&mutex->gate_, memory_order_acquire)) {
        /* spin */
    }
    while (atomic_load_explicit(&mutex->state_, memory_order_relaxed) < 0) {
        /* spin */
    }
    atomic_fetch_add_explicit(&mutex->state_, 1, memory_order_relaxed);
    atomic_flag_clear_explicit(&mutex->gate_, memory_order_release);
}

ZLANG_STATIC_INLINE void zlang_shared_mutex_unlock_shared(zlang_shared_mutex_t *mutex) {
    atomic_fetch_sub_explicit(&mutex->state_, 1, memory_order_release);
}

typedef void *(*zlang_thread_entry_t)(void *);

#if defined(_WIN32)
#include <windows.h>
typedef struct zlang_thread_t {
    HANDLE id_;
    void *context_;
    bool started_;
    bool joined_;
} zlang_thread_t;
// clang-format off
#define ZLANG_THREAD_INIT {NULL, NULL, false, false}
// clang-format on
ZLANG_STATIC_INLINE void zlang_thread_init(zlang_thread_t *thread) {
    thread->id_ = NULL;
    thread->context_ = NULL;
    thread->started_ = false;
    thread->joined_ = false;
}
ZLANG_STATIC_INLINE zlang_thread_t zlang_thread_start(zlang_thread_entry_t entry, void *context) {
    zlang_thread_t _thread_k = ZLANG_THREAD_INIT;
    _thread_k.id_ = CreateThread(NULL, 0U, (LPTHREAD_START_ROUTINE)entry, context, 0U, NULL);
    if (_thread_k.id_ == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
    }
    _thread_k.context_ = context;
    _thread_k.started_ = true;
    return _thread_k;
}
ZLANG_STATIC_INLINE void zlang_thread_join(zlang_thread_t *thread) {
    if (!thread->started_ || thread->joined_) {
        return;
    }
    if (WaitForSingleObject(thread->id_, INFINITE) == WAIT_FAILED) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    (void)CloseHandle(thread->id_);
    /* The thread entry owns the context and releases it before returning. */
    thread->context_ = NULL;
    thread->joined_ = true;
}
#elif defined(__wasm__) || defined(__EMSCRIPTEN__)
typedef struct zlang_thread_t {
    void *context_;
    bool started_;
    bool joined_;
} zlang_thread_t;
// clang-format off
#define ZLANG_THREAD_INIT {NULL, false, false}
// clang-format on
ZLANG_STATIC_INLINE void zlang_thread_init(zlang_thread_t *thread) {
    thread->context_ = NULL;
    thread->started_ = false;
    thread->joined_ = false;
}
ZLANG_STATIC_INLINE zlang_thread_t zlang_thread_start(zlang_thread_entry_t entry, void *context) {
    zlang_thread_t _thread_k = ZLANG_THREAD_INIT;
    entry(context);
    _thread_k.context_ = context;
    _thread_k.started_ = true;
    return _thread_k;
}
ZLANG_STATIC_INLINE void zlang_thread_join(zlang_thread_t *thread) {
    if (!thread->started_ || thread->joined_) {
        return;
    }
    /* The thread entry owns the context and releases it before returning. */
    thread->context_ = NULL;
    thread->joined_ = true;
}
#else
#include <pthread.h>
#include <time.h>
typedef struct zlang_thread_t {
    pthread_t id_;
    void *context_;
    bool started_;
    bool joined_;
} zlang_thread_t;
// clang-format off
#define ZLANG_THREAD_INIT {0, NULL, false, false}
// clang-format on
ZLANG_STATIC_INLINE void zlang_thread_init(zlang_thread_t *thread) {
    thread->id_ = 0;
    thread->context_ = NULL;
    thread->started_ = false;
    thread->joined_ = false;
}
ZLANG_STATIC_INLINE zlang_thread_t zlang_thread_start(zlang_thread_entry_t entry, void *context) {
    zlang_thread_t _thread_k = ZLANG_THREAD_INIT;
    if (pthread_create(&_thread_k.id_, NULL, entry, context) != 0) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
    }
    _thread_k.context_ = context;
    _thread_k.started_ = true;
    return _thread_k;
}
ZLANG_STATIC_INLINE void zlang_thread_join(zlang_thread_t *thread) {
    if (!thread->started_ || thread->joined_) {
        return;
    }
    if (pthread_join(thread->id_, NULL) != 0) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    /* The thread entry owns the context and releases it before returning. */
    thread->context_ = NULL;
    thread->joined_ = true;
}
#endif

#define ZLANG_EXECUTOR_QUEUE_CAPACITY 64U
#define ZLANG_EXECUTOR_TIMER_CAPACITY 32U
#define ZLANG_STRAND_QUEUE_CAPACITY 64U

#if defined(_WIN32)
typedef CRITICAL_SECTION zlang_sync_mutex_t;
typedef CONDITION_VARIABLE zlang_sync_cond_t;
ZLANG_STATIC_INLINE void zlang_sync_mutex_init(zlang_sync_mutex_t *mutex) {
    InitializeCriticalSection(mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_mutex_lock(zlang_sync_mutex_t *mutex) {
    EnterCriticalSection(mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_mutex_unlock(zlang_sync_mutex_t *mutex) {
    LeaveCriticalSection(mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_mutex_destroy(zlang_sync_mutex_t *mutex) {
    DeleteCriticalSection(mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_init(zlang_sync_cond_t *cond) {
    InitializeConditionVariable(cond);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_wait(zlang_sync_cond_t *cond, zlang_sync_mutex_t *mutex) {
    (void)SleepConditionVariableCS(cond, mutex, INFINITE);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_wait_ms(zlang_sync_cond_t *cond, zlang_sync_mutex_t *mutex,
                                                 uint32_t milliseconds) {
    (void)SleepConditionVariableCS(cond, mutex, (DWORD)milliseconds);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_signal(zlang_sync_cond_t *cond) {
    WakeConditionVariable(cond);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_broadcast(zlang_sync_cond_t *cond) {
    WakeAllConditionVariable(cond);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_destroy(zlang_sync_cond_t *cond) { (void)cond; }
ZLANG_STATIC_INLINE uint64_t zlang_sync_now_ms(void) { return (uint64_t)GetTickCount64(); }
#elif defined(__wasm__) || defined(__EMSCRIPTEN__)
typedef struct zlang_sync_mutex_t {
    uint8_t unused_;
} zlang_sync_mutex_t;
typedef struct zlang_sync_cond_t {
    uint8_t unused_;
} zlang_sync_cond_t;
ZLANG_STATIC_INLINE void zlang_sync_mutex_init(zlang_sync_mutex_t *mutex) { (void)mutex; }
ZLANG_STATIC_INLINE void zlang_sync_mutex_lock(zlang_sync_mutex_t *mutex) { (void)mutex; }
ZLANG_STATIC_INLINE void zlang_sync_mutex_unlock(zlang_sync_mutex_t *mutex) { (void)mutex; }
ZLANG_STATIC_INLINE void zlang_sync_mutex_destroy(zlang_sync_mutex_t *mutex) { (void)mutex; }
ZLANG_STATIC_INLINE void zlang_sync_cond_init(zlang_sync_cond_t *cond) { (void)cond; }
ZLANG_STATIC_INLINE void zlang_sync_cond_wait(zlang_sync_cond_t *cond, zlang_sync_mutex_t *mutex) {
    (void)cond;
    (void)mutex;
}
ZLANG_STATIC_INLINE void zlang_sync_cond_wait_ms(zlang_sync_cond_t *cond, zlang_sync_mutex_t *mutex,
                                                 uint32_t milliseconds) {
    (void)cond;
    (void)mutex;
    (void)milliseconds;
}
ZLANG_STATIC_INLINE void zlang_sync_cond_signal(zlang_sync_cond_t *cond) { (void)cond; }
ZLANG_STATIC_INLINE void zlang_sync_cond_broadcast(zlang_sync_cond_t *cond) { (void)cond; }
ZLANG_STATIC_INLINE void zlang_sync_cond_destroy(zlang_sync_cond_t *cond) { (void)cond; }
ZLANG_STATIC_INLINE uint64_t zlang_sync_now_ms(void) {
    return (uint64_t)clock() * 1000U / (uint64_t)CLOCKS_PER_SEC;
}
#else
typedef pthread_mutex_t zlang_sync_mutex_t;
typedef pthread_cond_t zlang_sync_cond_t;
ZLANG_STATIC_INLINE void zlang_sync_mutex_init(zlang_sync_mutex_t *mutex) {
    (void)pthread_mutex_init(mutex, NULL);
}
ZLANG_STATIC_INLINE void zlang_sync_mutex_lock(zlang_sync_mutex_t *mutex) {
    (void)pthread_mutex_lock(mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_mutex_unlock(zlang_sync_mutex_t *mutex) {
    (void)pthread_mutex_unlock(mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_mutex_destroy(zlang_sync_mutex_t *mutex) {
    (void)pthread_mutex_destroy(mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_init(zlang_sync_cond_t *cond) {
    (void)pthread_cond_init(cond, NULL);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_wait(zlang_sync_cond_t *cond, zlang_sync_mutex_t *mutex) {
    (void)pthread_cond_wait(cond, mutex);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_wait_ms(zlang_sync_cond_t *cond, zlang_sync_mutex_t *mutex,
                                                 uint32_t milliseconds) {
    struct timespec _deadline_k;
    _deadline_k.tv_sec = time(NULL) + (time_t)(milliseconds / 1000U) + 1;
    _deadline_k.tv_nsec = 0L;
    (void)pthread_cond_timedwait(cond, mutex, &_deadline_k);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_signal(zlang_sync_cond_t *cond) {
    (void)pthread_cond_signal(cond);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_broadcast(zlang_sync_cond_t *cond) {
    (void)pthread_cond_broadcast(cond);
}
ZLANG_STATIC_INLINE void zlang_sync_cond_destroy(zlang_sync_cond_t *cond) {
    (void)pthread_cond_destroy(cond);
}
ZLANG_STATIC_INLINE uint64_t zlang_sync_now_ms(void) { return (uint64_t)time(NULL) * 1000U; }
#endif

typedef struct zlang_executor_job_t {
    zlang_thread_entry_t entry_;
    void *context_;
} zlang_executor_job_t;

typedef struct zlang_executor_timer_t {
    zlang_thread_entry_t entry_;
    void *context_;
    uint64_t due_ms_;
    bool active_;
} zlang_executor_timer_t;

typedef struct zlang_executor_t {
    zlang_sync_mutex_t mutex_;
    zlang_sync_cond_t ready_;
    zlang_executor_job_t queue_[ZLANG_EXECUTOR_QUEUE_CAPACITY];
    zlang_executor_timer_t timers_[ZLANG_EXECUTOR_TIMER_CAPACITY];
    size_t head_;
    size_t count_;
    size_t timer_count_;
    bool stopped_;
    bool running_;
    bool guarded_;
} zlang_executor_t;

ZLANG_STATIC_INLINE zlang_executor_t *zlang_executor_create(uint32_t workers) {
    (void)workers;
    zlang_executor_t *const _executor_k =
        (zlang_executor_t *)ZLANG_ALLOCATE(sizeof(zlang_executor_t));
    if (_executor_k == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return NULL;
    }
    memset(_executor_k, 0, sizeof(*_executor_k));
    zlang_sync_mutex_init(&_executor_k->mutex_);
    zlang_sync_cond_init(&_executor_k->ready_);
    return _executor_k;
}

ZLANG_STATIC_INLINE void zlang_executor_post(zlang_executor_t *executor, zlang_thread_entry_t entry,
                                             void *context) {
    if (executor == NULL) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
        return;
    }
    zlang_sync_mutex_lock(&executor->mutex_);
    if (executor->count_ >= ZLANG_EXECUTOR_QUEUE_CAPACITY) {
        zlang_sync_mutex_unlock(&executor->mutex_);
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return;
    }
    const size_t _tail_k = (executor->head_ + executor->count_) % ZLANG_EXECUTOR_QUEUE_CAPACITY;
    executor->queue_[_tail_k].entry_ = entry;
    executor->queue_[_tail_k].context_ = context;
    ++executor->count_;
    zlang_sync_cond_signal(&executor->ready_);
    zlang_sync_mutex_unlock(&executor->mutex_);
}

ZLANG_STATIC_INLINE void zlang_executor_timer_post(zlang_executor_t *executor, uint32_t delay_ms,
                                                   zlang_thread_entry_t entry, void *context) {
    if (executor == NULL) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
        return;
    }
    zlang_sync_mutex_lock(&executor->mutex_);
    if (executor->timer_count_ >= ZLANG_EXECUTOR_TIMER_CAPACITY) {
        zlang_sync_mutex_unlock(&executor->mutex_);
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return;
    }
    zlang_executor_timer_t *const _timer_k = &executor->timers_[executor->timer_count_++];
    _timer_k->entry_ = entry;
    _timer_k->context_ = context;
    _timer_k->due_ms_ = zlang_sync_now_ms() + (uint64_t)delay_ms;
    _timer_k->active_ = true;
    zlang_sync_cond_signal(&executor->ready_);
    zlang_sync_mutex_unlock(&executor->mutex_);
}

ZLANG_STATIC_INLINE void zlang_executor_stop(zlang_executor_t *executor) {
    if (executor == NULL) {
        return;
    }
    zlang_sync_mutex_lock(&executor->mutex_);
    executor->stopped_ = true;
    zlang_sync_cond_broadcast(&executor->ready_);
    zlang_sync_mutex_unlock(&executor->mutex_);
}

ZLANG_STATIC_INLINE void zlang_executor_restart(zlang_executor_t *executor) {
    if (executor == NULL) {
        return;
    }
    zlang_sync_mutex_lock(&executor->mutex_);
    executor->stopped_ = false;
    zlang_sync_mutex_unlock(&executor->mutex_);
}

ZLANG_STATIC_INLINE void zlang_executor_ready_timers(zlang_executor_t *executor,
                                                     uint32_t *wait_ms_out) {
    const uint64_t _now_k = zlang_sync_now_ms();
    uint64_t _next_k = UINT64_MAX;
    for (size_t _index = 0U; _index < executor->timer_count_; ++_index) {
        zlang_executor_timer_t *const _timer_k = &executor->timers_[_index];
        if (!_timer_k->active_) {
            continue;
        }
        if (_timer_k->due_ms_ <= _now_k) {
            if (executor->count_ < ZLANG_EXECUTOR_QUEUE_CAPACITY) {
                const size_t _tail_k =
                    (executor->head_ + executor->count_) % ZLANG_EXECUTOR_QUEUE_CAPACITY;
                executor->queue_[_tail_k].entry_ = _timer_k->entry_;
                executor->queue_[_tail_k].context_ = _timer_k->context_;
                ++executor->count_;
                _timer_k->active_ = false;
            }
        } else if (_timer_k->due_ms_ < _next_k) {
            _next_k = _timer_k->due_ms_;
        }
    }
    const uint64_t _wait_k = _next_k == UINT64_MAX ? 100U : _next_k - _now_k;
    *wait_ms_out = _wait_k > 100U ? 100U : (uint32_t)_wait_k;
    if (*wait_ms_out == 0U) {
        *wait_ms_out = 1U;
    }
}

ZLANG_STATIC_INLINE void zlang_executor_run(zlang_executor_t *executor) {
    if (executor == NULL) {
        return;
    }
    zlang_sync_mutex_lock(&executor->mutex_);
    if (executor->running_) {
        zlang_sync_mutex_unlock(&executor->mutex_);
        return;
    }
    executor->running_ = true;
    for (;;) {
        uint32_t _wait_k = 100U;
        zlang_executor_ready_timers(executor, &_wait_k);
        if (executor->count_ > 0U) {
            const zlang_executor_job_t _job_k = executor->queue_[executor->head_];
            executor->head_ = (executor->head_ + 1U) % ZLANG_EXECUTOR_QUEUE_CAPACITY;
            --executor->count_;
            zlang_sync_mutex_unlock(&executor->mutex_);
            _job_k.entry_(_job_k.context_);
            zlang_sync_mutex_lock(&executor->mutex_);
            continue;
        }
        if (executor->stopped_ && !executor->guarded_) {
            break;
        }
        zlang_sync_cond_wait_ms(&executor->ready_, &executor->mutex_, _wait_k);
    }
    executor->running_ = false;
    zlang_sync_mutex_unlock(&executor->mutex_);
}

ZLANG_STATIC_INLINE void zlang_executor_destroy(zlang_executor_t *executor) {
    if (executor == NULL) {
        return;
    }
    zlang_sync_cond_destroy(&executor->ready_);
    zlang_sync_mutex_destroy(&executor->mutex_);
    ZLANG_RELEASE(executor);
}

typedef struct zlang_strand_job_t {
    zlang_thread_entry_t entry_;
    void *context_;
} zlang_strand_job_t;

typedef struct zlang_strand_t {
    zlang_executor_t *executor_;
    zlang_sync_mutex_t mutex_;
    zlang_strand_job_t queue_[ZLANG_STRAND_QUEUE_CAPACITY];
    size_t head_;
    size_t count_;
    bool scheduled_;
} zlang_strand_t;

ZLANG_STATIC_INLINE void *zlang_strand_drain(void *context);

ZLANG_STATIC_INLINE void zlang_strand_post(zlang_strand_t *strand, zlang_thread_entry_t entry,
                                           void *context) {
    if (strand == NULL || strand->executor_ == NULL) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
        return;
    }
    zlang_sync_mutex_lock(&strand->mutex_);
    if (strand->count_ >= ZLANG_STRAND_QUEUE_CAPACITY) {
        zlang_sync_mutex_unlock(&strand->mutex_);
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return;
    }
    const size_t _tail_k = (strand->head_ + strand->count_) % ZLANG_STRAND_QUEUE_CAPACITY;
    strand->queue_[_tail_k].entry_ = entry;
    strand->queue_[_tail_k].context_ = context;
    ++strand->count_;
    const bool _schedule_k = !strand->scheduled_;
    if (_schedule_k) {
        strand->scheduled_ = true;
    }
    zlang_sync_mutex_unlock(&strand->mutex_);
    if (_schedule_k) {
        zlang_executor_post(strand->executor_, zlang_strand_drain, strand);
    }
}

ZLANG_STATIC_INLINE void *zlang_strand_drain(void *context) {
    zlang_strand_t *const _strand_k = (zlang_strand_t *)context;
    zlang_sync_mutex_lock(&_strand_k->mutex_);
    if (_strand_k->count_ == 0U) {
        _strand_k->scheduled_ = false;
        zlang_sync_mutex_unlock(&_strand_k->mutex_);
        return NULL;
    }
    const zlang_strand_job_t _job_k = _strand_k->queue_[_strand_k->head_];
    _strand_k->head_ = (_strand_k->head_ + 1U) % ZLANG_STRAND_QUEUE_CAPACITY;
    --_strand_k->count_;
    const bool _reschedule_k = _strand_k->count_ > 0U;
    if (!_reschedule_k) {
        _strand_k->scheduled_ = false;
    }
    zlang_sync_mutex_unlock(&_strand_k->mutex_);
    _job_k.entry_(_job_k.context_);
    if (_reschedule_k) {
        zlang_executor_post(_strand_k->executor_, zlang_strand_drain, _strand_k);
    }
    return NULL;
}

ZLANG_STATIC_INLINE zlang_strand_t *zlang_strand_create(zlang_executor_t *executor) {
    if (executor == NULL) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
        return NULL;
    }
    zlang_strand_t *const _strand_k = (zlang_strand_t *)ZLANG_ALLOCATE(sizeof(zlang_strand_t));
    if (_strand_k == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return NULL;
    }
    memset(_strand_k, 0, sizeof(*_strand_k));
    _strand_k->executor_ = executor;
    zlang_sync_mutex_init(&_strand_k->mutex_);
    return _strand_k;
}

ZLANG_STATIC_INLINE void zlang_strand_destroy(zlang_strand_t *strand) {
    if (strand == NULL) {
        return;
    }
    zlang_sync_mutex_destroy(&strand->mutex_);
    ZLANG_RELEASE(strand);
}

typedef struct zlang_work_guard_t {
    zlang_executor_t *executor_;
} zlang_work_guard_t;

ZLANG_STATIC_INLINE zlang_work_guard_t *zlang_work_guard_create(void) {
    zlang_work_guard_t *const _guard_k =
        (zlang_work_guard_t *)ZLANG_ALLOCATE(sizeof(zlang_work_guard_t));
    if (_guard_k == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return NULL;
    }
    memset(_guard_k, 0, sizeof(*_guard_k));
    return _guard_k;
}

ZLANG_STATIC_INLINE void zlang_work_guard_keep(zlang_work_guard_t *guard,
                                               zlang_executor_t *executor) {
    if (guard == NULL || executor == NULL) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
        return;
    }
    guard->executor_ = executor;
    zlang_sync_mutex_lock(&executor->mutex_);
    executor->guarded_ = true;
    zlang_sync_mutex_unlock(&executor->mutex_);
}

ZLANG_STATIC_INLINE void zlang_work_guard_release(zlang_work_guard_t *guard) {
    if (guard == NULL || guard->executor_ == NULL) {
        return;
    }
    zlang_sync_mutex_lock(&guard->executor_->mutex_);
    guard->executor_->guarded_ = false;
    zlang_sync_mutex_unlock(&guard->executor_->mutex_);
    guard->executor_ = NULL;
    ZLANG_RELEASE(guard);
}

ZLANG_STATIC_INLINE void zlang_executor_submit(zlang_executor_t *executor,
                                               zlang_thread_entry_t entry, void *context) {
    zlang_executor_post(executor, entry, context);
}

ZLANG_STATIC_INLINE void zlang_strand_submit(zlang_strand_t *strand, zlang_thread_entry_t entry,
                                             void *context) {
    zlang_strand_post(strand, entry, context);
}

ZLANG_STATIC_INLINE void zlang_executor_join(zlang_executor_t *executor) {
    zlang_executor_stop(executor);
}

ZLANG_STATIC_INLINE void zlang_strand_join(zlang_strand_t *strand) { (void)strand; }

typedef struct zlang_timer_t {
    zlang_executor_t *executor_;
} zlang_timer_t;

ZLANG_STATIC_INLINE zlang_timer_t *zlang_timer_create(uint32_t delay_ms, zlang_thread_entry_t entry,
                                                      void *context) {
    zlang_timer_t *const _timer_k = (zlang_timer_t *)ZLANG_ALLOCATE(sizeof(zlang_timer_t));
    if (_timer_k == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return NULL;
    }
    memset(_timer_k, 0, sizeof(*_timer_k));
    ZLANG_RELEASE(_timer_k);
    zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    (void)delay_ms;
    (void)entry;
    (void)context;
    return NULL;
}

ZLANG_STATIC_INLINE void zlang_timer_join(zlang_timer_t *timer) { ZLANG_RELEASE(timer); }

ZLANG_STATIC_INLINE void zlang_async_post(void *target, uint32_t kind, zlang_thread_entry_t entry,
                                          void *context) {
    if (kind == 1U) {
        zlang_strand_post((zlang_strand_t *)target, entry, context);
    } else {
        zlang_executor_post((zlang_executor_t *)target, entry, context);
    }
}

ZLANG_STATIC_INLINE void zlang_async_timer(void *target, uint32_t kind, uint32_t delay_ms,
                                           zlang_thread_entry_t entry, void *context) {
    (void)kind;
    zlang_executor_timer_post((zlang_executor_t *)target, delay_ms, entry, context);
}

#define ZLANG_STRING_ASSIGN(base, field, value, capacity)                                          \
    ((base).field##_ = zlang_string_clone((value), (base).field##_storage_, (capacity)))

#if defined(_MSC_VER)
#define ZLANG_THREAD_LOCAL __declspec(thread)
#define ZLANG_THREAD_LOCAL_SUPPORTED 1
#elif defined(__wasm__) || defined(__EMSCRIPTEN__)
#define ZLANG_THREAD_LOCAL
#define ZLANG_THREAD_LOCAL_SUPPORTED 0
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_THREADS__)
#define ZLANG_THREAD_LOCAL _Thread_local
#define ZLANG_THREAD_LOCAL_SUPPORTED 1
#else
#define ZLANG_THREAD_LOCAL
#define ZLANG_THREAD_LOCAL_SUPPORTED 0
#endif

/** @file
 * @brief Runtime primitives called by C code emitted from Zlang.
 *
 * Generated code never formats an error string at runtime. Errors are reported as fixed numeric
 * trap codes declared in SPEC.md.
 */
/** @brief Allocate heap storage through the replaceable project hook. */
ZLANG_STATIC_INLINE void *zlang_heap_allocate(const size_t size) {
    void *const _pointer_k = ZLANG_ALLOCATE(size);
    if (_pointer_k == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
    }
    return _pointer_k;
}

/** @brief Release heap storage through the replaceable project hook. */
ZLANG_STATIC_INLINE void zlang_heap_release(void *const pointer) {
    if (pointer != NULL) {
        ZLANG_RELEASE(pointer);
    }
}
/**
 * @brief Control block shared by `shared heap` and `weak heap` handles.
 *
 * `strong_` counts owners that keep the payload alive. `weak_` counts weak handles plus one
 * implicit count held by the strong owners, so the payload storage survives until the last weak
 * handle is released, exactly like `std::weak_ptr`. The block never frees the payload separately:
 * the payload is inline, so it is reclaimed with the block.
 */
/**
 * @brief Result envelope for a payload that is an owned `shared heap` handle.
 *
 * `code_` and `what_` mirror `zlang_std_status_t` and `zlang_std_status_message` without pulling
 * the standard status header into the runtime; the values are the same by contract.
 */
typedef struct zlang_std_result_handle_status_t {
    void *value_;
    int code_;
    zlang_string_t what_;
} zlang_std_result_handle_status_t;

typedef struct zlang_shared_block_t {
    atomic_uint strong_;
    atomic_uint weak_;
    /* Runs once when the last strong owner drops, before the payload stops being reachable.
       `unique heap` does not need it: its fields are released statically. */
    void (*destroy_)(void *);
    max_align_t align_;
} zlang_shared_block_t;

/* clang-analyzer assumes every fetch_sub reaches zero at the same time, so two weak owners look
   like a use after free. The counts are atomic and the block outlives every weak handle by
   construction. */
/* GCC reports a false positive for the container_of arithmetic below when the payload is small; the
   layout is exact, so the diagnostic is scoped to these helpers. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
#endif
ZLANG_STATIC_INLINE zlang_shared_block_t *zlang_shared_block_of(void *const pointer) {
    const size_t _offset_k = offsetof(zlang_shared_block_t, align_);
    /* clang-analyzer does not model the atomic counts; GCC warns about the container_of pattern on
       a small payload. Both are false positives for this layout. */
    // NOLINTNEXTLINE(clang-analyzer-unix.Malloc, performance-no-int-to-ptr)
    return (zlang_shared_block_t *)((unsigned char *)pointer - _offset_k);
}

/**
 * @brief Allocate a shared payload.
 *
 * `destroy` runs once when the last strong owner drops; pass `NULL` for a payload without owning
 * fields. The payload memory itself is reclaimed with the block, after the last weak handle.
 */
ZLANG_STATIC_INLINE void *zlang_shared_allocate(const size_t size, void (*destroy)(void *)) {
    /* GCC's -Warray-bounds reports a false positive on this allocation: the block is
       `offsetof(align_) + size` bytes and the payload starts at `offsetof(align_)`. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
#endif
    const size_t _offset_k = offsetof(zlang_shared_block_t, align_);
    zlang_shared_block_t *const _block_k = (zlang_shared_block_t *)ZLANG_ALLOCATE(_offset_k + size);
    if (_block_k == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return NULL;
    }
    atomic_init(&_block_k->strong_, 1U);
    atomic_init(&_block_k->weak_, 1U);
    _block_k->destroy_ = destroy;
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
    return (void *)((unsigned char *)_block_k + _offset_k);
}

ZLANG_STATIC_INLINE void zlang_shared_retain(void *pointer) {
    if (pointer == NULL) {
        return;
    }
    (void)atomic_fetch_add_explicit(&zlang_shared_block_of(pointer)->strong_, 1U,
                                    memory_order_acq_rel);
}

ZLANG_STATIC_INLINE void zlang_shared_release(void *pointer) {
    if (pointer == NULL) {
        return;
    }
    zlang_shared_block_t *const _block_k = zlang_shared_block_of(pointer);
    if (atomic_fetch_sub_explicit(&_block_k->strong_, 1U, memory_order_acq_rel) != 1U) {
        return;
    }
    /* Exactly one thread observes the 1 -> 0 transition, so the destructor runs once. */
    if (_block_k->destroy_ != NULL) {
        _block_k->destroy_(pointer);
    }
    /* The last strong owner drops the implicit weak count; the block survives while weak handles
       still reference it. */
    if (atomic_fetch_sub_explicit(&_block_k->weak_, 1U, memory_order_acq_rel) == 1U) {
        ZLANG_RELEASE(_block_k);
    }
}

/** @brief Create a weak handle for an existing shared handle, like `std::weak_ptr`. */
ZLANG_STATIC_INLINE void *zlang_shared_weak_retain(void *pointer) {
    if (pointer == NULL) {
        return NULL;
    }
    (void)atomic_fetch_add_explicit(&zlang_shared_block_of(pointer)->weak_, 1U,
                                    memory_order_acq_rel);
    return pointer;
}

/** @brief Drop a weak handle; the block is freed when the last weak handle goes away. */
ZLANG_STATIC_INLINE void zlang_shared_weak_release(void *pointer) {
    if (pointer == NULL) {
        return;
    }
    zlang_shared_block_t *const _block_k = zlang_shared_block_of(pointer);
    if (atomic_fetch_sub_explicit(&_block_k->weak_, 1U, memory_order_acq_rel) == 1U) {
        ZLANG_RELEASE(_block_k);
    }
}

/** @brief Retain a shared handle and return it, for use in assignment helpers. */
ZLANG_STATIC_INLINE void *zlang_shared_retain_handle(void *pointer) {
    zlang_shared_retain(pointer);
    return pointer;
}

/**
 * @brief Assign a shared handle to a slot, releasing the previous handle.
 *
 * The new handle is retained before the old one is released, so assigning the handle a slot
 * already holds keeps the count stable and never frees the payload through the old reference.
 */
ZLANG_STATIC_INLINE void zlang_shared_assign(void **slot, void *source) {
    void *const _retained_k = zlang_shared_retain_handle(source);
    void *const _previous_k = *slot;
    *slot = _retained_k;
    if (_previous_k != NULL) {
        zlang_shared_release(_previous_k);
    }
}

/** @brief Build a payload in place and assign it to a shared slot.
 *  The slot takes the only remaining strong reference: the block is allocated, the value is copied
 *  into it, the slot retains it and the temporary reference is dropped, so the caller never holds a
 *  handle it must release. A `value` that owns fields transfers them by the copy, exactly like
 *  assigning a fresh value into a local that is never destroyed. */
ZLANG_STATIC_INLINE void zlang_shared_assign_fresh(void **slot, const size_t size,
                                                   void (*destroy)(void *), const void *value) {
    void *const _payload_k = zlang_shared_allocate(size, destroy);
    memcpy(_payload_k, value, size);
    zlang_shared_assign(slot, _payload_k);
    zlang_shared_release(_payload_k);
}

/** @brief Assign a weak handle to a slot, releasing the previous weak count. */
ZLANG_STATIC_INLINE void zlang_shared_weak_assign(void **slot, void *source) {
    void *const _retained_k = zlang_shared_weak_retain(source);
    void *const _previous_k = *slot;
    *slot = _retained_k;
    if (_previous_k != NULL) {
        zlang_shared_weak_release(_previous_k);
    }
}

/** @brief Promote a weak handle to a shared one, or `NULL` when the payload is already gone. */
ZLANG_STATIC_INLINE void *zlang_shared_upgrade(void *pointer) {
    if (pointer == NULL) {
        return NULL;
    }
    zlang_shared_block_t *const _block_k = zlang_shared_block_of(pointer);
    unsigned int _expected_k = atomic_load_explicit(&_block_k->strong_, memory_order_acquire);
    while (_expected_k != 0U) {
        if (atomic_compare_exchange_weak_explicit(&_block_k->strong_, &_expected_k,
                                                  _expected_k + 1U, memory_order_acq_rel,
                                                  memory_order_acquire)) {
            return pointer;
        }
    }
    return NULL;
}

/**
 * @brief Promote a weak handle into the result envelope for handle payloads.
 *
 * A successful upgrade adds one strong reference that the envelope owns; the plan releases it when
 * the envelope leaves scope.
 */
ZLANG_STATIC_INLINE zlang_std_result_handle_status_t zlang_shared_upgrade_result(void *pointer) {
    zlang_std_result_handle_status_t _result_k;
    _result_k.value_ = zlang_shared_upgrade(pointer);
    if (_result_k.value_ != NULL) {
        _result_k.code_ = 0;
        _result_k.what_ = (zlang_string_t){"success", 7U};
    } else {
        _result_k.code_ = 3;
        _result_k.what_ = (zlang_string_t){"invalid argument", 16U};
    }
    return _result_k;
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

/** @brief True when the envelope carries a live handle. */
ZLANG_STATIC_INLINE bool zlang_shared_result_is_ok(const zlang_std_result_handle_status_t result) {
    return result.code_ == 0;
}

/**
 * @brief Write the exact declared byte count of a string to a stream.
 * @param stream Destination stream.
 * @param value String view to write.
 * @return `true` on success.
 */
ZLANG_STATIC_INLINE bool zlang_write(FILE *stream, zlang_string_t value) {
    if (stream == NULL || (value.data_ == NULL && value.length_ != 0U)) {
        return false;
    }
    if (value.length_ == 0U) {
        return true;
    }
    return fwrite(value.data_, 1U, value.length_, stream) == value.length_;
}

/**
 * @brief Write a string view to standard output.
 * @param value String view to write.
 * @return `true` on success.
 */
ZLANG_STATIC_INLINE bool zlang_print(zlang_string_t value) { return zlang_write(stdout, value); }

/**
 * @brief Add two signed integers, trapping on overflow.
 * @param left Left operand.
 * @param right Right operand.
 * @return The sum when it is representable.
 */
ZLANG_STATIC_INLINE int32_t zlang_add_i32(int32_t left, int32_t right) {
    const bool _overflow_k =
        (right > 0 && left > INT32_MAX - right) || (right < 0 && left < INT32_MIN - right);
    if (_overflow_k) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left + right;
}

/**
 * @brief Add two unsigned integers, trapping on overflow.
 * @param left Left operand.
 * @param right Right operand.
 * @return The sum when it is representable.
 */
ZLANG_STATIC_INLINE uint32_t zlang_add_u32(uint32_t left, uint32_t right) {
    if (right > UINT32_MAX - left) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left + right;
}

/**
 * @brief Print a signed int32 using fixed stack storage.
 * @param value Value to write.
 * @return `true` on success.
 */
ZLANG_STATIC_INLINE bool zlang_print_i32(int32_t value) {
    char _digits[16];
    size_t _position_k = sizeof(_digits) - 1U;
    uint32_t _magnitude_k = value < 0 ? (uint32_t)(-(int64_t)value) : (uint32_t)value;

    _digits[_position_k] = '\0';
    do {
        _digits[--_position_k] = (char)('0' + (_magnitude_k % 10U));
        _magnitude_k /= 10U;
    } while (_magnitude_k != 0U);
    if (value < 0) {
        _digits[--_position_k] = '-';
    }
    return zlang_write(stdout, (zlang_string_t){_digits + _position_k,
                                                (uint32_t)(sizeof(_digits) - 1U - _position_k)});
}

/**
 * @brief Print an unsigned int32 using fixed stack storage.
 * @param value Value to write.
 * @return `true` on success.
 */
ZLANG_STATIC_INLINE bool zlang_print_u32(uint32_t value) {
    char _digits[16];
    size_t _position_k = sizeof(_digits) - 1U;

    _digits[_position_k] = '\0';
    do {
        _digits[--_position_k] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);
    return zlang_write(stdout, (zlang_string_t){_digits + _position_k,
                                                (uint32_t)(sizeof(_digits) - 1U - _position_k)});
}

/**
 * @brief Print a boolean as `true` or `false`.
 * @param value Value to write.
 * @return `true` on success.
 */
ZLANG_STATIC_INLINE bool zlang_print_bool(bool value) {
    return zlang_print((zlang_string_t){value ? "true" : "false", value ? 4U : 5U});
}

/**
 * @brief Negate a signed 32-bit int32, trapping on overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_neg_i32(int32_t value) {
    /* cppcheck-suppress integerOverflowCond */
    if (value == INT32_MIN) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
        return INT32_MIN;
    }
    return -value;
}

/**
 * @brief Negate a signed 64-bit int32, trapping on overflow.
 */
ZLANG_STATIC_INLINE int64_t zlang_neg_i64(int64_t value) {
    /* cppcheck-suppress integerOverflowCond */
    if (value == INT64_MIN) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
        return INT64_MIN;
    }
    return -value;
}

/**
 * @brief Subtract two signed integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_sub_i32(int32_t left, int32_t right) {
    const int64_t _result_k = (int64_t)left - (int64_t)right;
    if (_result_k < INT32_MIN || _result_k > INT32_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (int32_t)_result_k;
}

/**
 * @brief Subtract two unsigned integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint32_t zlang_sub_u32(uint32_t left, uint32_t right) {
    if (right > left) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left - right;
}

/**
 * @brief Multiply two signed integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_mul_i32(int32_t left, int32_t right) {
    const int64_t _result_k = (int64_t)left * (int64_t)right;
    if (_result_k < INT32_MIN || _result_k > INT32_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (int32_t)_result_k;
}

/**
 * @brief Multiply two unsigned integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint32_t zlang_mul_u32(uint32_t left, uint32_t right) {
    if (left != 0U && right > UINT32_MAX / left) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left * right;
}

/**
 * @brief Divide two signed integers, trapping on zero and overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_div_i32(int32_t left, int32_t right) {
    if (right == 0) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    if (left == INT32_MIN && right == -1) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left / right;
}

/**
 * @brief Divide two unsigned integers, trapping on zero.
 */
ZLANG_STATIC_INLINE uint32_t zlang_div_u32(uint32_t left, uint32_t right) {
    if (right == 0U) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left / right;
}

/**
 * @brief Remainder of two signed integers, trapping on zero and overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_mod_i32(int32_t left, int32_t right) {
    if (right == 0) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    if (left == INT32_MIN && right == -1) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left % right;
}

/**
 * @brief Remainder of two unsigned integers, trapping on zero.
 */
ZLANG_STATIC_INLINE uint32_t zlang_mod_u32(uint32_t left, uint32_t right) {
    if (right == 0U) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left % right;
}

/**
 * @brief Print a signed 64-bit int32 using fixed stack storage.
 */
ZLANG_STATIC_INLINE bool zlang_print_i64(int64_t value) {
    char _digits[24];
    size_t _position_k = sizeof(_digits) - 1U;
    uint64_t _magnitude_k = value < 0 ? (uint64_t)(-(value + 1)) + 1U : (uint64_t)value;

    _digits[_position_k] = '\0';
    do {
        _digits[--_position_k] = (char)('0' + (_magnitude_k % 10U));
        _magnitude_k /= 10U;
    } while (_magnitude_k != 0U);
    if (value < 0) {
        _digits[--_position_k] = '-';
    }
    return zlang_write(stdout, (zlang_string_t){_digits + _position_k,
                                                (uint32_t)(sizeof(_digits) - 1U - _position_k)});
}

/**
 * @brief Print an uint32 64-bit int32 using fixed stack storage.
 */
ZLANG_STATIC_INLINE bool zlang_print_u64(uint64_t value) {
    char _digits[24];
    size_t _position_k = sizeof(_digits) - 1U;

    _digits[_position_k] = '\0';
    do {
        _digits[--_position_k] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);
    return zlang_write(stdout, (zlang_string_t){_digits + _position_k,
                                                (uint32_t)(sizeof(_digits) - 1U - _position_k)});
}

/**
 * @brief Print a 32-bit float with a deterministic decimal form.
 */
ZLANG_STATIC_INLINE bool zlang_print_f32(float value) {
    char _digits[64];
    const int _written_k = snprintf(_digits, sizeof(_digits), "%.9g", (double)value);
    if (_written_k < 0 || (size_t)_written_k >= sizeof(_digits)) {
        return false;
    }
    return zlang_print((zlang_string_t){_digits, (uint32_t)_written_k});
}

/**
 * @brief Print a 64-bit double with a deterministic decimal form.
 */
ZLANG_STATIC_INLINE bool zlang_print_f64(double value) {
    char _digits[64];
    const int _written_k = snprintf(_digits, sizeof(_digits), "%.17g", value);
    if (_written_k < 0 || (size_t)_written_k >= sizeof(_digits)) {
        return false;
    }
    return zlang_print((zlang_string_t){_digits, (uint32_t)_written_k});
}

/**
 * @brief Add two signed 64-bit integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE int64_t zlang_add_i64(int64_t left, int64_t right) {
    const bool _overflow_k =
        (right > 0 && left > INT64_MAX - right) || (right < 0 && left < INT64_MIN - right);
    if (_overflow_k) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left + right;
}

/**
 * @brief Add two uint32 64-bit integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint64_t zlang_add_u64(uint64_t left, uint64_t right) {
    if (right > UINT64_MAX - left) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left + right;
}

/**
 * @brief Subtract two signed 64-bit integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE int64_t zlang_sub_i64(int64_t left, int64_t right) {
    const bool _overflow_k =
        (right < 0 && left > INT64_MAX + right) || (right > 0 && left < INT64_MIN + right);
    if (_overflow_k) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left - right;
}

/**
 * @brief Subtract two uint32 64-bit integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint64_t zlang_sub_u64(uint64_t left, uint64_t right) {
    if (right > left) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left - right;
}

/**
 * @brief Multiply two signed 64-bit integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE int64_t zlang_mul_i64(int64_t left, int64_t right) {
    if ((left == -1 && right == INT64_MIN) || (right == -1 && left == INT64_MIN)) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    uint64_t _magnitude_left_k = left < 0 ? (uint64_t)(-(left + 1)) + 1U : (uint64_t)left;
    uint64_t _magnitude_right_k = right < 0 ? (uint64_t)(-(right + 1)) + 1U : (uint64_t)right;
    const uint64_t _limit_k =
        (left < 0) != (right < 0) ? (uint64_t)INT64_MAX + 1U : (uint64_t)INT64_MAX;
    if (_magnitude_left_k != 0U && _magnitude_right_k > _limit_k / _magnitude_left_k) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    const uint64_t _result_k = _magnitude_left_k * _magnitude_right_k;
    if ((left < 0) != (right < 0)) {
        if (_result_k == (uint64_t)INT64_MAX + 1U) {
            return INT64_MIN;
        }
        return -(int64_t)_result_k;
    }
    return (int64_t)_result_k;
}

/**
 * @brief Multiply two uint32 64-bit integers, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint64_t zlang_mul_u64(uint64_t left, uint64_t right) {
    if (left != 0U && right > UINT64_MAX / left) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return left * right;
}

/**
 * @brief Divide two signed 64-bit integers, trapping on zero and overflow.
 */
ZLANG_STATIC_INLINE int64_t zlang_div_i64(int64_t left, int64_t right) {
    if (right == 0) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    if (left == INT64_MIN && right == -1) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left / right;
}

/**
 * @brief Divide two uint32 64-bit integers, trapping on zero.
 */
ZLANG_STATIC_INLINE uint64_t zlang_div_u64(uint64_t left, uint64_t right) {
    if (right == 0U) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left / right;
}

/**
 * @brief Remainder of two signed 64-bit integers.
 */
ZLANG_STATIC_INLINE int64_t zlang_mod_i64(int64_t left, int64_t right) {
    if (right == 0) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    if (left == INT64_MIN && right == -1) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left % right;
}

/**
 * @brief Remainder of two uint32 64-bit integers.
 */
ZLANG_STATIC_INLINE uint64_t zlang_mod_u64(uint64_t left, uint64_t right) {
    if (right == 0U) {
        zlang_trap(ZLANG_TRAP_DIVISION_BY_ZERO);
    }
    // cppcheck-suppress zerodiv
    // cppcheck-suppress zerodivcond
    return left % right;
}

/**
 * @brief Convert a signed 64-bit value to int32_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_to_i32_i64(int64_t value) {
    if (value < (int64_t)INT32_MIN || value > (int64_t)INT32_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (int32_t)value;
}

/**
 * @brief Convert an uint32 32-bit value to int32_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_to_i32_u32(uint32_t value) {
    if (value > (uint32_t)INT32_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (int32_t)value;
}

/**
 * @brief Convert a floating value to int32_t, trapping on invalid input.
 */
ZLANG_STATIC_INLINE int32_t zlang_to_i32_f64(double value) {
    if (!isfinite(value) || value < (double)INT32_MIN || value > (double)INT32_MAX) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    return (int32_t)value;
}

/**
 * @brief Convert a signed 64-bit value to uint32_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint32_t zlang_to_u32_i64(int64_t value) {
    if (value < 0 || value > (int64_t)UINT32_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (uint32_t)value;
}

/**
 * @brief Convert an uint32 32-bit value to uint32_t.
 */
ZLANG_STATIC_INLINE uint32_t zlang_to_u32_u32(uint32_t value) { return value; }

/**
 * @brief Convert a floating value to uint32_t, trapping on invalid input.
 */
ZLANG_STATIC_INLINE uint32_t zlang_to_u32_f64(double value) {
    if (!isfinite(value) || value < 0.0 || value > (double)UINT32_MAX) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    return (uint32_t)value;
}

/**
 * @brief Convert an uint32 64-bit value to int32_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE int32_t zlang_to_i32_u64(uint64_t value) {
    if (value > (uint64_t)INT32_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (int32_t)value;
}

/**
 * @brief Convert an uint32 64-bit value to uint32_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint32_t zlang_to_u32_u64(uint64_t value) {
    if (value > (uint64_t)UINT32_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (uint32_t)value;
}

/**
 * @brief Convert an uint32 64-bit value to int64_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE int64_t zlang_to_i64_u64(uint64_t value) {
    if (value > (uint64_t)INT64_MAX) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (int64_t)value;
}

/**
 * @brief Convert a signed 64-bit value to uint64_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE uint64_t zlang_to_u64_i64(int64_t value) {
    if (value < 0) {
        zlang_trap(ZLANG_TRAP_OVERFLOW);
    }
    return (uint64_t)value;
}

/**
 * @brief Convert an uint32 64-bit value to uint64_t.
 */
ZLANG_STATIC_INLINE uint64_t zlang_to_u64_u64(uint64_t value) { return value; }

/**
 * @brief Convert a floating value to uint64_t, trapping on invalid input.
 */
ZLANG_STATIC_INLINE uint64_t zlang_to_u64_f64(double value) {
    if (!isfinite(value) || value < 0.0 || value >= 18446744073709551616.0) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    return (uint64_t)value;
}

/**
 * @brief Convert a signed 64-bit value to int64_t, trapping on overflow.
 */
ZLANG_STATIC_INLINE int64_t zlang_to_i64_i64(int64_t value) { return value; }

/**
 * @brief Convert a floating value to int64_t, trapping on invalid input.
 */
ZLANG_STATIC_INLINE int64_t zlang_to_i64_f64(double value) {
    if (!isfinite(value) || value < -9223372036854775808.0 || value >= 9223372036854775808.0) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    return (int64_t)value;
}

/**
 * @brief Compare two string views by content.
 * @return -1 when left is byte-wise smaller, 0 when equal, 1 when greater.
 */
ZLANG_STATIC_INLINE int32_t zlang_string_equal_compare(zlang_string_t left, zlang_string_t right) {
    if ((left.data_ == NULL && left.length_ != 0U) ||
        (right.data_ == NULL && right.length_ != 0U)) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
    }
    const uint32_t _length_k = left.length_ < right.length_ ? left.length_ : right.length_;
    for (uint32_t _index = 0U; _index < _length_k; ++_index) {
        const uint8_t _left_k = (uint8_t)left.data_[_index];
        const uint8_t _right_k = (uint8_t)right.data_[_index];
        if (_left_k < _right_k) {
            return -1;
        }
        if (_left_k > _right_k) {
            return 1;
        }
    }
    if (left.length_ < right.length_) {
        return -1;
    }
    if (left.length_ > right.length_) {
        return 1;
    }
    return 0;
}

/**
 * @brief Test two string views for content equality.
 */
ZLANG_STATIC_INLINE bool zlang_string_equal(zlang_string_t left, zlang_string_t right) {
    return zlang_string_equal_compare(left, right) == 0;
}

/**
 * @brief Concatenate string views into caller-owned storage.
 * @param storage Destination buffer with room for `capacity + 1` bytes.
 * @param capacity Maximum number of content bytes, excluding the terminator.
 * @param parts String views to concatenate in order.
 * @param count Number of views.
 * @return A view of `storage` containing the concatenated bytes.
 *
 * Parts are copied from last to first so a caller-owned buffer may also be one
 * of the inputs. Overflow and insufficient capacity trap instead of growing.
 */
ZLANG_STATIC_INLINE zlang_string_t zlang_string_concat(char *storage, uint32_t capacity,
                                                       const zlang_string_t *parts, size_t count) {
    size_t _total_k = 0U;
    for (size_t _index = 0U; _index < count; ++_index) {
        if (parts == NULL || (parts[_index].data_ == NULL && parts[_index].length_ != 0U)) {
            zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
            return (zlang_string_t){NULL, 0U};
        }
        if ((size_t)parts[_index].length_ > (size_t)(UINT32_MAX - (uint32_t)_total_k)) {
            zlang_trap(ZLANG_TRAP_OVERFLOW);
            return (zlang_string_t){NULL, 0U};
        }
        _total_k += (size_t)parts[_index].length_;
    }
    if (_total_k > (size_t)capacity) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return (zlang_string_t){NULL, 0U};
    }
    if (_total_k != 0U && storage == NULL) {
        zlang_trap(ZLANG_TRAP_INVALID_ARGUMENT);
        return (zlang_string_t){NULL, 0U};
    }

    size_t _offset_k = _total_k;
    for (size_t _index = count; _index > 0U; --_index) {
        const zlang_string_t _part_k = parts[_index - 1U];
        _offset_k -= (size_t)_part_k.length_;
        if (_part_k.length_ != 0U) {
            memmove(storage + _offset_k, _part_k.data_, (size_t)_part_k.length_);
        }
    }
    if (storage != NULL) {
        storage[_total_k] = '\0';
    }
    return (zlang_string_t){storage, (uint32_t)_total_k};
}

/**
 * @brief Append a bounded string to caller-owned sequence storage.
 * @param storage Flat storage with `capacity * (element_capacity + 1)` bytes.
 * @param data String views updated with the stored element.
 * @param length Current element count; updated on success.
 * @param capacity Maximum element count.
 * @param element_capacity Content capacity of one element.
 * @param parts String views to concatenate into the new element.
 * @param count Number of views.
 * @return The stored string view.
 */
ZLANG_STATIC_INLINE zlang_string_t zlang_string_array_append(char *storage, zlang_string_t *data,
                                                             uint32_t *length, uint32_t capacity,
                                                             uint32_t element_capacity,
                                                             const zlang_string_t *parts,
                                                             size_t count) {
    if (storage == NULL || data == NULL || length == NULL || parts == NULL || *length >= capacity ||
        element_capacity == UINT32_MAX || capacity > UINT32_MAX / (element_capacity + 1U)) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return (zlang_string_t){NULL, 0U};
    }
    char *const _slot_k = storage + ((size_t)(*length) * (size_t)(element_capacity + 1U));
    const zlang_string_t _stored_k = zlang_string_concat(_slot_k, element_capacity, parts, count);
    data[*length] = _stored_k;
    ++(*length);
    return _stored_k;
}

/** @brief Rebind a length to caller-owned storage after an aggregate copy. */
ZLANG_STATIC_INLINE zlang_string_t zlang_string_attach(char *storage, uint32_t length,
                                                       uint32_t capacity) {
    if (storage == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return (zlang_string_t){(char *)0, 0U};
    }
    if (length > capacity) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return (zlang_string_t){storage, 0U};
    }
    storage[length] = '\0';
    zlang_string_t _result_k = {storage, length};
    return _result_k;
}

/** @brief Allocate a heap-owned bounded string slot. */
ZLANG_STATIC_INLINE zlang_string_t *zlang_string_heap_allocate(const uint32_t capacity) {
    if (capacity == UINT32_MAX) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return (zlang_string_t *)0;
    }
    const size_t _size_k = sizeof(zlang_string_t) + ((size_t)capacity + 1U);
    void *const _memory_k = ZLANG_ALLOCATE(_size_k);
    if (_memory_k == NULL) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return (zlang_string_t *)0;
    }
    zlang_string_t *const _value_k = (zlang_string_t *)_memory_k;
    char *const _storage_k = (char *)_memory_k + sizeof(zlang_string_t);
    _value_k->data_ = _storage_k;
    _value_k->length_ = 0U;
    _storage_k[0] = '\0';
    return _value_k;
}

/** @brief Copy a string view into caller-owned storage and return a bounded view. */
ZLANG_STATIC_INLINE zlang_string_t zlang_string_clone(zlang_string_t source, char *storage,
                                                      uint32_t capacity) {
    if (storage == NULL || capacity == 0U) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
    }
    uint32_t _count_k = source.length_;
    if (_count_k > capacity) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
    }
    if (_count_k > 0U) {
        memcpy(storage, source.data_, _count_k);
    }
    storage[_count_k] = '\0';
    zlang_string_t _result_k = {storage, _count_k};
    return _result_k;
}

#if defined(ZLANG_STD_VIEW)

/** @brief Bounded borrowed window over caller-owned contiguous storage. */
typedef struct zlang_view_t {
    void *data_;
    uint32_t length_;
    size_t element_size_;
} zlang_view_t;

/** @brief Create a bounded view with an offset and count. */
ZLANG_STATIC_INLINE zlang_view_t zlang_view_make(void *data, uint32_t capacity, uint32_t offset,
                                                 uint32_t count, size_t element_size) {
    if (data == NULL || element_size == 0U || offset > capacity || count > capacity - offset) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
    }
    zlang_view_t _view_k = {(char *)data + ((size_t)offset * element_size), count, element_size};
    return _view_k;
}

/** @brief Create a bounded read-only view with an offset and count. */
ZLANG_STATIC_INLINE zlang_view_t zlang_view_make_const(const void *data, uint32_t capacity,
                                                       uint32_t offset, uint32_t count,
                                                       size_t element_size) {
    if (data == NULL || element_size == 0U || offset > capacity || count > capacity - offset) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
    }
    zlang_view_t _view_k;
    memcpy(&_view_k.data_, &data, sizeof(data));
    _view_k.data_ = (char *)_view_k.data_ + ((size_t)offset * element_size);
    _view_k.length_ = count;
    _view_k.element_size_ = element_size;
    return _view_k;
}

#endif

/**
 * @brief Read an element pointer with a bounds trap.
 */
ZLANG_STATIC_INLINE void *zlang_array_get(void *data, uint32_t index, uint32_t length,
                                          size_t element_size) {
    if (data == NULL || index >= length || element_size == 0U) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
        return NULL;
    }
    return (char *)data + ((size_t)index * element_size);
}

/**
 * @brief Read a signed int32 element with a bounds trap.
 */
ZLANG_STATIC_INLINE int32_t zlang_array_get_i32(const int32_t *data, uint32_t index,
                                                uint32_t length) {
    if (data == NULL || index >= length) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
        return 0;
    }
    return data[index];
}

/**
 * @brief Read an unsigned int32 element with a bounds trap.
 */
ZLANG_STATIC_INLINE uint32_t zlang_array_get_u32(const uint32_t *data, uint32_t index,
                                                 uint32_t length) {
    if (data == NULL || index >= length) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
        return 0U;
    }
    return data[index];
}

/**
 * @brief Read a boolean element with a bounds trap.
 */
ZLANG_STATIC_INLINE bool zlang_array_get_bool(const bool *data, uint32_t index, uint32_t length) {
    if (data == NULL || index >= length) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
        return false;
    }
    return data[index];
}

/**
 * @brief Read a bounded string element with a bounds trap.
 */
ZLANG_STATIC_INLINE zlang_string_t zlang_array_get_string(const zlang_string_t *data,
                                                          uint32_t index, uint32_t length) {
    const zlang_string_t _empty_k = {NULL, 0U};
    if (data == NULL || index >= length) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
        return _empty_k;
    }
    return data[index];
}

/**
 * @brief Read one byte of a bounded string with a bounds trap.
 */
ZLANG_STATIC_INLINE uint32_t zlang_string_byte(zlang_string_t value, uint32_t index) {
    if (value.data_ == NULL || index >= value.length_) {
        zlang_trap(ZLANG_TRAP_BOUNDS);
        return 0U;
    }
    return (uint32_t)(unsigned char)value.data_[index];
}

/**
 * @brief Append one element to a fixed-capacity sequence, trapping on overflow.
 * @param data Sequence storage.
 * @param length Current element count; updated on success.
 * @param capacity Maximum element count.
 * @param element_size Size of one element in bytes.
 * @param value Element to copy from.
 */
ZLANG_STATIC_INLINE void zlang_array_append(void *data, uint32_t *length, uint32_t capacity,
                                            size_t element_size, const void *value) {
    if (data == NULL || length == NULL || value == NULL || element_size == 0U ||
        *length >= capacity) {
        zlang_trap(ZLANG_TRAP_CAPACITY);
        return;
    }
    memcpy((char *)data + ((size_t)(*length) * element_size), value, element_size);
    ++(*length);
}

#if defined(ZLANG_STD_RANDOM_GENERATE_INT32) || defined(ZLANG_STD_RANDOM_GENERATE_UINT32) ||       \
    defined(ZLANG_STD_RANDOM_GENERATE_INT64) || defined(ZLANG_STD_RANDOM_GENERATE_UINT64) ||       \
    defined(ZLANG_STD_RANDOM_GENERATE_FLOAT32) || defined(ZLANG_STD_RANDOM_GENERATE_FLOAT64)
#include "zlang/standard/random/state.h"
#endif

#if defined(ZLANG_STD_RANDOM_GENERATE_INT32)
#include "zlang/standard/random/generate_int32.h"
#endif
#if defined(ZLANG_STD_RANDOM_GENERATE_UINT32)
#include "zlang/standard/random/generate_uint32.h"
#endif
#if defined(ZLANG_STD_RANDOM_GENERATE_INT64)
#include "zlang/standard/random/generate_int64.h"
#endif
#if defined(ZLANG_STD_RANDOM_GENERATE_UINT64)
#include "zlang/standard/random/generate_uint64.h"
#endif
#if defined(ZLANG_STD_RANDOM_GENERATE_FLOAT32)
#include "zlang/standard/random/generate_float32.h"
#endif
#if defined(ZLANG_STD_RANDOM_GENERATE_FLOAT64)
#include "zlang/standard/random/generate_float64.h"
#endif

#if defined(ZLANG_STD_PROGRAM_OPTIONS_ARGUMENT_COUNT) ||                                           \
    defined(ZLANG_STD_PROGRAM_OPTIONS_ARGUMENT_AT) ||                                              \
    defined(ZLANG_STD_PROGRAM_OPTIONS_HAS_OPTION) ||                                               \
    defined(ZLANG_STD_PROGRAM_OPTIONS_OPTION_VALUE) || defined(ZLANG_STD_PROGRAM_OPTIONS_HAS_FLAG)
#include "zlang/standard/program/options.h"
#endif

#include "zlang/standard/io/stream.h"

#if defined(ZLANG_STD_RESULT)
#include "zlang/standard/result/result.h"

typedef struct zlang_std_result_executor_status_t {
    ZLANG_STD_RESULT_FIELDS_CODE
    zlang_executor_t *value_;
    ZLANG_STD_RESULT_FIELDS_WHAT
    ZLANG_STD_RESULT_TIME_FIELD
    ZLANG_STD_RESULT_DUMP_FIELD
} zlang_std_result_executor_status_t;

typedef struct zlang_std_result_strand_status_t {
    ZLANG_STD_RESULT_FIELDS_CODE
    zlang_strand_t *value_;
    ZLANG_STD_RESULT_FIELDS_WHAT
    ZLANG_STD_RESULT_TIME_FIELD
    ZLANG_STD_RESULT_DUMP_FIELD
} zlang_std_result_strand_status_t;

typedef struct zlang_std_result_work_guard_status_t {
    ZLANG_STD_RESULT_FIELDS_CODE
    zlang_work_guard_t value_;
    ZLANG_STD_RESULT_FIELDS_WHAT
    ZLANG_STD_RESULT_TIME_FIELD
    ZLANG_STD_RESULT_DUMP_FIELD
} zlang_std_result_work_guard_status_t;

typedef struct zlang_std_result_timer_status_t {
    ZLANG_STD_RESULT_FIELDS_CODE
    zlang_timer_t value_;
    ZLANG_STD_RESULT_FIELDS_WHAT
    ZLANG_STD_RESULT_TIME_FIELD
    ZLANG_STD_RESULT_DUMP_FIELD
} zlang_std_result_timer_status_t;

typedef struct zlang_std_result_thread_status_t {
    ZLANG_STD_RESULT_FIELDS_CODE
    zlang_thread_t value_;
    ZLANG_STD_RESULT_FIELDS_WHAT
    ZLANG_STD_RESULT_TIME_FIELD
    ZLANG_STD_RESULT_DUMP_FIELD
} zlang_std_result_thread_status_t;
#endif

#if defined(ZLANG_STD_CONCURRENT_EXECUTOR) || defined(ZLANG_STD_CONCURRENT_STRAND) ||              \
    defined(ZLANG_STD_CONCURRENT_WORK_GUARD) || defined(ZLANG_STD_CONCURRENT_POST) ||              \
    defined(ZLANG_STD_CONCURRENT_TIMER) || defined(ZLANG_STD_CONCURRENT_SPAWN) ||                  \
    defined(ZLANG_STD_CONCURRENT_JOIN)
#include "zlang/standard/concurrent/concurrent.h"
#endif

#if defined(ZLANG_STD_IO_READ) || defined(ZLANG_STD_IO_READ_LINE) ||                               \
    defined(ZLANG_STD_IO_WRITE_STRING) || defined(ZLANG_STD_IO_WRITE_BOOL) ||                      \
    defined(ZLANG_STD_IO_WRITE_I32) || defined(ZLANG_STD_IO_WRITE_U32) ||                          \
    defined(ZLANG_STD_IO_WRITE_I64) || defined(ZLANG_STD_IO_WRITE_U64) ||                          \
    defined(ZLANG_STD_IO_WRITE_F32) || defined(ZLANG_STD_IO_WRITE_F64)
#include "zlang/standard/io/io.h"
#endif

#if defined(ZLANG_STD_MATH_ABS_I32) || defined(ZLANG_STD_MATH_ABS_U32) ||                          \
    defined(ZLANG_STD_MATH_ABS_I64) || defined(ZLANG_STD_MATH_ABS_U64) ||                          \
    defined(ZLANG_STD_MATH_ABS_F32) || defined(ZLANG_STD_MATH_ABS_F64) ||                          \
    defined(ZLANG_STD_MATH_CLAMP_I32) || defined(ZLANG_STD_MATH_CLAMP_U32) ||                      \
    defined(ZLANG_STD_MATH_CLAMP_I64) || defined(ZLANG_STD_MATH_CLAMP_U64) ||                      \
    defined(ZLANG_STD_MATH_CLAMP_F32) || defined(ZLANG_STD_MATH_CLAMP_F64) ||                      \
    defined(ZLANG_STD_MATH_MIN_I32) || defined(ZLANG_STD_MATH_MIN_U32) ||                          \
    defined(ZLANG_STD_MATH_MIN_I64) || defined(ZLANG_STD_MATH_MIN_U64) ||                          \
    defined(ZLANG_STD_MATH_MIN_F32) || defined(ZLANG_STD_MATH_MIN_F64) ||                          \
    defined(ZLANG_STD_MATH_MAX_I32) || defined(ZLANG_STD_MATH_MAX_U32) ||                          \
    defined(ZLANG_STD_MATH_MAX_I64) || defined(ZLANG_STD_MATH_MAX_U64) ||                          \
    defined(ZLANG_STD_MATH_MAX_F32) || defined(ZLANG_STD_MATH_MAX_F64) ||                          \
    defined(ZLANG_STD_MATH_SQRT_F32) || defined(ZLANG_STD_MATH_SQRT_F64)
#include "zlang/standard/math/math.h"
#endif

#if defined(ZLANG_STD_STRINGS_COMPARE) || defined(ZLANG_STD_STRINGS_CONTAINS) ||                   \
    defined(ZLANG_STD_STRINGS_STARTS_WITH) || defined(ZLANG_STD_STRINGS_PARSE_INT32) ||            \
    defined(ZLANG_STD_STRINGS_FORMAT_INT32)
#include "zlang/standard/strings/strings.h"
#endif

#endif /* ZLANG_RUNTIME_RUNTIME_H */
