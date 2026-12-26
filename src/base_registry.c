// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include "base_registry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base_elements.h"

void base_registry_init(BaseRegistry* reg) {
  if (!reg) return;
  reg->items = NULL;
  reg->count = 0;
  reg->capacity = 0;
}

void base_registry_free(BaseRegistry* reg) {
  if (!reg) return;
  for (size_t i = 0; i < reg->count; i++) {
    CompBase* c = reg->items[i];
    if (!c) continue;
    if (c->ops && c->ops->destroy) {
      c->ops->destroy(c);
    } else {
      comp_base_cleanup(c);
    }
  }
  free(reg->items);
  reg->items = NULL;
  reg->count = 0;
  reg->capacity = 0;
}

int base_registry_register(BaseRegistry* reg, CompBase* comp) {
  if (!reg || !comp) return -1;
  if (reg->count == reg->capacity) {
    size_t nc = reg->capacity ? reg->capacity * 2 : 12;
    CompBase** ni = (CompBase**)realloc(reg->items, nc * sizeof(CompBase*));
    if (!ni) {
      if (comp->ops && comp->ops->destroy) comp->ops->destroy(comp);
      return -1;
    }
    reg->items = ni;
    reg->capacity = nc;
  }
  reg->items[reg->count++] = comp;
  return 0;
}

int base_registry_register_builtins(BaseRegistry* reg) {
  return base_elements_register_all(reg);
}

const CompBase* base_registry_find(const BaseRegistry* reg, const char* name) {
  if (!reg || !name) return NULL;
  for (size_t i = 0; i < reg->count; i++) {
    if (reg->items[i] && strcmp(reg->items[i]->name, name) == 0) {
      return reg->items[i];
    }
  }
  return NULL;
}

int base_registry_register_doc_defs(BaseRegistry* reg, const BaseDoc* doc,
                                    BaseDiagList* diags) {
  if (!reg || !doc) return -1;
  for (size_t i = 0; i < doc->comp_defs_count; i++) {
    const BaseCompDef* def = doc->comp_defs[i];
    if (base_registry_find(reg, def->name) != NULL) {
      char msg[128];
      snprintf(msg, sizeof(msg), "Duplicate component definition '%s'.",
               def->name);
      base_diag_add(diags, BASE_DIAG_ERROR, def->span, "E_DUP_COMP", msg);
      return -1;
    }
    CompBase* comp = base_component_create(def);
    if (!comp || base_registry_register(reg, comp) != 0) return -1;
  }
  return 0;
}

/* Reject event strings that look like embedded executable JS/scripts. */
static int is_inert_signal_id(const char* val) {
  if (!val || val[0] == '\0') return 0;
  if (strchr(val, ';') || strchr(val, '{') || strchr(val, '}') ||
      strstr(val, "=>") || strstr(val, "function ") ||
      strstr(val, "javascript:")) {
    return 0;
  }
  return 1;
}

static int validate_node(const BaseRegistry* reg, BaseNode* node,
                         BaseDiagList* diags) {
  const CompBase* schema = base_registry_find(reg, node->tipo);
  if (!schema) {
    char msg[128];
    snprintf(msg, sizeof(msg),
             "Unknown element or component '%s' (must extend CompBase or be "
             "declared with 'comp').",
             node->tipo);
    base_diag_add(diags, BASE_DIAG_ERROR, node->span, "E_UNKNOWN_COMP", msg);
    return -1;
  }
  /* Reject children on leaf elements (e.g. img) */
  if (!schema->allows_children && node->hijos_count > 0) {
    char msg[128];
    snprintf(msg, sizeof(msg), "Element '%s' cannot contain child nodes.",
             node->tipo);
    base_diag_add(diags, BASE_DIAG_ERROR, node->span, "E_NO_CHILDREN", msg);
    return -1;
  }

  /* Apply CompBase defaults when omitted */
  for (size_t i = 0; i < schema->default_props_count; i++) {
    if (!base_node_get_prop(node, schema->default_props[i].key)) {
      BaseValue* cloned = base_value_clone(schema->default_props[i].value);
      if (cloned)
        base_node_set_prop(node, schema->default_props[i].key, cloned);
    }
  }

  /* Validate event hooks stay inert strings/signal IDs */
  for (size_t i = 0; i < node->eventos_count; i++) {
    const char* ev_val = base_value_as_str(node->eventos[i].value);
    if (!is_inert_signal_id(ev_val)) {
      char msg[160];
      snprintf(msg, sizeof(msg),
               "Event binding '%s' must be an inert signal ID string, not "
               "executable script.",
               node->eventos[i].key);
      base_diag_add(diags, BASE_DIAG_ERROR, node->span, "E_SCRIPT_EVENT", msg);
      return -1;
    }
  }

  /* Run element-specific validation hook if provided */
  if (schema->ops && schema->ops->validate) {
    if (schema->ops->validate(schema, node, diags) != 0) return -1;
  }

  /* Recurse into hijos */
  for (size_t i = 0; i < node->hijos_count; i++) {
    if (validate_node(reg, node->hijos[i], diags) != 0) return -1;
  }
  return 0;
}

int base_validate_doc(const BaseRegistry* reg, BaseDoc* doc,
                      BaseDiagList* diags) {
  if (!reg || !doc) return -1;
  int status = 0;
  for (size_t i = 0; i < doc->comp_defs_count; i++) {
    BaseCompDef* def = doc->comp_defs[i];
    for (size_t j = 0; j < def->body_count; j++) {
      if (validate_node(reg, def->body[j], diags) != 0) status = -1;
    }
  }
  for (size_t i = 0; i < doc->nodos_count; i++) {
    if (validate_node(reg, doc->nodos[i], diags) != 0) status = -1;
  }
  return status;
}
