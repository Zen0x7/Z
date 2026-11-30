/** @file
 * @brief Deterministic lifecycle certificate writer and verifier API.
 */

#ifndef ZLANG_COMPILER_CERTIFICATE_H
#define ZLANG_COMPILER_CERTIFICATE_H

#include "zlang/compiler/lifetime.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZLANG_CERTIFICATE_SCHEMA 1U
#define ZLANG_CERTIFICATE_TOOLCHAIN "0.50.0"
#define ZLANG_CERTIFICATE_LANGUAGE "0.50"
#define ZLANG_CERTIFICATE_HASH_ALGORITHM "zlang-rot64"

uint64_t zlang_certificate_hash(const char *bytes, size_t length);

/* Writes the certificate and reports why it refused on `message` (may be NULL).
   The writer refuses when the emitted C performs more heap releases than the lifetime plan
   describes: the certificate would otherwise claim completeness for a release it does not cover. */
bool zlang_certificate_write(const char *path, const char *source_file, const char *c_source,
                             const zlang_lifetime_plan_t *plan, char *message, size_t capacity);

bool zlang_certificate_verify(const char *certificate_path, const char *source_path,
                              const char *c_path, char *message, size_t capacity);

/* Verifies already-read buffers. Every buffer must be NUL-terminated and must not
   contain an embedded NUL; embedded NUL bytes are rejected as malformed input. */
bool zlang_certificate_verify_buffers(const char *certificate, size_t certificate_length,
                                      const char *source, size_t source_length,
                                      const char *c_source, size_t c_length, char *message,
                                      size_t capacity);

#endif /* ZLANG_COMPILER_CERTIFICATE_H */
