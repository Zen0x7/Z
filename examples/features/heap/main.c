#define ZLANG_STD_IO_WRITE_STRING

#define ZLANG_STD_IO_WRITE_I32

#include <stdbool.h>
#include <stdint.h>

#include <zlang/runtime/runtime.h>

/* generated value constants */
#define ZLANG_ZERO 0U
#define ZLANG_ONE 1U
#define ZLANG_TWO 2U

/* generated string literals */
#define ZLANG_LITERAL_0_LENGTH 1U
static const char zlang_gen_literal_0_data[] = "\n";
static const zlang_string_t zlang_gen_literal_0 = { zlang_gen_literal_0_data, ZLANG_LITERAL_0_LENGTH };

/* generated function prototypes */

void app_fn_pass(int32_t app_param_value, int32_t *app_return);
void app_fn_pass_m1(int32_t *app_param_value, int32_t *app_return);
void app_fn_pass_m1_h(int32_t *app_param_value, int32_t **app_return);
int32_t app_fn_main(void);

void app_fn_pass(int32_t app_param_value, int32_t *app_return) {
    (*app_return) = app_param_value;
return;
}

void app_fn_pass_m1(int32_t *app_param_value_1, int32_t *app_return) {
    (*app_return) = (*app_param_value_1);
return;
}

void app_fn_pass_m1_h(int32_t *app_param_value, int32_t **app_return) {
    *app_return = app_param_value;
return;
}

int32_t app_fn_main(void) {
    int32_t *app_local_source = zlang_heap_allocate(sizeof(int32_t));
    (*app_local_source) = 7;
    int32_t *app_local_result;
    app_fn_pass_m1_h(app_local_source, &app_local_result);
    app_local_source = (void *)0;
    zlang_std_io_write_i32((*app_local_result));
    zlang_std_io_write_string(zlang_gen_literal_0);

    int32_t zlang_gen_return_2 = 0;
    zlang_heap_release(app_local_result);
    zlang_heap_release(app_local_source);
    return zlang_gen_return_2;
}

int main(void) {
    return (int)app_fn_main();
}
