#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "base.h"

static char* read_file(const char* path, size_t* out_len) {
  FILE* f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  if (sz < 0) {
    fclose(f);
    return NULL;
  }
  fseek(f, 0, SEEK_SET);
  char* buf = (char*)malloc((size_t)sz + 1);
  if (!buf) {
    fclose(f);
    return NULL;
  }
  size_t n = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  buf[n] = '\0';
  if (out_len) *out_len = n;
  return buf;
}

static void print_diags(const BaseDiagList* diags) {
  for (size_t i = 0; i < diags->count; i++) {
    const BaseDiag* d = &diags->items[i];
    fprintf(stderr, "[%s] %zu:%zu: %s\n", d->code, d->span.start_line,
            d->span.start_col, d->message);
  }
}

static void write_svg_escaped(FILE* out, const char* s) {
  if (!s) return;
  for (const char* p = s; *p; p++) {
    switch (*p) {
      case '&':
        fputs("&amp;", out);
        break;
      case '<':
        fputs("&lt;", out);
        break;
      case '>':
        fputs("&gt;", out);
        break;
      case '"':
        fputs("&quot;", out);
        break;
      default:
        fputc(*p, out);
        break;
    }
  }
}

static const char* draw_kind_name(BaseDrawCmdKind kind) {
  switch (kind) {
    case BASE_DRAW_RECT:
      return "RECT";
    case BASE_DRAW_TEXT:
      return "TEXT";
    case BASE_DRAW_BUTTON:
      return "BUTTON";
    case BASE_DRAW_LINK:
      return "LINK";
    case BASE_DRAW_IMAGE:
      return "IMAGE";
    default:
      return "RECT";
  }
}

static void emit_svg(FILE* out, const BaseLayoutTree* tree,
                     const BaseDrawList* cmds) {
  const double preview_font_px = 16.0;
  fprintf(
      out,
      "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %.1f %.1f\" "
      "width=\"%.0f\" height=\"%.0f\" font-family=\"system-ui, sans-serif\">\n",
      tree->viewport_w, tree->viewport_h, tree->viewport_w, tree->viewport_h);
  fprintf(out,
          "  <rect x=\"0\" y=\"0\" width=\"%.1f\" height=\"%.1f\" "
          "fill=\"#f8fafc\"/>\n",
          tree->viewport_w, tree->viewport_h);

  for (size_t i = 0; i < cmds->count; i++) {
    const BaseDrawCmd* c = &cmds->items[i];
    if (c->kind == BASE_DRAW_RECT) {
      fprintf(
          out,
          "  <rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" "
          "rx=\"6\" fill=\"#ffffff\" stroke=\"#cbd5e1\" stroke-width=\"1\"/>\n",
          c->rect.x, c->rect.y, c->rect.w, c->rect.h);
    } else if (c->kind == BASE_DRAW_BUTTON) {
      fprintf(out, "  <g data-tab-index=\"%d\" data-en-click=\"", c->tab_index);
      write_svg_escaped(out, c->on_click ? c->on_click : "");
      fprintf(out, "\">\n");
      fprintf(out,
              "    <rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" "
              "rx=\"6\" fill=\"#2563eb\"/>\n",
              c->rect.x, c->rect.y, c->rect.w, c->rect.h);
      fprintf(out,
              "    <text x=\"%.1f\" y=\"%.1f\" font-size=\"%.1f\" "
              "fill=\"#ffffff\">",
              c->rect.x + 16.0, c->rect.y + preview_font_px + 8.0,
              preview_font_px);
      write_svg_escaped(out, c->label);
      fprintf(out, "</text>\n  </g>\n");
    } else if (c->kind == BASE_DRAW_LINK) {
      fprintf(out, "  <a href=\"");
      write_svg_escaped(out, c->href ? c->href : "#");
      fprintf(out, "\" data-tab-index=\"%d\">\n", c->tab_index);
      fprintf(
          out,
          "    <text x=\"%.1f\" y=\"%.1f\" font-size=\"%.1f\" fill=\"#1d4ed8\" "
          "text-decoration=\"underline\">",
          c->rect.x, c->rect.y + preview_font_px, preview_font_px);
      write_svg_escaped(out, c->label);
      fprintf(out, "</text>\n  </a>\n");
    } else if (c->kind == BASE_DRAW_IMAGE) {
      fprintf(out,
              "  <rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" "
              "rx=\"4\" fill=\"#e2e8f0\" stroke=\"#94a3b8\" "
              "stroke-dasharray=\"6 4\"/>\n",
              c->rect.x, c->rect.y, c->rect.w, c->rect.h);
      fprintf(
          out,
          "  <text x=\"%.1f\" y=\"%.1f\" font-size=\"14\" fill=\"#334155\">",
          c->rect.x + 12.0, c->rect.y + 24.0);
      write_svg_escaped(out, c->label ? c->label : "img");
      if (c->href) {
        fputs(" (", out);
        write_svg_escaped(out, c->href);
        fputs(")", out);
      }
      fprintf(out, "</text>\n");
    } else {
      fprintf(
          out,
          "  <text x=\"%.1f\" y=\"%.1f\" font-size=\"%.1f\" fill=\"#0f172a\">",
          c->rect.x, c->rect.y + preview_font_px, preview_font_px);
      write_svg_escaped(out, c->label);
      fprintf(out, "</text>\n");
    }
  }
  fprintf(out, "</svg>\n");
}

static void emit_layout_dump(FILE* out, const BaseLayoutTree* tree,
                             const BaseDrawList* cmds) {
  fprintf(out, "BASE v%s Viewport: %.1f x %.1f (%zu draw commands)\n",
          BASE_VERSION_STRING, tree->viewport_w, tree->viewport_h, cmds->count);
  for (size_t i = 0; i < cmds->count; i++) {
    const BaseDrawCmd* c = &cmds->items[i];
    fprintf(out, "  [%zu] %-6s (%.1f, %.1f) %.1fx%.1f", i,
            draw_kind_name(c->kind), c->rect.x, c->rect.y, c->rect.w,
            c->rect.h);
    if (c->focusable) fprintf(out, " tab=%d", c->tab_index);
    if (c->on_click) fprintf(out, " en_click=\"%s\"", c->on_click);
    if (c->href) fprintf(out, " href=\"%s\"", c->href);
    if (c->label) fprintf(out, " \"%s\"", c->label);
    fputc('\n', out);
  }
}

typedef struct {
  char** names;
  size_t count;
  size_t cap;
} DomainSet;

static int domain_set_contains(const DomainSet* ds, const char* name) {
  for (size_t i = 0; i < ds->count; i++) {
    if (strcmp(ds->names[i], name) == 0) return 1;
  }
  return 0;
}

static int domain_set_add(DomainSet* ds, const char* name) {
  if (ds->count == ds->cap) {
    size_t nc = ds->cap ? ds->cap * 2 : 8;
    char** nn = (char**)realloc(ds->names, nc * sizeof(char*));
    if (!nn) return -1;
    ds->names = nn;
    ds->cap = nc;
  }
  size_t len = strlen(name);
  char* copy = (char*)malloc(len + 1);
  if (!copy) return -1;
  memcpy(copy, name, len + 1);
  ds->names[ds->count++] = copy;
  return 0;
}

static void domain_set_free(DomainSet* ds) {
  for (size_t i = 0; i < ds->count; i++) free(ds->names[i]);
  free(ds->names);
  ds->names = NULL;
  ds->count = 0;
  ds->cap = 0;
}

static int ends_with_base(const char* name) {
  size_t n = strlen(name);
  return n > 5 && strcmp(name + n - 5, ".base") == 0;
}

static int scan_domains_dir(const char* dir_path, const struct stat* root_st,
                            BaseDoc* root_doc, DomainSet* seen,
                            BaseDiagList* diags) {
  DIR* dir = opendir(dir_path);
  if (!dir) return 0;

  struct dirent* ent;
  int rc = 0;
  while ((ent = readdir(dir)) != NULL && rc == 0) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;

    size_t plen = strlen(dir_path) + 1 + strlen(ent->d_name);
    char* full = (char*)malloc(plen + 1);
    if (!full) {
      rc = -1;
      break;
    }
    snprintf(full, plen + 1, "%s/%s", dir_path, ent->d_name);

    struct stat st;
    if (stat(full, &st) != 0) {
      free(full);
      continue;
    }
    if (S_ISDIR(st.st_mode)) {
      rc = scan_domains_dir(full, root_st, root_doc, seen, diags);
      free(full);
      continue;
    }
    if (!S_ISREG(st.st_mode) || !ends_with_base(ent->d_name)) {
      free(full);
      continue;
    }
    if (st.st_dev == root_st->st_dev && st.st_ino == root_st->st_ino) {
      free(full);
      continue;
    }

    size_t flen = 0;
    char* src = read_file(full, &flen);
    if (!src) {
      free(full);
      continue;
    }

    BaseDoc* sub = NULL;
    if (base_frontend_indent()->parse(src, flen, &sub, diags) != 0) {
      fprintf(stderr, "While scanning '%s':\n", full);
      free(src);
      free(full);
      rc = -1;
      break;
    }
    free(src);

    if (sub->dominio) {
      if (domain_set_contains(seen, sub->dominio)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Duplicate domain '%s' found in '%s'.",
                 sub->dominio, full);
        base_diag_add(diags, BASE_DIAG_ERROR, segmento_make(0, 0, 1, 1, 1, 1),
                      "E_DUP_DOMAIN", msg);
        base_doc_free(sub);
        free(full);
        rc = -1;
        break;
      }
      if (domain_set_add(seen, sub->dominio) != 0) {
        base_doc_free(sub);
        free(full);
        rc = -1;
        break;
      }
      /* Transfer ownership of qualified comp defs into root_doc */
      for (size_t i = 0; i < sub->comp_defs_count; i++) {
        base_doc_add_comp_def(root_doc, sub->comp_defs[i]);
      }
      sub->comp_defs_count = 0;
    }
    base_doc_free(sub);
    free(full);
  }

  closedir(dir);
  return rc;
}

static int load_sibling_domains(const char* root_path, BaseDoc* root_doc,
                                BaseDiagList* diags) {
  struct stat root_st;
  if (stat(root_path, &root_st) != 0) return -1;

  const char* slash = strrchr(root_path, '/');
  char* dir_path = NULL;
  if (slash) {
    size_t dlen = (size_t)(slash - root_path);
    if (dlen == 0) dlen = 1;
    dir_path = (char*)malloc(dlen + 1);
    if (!dir_path) return -1;
    memcpy(dir_path, root_path, dlen);
    dir_path[dlen] = '\0';
  } else {
    dir_path = (char*)malloc(2);
    if (!dir_path) return -1;
    strcpy(dir_path, ".");
  }

  DomainSet seen = {0};
  int rc = scan_domains_dir(dir_path, &root_st, root_doc, &seen, diags);
  domain_set_free(&seen);
  free(dir_path);
  return rc;
}

int main(int argc, char** argv) {
  const char* mode = "--layout";
  const char* path = NULL;
  double viewport_w = 800.0;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--ast") == 0 ||
        strcmp(argv[i], "--ast-expandido") == 0 ||
        strcmp(argv[i], "--svg") == 0 || strcmp(argv[i], "--layout") == 0) {
      mode = argv[i];
    } else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
      viewport_w = atof(argv[++i]);
    } else if (!path) {
      path = argv[i];
    } else {
      fprintf(stderr,
              "Usage: %s [--ast|--svg|--layout] [--width N] <file.base>\n",
              argv[0]);
      return 2;
    }
  }

  if (!path) {
    fprintf(stderr,
            "Usage: %s [--ast|--svg|--layout] [--width N] <file.base>\n",
            argv[0]);
    return 2;
  }

  size_t len = 0;
  char* src = read_file(path, &len);
  if (!src) {
    fprintf(stderr, "Error: could not read '%s'\n", path);
    return 1;
  }

  BaseDiagList diags;
  base_diag_list_init(&diags);

  const BaseFrontend* fe = base_frontend_indent();
  BaseDoc* doc = NULL;
  if (fe->parse(src, len, &doc, &diags) != 0) {
    print_diags(&diags);
    base_diag_list_free(&diags);
    free(src);
    return 1;
  }

  BaseRegistry reg;
  base_registry_init(&reg);
  base_registry_register_builtins(&reg);

  if (!doc->dominio && load_sibling_domains(path, doc, &diags) != 0) {
    print_diags(&diags);
    base_doc_free(doc);
    base_diag_list_free(&diags);
    free(src);
    return 1;
  }

  if (base_registry_register_doc_defs(&reg, doc, &diags) != 0 ||
      base_validate_doc(&reg, doc, &diags) != 0) {
    print_diags(&diags);
    base_registry_free(&reg);
    base_doc_free(doc);
    base_diag_list_free(&diags);
    free(src);
    return 1;
  }

  if (strcmp(mode, "--ast") == 0) {
    char* json = base_ast_to_json(doc);
    if (json) {
      fputs(json, stdout);
      free(json);
    }
  } else if (strcmp(mode, "--ast-expandido") == 0) {
    BaseDoc* expanded = base_doc_expand(doc, &diags);
    if (!expanded) {
      print_diags(&diags);
      base_registry_free(&reg);
      base_doc_free(doc);
      base_diag_list_free(&diags);
      free(src);
      return 1;
    }

    char* json = base_ast_to_json(expanded);
    if (json) {
      fputs(json, stdout);
      free(json);
    }
    base_doc_free(expanded);
  } else {
    BaseLayoutTree* tree = base_layout_doc(doc, &reg, viewport_w);
    BaseDrawList cmds;
    base_paint_tree(tree, &cmds);
    if (strcmp(mode, "--svg") == 0) {
      emit_svg(stdout, tree, &cmds);
    } else {
      emit_layout_dump(stdout, tree, &cmds);
    }
    base_draw_list_free(&cmds);
    base_layout_tree_free(tree);
  }

  base_registry_free(&reg);
  base_doc_free(doc);
  base_diag_list_free(&diags);
  free(src);
  return 0;
}
