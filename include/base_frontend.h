// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#ifndef BASE_FRONTEND_H
#define BASE_FRONTEND_H

#include <stddef.h>

#include "base_ast.h"
#include "base_span.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Syntax frontend interface.
 * Implements the indentation + `{ }` props grammar defined in
 * docs/grammar.kvms.
 */
typedef struct {
  const char* name;
  const char* version;
  int (*parse)(const char* source, size_t length, BaseDoc** out_doc,
               BaseDiagList* diags);
} BaseFrontend;

/* Built-in indentation-based frontend. */
const BaseFrontend* base_frontend_indent(void);

#ifdef __cplusplus
}
#endif

#endif /* BASE_FRONTEND_H */
