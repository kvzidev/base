// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#ifndef BASE_SPAN_H
#define BASE_SPAN_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Common source span (Segmento) used by the AST and diagnostics.
 * Line and column numbers are 1-based. Byte offsets are 0-based.
 */
typedef struct {
  size_t start_byte;
  size_t end_byte;
  size_t start_line;
  size_t start_col;
  size_t end_line;
  size_t end_col;
} Segmento;

typedef enum { BASE_DIAG_ERROR = 0, BASE_DIAG_WARNING = 1 } BaseDiagSeverity;

typedef struct {
  BaseDiagSeverity severity;
  Segmento span;
  char* code;
  char* message;
} BaseDiag;

typedef struct {
  BaseDiag* items;
  size_t count;
  size_t capacity;
} BaseDiagList;

void base_diag_list_init(BaseDiagList* list);
void base_diag_list_free(BaseDiagList* list);
int base_diag_add(BaseDiagList* list, BaseDiagSeverity severity, Segmento span,
                  const char* code, const char* message);
int base_diag_has_errors(const BaseDiagList* list);

Segmento segmento_make(size_t start_byte, size_t end_byte, size_t start_line,
                       size_t start_col, size_t end_line, size_t end_col);

#ifdef __cplusplus
}
#endif

#endif /* BASE_SPAN_H */
