// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include "base_layout.h"

#include <stdlib.h>
#include <string.h>

/* Estimate wrapped line count for a given UTF-8 string at logical font_size_px.
 */
size_t base_measure_wrapped_lines(const char* text, double avail_w,
                                  double font_size_px) {
  if (!text || text[0] == '\0') return 1;
  double avg_glyph_w = font_size_px * 0.55;
  size_t max_chars =
      (size_t)(avail_w / (avg_glyph_w > 1.0 ? avg_glyph_w : 1.0));
  if (max_chars < 1) max_chars = 1;

  size_t lines = 1;
  size_t col = 0;
  const char* p = text;

  while (*p) {
    if (*p == '\n') {
      lines++;
      col = 0;
      p++;
      continue;
    }
    const char* wstart = p;
    while (*p && *p != ' ' && *p != '\n') p++;
    size_t wlen = 0;
    for (const unsigned char* q = (const unsigned char*)wstart;
         q < (const unsigned char*)p; q++) {
      if ((*q & 0xC0) != 0x80) wlen++;
    }

    if (col > 0 && col + wlen > max_chars) {
      lines++;
      col = 0;
    }
    while (wlen > max_chars) {
      lines++;
      wlen -= max_chars;
    }
    col += wlen;
    if (*p == ' ') {
      if (col + 1 > max_chars) {
        lines++;
        col = 0;
      } else {
        col++;
      }
      p++;
    }
  }
  return lines;
}

BaseLayoutNode* base_layout_node_alloc(const BaseNode* ast,
                                       const CompBase* comp, double x, double y,
                                       double w) {
  BaseLayoutNode* ln = (BaseLayoutNode*)calloc(1, sizeof(BaseLayoutNode));
  if (!ln) return NULL;
  ln->ast = ast;
  ln->comp = comp;
  ln->tab_index = -1;
  ln->box.x = x;
  ln->box.y = y;
  ln->box.w = w;
  return ln;
}

/* Dispatch layout strictly through CompBase vtable, zero strcmp on element
 * names. */
BaseLayoutNode* base_layout_child(const BaseNode* child_ast,
                                  const BaseRegistry* reg, double x, double y,
                                  double avail_w, int* next_tab_index) {
  if (!child_ast || !reg) return NULL;
  const CompBase* comp = base_registry_find(reg, child_ast->tipo);
  if (comp && comp->ops && comp->ops->layout) {
    return comp->ops->layout(comp, child_ast, reg, x, y, avail_w,
                             next_tab_index);
  }
  /* Fallback box if an unregistered node is passed directly to layout. */
  BaseLayoutNode* ln = base_layout_node_alloc(child_ast, NULL, x, y, avail_w);
  if (ln)
    ln->box.h = BASE_DEFAULT_TEXT_SIZE_PX * BASE_DEFAULT_LINE_HEIGHT + 16.0;
  return ln;
}

BaseLayoutTree* base_layout_doc(const BaseDoc* doc, const BaseRegistry* reg,
                                double viewport_w) {
  if (!doc || !reg) return NULL;
  if (viewport_w <= 0.0) viewport_w = 800.0;

  BaseLayoutTree* tree = (BaseLayoutTree*)calloc(1, sizeof(BaseLayoutTree));
  if (!tree) return NULL;
  tree->viewport_w = viewport_w;

  double outer_pad = 16.0;
  double gap = 12.0;
  double avail_w = (viewport_w > 2.0 * outer_pad)
                       ? (viewport_w - 2.0 * outer_pad)
                       : viewport_w;
  double cur_y = outer_pad;
  int next_tab = 0;

  if (doc->nodos_count > 0) {
    tree->roots =
        (BaseLayoutNode**)calloc(doc->nodos_count, sizeof(BaseLayoutNode*));
    tree->roots_count = doc->nodos_count;
    for (size_t i = 0; i < doc->nodos_count; i++) {
      BaseLayoutNode* rn = base_layout_child(doc->nodos[i], reg, outer_pad,
                                             cur_y, avail_w, &next_tab);
      tree->roots[i] = rn;
      if (rn) {
        cur_y += rn->box.h;
        if (i + 1 < doc->nodos_count) cur_y += gap;
      }
    }
  }

  tree->viewport_h = cur_y + outer_pad;
  return tree;
}

static void free_layout_node(BaseLayoutNode* ln) {
  if (!ln) return;
  for (size_t i = 0; i < ln->children_count; i++) {
    free_layout_node(ln->children[i]);
  }
  free(ln->children);
  free(ln);
}

void base_layout_tree_free(BaseLayoutTree* tree) {
  if (!tree) return;
  for (size_t i = 0; i < tree->roots_count; i++) {
    free_layout_node(tree->roots[i]);
  }
  free(tree->roots);
  free(tree);
}

int base_draw_list_push(BaseDrawList* list, BaseDrawCmd cmd) {
  if (list->count == list->capacity) {
    size_t nc = list->capacity ? list->capacity * 2 : 16;
    BaseDrawCmd* ni =
        (BaseDrawCmd*)realloc(list->items, nc * sizeof(BaseDrawCmd));
    if (!ni) return -1;
    list->items = ni;
    list->capacity = nc;
  }
  list->items[list->count++] = cmd;
  return 0;
}

static int paint_node(const BaseLayoutNode* ln, BaseDrawList* out) {
  if (!ln) return 0;
  if (ln->comp && ln->comp->ops && ln->comp->ops->paint) {
    if (ln->comp->ops->paint(ln->comp, ln, out) != 0) return -1;
  } else {
    BaseDrawCmd cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.kind = BASE_DRAW_RECT;
    cmd.rect = ln->box;
    cmd.label = ln->ast ? ln->ast->tipo : "";
    cmd.tab_index = ln->tab_index;
    if (base_draw_list_push(out, cmd) != 0) return -1;
  }

  for (size_t i = 0; i < ln->children_count; i++) {
    if (paint_node(ln->children[i], out) != 0) return -1;
  }
  return 0;
}

int base_paint_tree(const BaseLayoutTree* tree, BaseDrawList* out_list) {
  if (!tree || !out_list) return -1;
  out_list->items = NULL;
  out_list->count = 0;
  out_list->capacity = 0;
  for (size_t i = 0; i < tree->roots_count; i++) {
    if (paint_node(tree->roots[i], out_list) != 0) return -1;
  }
  return 0;
}

void base_draw_list_free(BaseDrawList* list) {
  if (!list) return;
  free(list->items);
  list->items = NULL;
  list->count = 0;
  list->capacity = 0;
}
