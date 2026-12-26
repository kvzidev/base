// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include "base_comp_base.h"

#include <stdlib.h>
#include <string.h>

static char* cstrdup(const char* s) {
  if (!s) return NULL;
  size_t n = strlen(s);
  char* copy = (char*)malloc(n + 1);
  if (!copy) return NULL;
  memcpy(copy, s, n + 1);
  return copy;
}

int comp_base_init(CompBase* self, const char* name, BaseClase clase,
                   int is_builtin, int focusable, int allows_children,
                   const CompBaseOps* ops) {
  if (!self || !name || !ops) return -1;
  memset(self, 0, sizeof(*self));
  self->name = cstrdup(name);
  if (!self->name) return -1;
  self->clase = clase;
  self->is_builtin = is_builtin ? 1 : 0;
  self->focusable = focusable ? 1 : 0;
  self->allows_children = allows_children ? 1 : 0;
  self->ops = ops;
  return 0;
}

int comp_base_add_default_prop(CompBase* self, const char* key,
                               BaseValue* value) {
  if (!self || !key || !value) return -1;
  for (size_t i = 0; i < self->default_props_count; i++) {
    if (strcmp(self->default_props[i].key, key) == 0) {
      base_value_free(self->default_props[i].value);
      self->default_props[i].value = value;
      return 0;
    }
  }
  if (self->default_props_count == self->default_props_cap) {
    size_t nc = self->default_props_cap ? self->default_props_cap * 2 : 4;
    BaseKV* np = (BaseKV*)realloc(self->default_props, nc * sizeof(BaseKV));
    if (!np) {
      base_value_free(value);
      return -1;
    }
    self->default_props = np;
    self->default_props_cap = nc;
  }
  self->default_props[self->default_props_count].key = cstrdup(key);
  if (!self->default_props[self->default_props_count].key) {
    base_value_free(value);
    return -1;
  }
  self->default_props[self->default_props_count].value = value;
  self->default_props_count++;
  return 0;
}

void comp_base_cleanup(CompBase* self) {
  if (!self) return;
  free(self->name);
  self->name = NULL;
  for (size_t i = 0; i < self->default_props_count; i++) {
    free(self->default_props[i].key);
    base_value_free(self->default_props[i].value);
  }
  free(self->default_props);
  self->default_props = NULL;
  self->default_props_count = 0;
  self->default_props_cap = 0;
}
