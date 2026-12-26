// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include "base_ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BASE_MAX_EXPAND_DEPTH 64

static char* xstrdup(const char* s) {
  if (!s) return NULL;
  size_t n = strlen(s);
  char* copy = (char*)malloc(n + 1);
  if (!copy) return NULL;
  memcpy(copy, s, n + 1);
  return copy;
}

static int kv_set(BaseKV** arr, size_t* count, size_t* cap, const char* key,
                  BaseValue* value) {
  if (!key || !value) return -1;
  for (size_t i = 0; i < *count; i++) {
    if (strcmp((*arr)[i].key, key) == 0) {
      base_value_free((*arr)[i].value);
      (*arr)[i].value = value;
      return 0;
    }
  }
  if (*count == *cap) {
    size_t new_cap = *cap ? (*cap * 2) : 4;
    BaseKV* na = (BaseKV*)realloc(*arr, new_cap * sizeof(BaseKV));
    if (!na) {
      base_value_free(value);
      return -1;
    }
    *arr = na;
    *cap = new_cap;
  }
  (*arr)[*count].key = xstrdup(key);
  if (!(*arr)[*count].key) {
    base_value_free(value);
    return -1;
  }
  (*arr)[*count].value = value;
  (*count)++;
  return 0;
}

static const BaseValue* kv_get(const BaseKV* arr, size_t count,
                               const char* key) {
  if (!key) return NULL;
  for (size_t i = 0; i < count; i++) {
    if (strcmp(arr[i].key, key) == 0) return arr[i].value;
  }
  return NULL;
}

static void kv_free(BaseKV* arr, size_t count) {
  for (size_t i = 0; i < count; i++) {
    free(arr[i].key);
    base_value_free(arr[i].value);
  }
  free(arr);
}

const char* base_clase_to_str(BaseClase clase) {
  switch (clase) {
    case BASE_CLASE_ELEMENTO:
      return "elemento";
    case BASE_CLASE_COMPONENTE:
      return "componente";
    default:
      return "elemento";
  }
}

/* --- BaseValue implementation --- */
BaseValue* base_value_string(const char* s) {
  BaseValue* v = (BaseValue*)calloc(1, sizeof(BaseValue));
  if (!v) return NULL;
  v->kind = BASE_VAL_STRING;
  v->as.str = xstrdup(s ? s : "");
  if (!v->as.str) {
    free(v);
    return NULL;
  }
  return v;
}

BaseValue* base_value_number(double num, const char* raw) {
  BaseValue* v = (BaseValue*)calloc(1, sizeof(BaseValue));
  if (!v) return NULL;
  v->kind = BASE_VAL_NUMBER;
  v->as.number.num = num;
  if (raw) {
    v->as.number.raw = xstrdup(raw);
  } else {
    char buf[64];
    snprintf(buf, sizeof(buf), "%.15g", num);
    v->as.number.raw = xstrdup(buf);
  }
  if (!v->as.number.raw) {
    free(v);
    return NULL;
  }
  return v;
}

BaseValue* base_value_bool(int b) {
  BaseValue* v = (BaseValue*)calloc(1, sizeof(BaseValue));
  if (!v) return NULL;
  v->kind = BASE_VAL_BOOL;
  v->as.boolean = b ? 1 : 0;
  return v;
}

BaseValue* base_value_list(void) {
  BaseValue* v = (BaseValue*)calloc(1, sizeof(BaseValue));
  if (!v) return NULL;
  v->kind = BASE_VAL_LIST;
  return v;
}

BaseValue* base_value_object(void) {
  BaseValue* v = (BaseValue*)calloc(1, sizeof(BaseValue));
  if (!v) return NULL;
  v->kind = BASE_VAL_OBJECT;
  return v;
}

int base_value_list_push(BaseValue* list, BaseValue* item) {
  if (!list || list->kind != BASE_VAL_LIST || !item) return -1;
  if (list->as.list.count == list->as.list.cap) {
    size_t nc = list->as.list.cap ? list->as.list.cap * 2 : 4;
    BaseValue** ni =
        (BaseValue**)realloc(list->as.list.items, nc * sizeof(BaseValue*));
    if (!ni) {
      base_value_free(item);
      return -1;
    }
    list->as.list.items = ni;
    list->as.list.cap = nc;
  }
  list->as.list.items[list->as.list.count++] = item;
  return 0;
}

int base_value_object_set(BaseValue* obj, const char* key, BaseValue* val) {
  if (!obj || obj->kind != BASE_VAL_OBJECT) return -1;
  return kv_set(&obj->as.object.entries, &obj->as.object.count,
                &obj->as.object.cap, key, val);
}

const BaseValue* base_value_object_get(const BaseValue* obj, const char* key) {
  if (!obj || obj->kind != BASE_VAL_OBJECT) return NULL;
  return kv_get(obj->as.object.entries, obj->as.object.count, key);
}

BaseValue* base_value_clone(const BaseValue* val) {
  if (!val) return NULL;
  switch (val->kind) {
    case BASE_VAL_STRING:
      return base_value_string(val->as.str);
    case BASE_VAL_NUMBER:
      return base_value_number(val->as.number.num, val->as.number.raw);
    case BASE_VAL_BOOL:
      return base_value_bool(val->as.boolean);
    case BASE_VAL_LIST: {
      BaseValue* copy = base_value_list();
      if (!copy) return NULL;
      for (size_t i = 0; i < val->as.list.count; i++) {
        BaseValue* item = base_value_clone(val->as.list.items[i]);
        if (!item || base_value_list_push(copy, item) != 0) {
          base_value_free(copy);
          return NULL;
        }
      }
      return copy;
    }
    case BASE_VAL_OBJECT: {
      BaseValue* copy = base_value_object();
      if (!copy) return NULL;
      for (size_t i = 0; i < val->as.object.count; i++) {
        BaseValue* ev = base_value_clone(val->as.object.entries[i].value);
        if (!ev || base_value_object_set(copy, val->as.object.entries[i].key,
                                         ev) != 0) {
          base_value_free(copy);
          return NULL;
        }
      }
      return copy;
    }
  }
  return NULL;
}

void base_value_free(BaseValue* val) {
  if (!val) return;
  switch (val->kind) {
    case BASE_VAL_STRING:
      free(val->as.str);
      break;
    case BASE_VAL_NUMBER:
      free(val->as.number.raw);
      break;
    case BASE_VAL_BOOL:
      break;
    case BASE_VAL_LIST:
      for (size_t i = 0; i < val->as.list.count; i++) {
        base_value_free(val->as.list.items[i]);
      }
      free(val->as.list.items);
      break;
    case BASE_VAL_OBJECT:
      kv_free(val->as.object.entries, val->as.object.count);
      break;
  }
  free(val);
}

const char* base_value_as_str(const BaseValue* val) {
  if (!val || val->kind != BASE_VAL_STRING) return NULL;
  return val->as.str;
}

/* --- BaseNode implementation --- */
BaseNode* base_node_new(BaseClase clase, const char* tipo, Segmento span) {
  BaseNode* n = (BaseNode*)calloc(1, sizeof(BaseNode));
  if (!n) return NULL;
  n->clase = clase;
  n->tipo = xstrdup(tipo ? tipo : "");
  n->span = span;
  if (!n->tipo) {
    free(n);
    return NULL;
  }
  return n;
}

void base_node_free(BaseNode* node) {
  if (!node) return;
  free(node->tipo);
  free(node->id);
  free(node->origen);
  kv_free(node->props, node->props_count);
  kv_free(node->eventos, node->eventos_count);
  for (size_t i = 0; i < node->hijos_count; i++) {
    base_node_free(node->hijos[i]);
  }
  free(node->hijos);
  free(node);
}

int base_node_set_prop(BaseNode* node, const char* key, BaseValue* value) {
  if (!node || !key || !value) return -1;
  const char* s = base_value_as_str(value);
  if (strcmp(key, "id") == 0 && s) {
    free(node->id);
    node->id = xstrdup(s);
  }
  return kv_set(&node->props, &node->props_count, &node->props_cap, key, value);
}

int base_node_set_prop_str(BaseNode* node, const char* key, const char* value) {
  BaseValue* v = base_value_string(value ? value : "");
  if (!v) return -1;
  return base_node_set_prop(node, key, v);
}

const BaseValue* base_node_get_prop(const BaseNode* node, const char* key) {
  if (!node) return NULL;
  return kv_get(node->props, node->props_count, key);
}

const char* base_node_get_prop_str(const BaseNode* node, const char* key) {
  return base_value_as_str(base_node_get_prop(node, key));
}

int base_node_set_evento(BaseNode* node, const char* key, const char* value) {
  if (!node || !key) return -1;
  BaseValue* v = base_value_string(value ? value : "");
  if (!v) return -1;
  return kv_set(&node->eventos, &node->eventos_count, &node->eventos_cap, key,
                v);
}

const char* base_node_get_evento(const BaseNode* node, const char* key) {
  if (!node) return NULL;
  return base_value_as_str(kv_get(node->eventos, node->eventos_count, key));
}

int base_node_add_hijo(BaseNode* node, BaseNode* child) {
  if (!node || !child) return -1;
  if (node->hijos_count == node->hijos_cap) {
    size_t nc = node->hijos_cap ? node->hijos_cap * 2 : 4;
    BaseNode** nh = (BaseNode**)realloc(node->hijos, nc * sizeof(BaseNode*));
    if (!nh) return -1;
    node->hijos = nh;
    node->hijos_cap = nc;
  }
  node->hijos[node->hijos_count++] = child;
  return 0;
}

/* --- BaseCompDef implementation --- */
BaseCompDef* base_comp_def_new(const char* name, Segmento span) {
  BaseCompDef* d = (BaseCompDef*)calloc(1, sizeof(BaseCompDef));
  if (!d) return NULL;
  d->name = xstrdup(name ? name : "");
  d->span = span;
  if (!d->name) {
    free(d);
    return NULL;
  }
  return d;
}

void base_comp_def_free(BaseCompDef* def) {
  if (!def) return;
  free(def->name);
  kv_free(def->params, def->params_count);
  for (size_t i = 0; i < def->body_count; i++) {
    base_node_free(def->body[i]);
  }
  free(def->body);
  free(def);
}

int base_comp_def_add_param(BaseCompDef* def, const char* key,
                            BaseValue* default_val) {
  if (!def) return -1;
  return kv_set(&def->params, &def->params_count, &def->params_cap, key,
                default_val);
}

int base_comp_def_add_body(BaseCompDef* def, BaseNode* node) {
  if (!def || !node) return -1;
  if (def->body_count == def->body_cap) {
    size_t nc = def->body_cap ? def->body_cap * 2 : 4;
    BaseNode** nb = (BaseNode**)realloc(def->body, nc * sizeof(BaseNode*));
    if (!nb) return -1;
    def->body = nb;
    def->body_cap = nc;
  }
  def->body[def->body_count++] = node;
  return 0;
}

/* --- BaseDoc implementation --- */
BaseDoc* base_doc_new(void) {
  BaseDoc* doc = (BaseDoc*)calloc(1, sizeof(BaseDoc));
  if (!doc) return NULL;
  doc->version = xstrdup(BASE_AST_VERSION);
  doc->modo = xstrdup("directo");
  if (!doc->version || !doc->modo) {
    free(doc->version);
    free(doc->modo);
    free(doc->dominio);
    free(doc);
    return NULL;
  }
  return doc;
}

void base_doc_free(BaseDoc* doc) {
  if (!doc) return;
  free(doc->version);
  free(doc->modo);
  kv_free(doc->meta, doc->meta_count);
  for (size_t i = 0; i < doc->comp_defs_count; i++) {
    base_comp_def_free(doc->comp_defs[i]);
  }
  free(doc->comp_defs);
  for (size_t i = 0; i < doc->nodos_count; i++) {
    base_node_free(doc->nodos[i]);
  }
  free(doc->nodos);
  free(doc);
}

int base_doc_add_meta(BaseDoc* doc, const char* key, BaseValue* value) {
  if (!doc) return -1;
  return kv_set(&doc->meta, &doc->meta_count, &doc->meta_cap, key, value);
}

const BaseValue* base_doc_get_meta(const BaseDoc* doc, const char* key) {
  if (!doc) return NULL;
  return kv_get(doc->meta, doc->meta_count, key);
}

int base_doc_add_node(BaseDoc* doc, BaseNode* node) {
  if (!doc || !node) return -1;
  if (doc->nodos_count == doc->nodos_cap) {
    size_t nc = doc->nodos_cap ? doc->nodos_cap * 2 : 8;
    BaseNode** nn = (BaseNode**)realloc(doc->nodos, nc * sizeof(BaseNode*));
    if (!nn) return -1;
    doc->nodos = nn;
    doc->nodos_cap = nc;
  }
  doc->nodos[doc->nodos_count++] = node;
  return 0;
}

int base_doc_add_comp_def(BaseDoc* doc, BaseCompDef* def) {
  if (!doc || !def) return -1;
  if (doc->comp_defs_count == doc->comp_defs_cap) {
    size_t nc = doc->comp_defs_cap ? doc->comp_defs_cap * 2 : 4;
    BaseCompDef** nd =
        (BaseCompDef**)realloc(doc->comp_defs, nc * sizeof(BaseCompDef*));
    if (!nd) return -1;
    doc->comp_defs = nd;
    doc->comp_defs_cap = nc;
  }
  doc->comp_defs[doc->comp_defs_count++] = def;
  return 0;
}

/* --- Dynamic string buffer for JSON serialization --- */
typedef struct {
  char* data;
  size_t len;
  size_t cap;
} StrBuf;

static int sb_reserve(StrBuf* sb, size_t extra) {
  if (sb->len + extra + 1 <= sb->cap) return 0;
  size_t nc = sb->cap ? sb->cap * 2 : 256;
  while (nc < sb->len + extra + 1) nc *= 2;
  char* nd = (char*)realloc(sb->data, nc);
  if (!nd) return -1;
  sb->data = nd;
  sb->cap = nc;
  return 0;
}

static int sb_append_n(StrBuf* sb, const char* s, size_t n) {
  if (sb_reserve(sb, n) != 0) return -1;
  memcpy(sb->data + sb->len, s, n);
  sb->len += n;
  sb->data[sb->len] = '\0';
  return 0;
}

static int sb_append(StrBuf* sb, const char* s) {
  return sb_append_n(sb, s, strlen(s));
}

static int sb_append_indent(StrBuf* sb, int depth) {
  for (int i = 0; i < depth; i++) {
    if (sb_append_n(sb, "  ", 2) != 0) return -1;
  }
  return 0;
}

static int sb_append_json_str(StrBuf* sb, const char* s) {
  if (!s) s = "";
  if (sb_append_n(sb, "\"", 1) != 0) return -1;
  for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
    switch (*p) {
      case '"':
        if (sb_append(sb, "\\\"") != 0) return -1;
        break;
      case '\\':
        if (sb_append(sb, "\\\\") != 0) return -1;
        break;
      case '\b':
        if (sb_append(sb, "\\b") != 0) return -1;
        break;
      case '\f':
        if (sb_append(sb, "\\f") != 0) return -1;
        break;
      case '\n':
        if (sb_append(sb, "\\n") != 0) return -1;
        break;
      case '\r':
        if (sb_append(sb, "\\r") != 0) return -1;
        break;
      case '\t':
        if (sb_append(sb, "\\t") != 0) return -1;
        break;
      default:
        if (*p < 0x20) {
          char esc[7];
          snprintf(esc, sizeof(esc), "\\u%04x", (unsigned int)*p);
          if (sb_append(sb, esc) != 0) return -1;
        } else {
          if (sb_append_n(sb, (const char*)p, 1) != 0) return -1;
        }
        break;
    }
  }
  return sb_append_n(sb, "\"", 1);
}

static int sb_append_kv_obj(StrBuf* sb, const BaseKV* kvs, size_t count,
                            int depth);

static int sb_append_value(StrBuf* sb, const BaseValue* val, int depth) {
  if (!val) return sb_append(sb, "null");
  switch (val->kind) {
    case BASE_VAL_STRING:
      return sb_append_json_str(sb, val->as.str);
    case BASE_VAL_NUMBER:
      return sb_append(sb, val->as.number.raw ? val->as.number.raw : "0");
    case BASE_VAL_BOOL:
      return sb_append(sb, val->as.boolean ? "true" : "false");
    case BASE_VAL_LIST:
      if (val->as.list.count == 0) return sb_append(sb, "[]");
      if (sb_append(sb, "[\n") != 0) return -1;
      for (size_t i = 0; i < val->as.list.count; i++) {
        if (sb_append_indent(sb, depth + 1) != 0) return -1;
        if (sb_append_value(sb, val->as.list.items[i], depth + 1) != 0)
          return -1;
        if (i + 1 < val->as.list.count && sb_append(sb, ",") != 0) return -1;
        if (sb_append(sb, "\n") != 0) return -1;
      }
      if (sb_append_indent(sb, depth) != 0) return -1;
      return sb_append(sb, "]");
    case BASE_VAL_OBJECT:
      return sb_append_kv_obj(sb, val->as.object.entries, val->as.object.count,
                              depth);
  }
  return sb_append(sb, "null");
}

static int sb_append_kv_obj(StrBuf* sb, const BaseKV* kvs, size_t count,
                            int depth) {
  if (count == 0) return sb_append(sb, "{}");
  if (sb_append(sb, "{\n") != 0) return -1;
  for (size_t i = 0; i < count; i++) {
    if (sb_append_indent(sb, depth + 1) != 0) return -1;
    if (sb_append_json_str(sb, kvs[i].key) != 0) return -1;
    if (sb_append(sb, ": ") != 0) return -1;
    if (sb_append_value(sb, kvs[i].value, depth + 1) != 0) return -1;
    if (i + 1 < count) {
      if (sb_append(sb, ",") != 0) return -1;
    }
    if (sb_append(sb, "\n") != 0) return -1;
  }
  if (sb_append_indent(sb, depth) != 0) return -1;
  return sb_append(sb, "}");
}

static int sb_append_node(StrBuf* sb, const BaseNode* node, int depth) {
  if (sb_append_indent(sb, depth) != 0) return -1;
  if (sb_append(sb, "{\n") != 0) return -1;

  if (sb_append_indent(sb, depth + 1) != 0) return -1;
  if (sb_append(sb, "\"clase\": ") != 0) return -1;
  if (sb_append_json_str(sb, base_clase_to_str(node->clase)) != 0) return -1;
  if (sb_append(sb, ",\n") != 0) return -1;

  if (sb_append_indent(sb, depth + 1) != 0) return -1;
  if (sb_append(sb, "\"tipo\": ") != 0) return -1;
  if (sb_append_json_str(sb, node->tipo) != 0) return -1;
  if (sb_append(sb, ",\n") != 0) return -1;

  if (sb_append_indent(sb, depth + 1) != 0) return -1;
  if (sb_append(sb, "\"props\": ") != 0) return -1;
  if (sb_append_kv_obj(sb, node->props, node->props_count, depth + 1) != 0)
    return -1;
  if (sb_append(sb, ",\n") != 0) return -1;

  if (sb_append_indent(sb, depth + 1) != 0) return -1;
  if (sb_append(sb, "\"eventos\": ") != 0) return -1;
  if (sb_append_kv_obj(sb, node->eventos, node->eventos_count, depth + 1) != 0)
    return -1;
  if (sb_append(sb, ",\n") != 0) return -1;

  if (sb_append_indent(sb, depth + 1) != 0) return -1;
  if (sb_append(sb, "\"hijos\": ") != 0) return -1;
  if (node->hijos_count == 0) {
    if (sb_append(sb, "[]") != 0) return -1;
  } else {
    if (sb_append(sb, "[\n") != 0) return -1;
    for (size_t i = 0; i < node->hijos_count; i++) {
      if (sb_append_node(sb, node->hijos[i], depth + 2) != 0) return -1;
      if (i + 1 < node->hijos_count) {
        if (sb_append(sb, ",") != 0) return -1;
      }
      if (sb_append(sb, "\n") != 0) return -1;
    }
    if (sb_append_indent(sb, depth + 1) != 0) return -1;
    if (sb_append(sb, "]") != 0) return -1;
  }

  if (node->origen) {
    if (sb_append(sb, ",\n") != 0) return -1;
    if (sb_append_indent(sb, depth + 1) != 0) return -1;
    if (sb_append(sb, "\"origen\": ") != 0) return -1;
    if (sb_append_json_str(sb, node->origen) != 0) return -1;
  }
  if (node->expandido) {
    if (sb_append(sb, ",\n") != 0) return -1;
    if (sb_append_indent(sb, depth + 1) != 0) return -1;
    if (sb_append(sb, "\"expandido\": true") != 0) return -1;
  }

  if (sb_append(sb, "\n") != 0) return -1;
  if (sb_append_indent(sb, depth) != 0) return -1;
  return sb_append(sb, "}");
}

char* base_ast_to_json(const BaseDoc* doc) {
  if (!doc) return NULL;
  StrBuf sb = {0};
  if (sb_append(&sb, "{\n") != 0) goto fail;

  if (sb_append(&sb, "  \"versión\": ") != 0) goto fail;
  if (sb_append_json_str(&sb, doc->version ? doc->version : BASE_AST_VERSION) !=
      0)
    goto fail;
  if (sb_append(&sb, ",\n") != 0) goto fail;

  if (sb_append(&sb, "  \"modo\": ") != 0) goto fail;
  if (sb_append_json_str(&sb, doc->modo ? doc->modo : "directo") != 0)
    goto fail;
  if (sb_append(&sb, ",\n") != 0) goto fail;

  if (doc->meta_count > 0) {
    if (sb_append(&sb, "  \"meta\": ") != 0) goto fail;
    if (sb_append_kv_obj(&sb, doc->meta, doc->meta_count, 1) != 0) goto fail;
    if (sb_append(&sb, ",\n") != 0) goto fail;
  }

  if (doc->comp_defs_count > 0) {
    if (sb_append(&sb, "  \"componentes\": {\n") != 0) goto fail;
    for (size_t i = 0; i < doc->comp_defs_count; i++) {
      const BaseCompDef* def = doc->comp_defs[i];
      if (sb_append_indent(&sb, 2) != 0) goto fail;
      if (sb_append_json_str(&sb, def->name) != 0) goto fail;
      if (sb_append(&sb, ": {\n") != 0) goto fail;

      if (sb_append_indent(&sb, 3) != 0) goto fail;
      if (sb_append(&sb, "\"nombre\": ") != 0) goto fail;
      if (sb_append_json_str(&sb, def->name) != 0) goto fail;
      if (sb_append(&sb, ",\n") != 0) goto fail;

      if (sb_append_indent(&sb, 3) != 0) goto fail;
      if (sb_append(&sb, "\"parametros\": ") != 0) goto fail;
      if (sb_append_kv_obj(&sb, def->params, def->params_count, 3) != 0)
        goto fail;
      if (sb_append(&sb, ",\n") != 0) goto fail;

      if (sb_append_indent(&sb, 3) != 0) goto fail;
      if (sb_append(&sb, "\"cuerpo\": ") != 0) goto fail;
      if (def->body_count == 0) {
        if (sb_append(&sb, "[]\n") != 0) goto fail;
      } else {
        if (sb_append(&sb, "[\n") != 0) goto fail;
        for (size_t j = 0; j < def->body_count; j++) {
          if (sb_append_node(&sb, def->body[j], 4) != 0) goto fail;
          if (j + 1 < def->body_count && sb_append(&sb, ",") != 0) goto fail;
          if (sb_append(&sb, "\n") != 0) goto fail;
        }
        if (sb_append_indent(&sb, 3) != 0) goto fail;
        if (sb_append(&sb, "]\n") != 0) goto fail;
      }

      if (sb_append_indent(&sb, 2) != 0) goto fail;
      if (sb_append(&sb, "}") != 0) goto fail;
      if (i + 1 < doc->comp_defs_count && sb_append(&sb, ",") != 0) goto fail;
      if (sb_append(&sb, "\n") != 0) goto fail;
    }
    if (sb_append(&sb, "  },\n") != 0) goto fail;
  }

  if (sb_append(&sb, "  \"nodos\": ") != 0) goto fail;
  if (doc->nodos_count == 0) {
    if (sb_append(&sb, "[]\n") != 0) goto fail;
  } else {
    if (sb_append(&sb, "[\n") != 0) goto fail;
    for (size_t i = 0; i < doc->nodos_count; i++) {
      if (sb_append_node(&sb, doc->nodos[i], 2) != 0) goto fail;
      if (i + 1 < doc->nodos_count) {
        if (sb_append(&sb, ",") != 0) goto fail;
      }
      if (sb_append(&sb, "\n") != 0) goto fail;
    }
    if (sb_append(&sb, "  ]\n") != 0) goto fail;
  }

  if (sb_append(&sb, "}\n") != 0) goto fail;
  return sb.data;

fail:
  free(sb.data);
  return NULL;
}

static const BaseCompDef* find_comp_def(const BaseDoc* doc, const char* name) {
  if (!doc || !name) return NULL;
  for (size_t i = 0; i < doc->comp_defs_count; i++) {
    if (strcmp(doc->comp_defs[i]->name, name) == 0) return doc->comp_defs[i];
  }
  return NULL;
}

BaseNode* base_node_clone(const BaseNode* node) {
  if (!node) return NULL;
  BaseNode* copy = base_node_new(node->clase, node->tipo, node->span);
  if (!copy) return NULL;
  if (node->id) copy->id = xstrdup(node->id);
  if (node->origen) copy->origen = xstrdup(node->origen);
  copy->expandido = node->expandido;

  for (size_t i = 0; i < node->props_count; i++) {
    BaseValue* v = base_value_clone(node->props[i].value);
    if (v) base_node_set_prop(copy, node->props[i].key, v);
  }
  for (size_t i = 0; i < node->eventos_count; i++) {
    const char* ev = base_value_as_str(node->eventos[i].value);
    base_node_set_evento(copy, node->eventos[i].key, ev ? ev : "");
  }
  for (size_t i = 0; i < node->hijos_count; i++) {
    BaseNode* ch = base_node_clone(node->hijos[i]);
    if (ch) base_node_add_hijo(copy, ch);
  }
  return copy;
}

static int append_node(BaseNode*** arr, size_t* count, size_t* cap,
                       BaseNode* node) {
  if (*count == *cap) {
    size_t nc = *cap ? *cap * 2 : 8;
    BaseNode** na = (BaseNode**)realloc(*arr, nc * sizeof(BaseNode*));
    if (!na) return -1;
    *arr = na;
    *cap = nc;
  }
  (*arr)[(*count)++] = node;
  return 0;
}

static int expand_into_list(const BaseDoc* src_doc, const BaseNode* node,
                            BaseNode*** out_arr, size_t* out_count,
                            size_t* out_cap, BaseNode* parent,
                            const char** stack, size_t depth,
                            BaseDiagList* diags) {
  if (node->clase == BASE_CLASE_COMPONENTE) {
    const BaseCompDef* def = find_comp_def(src_doc, node->tipo);
    if (def) {
      for (size_t i = 0; i < depth; i++) {
        if (strcmp(stack[i], def->name) == 0) {
          char msg[160];
          snprintf(msg, sizeof(msg),
                   "Cyclic component expansion detected involving '%s'.",
                   def->name);
          base_diag_add(diags, BASE_DIAG_ERROR, node->span, "E_COMP_CYCLE",
                        msg);
          return -1;
        }
      }
      if (depth >= BASE_MAX_EXPAND_DEPTH) {
        base_diag_add(diags, BASE_DIAG_ERROR, node->span, "E_COMP_DEPTH",
                      "Maximum component expansion depth exceeded.");
        return -1;
      }

      stack[depth] = def->name;
      for (size_t i = 0; i < def->body_count; i++) {
        size_t before = parent ? parent->hijos_count : *out_count;
        if (expand_into_list(src_doc, def->body[i], out_arr, out_count, out_cap,
                             parent, stack, depth + 1, diags) != 0) {
          return -1;
        }
        size_t after = parent ? parent->hijos_count : *out_count;
        for (size_t k = before; k < after; k++) {
          BaseNode* inst = parent ? parent->hijos[k] : (*out_arr)[k];
          if (!inst->origen) {
            inst->origen = xstrdup(def->name);
            inst->expandido = 1;
          }
        }
      }
      return 0;
    }
  }

  BaseNode* copy = base_node_new(node->clase, node->tipo, node->span);
  if (!copy) return -1;
  if (node->id) copy->id = xstrdup(node->id);
  for (size_t i = 0; i < node->props_count; i++) {
    BaseValue* v = base_value_clone(node->props[i].value);
    if (v) base_node_set_prop(copy, node->props[i].key, v);
  }
  for (size_t i = 0; i < node->eventos_count; i++) {
    const char* ev = base_value_as_str(node->eventos[i].value);
    base_node_set_evento(copy, node->eventos[i].key, ev ? ev : "");
  }
  for (size_t i = 0; i < node->hijos_count; i++) {
    if (expand_into_list(src_doc, node->hijos[i], NULL, NULL, NULL, copy, stack,
                         depth, diags) != 0) {
      base_node_free(copy);
      return -1;
    }
  }
  if (parent) {
    if (base_node_add_hijo(parent, copy) != 0) {
      base_node_free(copy);
      return -1;
    }
  } else if (append_node(out_arr, out_count, out_cap, copy) != 0) {
    base_node_free(copy);
    return -1;
  }
  return 0;
}

BaseDoc* base_doc_expand(const BaseDoc* doc, BaseDiagList* diags) {
  if (!doc) return NULL;
  BaseDoc* out = base_doc_new();
  if (!out) return NULL;
  free(out->version);
  free(out->modo);
  out->version = xstrdup(doc->version ? doc->version : BASE_AST_VERSION);
  out->modo = xstrdup("expandido");

  for (size_t i = 0; i < doc->meta_count; i++) {
    BaseValue* v = base_value_clone(doc->meta[i].value);
    if (v) base_doc_add_meta(out, doc->meta[i].key, v);
  }

  const char* stack[BASE_MAX_EXPAND_DEPTH];
  for (size_t i = 0; i < doc->nodos_count; i++) {
    if (expand_into_list(doc, doc->nodos[i], &out->nodos, &out->nodos_count,
                         &out->nodos_cap, NULL, stack, 0, diags) != 0) {
      base_doc_free(out);
      return NULL;
    }
  }
  return out;
}
