// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include "base_elements.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base_layout.h"

static void generic_destroy(CompBase* self) {
  comp_base_cleanup(self);
  free(self);
}

/* =========================================================================
 * Container layout/paint: `bloque` and user-defined `comp`
 * ========================================================================= */
static BaseLayoutNode* layout_container(const CompBase* self,
                                        const BaseNode* node,
                                        const BaseRegistry* reg, double x,
                                        double y, double avail_w,
                                        int* next_tab_index) {
  /* Preview-only fallback geometry (not part of BASE structure) */
  const double pad = (self->clase == BASE_CLASE_ELEMENTO) ? 12.0 : 8.0;
  const double gap = 8.0;
  const double inner_w =
      (avail_w > 2.0 * pad) ? (avail_w - 2.0 * pad) : avail_w;
  double cur_y = y + pad;

  BaseLayoutNode* ln = base_layout_node_alloc(node, self, x, y, avail_w);
  if (!ln) return NULL;

  if (node->hijos_count > 0) {
    ln->children =
        (BaseLayoutNode**)calloc(node->hijos_count, sizeof(BaseLayoutNode*));
    ln->children_count = node->hijos_count;
    for (size_t i = 0; i < node->hijos_count; i++) {
      BaseLayoutNode* ch = base_layout_child(node->hijos[i], reg, x + pad,
                                             cur_y, inner_w, next_tab_index);
      ln->children[i] = ch;
      if (ch) {
        cur_y += ch->box.h;
        if (i + 1 < node->hijos_count) cur_y += gap;
      }
    }
    cur_y += pad;
  } else {
    cur_y =
        y + BASE_DEFAULT_TEXT_SIZE_PX * BASE_DEFAULT_LINE_HEIGHT + 2.0 * pad;
  }
  ln->box.h = cur_y - y;
  return ln;
}

static int paint_container(const CompBase* self, const BaseLayoutNode* ln,
                           BaseDrawList* out) {
  (void)self;
  BaseDrawCmd cmd;
  memset(&cmd, 0, sizeof(cmd));
  cmd.kind = BASE_DRAW_RECT;
  cmd.rect = ln->box;
  cmd.label = ln->ast->tipo;
  cmd.on_click = base_node_get_evento(ln->ast, "en_click");
  cmd.tab_index = ln->tab_index;
  cmd.focusable = 0;
  return base_draw_list_push(out, cmd);
}

static int expect_prop_kind(const BaseNode* node, const char* key,
                            BaseValueKind expected, const char* expected_name,
                            BaseDiagList* diags) {
  const BaseValue* val = base_node_get_prop(node, key);
  if (!val) return 0; /* omitted props get defaults */
  if (val->kind != expected) {
    char msg[160];
    snprintf(msg, sizeof(msg), "Property '%s' on '%s' must be a %s.", key,
             node->tipo, expected_name);
    base_diag_add(diags, BASE_DIAG_ERROR, node->span, "E_PROP_TYPE", msg);
    return -1;
  }
  return 0;
}

static int validate_bloque(const CompBase* self, BaseNode* node,
                           BaseDiagList* diags) {
  (void)self;
  return expect_prop_kind(node, "dirección", BASE_VAL_STRING, "string", diags);
}

static int validate_text(const CompBase* self, BaseNode* node,
                         BaseDiagList* diags) {
  (void)self;
  return expect_prop_kind(node, "texto", BASE_VAL_STRING, "string", diags);
}

static int validate_boton(const CompBase* self, BaseNode* node,
                          BaseDiagList* diags) {
  (void)self;
  if (expect_prop_kind(node, "texto", BASE_VAL_STRING, "string", diags) != 0)
    return -1;
  if (expect_prop_kind(node, "activo", BASE_VAL_BOOL, "boolean (verum/falso)",
                       diags) != 0)
    return -1;
  return 0;
}

static int validate_enlace(const CompBase* self, BaseNode* node,
                           BaseDiagList* diags) {
  (void)self;
  if (expect_prop_kind(node, "texto", BASE_VAL_STRING, "string", diags) != 0)
    return -1;
  if (expect_prop_kind(node, "destino", BASE_VAL_STRING, "string", diags) != 0)
    return -1;
  return 0;
}

static int validate_img(const CompBase* self, BaseNode* node,
                        BaseDiagList* diags) {
  (void)self;
  if (expect_prop_kind(node, "alt", BASE_VAL_STRING, "string", diags) != 0)
    return -1;
  if (expect_prop_kind(node, "sino", BASE_VAL_STRING, "string", diags) != 0)
    return -1;
  if (expect_prop_kind(node, "fuentes", BASE_VAL_LIST, "list", diags) != 0)
    return -1;

  const BaseValue* fuentes = base_node_get_prop(node, "fuentes");
  if (fuentes) {
    for (size_t i = 0; i < fuentes->as.list.count; i++) {
      const BaseValue* item = fuentes->as.list.items[i];
      if (item->kind == BASE_VAL_STRING) continue;
      if (item->kind != BASE_VAL_OBJECT) {
        base_diag_add(
            diags, BASE_DIAG_ERROR, node->span, "E_PROP_TYPE",
            "Each entry in 'img.fuentes' must be a string or an object.");
        return -1;
      }
      const BaseValue* url = base_value_object_get(item, "url");
      if (!url || url->kind != BASE_VAL_STRING) {
        base_diag_add(
            diags, BASE_DIAG_ERROR, node->span, "E_PROP_TYPE",
            "Each object in 'img.fuentes' must have a string 'url' property.");
        return -1;
      }
      const BaseValue* ancho = base_value_object_get(item, "ancho");
      if (ancho && ancho->kind != BASE_VAL_NUMBER) {
        base_diag_add(diags, BASE_DIAG_ERROR, node->span, "E_PROP_TYPE",
                      "'ancho' inside 'img.fuentes' must be a number.");
        return -1;
      }
    }
  }
  return 0;
}

static int validate_lista(const CompBase* self, BaseNode* node,
                          BaseDiagList* diags) {
  (void)self;
  return expect_prop_kind(node, "ordenada", BASE_VAL_BOOL,
                          "boolean (verum/falso)", diags);
}

static const CompBaseOps BLOQUE_OPS = {validate_bloque, layout_container,
                                       paint_container, generic_destroy};

/* =========================================================================
 * Text / Heading layout/paint: `p`, `t1`, `t2`, `t3`, `t4`
 * ========================================================================= */
static BaseLayoutNode* layout_text(const CompBase* self, const BaseNode* node,
                                   const BaseRegistry* reg, double x, double y,
                                   double avail_w, int* next_tab_index) {
  /* Preview-only fallback metrics; font sizes belong to the future Style layer
   */
  const double fsize = BASE_DEFAULT_TEXT_SIZE_PX;
  const double line_height = BASE_DEFAULT_LINE_HEIGHT;
  const char* val = base_node_get_prop_str(node, "texto");
  size_t lines = base_measure_wrapped_lines(val, avail_w, fsize);
  double cur_y = y + (double)lines * fsize * line_height;

  BaseLayoutNode* ln = base_layout_node_alloc(node, self, x, y, avail_w);
  if (!ln) return NULL;
  ln->line_count = lines;

  if (node->hijos_count > 0) {
    ln->children =
        (BaseLayoutNode**)calloc(node->hijos_count, sizeof(BaseLayoutNode*));
    ln->children_count = node->hijos_count;
    for (size_t i = 0; i < node->hijos_count; i++) {
      BaseLayoutNode* ch = base_layout_child(
          node->hijos[i], reg, x + 12.0, cur_y,
          avail_w > 12.0 ? avail_w - 12.0 : avail_w, next_tab_index);
      ln->children[i] = ch;
      if (ch) cur_y += ch->box.h;
    }
  }
  ln->box.h = cur_y - y;
  return ln;
}

static int paint_text(const CompBase* self, const BaseLayoutNode* ln,
                      BaseDrawList* out) {
  (void)self;
  BaseDrawCmd cmd;
  memset(&cmd, 0, sizeof(cmd));
  cmd.kind = BASE_DRAW_TEXT;
  cmd.rect = ln->box;
  cmd.label = base_node_get_prop_str(ln->ast, "texto");
  cmd.on_click = base_node_get_evento(ln->ast, "en_click");
  cmd.tab_index = ln->tab_index;
  cmd.focusable = 0;
  return base_draw_list_push(out, cmd);
}

static const CompBaseOps TEXT_OPS = {validate_text, layout_text, paint_text,
                                     generic_destroy};

/* =========================================================================
 * Button layout/paint: `botón`
 * ========================================================================= */
static BaseLayoutNode* layout_boton(const CompBase* self, const BaseNode* node,
                                    const BaseRegistry* reg, double x, double y,
                                    double avail_w, int* next_tab_index) {
  (void)reg;
  const double pad_x = 16.0;
  const double pad_y = 8.0;
  const double fsize = BASE_DEFAULT_TEXT_SIZE_PX;

  const char* label = base_node_get_prop_str(node, "texto");
  if (!label || label[0] == '\0') label = "botón";

  size_t lines =
      base_measure_wrapped_lines(label, avail_w - 2.0 * pad_x, fsize);
  double text_h = (double)lines * fsize * BASE_DEFAULT_LINE_HEIGHT;

  BaseLayoutNode* ln = base_layout_node_alloc(node, self, x, y, avail_w);
  if (!ln) return NULL;
  ln->line_count = lines;
  ln->box.h = text_h + 2.0 * pad_y;
  if (self->focusable && next_tab_index) {
    ln->tab_index = (*next_tab_index)++;
  }
  return ln;
}

static int paint_boton(const CompBase* self, const BaseLayoutNode* ln,
                       BaseDrawList* out) {
  const char* label = base_node_get_prop_str(ln->ast, "texto");
  if (!label || label[0] == '\0') label = "botón";

  BaseDrawCmd cmd;
  memset(&cmd, 0, sizeof(cmd));
  cmd.kind = BASE_DRAW_BUTTON;
  cmd.rect = ln->box;
  cmd.label = label;
  cmd.on_click = base_node_get_evento(ln->ast, "en_click");
  cmd.tab_index = ln->tab_index;
  cmd.focusable = self->focusable;
  return base_draw_list_push(out, cmd);
}

static const CompBaseOps BOTON_OPS = {validate_boton, layout_boton, paint_boton,
                                      generic_destroy};

/* =========================================================================
 * Link layout/paint: `enlace`
 * ========================================================================= */
static BaseLayoutNode* layout_enlace(const CompBase* self, const BaseNode* node,
                                     const BaseRegistry* reg, double x,
                                     double y, double avail_w,
                                     int* next_tab_index) {
  (void)reg;
  const double fsize = BASE_DEFAULT_TEXT_SIZE_PX;
  const char* label = base_node_get_prop_str(node, "texto");
  if (!label || label[0] == '\0')
    label = base_node_get_prop_str(node, "destino");
  if (!label || label[0] == '\0') label = "enlace";

  size_t lines = base_measure_wrapped_lines(label, avail_w, fsize);
  BaseLayoutNode* ln = base_layout_node_alloc(node, self, x, y, avail_w);
  if (!ln) return NULL;
  ln->line_count = lines;
  ln->box.h = (double)lines * fsize * BASE_DEFAULT_LINE_HEIGHT;
  if (self->focusable && next_tab_index) {
    ln->tab_index = (*next_tab_index)++;
  }
  return ln;
}

static int paint_enlace(const CompBase* self, const BaseLayoutNode* ln,
                        BaseDrawList* out) {
  const char* label = base_node_get_prop_str(ln->ast, "texto");
  if (!label || label[0] == '\0') label = "enlace";

  BaseDrawCmd cmd;
  memset(&cmd, 0, sizeof(cmd));
  cmd.kind = BASE_DRAW_LINK;
  cmd.rect = ln->box;
  cmd.label = label;
  cmd.href = base_node_get_prop_str(ln->ast, "destino");
  cmd.on_click = base_node_get_evento(ln->ast, "en_click");
  cmd.tab_index = ln->tab_index;
  cmd.focusable = self->focusable;
  return base_draw_list_push(out, cmd);
}

static const CompBaseOps ENLACE_OPS = {validate_enlace, layout_enlace,
                                       paint_enlace, generic_destroy};

/* =========================================================================
 * Image layout/paint: `img`
 * ========================================================================= */
static const char* resolve_img_src(const BaseNode* node) {
  const char* sino = base_node_get_prop_str(node, "sino");
  if (sino && sino[0] != '\0') return sino;
  const BaseValue* fuentes = base_node_get_prop(node, "fuentes");
  if (fuentes && fuentes->kind == BASE_VAL_LIST && fuentes->as.list.count > 0) {
    const BaseValue* first = fuentes->as.list.items[0];
    if (first && first->kind == BASE_VAL_OBJECT) {
      const char* url = base_value_as_str(base_value_object_get(first, "url"));
      if (url && url[0] != '\0') return url;
    } else if (first && first->kind == BASE_VAL_STRING) {
      return first->as.str;
    }
  }
  return NULL;
}

static BaseLayoutNode* layout_img(const CompBase* self, const BaseNode* node,
                                  const BaseRegistry* reg, double x, double y,
                                  double avail_w, int* next_tab_index) {
  (void)reg;
  (void)next_tab_index;
  const double aspect = 16.0 / 9.0; /* preview-only fallback */
  BaseLayoutNode* ln = base_layout_node_alloc(node, self, x, y, avail_w);
  if (!ln) return NULL;
  ln->box.h = avail_w / aspect;
  if (ln->box.h > 320.0) ln->box.h = 320.0;
  return ln;
}

static int paint_img(const CompBase* self, const BaseLayoutNode* ln,
                     BaseDrawList* out) {
  (void)self;
  BaseDrawCmd cmd;
  memset(&cmd, 0, sizeof(cmd));
  cmd.kind = BASE_DRAW_IMAGE;
  cmd.rect = ln->box;
  cmd.label = base_node_get_prop_str(ln->ast, "alt");
  cmd.href = resolve_img_src(ln->ast);
  cmd.on_click = base_node_get_evento(ln->ast, "en_click");
  cmd.tab_index = ln->tab_index;
  cmd.focusable = 0;
  return base_draw_list_push(out, cmd);
}

static const CompBaseOps IMG_OPS = {validate_img, layout_img, paint_img,
                                    generic_destroy};

static const CompBaseOps LISTA_OPS = {validate_lista, layout_container,
                                      paint_container, generic_destroy};

/* =========================================================================
 * Built-in element registration
 * ========================================================================= */
static int register_bloque(BaseRegistry* reg) {
  BaseElemBloque* e = (BaseElemBloque*)calloc(1, sizeof(BaseElemBloque));
  if (!e) return -1;
  if (comp_base_init(&e->base, "bloque", BASE_CLASE_ELEMENTO, 1, 0, 1,
                     &BLOQUE_OPS) != 0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "dirección",
                             base_value_string("vertical"));
  return base_registry_register(reg, &e->base);
}

static int register_text_elem(BaseRegistry* reg, const char* name) {
  BaseElemText* e = (BaseElemText*)calloc(1, sizeof(BaseElemText));
  if (!e) return -1;
  if (comp_base_init(&e->base, name, BASE_CLASE_ELEMENTO, 1, 0, 1, &TEXT_OPS) !=
      0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "texto", base_value_string(""));
  return base_registry_register(reg, &e->base);
}

static int register_boton(BaseRegistry* reg) {
  BaseElemBoton* e = (BaseElemBoton*)calloc(1, sizeof(BaseElemBoton));
  if (!e) return -1;
  if (comp_base_init(&e->base, "botón", BASE_CLASE_ELEMENTO, 1, 1, 1,
                     &BOTON_OPS) != 0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "texto", base_value_string(""));
  comp_base_add_default_prop(&e->base, "activo", base_value_bool(1));
  return base_registry_register(reg, &e->base);
}

static int register_enlace(BaseRegistry* reg) {
  BaseElemEnlace* e = (BaseElemEnlace*)calloc(1, sizeof(BaseElemEnlace));
  if (!e) return -1;
  if (comp_base_init(&e->base, "enlace", BASE_CLASE_ELEMENTO, 1, 1, 1,
                     &ENLACE_OPS) != 0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "texto", base_value_string(""));
  comp_base_add_default_prop(&e->base, "destino", base_value_string(""));
  return base_registry_register(reg, &e->base);
}

static int register_img(BaseRegistry* reg) {
  BaseElemImg* e = (BaseElemImg*)calloc(1, sizeof(BaseElemImg));
  if (!e) return -1;
  if (comp_base_init(&e->base, "img", BASE_CLASE_ELEMENTO, 1, 0, 0, &IMG_OPS) !=
      0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "alt", base_value_string(""));
  comp_base_add_default_prop(&e->base, "sino", base_value_string(""));
  comp_base_add_default_prop(&e->base, "fuentes", base_value_list());
  return base_registry_register(reg, &e->base);
}

static int register_tramo(BaseRegistry* reg) {
  BaseElemTramo* e = (BaseElemTramo*)calloc(1, sizeof(BaseElemTramo));
  if (!e) return -1;
  if (comp_base_init(&e->base, "tramo", BASE_CLASE_ELEMENTO, 1, 0, 0,
                     &TEXT_OPS) != 0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "texto", base_value_string(""));
  return base_registry_register(reg, &e->base);
}

static int register_lista(BaseRegistry* reg) {
  BaseElemLista* e = (BaseElemLista*)calloc(1, sizeof(BaseElemLista));
  if (!e) return -1;
  if (comp_base_init(&e->base, "lista", BASE_CLASE_ELEMENTO, 1, 0, 1,
                     &LISTA_OPS) != 0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "ordenada", base_value_bool(0));
  return base_registry_register(reg, &e->base);
}

static int register_item(BaseRegistry* reg) {
  BaseElemItem* e = (BaseElemItem*)calloc(1, sizeof(BaseElemItem));
  if (!e) return -1;
  if (comp_base_init(&e->base, "item", BASE_CLASE_ELEMENTO, 1, 0, 1,
                     &TEXT_OPS) != 0) {
    free(e);
    return -1;
  }
  comp_base_add_default_prop(&e->base, "texto", base_value_string(""));
  return base_registry_register(reg, &e->base);
}

int base_elements_register_all(BaseRegistry* reg) {
  if (!reg) return -1;
  if (register_bloque(reg) != 0) return -1;
  if (register_text_elem(reg, "p") != 0) return -1;
  if (register_text_elem(reg, "t1") != 0) return -1;
  if (register_text_elem(reg, "t2") != 0) return -1;
  if (register_text_elem(reg, "t3") != 0) return -1;
  if (register_text_elem(reg, "t4") != 0) return -1;
  if (register_boton(reg) != 0) return -1;
  if (register_enlace(reg) != 0) return -1;
  if (register_img(reg) != 0) return -1;
  if (register_tramo(reg) != 0) return -1;
  if (register_lista(reg) != 0) return -1;
  if (register_item(reg) != 0) return -1;
  return 0;
}

CompBase* base_component_create(const BaseCompDef* def) {
  if (!def) return NULL;
  BaseElemBloque* c = (BaseElemBloque*)calloc(1, sizeof(BaseElemBloque));
  if (!c) return NULL;
  if (comp_base_init(&c->base, def->name, BASE_CLASE_COMPONENTE, 0, 0, 1,
                     &BLOQUE_OPS) != 0) {
    free(c);
    return NULL;
  }
  for (size_t i = 0; i < def->params_count; i++) {
    BaseValue* cloned = base_value_clone(def->params[i].value);
    if (cloned)
      comp_base_add_default_prop(&c->base, def->params[i].key, cloned);
  }
  return &c->base;
}
