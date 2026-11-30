#include "bridge.h"

#include <stdlib.h>

int32_t take(const int32_t value) {
    return value;
}

int32_t take_m1(int32_t *const value) {
    const int32_t result = *value;
    zlang_own_release(value);
    return result;
}

void zlang_own_release(void *const handle) {
    free(handle);
}
