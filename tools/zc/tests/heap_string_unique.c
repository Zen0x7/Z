#define ZLANG_STD_IO_WRITE_STRING

#include <stdbool.h>
#include <stdint.h>

#include <zlang/runtime/runtime.h>

/* generated value constants */
#define ZLANG_ZERO 0U
#define ZLANG_ONE 1U
#define ZLANG_TWO 2U

/* generated capacities */
#define ZLANG_NAME_CAPACITY 8U

/* generated string literals */
#define ZLANG_LITERAL_0_LENGTH 4U
static const char zlang_gen_literal_0_data[] = "hola";
static const zlang_string_t zlang_gen_literal_0 = { zlang_gen_literal_0_data, ZLANG_LITERAL_0_LENGTH };
#define ZLANG_LITERAL_1_LENGTH 1U
static const char zlang_gen_literal_1_data[] = "\n";
static const zlang_string_t zlang_gen_literal_1 = { zlang_gen_literal_1_data, ZLANG_LITERAL_1_LENGTH };

/* generated function prototypes */

int32_t app_fn_main(void);

int32_t app_fn_main(void) {
    char *zlang_gen_name_storage_2 = (char *)zlang_heap_allocate(ZLANG_NAME_CAPACITY + ZLANG_ONE);
    zlang_string_t app_local_name = zlang_string_concat(zlang_gen_name_storage_2, ZLANG_NAME_CAPACITY, (zlang_string_t[]){ zlang_gen_literal_0 }, ZLANG_ONE);
    zlang_std_io_write_string(app_local_name);
    zlang_std_io_write_string(zlang_gen_literal_1);

    int32_t zlang_gen_return_3 = 0;
    zlang_heap_release(zlang_gen_name_storage_2);
    return zlang_gen_return_3;
}

int main(void) {
    return (int)app_fn_main();
}
