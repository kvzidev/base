// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include "base_span.h"

#include <stdlib.h>
#include <string.h>

static char* dup_str(const char* s) {
  if (!s) return NULL;
  size_t n = strlen(s);
  char* copy = (char*)malloc(n + 1);
  if (!copy) return NULL;
  memcpy(copy, s, n + 1);
  return copy;
}

Segmento segmento_make(size_t start_byte, size_t end_byte, size_t start_line,
                       size_t start_col, size_t end_line, size_t end_col) {
  Segmento seg;
  seg.start_byte = start_byte;
  seg.end_byte = end_byte;
  seg.start_line = start_line;
  seg.start_col = start_col;
  seg.end_line = end_line;
  seg.end_col = end_col;
  return seg;
}

void base_diag_list_init(BaseDiagList* list) {
  if (!list) return;
  list->items = NULL;
  list->count = 0;
  list->capacity = 0;
}

void base_diag_list_free(BaseDiagList* list) {
  if (!list) return;
  for (size_t i = 0; i < list->count; i++) {
    free(list->items[i].code);
    free(list->items[i].message);
  }
  free(list->items);
  list->items = NULL;
  list->count = 0;
  list->capacity = 0;
}

int base_diag_add(BaseDiagList* list, BaseDiagSeverity severity, Segmento span,
                  const char* code, const char* message) {
  if (!list) return -1;
  if (list->count == list->capacity) {
    size_t new_cap = list->capacity ? list->capacity * 2 : 8;
    BaseDiag* new_items =
        (BaseDiag*)realloc(list->items, new_cap * sizeof(BaseDiag));
    if (!new_items) return -1;
    list->items = new_items;
    list->capacity = new_cap;
  }
  BaseDiag* d = &list->items[list->count++];
  d->severity = severity;
  d->span = span;
  d->code = dup_str(code ? code : "E000");
  d->message = dup_str(message ? message : "");
  return 0;
}

int base_diag_has_errors(const BaseDiagList* list) {
  if (!list) return 0;
  for (size_t i = 0; i < list->count; i++) {
    if (list->items[i].severity == BASE_DIAG_ERROR) return 1;
  }
  return 0;
}
