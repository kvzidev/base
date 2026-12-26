// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#ifndef BASE_LAYOUT_H
#define BASE_LAYOUT_H

#include <stddef.h>

#include "base_ast.h"
#include "base_comp_base.h"
#include "base_registry.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BASE_DEFAULT_TEXT_SIZE_PX 16.0
#define BASE_DEFAULT_LINE_HEIGHT 1.4

typedef enum {
  BASE_DRAW_RECT = 0,
  BASE_DRAW_TEXT = 1,
  BASE_DRAW_BUTTON = 2,
  BASE_DRAW_LINK = 3,
  BASE_DRAW_IMAGE = 4
} BaseDrawCmdKind;

typedef struct {
  double x;
  double y;
  double w;
  double h;
} BaseRect;

/*
 * Laid-out node tree in viewport logical coordinates.
 * Origin (0, 0) is top-left of the canvas viewport.
 * Stores a borrowed CompBase pointer so painting dispatches directly via
 * vtable.
 */
struct BaseLayoutNode {
  const BaseNode* ast;
  const CompBase* comp;
  BaseRect box;
  int tab_index; /* >= 0 for focusable nodes, -1 otherwise */
  size_t line_count;
  struct BaseLayoutNode** children;
  size_t children_count;
};

typedef struct {
  double viewport_w;
  double viewport_h;
  BaseLayoutNode** roots;
  size_t roots_count;
} BaseLayoutTree;

/*
 * Abstract paint command emitted in source order (later nodes paint over
 * earlier). Event hooks stay inert strings (`on_click`) for the future logic
 * layer.
 */
typedef struct {
  BaseDrawCmdKind kind;
  BaseRect rect;
  const char* label;    /* text, button/link label, or alt text (borrowed) */
  const char* href;     /* enlace destino or image source URL (borrowed) */
  const char* on_click; /* inert event hook string, or NULL */
  int tab_index;
  int focusable;
} BaseDrawCmd;

struct BaseDrawList {
  BaseDrawCmd* items;
  size_t count;
  size_t capacity;
};

/* Helpers used by CompBase element implementations */
size_t base_measure_wrapped_lines(const char* text, double avail_w,
                                  double font_size_px);
BaseLayoutNode* base_layout_node_alloc(const BaseNode* ast,
                                       const CompBase* comp, double x, double y,
                                       double w);
BaseLayoutNode* base_layout_child(const BaseNode* child_ast,
                                  const BaseRegistry* reg, double x, double y,
                                  double avail_w, int* next_tab_index);
int base_draw_list_push(BaseDrawList* list, BaseDrawCmd cmd);

/*
 * Performs default layout pass by dispatching each node to its
 * CompBase.ops->layout.
 */
BaseLayoutTree* base_layout_doc(const BaseDoc* doc, const BaseRegistry* reg,
                                double viewport_w);
void base_layout_tree_free(BaseLayoutTree* tree);

/* Emits abstract paint commands in source (paint) order via
 * CompBase.ops->paint. */
int base_paint_tree(const BaseLayoutTree* tree, BaseDrawList* out_list);
void base_draw_list_free(BaseDrawList* list);

#ifdef __cplusplus
}
#endif

#endif /* BASE_LAYOUT_H */
