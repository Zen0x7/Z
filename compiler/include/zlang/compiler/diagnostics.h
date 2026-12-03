/** @file
 * @brief Stable diagnostic codes and source locations.
 */

#ifndef ZLANG_COMPILER_DIAGNOSTICS_H
#define ZLANG_COMPILER_DIAGNOSTICS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Codes match the categories published in SPEC.md. */
/* Reported only when the driver fails without a diagnostic: it marks a compiler bug, not a source
   error, so it never describes user code. */
#define ZLANG_DIAGNOSTIC_INTERNAL_FAILURE 1000U
#define ZLANG_DIAGNOSTIC_UNEXPECTED_TOKEN 1001U
#define ZLANG_DIAGNOSTIC_UNTERMINATED_STRING 1002U
#define ZLANG_DIAGNOSTIC_INVALID_CHARACTER 1003U
#define ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT 1004U
#define ZLANG_DIAGNOSTIC_LITERAL_OUT_OF_RANGE 2001U
#define ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION 2002U
#define ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER 2003U
#define ZLANG_DIAGNOSTIC_TYPE_MISMATCH 2004U
#define ZLANG_DIAGNOSTIC_SHADOWED_DECLARATION 2005U
#define ZLANG_DIAGNOSTIC_STRING_CAPACITY_REQUIRED 2006U
#define ZLANG_DIAGNOSTIC_NON_EXHAUSTIVE_MATCH 2007U
#define ZLANG_DIAGNOSTIC_DEFAULT_HIDES_VARIANTS 2008U
#define ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE 3001U
#define ZLANG_DIAGNOSTIC_UNUSED_CAPACITY 3002U
#define ZLANG_DIAGNOSTIC_INITIALIZER_TOO_LONG 3003U
#define ZLANG_DIAGNOSTIC_UNNECESSARY_REFERENCE 3004U
#define ZLANG_DIAGNOSTIC_STATIC_CONTAINER_CONFLICT 3005U
#define ZLANG_DIAGNOSTIC_STACK_OVERFLOW 3006U
#define ZLANG_DIAGNOSTIC_MOVE_DOWNGRADE 3007U
#define ZLANG_DIAGNOSTIC_VIEW_ESCAPE 3008U
#define ZLANG_DIAGNOSTIC_SHARED_STATIC_NESTING 3009U
#define ZLANG_DIAGNOSTIC_ILLEGAL_MOVE 3010U
#define ZLANG_DIAGNOSTIC_HEAP_CONTROL_FLOW 3011U
#define ZLANG_DIAGNOSTIC_UNJOINED_THREAD 3012U
#define ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN 3013U
#define ZLANG_DIAGNOSTIC_OWNERSHIP_LEAK 3014U
#define ZLANG_DIAGNOSTIC_OWNERSHIP_DOUBLE_RELEASE 3015U
#define ZLANG_DIAGNOSTIC_OWNERSHIP_ESCAPE 3016U
#define ZLANG_DIAGNOSTIC_INVALID_NATIVE_MOVE 3017U
#define ZLANG_DIAGNOSTIC_INVALID_LOCK_ORDER 3018U
#define ZLANG_DIAGNOSTIC_SPECIALIZATION_LIMIT 3019U
#define ZLANG_DIAGNOSTIC_SHARED_CYCLE 3020U
#define ZLANG_DIAGNOSTIC_HEAP_OWNERSHIP_REQUIRED 3021U
#define ZLANG_DIAGNOSTIC_RECURSIVE_REQUIRED 3022U
#define ZLANG_DIAGNOSTIC_WEAK_DANGLING 3023U
#define ZLANG_DIAGNOSTIC_VALUE_CYCLE 3024U
#define ZLANG_DIAGNOSTIC_EMISSION_LIMIT 3025U

typedef struct zlang_diagnostic_t {
    uint16_t code_;
    bool is_warning_;
    uint32_t line_;
    uint32_t column_;
    const char *message_;
} zlang_diagnostic_t;

typedef struct zlang_diagnostics_t {
    zlang_diagnostic_t *items_;
    size_t capacity_;
    size_t count_;
} zlang_diagnostics_t;

void zlang_diagnostics_init(zlang_diagnostics_t *diagnostics, zlang_diagnostic_t *items,
                            size_t capacity);

bool zlang_diagnostics_add(zlang_diagnostics_t *diagnostics, uint16_t code, uint32_t line,
                           uint32_t column, const char *message);

bool zlang_diagnostics_add_warning(zlang_diagnostics_t *diagnostics, uint16_t code, uint32_t line,
                                   uint32_t column, const char *message);

bool zlang_diagnostics_contains(const zlang_diagnostics_t *diagnostics, uint16_t code);

#endif /* ZLANG_COMPILER_DIAGNOSTICS_H */
