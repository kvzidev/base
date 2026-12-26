// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#ifndef BASE_REGISTRY_H
#define BASE_REGISTRY_H

#include "base_ast.h"
#include "base_comp_base.h"
#include "base_span.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Registry of CompBase implementations (built-in elements and user `comp`
 * defs). Takes ownership of every registered CompBase pointer.
 */
struct BaseRegistry {
  CompBase** items;
  size_t count;
  size_t capacity;
};

void base_registry_init(BaseRegistry* reg);
void base_registry_free(BaseRegistry* reg);

/* Registers a concrete CompBase implementation (ownership transferred to reg).
 */
int base_registry_register(BaseRegistry* reg, CompBase* comp);

/* Convenience helper: registers all built-in elements from base_elements.h. */
int base_registry_register_builtins(BaseRegistry* reg);

/* Registers all `comp` definitions declared in a parsed BaseDoc. */
int base_registry_register_doc_defs(BaseRegistry* reg, const BaseDoc* doc,
                                    BaseDiagList* diags);

const CompBase* base_registry_find(const BaseRegistry* reg, const char* name);

/*
 * Validates a document's AST exclusively via registered CompBase contracts:
 * - Every node type must exist in the registry.
 * - Event attributes (`en_*`) must be inert signal strings (no JS/script
 * blocks).
 * - Applies default props from CompBase schemas where omitted.
 * - Calls CompBase.ops->validate if defined.
 */
int base_validate_doc(const BaseRegistry* reg, BaseDoc* doc,
                      BaseDiagList* diags);

#ifdef __cplusplus
}
#endif

#endif /* BASE_REGISTRY_H */
