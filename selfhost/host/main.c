#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <zlang/runtime/runtime.h>

/* The production driver prefixes root functions with app_fn_; the bootstrap
   translator keeps source names. The build selects the entry name it links. */
#ifndef ZLANG_SELFHOST_ENTRY
#define ZLANG_SELFHOST_ENTRY app_fn_compile_all
#endif

int32_t ZLANG_SELFHOST_ENTRY(void);

void host_set_arguments(int argc, char **argv);

int main(int argc, char **argv) {
    host_set_arguments(argc, argv);
    return (int)ZLANG_SELFHOST_ENTRY();
}
