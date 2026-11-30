/* Generated Zlang bridge declarations. */
#include <stdbool.h>
#include <stdint.h>
#include <zlang/runtime/runtime.h>

#ifndef ZLANG_BRIDGE_MATHUTIL_H
#define ZLANG_BRIDGE_MATHUTIL_H

#ifndef ZLANG_BRIDGE_SCAFFOLDING_DISABLED
typedef struct m_mathutil_bridge_api_zlang_Scale {
    int32_t factor;
} m_mathutil_bridge_api_zlang_Scale;

#endif

int32_t scale_value(int32_t value, int32_t factor);
int32_t scale_value_m1(int32_t *, int32_t);
int32_t scale_value_m2(int32_t, int32_t *);
int32_t scale_value_m3(int32_t *, int32_t *);

void zlang_mathutil_release(void *handle);
#endif
