#include <stdbool.h>
#include <stdint.h>

#include <zlang/runtime/runtime.h>

/* generated value constants */
#define ZLANG_ZERO 0U
#define ZLANG_ONE 1U
#define ZLANG_TWO 2U

/* generated capacities */
#define ZLANG_FIRST_CAPACITY 2U
#define ZLANG_FIRST_LENGTH ZLANG_FIRST_EXTENT_0
#define ZLANG_FIRST_EXTENT_0 2U
#define ZLANG_SECOND_CAPACITY 2U
#define ZLANG_SECOND_LENGTH ZLANG_SECOND_EXTENT_0
#define ZLANG_SECOND_EXTENT_0 2U


/* generated sequence types */
typedef struct zlang_gen_array_i32_2_oh_t {
    int32_t data_[ZLANG_FIRST_CAPACITY];
} zlang_gen_array_i32_2_oh_t;

/* generated function prototypes */

int32_t app_fn_main(void);

int32_t app_fn_main(void) {
    zlang_gen_array_i32_2_oh_t *zlang_gen_first_storage_0 = zlang_shared_allocate(sizeof(zlang_gen_array_i32_2_oh_t), NULL);
    #define app_local_first (*zlang_gen_first_storage_0)
    app_local_first = (zlang_gen_array_i32_2_oh_t){ ZLANG_ZERO };
    zlang_gen_array_i32_2_oh_t *zlang_gen_second_storage_1 = zlang_gen_first_storage_0;
    #define app_local_second (*zlang_gen_second_storage_1)
    zlang_shared_retain(zlang_gen_second_storage_1);
    (void)app_local_second;

    int32_t zlang_gen_return_2 = 0;
    zlang_shared_release(zlang_gen_second_storage_1);
    zlang_shared_release(zlang_gen_first_storage_0);
    return zlang_gen_return_2;
}

int main(void) {
    return (int)app_fn_main();
}
