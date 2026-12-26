// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#ifndef BASE_AST_H
#define BASE_AST_H

#include <stddef.h>

#include "base_span.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BASE_AST_VERSION "0.1"

/*
 * Every node in a BASE AST is either a built-in/custom element (bloque, p,
 * botón, enlace, img, t1..t4, ...) or a component invocation (llamada_comp).
 * Note: bloque is an ELEMENTO, not a separate class.
 */
typedef enum { BASE_CLASE_ELEMENTO = 0, BASE_CLASE_COMPONENTE = 1 } BaseClase;

/* Structured property/metadata/argument value matching grammar.kvms */
typedef enum {
  BASE_VAL_STRING = 0,
  BASE_VAL_NUMBER = 1,
  BASE_VAL_BOOL = 2,
  BASE_VAL_LIST = 3,
  BASE_VAL_OBJECT = 4
} BaseValueKind;

typedef struct BaseKV BaseKV;

typedef struct BaseValue {
  BaseValueKind kind;
  union {
    char* str;
    struct {
      double num;
      char* raw; /* exact numeric lexeme for lossless JSON output */
    } number;
    int boolean;
    struct {
      struct BaseValue** items;
      size_t count;
      size_t cap;
    } list;
    struct {
      BaseKV* entries;
      size_t count;
      size_t cap;
    } object;
  } as;
} BaseValue;

struct BaseKV {
  char* key;
  BaseValue* value;
};

typedef struct BaseNode {
  BaseClase clase;
  char* tipo;
  char* id; /* CompBase: optional unique identifier */
  BaseKV* props;
  size_t props_count;
  size_t props_cap;
  BaseKV* eventos; /* Declarative inert signal bindings (en_*) */
  size_t eventos_count;
  size_t eventos_cap;
  struct BaseNode** hijos;
  size_t hijos_count;
  size_t hijos_cap;
  Segmento span;
  char* origen;
  int expandido;
} BaseNode;

/* Reusable component declaration: comp Name(param: default): */
typedef struct {
  char* name;
  BaseKV* params;
  size_t params_count;
  size_t params_cap;
  BaseNode** body;
  size_t body_count;
  size_t body_cap;
  Segmento span;
} BaseCompDef;

/* Root document: meta, comp declarations, and lienzo (body/viewport). */
typedef struct {
  char* version;
  char* modo;    /* "directo" or "expandido" */
  char* dominio; /* non-NULL for `dominio <name>` library files */
  BaseKV* meta;
  size_t meta_count;
  size_t meta_cap;
  BaseCompDef** comp_defs;
  size_t comp_defs_count;
  size_t comp_defs_cap;
  BaseNode** nodos;
  size_t nodos_count;
  size_t nodos_cap;
} BaseDoc;

const char* base_clase_to_str(BaseClase clase);

/* BaseValue constructors, cloning, and destruction */
BaseValue* base_value_string(const char* s);
BaseValue* base_value_number(double num, const char* raw);
BaseValue* base_value_bool(int b);
BaseValue* base_value_list(void);
BaseValue* base_value_object(void);
BaseValue* base_value_clone(const BaseValue* val);
void base_value_free(BaseValue* val);

int base_value_list_push(BaseValue* list, BaseValue* item);
int base_value_object_set(BaseValue* obj, const char* key, BaseValue* val);
const BaseValue* base_value_object_get(const BaseValue* obj, const char* key);

/* Convenience helper: returns borrowed string if val is BASE_VAL_STRING, else
 * NULL */
const char* base_value_as_str(const BaseValue* val);

/* BaseDoc API */
BaseDoc* base_doc_new(void);
void base_doc_free(BaseDoc* doc);
int base_doc_add_meta(BaseDoc* doc, const char* key, BaseValue* value);
const BaseValue* base_doc_get_meta(const BaseDoc* doc, const char* key);
int base_doc_add_node(BaseDoc* doc, BaseNode* node);
int base_doc_add_comp_def(BaseDoc* doc, BaseCompDef* def);
BaseDoc* base_doc_expand(const BaseDoc* doc, BaseDiagList* diags);

/* BaseCompDef API */
BaseCompDef* base_comp_def_new(const char* name, Segmento span);
void base_comp_def_free(BaseCompDef* def);
int base_comp_def_add_param(BaseCompDef* def, const char* key,
                            BaseValue* default_val);
int base_comp_def_add_body(BaseCompDef* def, BaseNode* node);

/* BaseNode API */
BaseNode* base_node_new(BaseClase clase, const char* tipo, Segmento span);
BaseNode* base_node_clone(const BaseNode* node);
void base_node_free(BaseNode* node);
int base_node_set_prop(BaseNode* node, const char* key, BaseValue* value);
int base_node_set_prop_str(BaseNode* node, const char* key, const char* value);
const BaseValue* base_node_get_prop(const BaseNode* node, const char* key);
const char* base_node_get_prop_str(const BaseNode* node, const char* key);
int base_node_set_evento(BaseNode* node, const char* key, const char* value);
const char* base_node_get_evento(const BaseNode* node, const char* key);
int base_node_add_hijo(BaseNode* node, BaseNode* child);

/*
 * Serializes the shared AST to canonical UTF-8 JSON (caller must free()).
 */
char* base_ast_to_json(const BaseDoc* doc);

#ifdef __cplusplus
}
#endif

#endif /* BASE_AST_H */
