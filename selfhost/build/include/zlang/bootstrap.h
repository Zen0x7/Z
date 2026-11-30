#ifndef ZLANG_SELFHOST_BOOTSTRAP_H
#define ZLANG_SELFHOST_BOOTSTRAP_H

#include <stddef.h>
#include <zlang/runtime/runtime.h>

void *zlang_project_acquire(size_t size);
void zlang_project_release(void *pointer);

#undef ZLANG_ALLOCATE
#undef ZLANG_RELEASE
#define ZLANG_ALLOCATE(size) zlang_project_acquire(size)
#define ZLANG_RELEASE(pointer) zlang_project_release(pointer)

#endif
