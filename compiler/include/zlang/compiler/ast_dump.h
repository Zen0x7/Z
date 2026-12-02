/** @file
 * @brief Stable JSON view of the parsed program, used by `zlang --emit-ast`.
 */

#ifndef ZLANG_COMPILER_AST_DUMP_H
#define ZLANG_COMPILER_AST_DUMP_H

#include "zlang/compiler/ast.h"

#include <stdio.h>

/** @brief Write the statement and expression tables of @p program as JSON.
 *
 * The dump mirrors the arrays the compiler works with: one object per statement and one per
 * expression, each with its kind name, source position and the indices that link them. It is not a
 * tree; a consumer walks `body_start_`/`body_count_` and `argument_indices_` to rebuild one. The
 * shape of this JSON is part of the tool contract, so a field is only added, never renamed.
 *
 * @param program Parsed program. Required.
 * @param stream Destination stream. Required.
 * @return True when the whole dump was written.
 */
bool zlang_ast_dump_json(const zlang_program_t *program, FILE *stream);

#endif /* ZLANG_COMPILER_AST_DUMP_H */
