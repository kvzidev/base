// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#ifndef BASE_COMP_BASE_H
#define BASE_COMP_BASE_H

#include "base_ast.h"
#include "base_span.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations so CompBase vtable stays decoupled from internals. */
typedef struct CompBase CompBase;
typedef struct BaseRegistry BaseRegistry;
typedef struct BaseLayoutNode BaseLayoutNode;
typedef struct BaseDrawList BaseDrawList;

/*
 * Virtual operation table implemented by every concrete element (and by the
 * generic component wrapper for user-defined `comp` declarations).
 *
 * The core engine (registry, validator, layout, painter) interacts exclusively
 * through CompBase + CompBaseOps, never via strcmp(node->tipo, ...).
 */
typedef struct {
  /* Optional element-specific validation hook. Return 0 on success, -1 on
   * error. */
  int (*validate)(const CompBase* self, BaseNode* node, BaseDiagList* diags);

  /* Computes geometry and creates the BaseLayoutNode subtree for `node`. */
  BaseLayoutNode* (*layout)(const CompBase* self, const BaseNode* node,
                            const BaseRegistry* reg, double x, double y,
                            double avail_w, int* next_tab_index);

  /* Emits abstract paint command(s) for `ln` into `out`. */
  int (*paint)(const CompBase* self, const BaseLayoutNode* ln,
               BaseDrawList* out);

  /* Optional destructor for heap-allocated subtypes (NULL for static
   * built-ins). */
  void (*destroy)(CompBase* self);
} CompBaseOps;

/*
 * Abstract base contract (`CompBase`).
 * Not registered in BaseRegistry itself and not usable directly in `.base`
 * files. Concrete elements in `base_elements.h` embed `CompBase base;` as their
 * first field.
 */
struct CompBase {
  char* name;
  BaseClase clase;
  int is_builtin;
  int focusable;
  int allows_children;
  BaseKV* default_props;
  size_t default_props_count;
  size_t default_props_cap;
  const CompBaseOps* ops;
};

int comp_base_init(CompBase* self, const char* name, BaseClase clase,
                   int is_builtin, int focusable, int allows_children,
                   const CompBaseOps* ops);

int comp_base_add_default_prop(CompBase* self, const char* key,
                               BaseValue* value);
void comp_base_cleanup(CompBase* self);

#ifdef __cplusplus
}
#endif

#endif /* BASE_COMP_BASE_H */
