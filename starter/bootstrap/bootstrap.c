#include "bootstrap/bootstrap.h"

#include <stdlib.h>

/* Replace these hooks with mmap, a pool, or any custom allocator. */
void *zlang_project_acquire(const size_t size) {
    return malloc(size);
}

void zlang_project_release(void *const pointer) {
    free(pointer);
}
