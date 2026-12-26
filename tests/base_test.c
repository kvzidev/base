// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include "base.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_pass = 0;
static int g_fail = 0;

#define ASSERT_TRUE(cond, msg)                                  \
  do {                                                          \
    if (!(cond)) {                                              \
      fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); \
      g_fail++;                                                 \
      return;                                                   \
    }                                                           \
  } while (0)

static char* load_fixture(const char* rel_path, size_t* out_len) {
  FILE* f = fopen(rel_path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  fseek(f, 0, SEEK_SET);
  char* buf = (char*)malloc((size_t)sz + 1);
  size_t n = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  buf[n] = '\0';
  if (out_len) *out_len = n;
  return buf;
}

static void test_valid_site_and_layout(void) {
  size_t len = 0;
  char* src = load_fixture("tests/fixtures/valid/valid_site.base", &len);
  ASSERT_TRUE(src != NULL, "load valid_site.base");

  BaseDiagList diags;
  base_diag_list_init(&diags);
  BaseDoc* doc = NULL;
  int rc = base_frontend_indent()->parse(src, len, &doc, &diags);
  ASSERT_TRUE(rc == 0 && doc != NULL, "parse valid_site.base");

  BaseRegistry reg;
  base_registry_init(&reg);
  ASSERT_TRUE(base_registry_register_builtins(&reg) == 0,
              "register built-in CompBase elements");
  ASSERT_TRUE(base_registry_register_doc_defs(&reg, doc, &diags) == 0,
              "register doc defs");
  ASSERT_TRUE(base_validate_doc(&reg, doc, &diags) == 0,
              "validate valid_site.base");

  /* Verify bloque is BASE_CLASE_ELEMENTO and Contador is BASE_CLASE_COMPONENTE
   */
  ASSERT_TRUE(doc->nodos_count == 4, "lienzo has 4 top-level nodes");
  ASSERT_TRUE(doc->nodos[0]->clase == BASE_CLASE_ELEMENTO,
              "bloque is BASE_CLASE_ELEMENTO");
  ASSERT_TRUE(doc->nodos[3]->clase == BASE_CLASE_COMPONENTE,
              "Contador call is BASE_CLASE_COMPONENTE");

  /* Verify structured BaseValue on img.fuentes */
  const BaseNode* img = doc->nodos[2]->hijos[1];
  const BaseValue* fuentes = base_node_get_prop(img, "fuentes");
  ASSERT_TRUE(fuentes != NULL && fuentes->kind == BASE_VAL_LIST &&
                  fuentes->as.list.count == 2,
              "img.fuentes is a 2-item list");
  ASSERT_TRUE(fuentes->as.list.items[0]->kind == BASE_VAL_OBJECT,
              "img.fuentes[0] is an object");
  const BaseValue* ancho =
      base_value_object_get(fuentes->as.list.items[0], "ancho");
  ASSERT_TRUE(ancho != NULL && ancho->kind == BASE_VAL_NUMBER &&
                  ancho->as.number.num == 1200.0,
              "img.fuentes[0].ancho == 1200");

  /* Verify bool prop on botón.activo */
  const BaseNode* boton = doc->nodos[0]->hijos[6];
  const BaseValue* activo = base_node_get_prop(boton, "activo");
  ASSERT_TRUE(activo != NULL && activo->kind == BASE_VAL_BOOL &&
                  activo->as.boolean == 1,
              "botón.activo is true bool");

  /* Verify CompBase is abstract and NOT registered */
  ASSERT_TRUE(base_registry_find(&reg, "CompBase") == NULL,
              "CompBase is abstract and not usable in .base files");

  char* json = base_ast_to_json(doc);
  ASSERT_TRUE(json != NULL, "serialize AST JSON");
  ASSERT_TRUE(strstr(json, "\"clase\": \"bloque\"") == NULL,
              "AST JSON never emits clase: bloque");

  BaseLayoutTree* tree = base_layout_doc(doc, &reg, 800.0);
  ASSERT_TRUE(tree != NULL && tree->roots_count == 4,
              "layout has 4 root nodes");
  ASSERT_TRUE(tree->roots[0]->box.w == 768.0,
              "root bloque takes full available width (800 - 32)");
  ASSERT_TRUE(
      tree->roots[1]->box.y > tree->roots[0]->box.y + tree->roots[0]->box.h,
      "second sibling bloque is pushed below first bloque");

  BaseDrawList cmds;
  ASSERT_TRUE(base_paint_tree(tree, &cmds) == 0, "paint tree");
  int saw_click = 0, saw_link = 0, saw_img = 0;
  for (size_t i = 0; i < cmds.count; i++) {
    if (cmds.items[i].kind == BASE_DRAW_BUTTON && cmds.items[i].on_click &&
        strcmp(cmds.items[i].on_click, "abrir_guía") == 0) {
      saw_click = 1;
      ASSERT_TRUE(cmds.items[i].focusable == 1 && cmds.items[i].tab_index >= 0,
                  "botón is focusable with source-order tab_index");
    }
    if (cmds.items[i].kind == BASE_DRAW_LINK && cmds.items[i].href &&
        strcmp(cmds.items[i].href, "https://example.com/guia") == 0) {
      saw_link = 1;
    }
    if (cmds.items[i].kind == BASE_DRAW_IMAGE && cmds.items[i].href &&
        strcmp(cmds.items[i].href, "hero.png") == 0) {
      saw_img = 1;
    }
  }
  ASSERT_TRUE(saw_click, "inert en_click signal preserved in draw command");
  ASSERT_TRUE(saw_link, "enlace draw command emitted with href");
  ASSERT_TRUE(saw_img, "img draw command emitted with fallback sino src");

  base_draw_list_free(&cmds);
  base_layout_tree_free(tree);
  free(json);
  base_registry_free(&reg);
  base_doc_free(doc);
  base_diag_list_free(&diags);
  free(src);
  g_pass++;
}

static void test_reject_fixture(const char* path, const char* expected_code) {
  size_t len = 0;
  char* src = load_fixture(path, &len);
  ASSERT_TRUE(src != NULL, path);

  BaseDiagList diags;
  base_diag_list_init(&diags);
  BaseDoc* doc = NULL;
  int rc = base_frontend_indent()->parse(src, len, &doc, &diags);
  if (rc == 0 && doc) {
    BaseRegistry reg;
    base_registry_init(&reg);
    base_registry_register_builtins(&reg);
    if (base_registry_register_doc_defs(&reg, doc, &diags) == 0) {
      rc = base_validate_doc(&reg, doc, &diags);
    } else {
      rc = -1;
    }
    base_registry_free(&reg);
  }

  ASSERT_TRUE(rc != 0 && diags.count > 0, expected_code);
  ASSERT_TRUE(strcmp(diags.items[0].code, expected_code) == 0, expected_code);
  ASSERT_TRUE(
      diags.items[0].span.start_line >= 1 && diags.items[0].span.start_col >= 1,
      "diagnostic includes 1-based line and col");

  base_doc_free(doc);
  base_diag_list_free(&diags);
  free(src);
  g_pass++;
}

static void test_props_separators(void) {
  const char* valid_src =
      "lienzo:\n"
      "  bloque:\n"
      "    p { texto: \"one\" estilos: \"lead\" }\n"
      "    p {\n"
      "      texto: \"three\"\n"
      "      estilos: \"muted\"\n"
      "    }\n";
  BaseDiagList diags;
  base_diag_list_init(&diags);
  BaseDoc* doc = NULL;
  ASSERT_TRUE(base_frontend_indent()->parse(valid_src, strlen(valid_src), &doc,
                                            &diags) == 0,
              "parse props with space/newline separators");
  ASSERT_TRUE(doc->nodos[0]->hijos_count == 2, "parsed 2 p nodes");
  ASSERT_TRUE(strcmp(base_node_get_prop_str(doc->nodos[0]->hijos[0], "estilos"),
                     "lead") == 0,
              "space-separated prop parsed");
  ASSERT_TRUE(strcmp(base_node_get_prop_str(doc->nodos[0]->hijos[1], "estilos"),
                     "muted") == 0,
              "newline-separated prop parsed");
  base_doc_free(doc);
  base_diag_list_free(&diags);

  const char* bad_src =
      "lienzo:\n"
      "  bloque:\n"
      "    p { texto: \"two\", estilos: \"body\" }\n";
  base_diag_list_init(&diags);
  doc = NULL;
  int rc =
      base_frontend_indent()->parse(bad_src, strlen(bad_src), &doc, &diags);
  ASSERT_TRUE(rc != 0 && diags.count > 0 &&
                  strcmp(diags.items[0].code, "E_EXPECT_KEY") == 0,
              "comma inside props_bloque rejected with E_EXPECT_KEY");
  base_doc_free(doc);
  base_diag_list_free(&diags);
  g_pass++;
}

static void test_wrapped_text_auto_height(void) {
  const char* src =
      "lienzo:\n"
      "  bloque:\n"
      "    p { texto: \"Short line\" }\n"
      "  bloque:\n"
      "    p { texto: \"This is a much longer paragraph of text designed to "
      "wrap across multiple logical lines inside a narrow viewport so that the "
      "parent bloque automatically expands vertically to fit it.\" }\n";
  BaseDiagList diags;
  base_diag_list_init(&diags);
  BaseDoc* doc = NULL;
  ASSERT_TRUE(
      base_frontend_indent()->parse(src, strlen(src), &doc, &diags) == 0,
      "parse wrap test");

  BaseRegistry reg;
  base_registry_init(&reg);
  base_registry_register_builtins(&reg);
  BaseLayoutTree* tree = base_layout_doc(doc, &reg, 260.0);
  ASSERT_TRUE(tree->roots[1]->box.h > tree->roots[0]->box.h,
              "wrapped p auto-expands bloque height");
  ASSERT_TRUE(tree->roots[1]->children[0]->line_count > 1,
              "long p wraps to multiple lines at 260px");

  base_layout_tree_free(tree);
  base_registry_free(&reg);
  base_doc_free(doc);
  base_diag_list_free(&diags);
  g_pass++;
}

static void test_comp_cycle_rejected(void) {
  const char* src =
      "comp A():\n"
      "  B()\n"
      "comp B():\n"
      "  A()\n"
      "lienzo:\n"
      "  A()\n";
  BaseDiagList diags;
  base_diag_list_init(&diags);
  BaseDoc* doc = NULL;
  ASSERT_TRUE(
      base_frontend_indent()->parse(src, strlen(src), &doc, &diags) == 0,
      "parse cyclic comps");

  BaseDoc* expanded = base_doc_expand(doc, &diags);
  ASSERT_TRUE(expanded == NULL && diags.count > 0 &&
                  strcmp(diags.items[0].code, "E_COMP_CYCLE") == 0,
              "cyclic component expansion rejected with E_COMP_CYCLE");

  base_doc_free(expanded);
  base_doc_free(doc);
  base_diag_list_free(&diags);
  g_pass++;
}

static void test_domain_comp_and_cycle(void) {
  const char* dom_src =
      "dominio Contador\n"
      "comp Contador(inicio: 0):\n"
      "  bloque:\n"
      "    p { texto: \"Hola\" }\n";
  const char* page_src =
      "lienzo:\n"
      "  Contador::Contador(inicio: 5)\n";

  BaseDiagList diags;
  base_diag_list_init(&diags);
  BaseDoc* dom = NULL;
  BaseDoc* page = NULL;
  ASSERT_TRUE(base_frontend_indent()->parse(dom_src, strlen(dom_src), &dom,
                                            &diags) == 0,
              "parse domain file");
  ASSERT_TRUE(dom->dominio && strcmp(dom->dominio, "Contador") == 0,
              "domain name captured");
  ASSERT_TRUE(dom->comp_defs_count == 1 &&
                  strcmp(dom->comp_defs[0]->name, "Contador::Contador") == 0,
              "domain comp def qualified as Contador::Contador");
  ASSERT_TRUE(base_frontend_indent()->parse(page_src, strlen(page_src), &page,
                                            &diags) == 0,
              "parse page calling Contador::Contador()");

  for (size_t i = 0; i < dom->comp_defs_count; i++) {
    base_doc_add_comp_def(page, dom->comp_defs[i]);
  }
  dom->comp_defs_count = 0;
  base_doc_free(dom);

  BaseRegistry reg;
  base_registry_init(&reg);
  base_registry_register_builtins(&reg);
  ASSERT_TRUE(base_registry_register_doc_defs(&reg, page, &diags) == 0,
              "register domain defs");
  if (base_validate_doc(&reg, page, &diags) != 0) {
    for (size_t i = 0; i < diags.count; i++) {
      fprintf(stderr, "DIAG [%s] %zu:%zu: %s\n", diags.items[i].code,
              diags.items[i].span.start_line, diags.items[i].span.start_col,
              diags.items[i].message);
    }
  }
  ASSERT_TRUE(base_validate_doc(&reg, page, &diags) == 0,
              "validate domain call");

  BaseDoc* expanded = base_doc_expand(page, &diags);
  ASSERT_TRUE(expanded != NULL && expanded->nodos_count == 1,
              "expand domain comp");
  ASSERT_TRUE(
      expanded->nodos[0]->origen &&
          strcmp(expanded->nodos[0]->origen, "Contador::Contador") == 0 &&
          expanded->nodos[0]->expandido == 1,
      "expanded node tracks qualified origen");

  base_doc_free(expanded);
  base_registry_free(&reg);
  base_doc_free(page);
  base_diag_list_free(&diags);
  g_pass++;
}

int main(void) {
  test_valid_site_and_layout();
  test_props_separators();
  test_wrapped_text_auto_height();
  test_comp_cycle_rejected();
  test_domain_comp_and_cycle();
  test_reject_fixture("tests/fixtures/reject_unexpected_char.base",
                      "E_LEX_CHAR");
  test_reject_fixture("tests/fixtures/reject_bad_indent.base",
                      "E_INDENT_MISMATCH");
  test_reject_fixture("tests/fixtures/reject_unterminated_comment.base",
                      "E_UNTERMINATED_COMMENT");
  test_reject_fixture("tests/fixtures/reject_script_event.base",
                      "E_SCRIPT_EVENT");
  test_reject_fixture("tests/fixtures/reject_unknown_comp.base",
                      "E_UNKNOWN_COMP");
  test_reject_fixture("tests/fixtures/reject_list_missing_comma.base",
                      "E_EXPECT_COMMA");

  printf("BASE conformance suite: %d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
