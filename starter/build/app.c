#define ZLANG_STD_RESULT

#define ZLANG_STD_CONCURRENT_EXECUTOR

#define ZLANG_STD_CONCURRENT_STRAND

#define ZLANG_STD_CONCURRENT_WORK_GUARD

#define ZLANG_STD_CONCURRENT_POST

#define ZLANG_STD_CONCURRENT_TIMER

#define ZLANG_STD_CONCURRENT_SPAWN

#define ZLANG_STD_CONCURRENT_JOIN

#define ZLANG_STD_IO_WRITE_STRING

#define ZLANG_STD_IO_WRITE_U32

#define ZLANG_STD_IO_WRITE_I32

#include <stdbool.h>
#include <stdint.h>
#include "bootstrap/bootstrap.h"
#define ZLANG_BRIDGE_SCAFFOLDING_DISABLED

#include "mathutil/bridge/mathutil.h"
#include <zlang/runtime/runtime.h>

/* generated value constants */
#define ZLANG_ZERO 0U
#define ZLANG_ONE 1U
#define ZLANG_TWO 2U

/* generated user types */
typedef struct app_struct_m_mathutil_bridge_api_zlang_scale_t app_struct_m_mathutil_bridge_api_zlang_scale_t;
typedef struct app_struct_m_mathutil_bridge_api_zlang_scale_t {
    int32_t factor_;
} app_struct_m_mathutil_bridge_api_zlang_scale_t;

/* generated string literals */
#define ZLANG_LITERAL_0_LENGTH 5U
static const char zlang_gen_literal_0_data[] = "task ";
static const zlang_string_t zlang_gen_literal_0 = { zlang_gen_literal_0_data, ZLANG_LITERAL_0_LENGTH };
#define ZLANG_LITERAL_1_LENGTH 1U
static const char zlang_gen_literal_1_data[] = "\n";
static const zlang_string_t zlang_gen_literal_1 = { zlang_gen_literal_1_data, ZLANG_LITERAL_1_LENGTH };
#define ZLANG_LITERAL_2_LENGTH 15U
static const char zlang_gen_literal_2_data[] = "factorial(5) = ";
static const zlang_string_t zlang_gen_literal_2 = { zlang_gen_literal_2_data, ZLANG_LITERAL_2_LENGTH };
#define ZLANG_LITERAL_3_LENGTH 20U
static const char zlang_gen_literal_3_data[] = "scale_value(7, 6) = ";
static const zlang_string_t zlang_gen_literal_3 = { zlang_gen_literal_3_data, ZLANG_LITERAL_3_LENGTH };
#define ZLANG_LITERAL_4_LENGTH 14U
static const char zlang_gen_literal_4_data[] = "heap_demo() = ";
static const zlang_string_t zlang_gen_literal_4 = { zlang_gen_literal_4_data, ZLANG_LITERAL_4_LENGTH };

/* generated function prototypes */

uint32_t app_fn_m_app_math_zlang_factorial(uint32_t app_param_value);
void app_fn_report(uint32_t app_param_value);
int32_t app_fn_drive(zlang_executor_t * app_param_e);
void app_fn_finish(zlang_executor_t * app_param_e, uint32_t app_param_value);
int32_t app_fn_heap_demo(void);
int32_t app_fn_main(void);

/* generated thread helpers */

typedef struct zlang_gen_thread_ctx_95 {
    zlang_executor_t * field_0_;
} zlang_gen_thread_ctx_95;
static void *zlang_gen_thread_thunk_95(void *context) {
    zlang_gen_thread_ctx_95 *const _ctx = (zlang_gen_thread_ctx_95 *)context;
    app_fn_drive(_ctx->field_0_);
    ZLANG_RELEASE(_ctx);
    return NULL;
}
static zlang_std_result_thread_status_t zlang_gen_spawn_95(zlang_executor_t * app_arg_0) {
    zlang_gen_thread_ctx_95 *const _ctx = (zlang_gen_thread_ctx_95 *)ZLANG_ALLOCATE(sizeof(zlang_gen_thread_ctx_95));
    _ctx->field_0_ = app_arg_0;
    return zlang_std_concurrent_spawn(zlang_thread_start(zlang_gen_thread_thunk_95, _ctx));
}


/* generated async helpers */

typedef struct zlang_gen_thread_ctx_79 {
    uint32_t field_0_;
} zlang_gen_thread_ctx_79;
static void *zlang_gen_thread_thunk_79(void *context) {
    zlang_gen_thread_ctx_79 *const _ctx = (zlang_gen_thread_ctx_79 *)context;
    app_fn_report(_ctx->field_0_);
    ZLANG_RELEASE(_ctx);
    return NULL;
}
static zlang_std_result_void_status_t zlang_gen_spawn_79(void *app_target, uint32_t app_target_kind, uint32_t app_arg_0) {
    zlang_gen_thread_ctx_79 *const _ctx = (zlang_gen_thread_ctx_79 *)ZLANG_ALLOCATE(sizeof(zlang_gen_thread_ctx_79));
    _ctx->field_0_ = app_arg_0;
    return zlang_std_concurrent_post(app_target, app_target_kind, zlang_gen_thread_thunk_79, _ctx);
}

typedef struct zlang_gen_thread_ctx_83 {
    uint32_t field_0_;
} zlang_gen_thread_ctx_83;
static void *zlang_gen_thread_thunk_83(void *context) {
    zlang_gen_thread_ctx_83 *const _ctx = (zlang_gen_thread_ctx_83 *)context;
    app_fn_report(_ctx->field_0_);
    ZLANG_RELEASE(_ctx);
    return NULL;
}
static zlang_std_result_void_status_t zlang_gen_spawn_83(void *app_target, uint32_t app_target_kind, uint32_t app_arg_0) {
    zlang_gen_thread_ctx_83 *const _ctx = (zlang_gen_thread_ctx_83 *)ZLANG_ALLOCATE(sizeof(zlang_gen_thread_ctx_83));
    _ctx->field_0_ = app_arg_0;
    return zlang_std_concurrent_post(app_target, app_target_kind, zlang_gen_thread_thunk_83, _ctx);
}

typedef struct zlang_gen_thread_ctx_87 {
    uint32_t field_0_;
} zlang_gen_thread_ctx_87;
static void *zlang_gen_thread_thunk_87(void *context) {
    zlang_gen_thread_ctx_87 *const _ctx = (zlang_gen_thread_ctx_87 *)context;
    app_fn_report(_ctx->field_0_);
    ZLANG_RELEASE(_ctx);
    return NULL;
}
static zlang_std_result_void_status_t zlang_gen_spawn_87(void *app_target, uint32_t app_target_kind, uint32_t app_arg_0) {
    zlang_gen_thread_ctx_87 *const _ctx = (zlang_gen_thread_ctx_87 *)ZLANG_ALLOCATE(sizeof(zlang_gen_thread_ctx_87));
    _ctx->field_0_ = app_arg_0;
    return zlang_std_concurrent_post(app_target, app_target_kind, zlang_gen_thread_thunk_87, _ctx);
}

typedef struct zlang_gen_thread_ctx_93 {
    zlang_executor_t * field_0_;
    uint32_t field_1_;
} zlang_gen_thread_ctx_93;
static void *zlang_gen_thread_thunk_93(void *context) {
    zlang_gen_thread_ctx_93 *const _ctx = (zlang_gen_thread_ctx_93 *)context;
    app_fn_finish(_ctx->field_0_, _ctx->field_1_);
    ZLANG_RELEASE(_ctx);
    return NULL;
}
static zlang_std_result_void_status_t zlang_gen_spawn_93(void *app_target, uint32_t app_target_kind, uint32_t app_delay, zlang_executor_t * app_arg_0, uint32_t app_arg_1) {
    zlang_gen_thread_ctx_93 *const _ctx = (zlang_gen_thread_ctx_93 *)ZLANG_ALLOCATE(sizeof(zlang_gen_thread_ctx_93));
    _ctx->field_0_ = app_arg_0;
    _ctx->field_1_ = app_arg_1;
    return zlang_std_concurrent_timer(app_target, app_target_kind, app_delay, zlang_gen_thread_thunk_93, _ctx);
}


uint32_t app_fn_m_app_math_zlang_factorial(uint32_t app_param_value) {
    if (app_param_value == 0U) {
        return 1U;
    }

    return zlang_mul_u32(app_param_value, app_fn_m_app_math_zlang_factorial(zlang_sub_u32(app_param_value, 1U)));
}

void app_fn_report(uint32_t app_param_value_5) {
    zlang_std_io_write_string(zlang_gen_literal_0);
    zlang_std_io_write_u32(app_param_value_5);
    zlang_std_io_write_string(zlang_gen_literal_1);

        return;
}

int32_t app_fn_drive(zlang_executor_t * app_param_e) {
    zlang_executor_run(app_param_e);

    return 0;
}

void app_fn_finish(zlang_executor_t * app_param_e_6, uint32_t app_param_value) {
    zlang_executor_stop(app_param_e_6);

        return;
}

int32_t app_fn_heap_demo(void) {
    int32_t *app_local_owned = zlang_heap_allocate(sizeof(int32_t));
    (*app_local_owned) = 10;
    int32_t *app_local_common = zlang_shared_allocate(sizeof(int32_t), NULL);
    (*app_local_common) = 20;

    int32_t zlang_gen_return_7 = zlang_add_i32((*app_local_owned), (*app_local_common));
    zlang_shared_release(app_local_common);
    zlang_heap_release(app_local_owned);
    return zlang_gen_return_7;
}

int32_t app_fn_main(void) {
    uint32_t app_local_count = 5U;
    zlang_std_io_write_string(zlang_gen_literal_2);
    zlang_std_io_write_u32(app_fn_m_app_math_zlang_factorial(app_local_count));
    zlang_std_io_write_string(zlang_gen_literal_1);
    int32_t app_local_scaled = scale_value(7, 6);
    zlang_std_io_write_string(zlang_gen_literal_3);
    zlang_std_io_write_i32(app_local_scaled);
    zlang_std_io_write_string(zlang_gen_literal_1);
    zlang_std_io_write_string(zlang_gen_literal_4);
    zlang_std_io_write_i32(app_fn_heap_demo());
    zlang_std_io_write_string(zlang_gen_literal_1);
    /* Every concurrency call returns a result. Check it before taking the handle: `get()` on a
       failed result would hand back an empty slot. The result itself is a value type, so it is safe
       to pass between functions with `clone`. */
    zlang_std_result_executor_status_t app_local_engine_result = zlang_std_concurrent_executor();

    if (!zlang_std_status_is_ok(app_local_engine_result.code_)) {
        zlang_std_io_write_string(app_local_engine_result.what_);
        zlang_std_io_write_string(zlang_gen_literal_1);

        return zlang_neg_i32(1);
    }

    zlang_executor_t * app_local_engine = app_local_engine_result.value_;
    zlang_std_result_strand_status_t app_local_ordered_result = zlang_std_concurrent_strand(app_local_engine);

    if (!zlang_std_status_is_ok(app_local_ordered_result.code_)) {
        zlang_std_io_write_string(app_local_ordered_result.what_);
        zlang_std_io_write_string(zlang_gen_literal_1);

        return zlang_neg_i32(2);
    }

    zlang_strand_t * app_local_ordered = app_local_ordered_result.value_;
    zlang_gen_spawn_79(app_local_engine, 0U, 1U);
    zlang_gen_spawn_83(app_local_ordered, 1U, 2U);
    zlang_gen_spawn_87(app_local_ordered, 1U, 3U);
    zlang_gen_spawn_93(app_local_engine, 0U, 5U, app_local_engine, 0U);
    zlang_std_result_thread_status_t app_local_driver_result = zlang_gen_spawn_95(app_local_engine);

    if (!zlang_std_status_is_ok(app_local_driver_result.code_)) {
        zlang_std_io_write_string(app_local_driver_result.what_);
        zlang_std_io_write_string(zlang_gen_literal_1);

        return zlang_neg_i32(3);
    }

    zlang_thread_t app_local_driver = app_local_driver_result.value_;
        zlang_std_concurrent_join(&app_local_driver);

    return 0;
}

int main(void) {
    return (int)app_fn_main();
}
