#ifndef ZLANG_PROJECT_BOOTSTRAP_H
#define ZLANG_PROJECT_BOOTSTRAP_H

#include <stddef.h>

void *zlang_project_acquire(size_t size);
void zlang_project_release(void *pointer);

#define ZLANG_ALLOCATE(size) zlang_project_acquire(size)
#define ZLANG_RELEASE(pointer) zlang_project_release(pointer)

#endif
