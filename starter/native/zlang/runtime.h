#ifndef ZLANG_PROJECT_NATIVE_ZLANG_RUNTIME_H
#define ZLANG_PROJECT_NATIVE_ZLANG_RUNTIME_H

/* Project-local allocator wiring for the Zlang runtime. */
#include "../app/bootstrap.h"

#define ZLANG_ALLOCATE(size) zlang_project_acquire(size)
#define ZLANG_RELEASE(pointer) zlang_project_release(pointer)

#include <zlang/runtime/runtime.h>

#endif
