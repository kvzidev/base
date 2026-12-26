// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base_frontend.h"

/* --- UTF-8 identifier helpers --- */
static int is_ident_start(unsigned char c) {
  return isalpha(c) || c == '_' || c >= 0x80;
}

static int is_ident_char(unsigned char c) {
  return isalnum(c) || c == '_' || c == '-' || c >= 0x80;
}

static char* dup_range(const char* s, size_t len) {
  char* out = (char*)malloc(len + 1);
  if (!out) return NULL;
  memcpy(out, s, len);
  out[len] = '\0';
  return out;
}

/* --- Token types --- */
typedef enum {
  TOK_EOF = 0,
  TOK_NEWLINE,
  TOK_INDENT,
  TOK_DEDENT,
  TOK_IDENT,
  TOK_STRING,
  TOK_NUMBER,
  TOK_BOOL,
  TOK_COLON,
  TOK_DOUBLE_COLON,
  TOK_COMMA,
  TOK_LPAREN,
  TOK_RPAREN,
  TOK_LBRACE,
  TOK_RBRACE,
  TOK_LBRACKET,
  TOK_RBRACKET,
  TOK_ERROR
} TokenKind;

typedef struct {
  TokenKind kind;
  char* text;
  Segmento span;
} Token;

typedef struct {
  Token* items;
  size_t count;
  size_t cap;
} TokenList;

static void token_list_free(TokenList* tl) {
  for (size_t i = 0; i < tl->count; i++) {
    free(tl->items[i].text);
  }
  free(tl->items);
  tl->items = NULL;
  tl->count = 0;
  tl->cap = 0;
}

static int token_push(TokenList* tl, TokenKind kind, char* text,
                      Segmento span) {
  if (tl->count == tl->cap) {
    size_t nc = tl->cap ? tl->cap * 2 : 64;
    Token* ni = (Token*)realloc(tl->items, nc * sizeof(Token));
    if (!ni) {
      free(text);
      return -1;
    }
    tl->items = ni;
    tl->cap = nc;
  }
  tl->items[tl->count].kind = kind;
  tl->items[tl->count].text = text;
  tl->items[tl->count].span = span;
  tl->count++;
  return 0;
}

/* Skip a block comment starting at '/;' until ';/'. Returns 0 on success. */
static int skip_block_comment(const char* src, size_t len, size_t* pos,
                              size_t* line, size_t* col, BaseDiagList* diags) {
  size_t sp = *pos, sl = *line, sc = *col;
  *pos += 2; /* consume '/;' */
  *col += 2;

  while (*pos + 1 < len) {
    if (src[*pos] == ';' && src[*pos + 1] == '/') {
      *pos += 2;
      *col += 2;
      return 0;
    }
    if (src[*pos] == '\n') {
      (*pos)++;
      (*line)++;
      *col = 1;
    } else {
      unsigned char ub = (unsigned char)src[*pos];
      (*pos)++;
      if ((ub & 0xC0) != 0x80) (*col)++;
    }
  }

  base_diag_add(diags, BASE_DIAG_ERROR,
                segmento_make(sp, *pos, sl, sc, *line, *col),
                "E_UNTERMINATED_COMMENT",
                "Unterminated block comment; expected closing ';/'.");
  return -1;
}

/* --- Lexer --- */
static int lex_indent_source(const char* src, size_t len, TokenList* out,
                             BaseDiagList* diags) {
  size_t pos = 0;
  size_t line = 1;
  size_t col = 1;

  size_t indent_stack[128];
  size_t indent_top = 0;
  indent_stack[0] = 0;

  int at_line_start = 1;
  int group_depth =
      0; /* > 0 inside { }, [ ], or ( ), suppresses INDENT/DEDENT */

  while (pos < len) {
    if (at_line_start && group_depth == 0) {
      size_t spaces = 0;
      size_t start_pos = pos;
      size_t start_col = col;
      while (pos < len) {
        char c = src[pos];
        if (c == ' ') {
          spaces++;
          pos++;
          col++;
        } else if (c == '\t') {
          Segmento seg = segmento_make(pos, pos + 1, line, col, line, col + 1);
          base_diag_add(diags, BASE_DIAG_ERROR, seg, "E_INDENT_TAB",
                        "Tabs are not permitted for indentation; use spaces.");
          return -1;
        } else if (c == '\r') {
          pos++;
        } else {
          break;
        }
      }

      /* Skip blank lines */
      if (pos >= len || src[pos] == '\n') {
        if (pos < len && src[pos] == '\n') {
          pos++;
          line++;
          col = 1;
        }
        continue;
      }

      /* Skip leading block comments without emitting INDENT/DEDENT */
      if (pos + 1 < len && src[pos] == '/' && src[pos + 1] == ';') {
        if (skip_block_comment(src, len, &pos, &line, &col, diags) != 0)
          return -1;
        while (pos < len && (src[pos] == ' ' || src[pos] == '\r')) {
          pos++;
          col++;
        }
        if (pos >= len || src[pos] == '\n') {
          if (pos < len && src[pos] == '\n') {
            pos++;
            line++;
            col = 1;
          }
          continue;
        }
      }

      size_t cur_indent = indent_stack[indent_top];
      Segmento seg = segmento_make(start_pos, pos, line, start_col, line, col);
      if (spaces > cur_indent) {
        if (indent_top + 1 >= 128) {
          base_diag_add(diags, BASE_DIAG_ERROR, seg, "E_INDENT_DEPTH",
                        "Maximum indentation depth exceeded.");
          return -1;
        }
        indent_stack[++indent_top] = spaces;
        token_push(out, TOK_INDENT, NULL, seg);
      } else if (spaces < cur_indent) {
        while (indent_top > 0 && spaces < indent_stack[indent_top]) {
          indent_top--;
          token_push(out, TOK_DEDENT, NULL, seg);
        }
        if (indent_stack[indent_top] != spaces) {
          base_diag_add(
              diags, BASE_DIAG_ERROR, seg, "E_INDENT_MISMATCH",
              "Inconsistent dedentation level does not match any outer block.");
          return -1;
        }
      }
      at_line_start = 0;
    }

    if (pos >= len) break;
    char c = src[pos];

    /* Horizontal whitespace & CR */
    if (c == ' ' || c == '\t' || c == '\r') {
      pos++;
      if (c != '\r') col++;
      continue;
    }

    /* Block comment `/; ... ;/` */
    if (c == '/' && pos + 1 < len && src[pos + 1] == ';') {
      if (skip_block_comment(src, len, &pos, &line, &col, diags) != 0)
        return -1;
      continue;
    }

    /* Newline (LF) */
    if (c == '\n') {
      token_push(out, TOK_NEWLINE, NULL,
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      line++;
      col = 1;
      at_line_start = 1;
      continue;
    }

    if (c == ':' && pos + 1 < len && src[pos + 1] == ':') {
      token_push(out, TOK_DOUBLE_COLON, dup_range("::", 2),
                 segmento_make(pos, pos + 2, line, col, line, col + 2));
      pos += 2;
      col += 2;
      continue;
    }

    /* Single-character punctuation */
    if (c == ':') {
      token_push(out, TOK_COLON, dup_range(":", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }
    if (c == ',') {
      token_push(out, TOK_COMMA, dup_range(",", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }
    if (c == '(') {
      group_depth++;
      token_push(out, TOK_LPAREN, dup_range("(", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }
    if (c == ')') {
      if (group_depth > 0) group_depth--;
      token_push(out, TOK_RPAREN, dup_range(")", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }
    if (c == '{') {
      group_depth++;
      token_push(out, TOK_LBRACE, dup_range("{", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }
    if (c == '}') {
      if (group_depth > 0) group_depth--;
      token_push(out, TOK_RBRACE, dup_range("}", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }
    if (c == '[') {
      group_depth++;
      token_push(out, TOK_LBRACKET, dup_range("[", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }
    if (c == ']') {
      if (group_depth > 0) group_depth--;
      token_push(out, TOK_RBRACKET, dup_range("]", 1),
                 segmento_make(pos, pos + 1, line, col, line, col + 1));
      pos++;
      col++;
      continue;
    }

    /* Quoted string literal (bindings like "{inicio}" stay literal strings) */
    if (c == '"') {
      size_t sp = pos, sl = line, sc = col;
      pos++;
      col++;
      char* buf = (char*)malloc(len - sp + 1);
      size_t blen = 0;
      if (!buf) return -1;
      int closed = 0;
      while (pos < len) {
        char ch = src[pos];
        if (ch == '\\' && pos + 1 < len) {
          char next = src[pos + 1];
          pos += 2;
          col += 2;
          if (next == 'n')
            buf[blen++] = '\n';
          else if (next == 't')
            buf[blen++] = '\t';
          else if (next == 'r')
            buf[blen++] = '\r';
          else if (next == '"')
            buf[blen++] = '"';
          else if (next == '\\')
            buf[blen++] = '\\';
          else
            buf[blen++] = next;
        } else if (ch == '"') {
          pos++;
          col++;
          closed = 1;
          break;
        } else if (ch == '\n') {
          free(buf);
          base_diag_add(diags, BASE_DIAG_ERROR,
                        segmento_make(sp, pos, sl, sc, line, col),
                        "E_UNTERMINATED_STR", "Unterminated string literal.");
          return -1;
        } else {
          buf[blen++] = ch;
          pos++;
          if (((unsigned char)ch & 0xC0) != 0x80) col++;
        }
      }
      if (!closed) {
        free(buf);
        base_diag_add(diags, BASE_DIAG_ERROR,
                      segmento_make(sp, pos, sl, sc, line, col),
                      "E_UNTERMINATED_STR",
                      "Unterminated string literal at end of file.");
        return -1;
      }
      buf[blen] = '\0';
      token_push(out, TOK_STRING, buf,
                 segmento_make(sp, pos, sl, sc, line, col));
      continue;
    }

    /* Number literal */
    if (isdigit((unsigned char)c) ||
        (c == '-' && pos + 1 < len && isdigit((unsigned char)src[pos + 1]))) {
      size_t sp = pos, sl = line, sc = col;
      if (src[pos] == '-') {
        pos++;
        col++;
      }
      while (pos < len &&
             (isdigit((unsigned char)src[pos]) || src[pos] == '.')) {
        pos++;
        col++;
      }
      char* num = dup_range(src + sp, pos - sp);
      token_push(out, TOK_NUMBER, num,
                 segmento_make(sp, pos, sl, sc, line, col));
      continue;
    }

    /* UTF-8 Identifier / keyword / boolean */
    if (is_ident_start((unsigned char)c)) {
      size_t sp = pos, sl = line, sc = col;
      while (pos < len && is_ident_char((unsigned char)src[pos])) {
        unsigned char ub = (unsigned char)src[pos];
        pos++;
        if ((ub & 0xC0) != 0x80) col++;
      }
      char* id = dup_range(src + sp, pos - sp);
      TokenKind kind = (strcmp(id, "verum") == 0 || strcmp(id, "falso") == 0)
                           ? TOK_BOOL
                           : TOK_IDENT;
      token_push(out, kind, id, segmento_make(sp, pos, sl, sc, line, col));
      continue;
    }

    /* Unexpected character */
    {
      char msg[96];
      snprintf(msg, sizeof(msg), "Unexpected character '%c' in input.", c);
      base_diag_add(diags, BASE_DIAG_ERROR,
                    segmento_make(pos, pos + 1, line, col, line, col + 1),
                    "E_LEX_CHAR", msg);
      return -1;
    }
  }

  if (out->count > 0 && out->items[out->count - 1].kind != TOK_NEWLINE) {
    token_push(out, TOK_NEWLINE, NULL,
               segmento_make(pos, pos, line, col, line, col));
  }

  while (indent_top > 0) {
    indent_top--;
    token_push(out, TOK_DEDENT, NULL,
               segmento_make(pos, pos, line, col, line, col));
  }

  token_push(out, TOK_EOF, NULL, segmento_make(pos, pos, line, col, line, col));
  return 0;
}

/* --- Parser --- */
typedef struct {
  const TokenList* tokens;
  size_t pos;
  BaseDiagList* diags;
} Parser;

static const Token* peek(const Parser* p) {
  if (p->pos >= p->tokens->count)
    return &p->tokens->items[p->tokens->count - 1];
  return &p->tokens->items[p->pos];
}

static const Token* advance(Parser* p) {
  const Token* t = peek(p);
  if (p->pos < p->tokens->count) p->pos++;
  return t;
}

static int is_event_key(const char* key) {
  return key && strncmp(key, "en_", 3) == 0;
}

static void skip_newlines(Parser* p) {
  while (peek(p)->kind == TOK_NEWLINE) advance(p);
}

static BaseValue* parse_value(Parser* p);

/*
 * Parses an object or props_bloque: `{ key: val ... }`.
 * Newlines and spaces are all accepted between entries.
 */
static int parse_brace_entries(Parser* p, BaseNode* node, BaseValue* obj) {
  if (peek(p)->kind != TOK_LBRACE) return -1;
  advance(p); /* '{' */

  while (peek(p)->kind != TOK_RBRACE && peek(p)->kind != TOK_EOF) {
    skip_newlines(p);
    if (peek(p)->kind == TOK_RBRACE || peek(p)->kind == TOK_EOF) break;

    const Token* kt = peek(p);
    if (kt->kind != TOK_IDENT) {
      base_diag_add(p->diags, BASE_DIAG_ERROR, kt->span, "E_EXPECT_KEY",
                    "Expected property name inside '{ ... }'.");
      return -1;
    }
    advance(p);

    if (peek(p)->kind != TOK_COLON) {
      base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_COLON",
                    "Expected ':' after property name.");
      return -1;
    }
    advance(p);

    BaseValue* val = parse_value(p);
    if (!val) return -1;

    if (node) {
      if (is_event_key(kt->text)) {
        if (base_node_get_evento(node, kt->text) != NULL) {
          char msg[128];
          snprintf(msg, sizeof(msg), "Duplicate event '%s' in '%s'.", kt->text,
                   node->tipo);
          base_diag_add(p->diags, BASE_DIAG_ERROR, kt->span, "E_DUP_KEY", msg);
          base_value_free(val);
          return -1;
        }
        const char* ev_str = base_value_as_str(val);
        base_node_set_evento(node, kt->text, ev_str ? ev_str : "");
        base_value_free(val);
      } else {
        if (base_node_get_prop(node, kt->text) != NULL) {
          char msg[128];
          snprintf(msg, sizeof(msg), "Duplicate property '%s' in '%s'.",
                   kt->text, node->tipo);
          base_diag_add(p->diags, BASE_DIAG_ERROR, kt->span, "E_DUP_KEY", msg);
          base_value_free(val);
          return -1;
        }
        base_node_set_prop(node, kt->text, val);
      }
    } else if (obj) {
      if (base_value_object_get(obj, kt->text) != NULL) {
        char msg[128];
        snprintf(msg, sizeof(msg), "Duplicate key '%s' in object literal.",
                 kt->text);
        base_diag_add(p->diags, BASE_DIAG_ERROR, kt->span, "E_DUP_KEY", msg);
        base_value_free(val);
        return -1;
      }
      base_value_object_set(obj, kt->text, val);
    } else {
      base_value_free(val);
    }
  }

  if (peek(p)->kind != TOK_RBRACE) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_RBRACE",
                  "Expected closing '}' for property block or object.");
    return -1;
  }
  advance(p);
  return 0;
}

/*
 * Parses a list literal: `[ val, val, ... ]`.
 * Commas are REQUIRED between elements (trailing comma allowed).
 */
static BaseValue* parse_list_value(Parser* p) {
  advance(p); /* '[' */
  BaseValue* list = base_value_list();
  if (!list) return NULL;

  skip_newlines(p);
  while (peek(p)->kind != TOK_RBRACKET && peek(p)->kind != TOK_EOF) {
    BaseValue* item = parse_value(p);
    if (!item) {
      base_value_free(list);
      return NULL;
    }
    base_value_list_push(list, item);

    skip_newlines(p);
    if (peek(p)->kind == TOK_COMMA) {
      advance(p);
      skip_newlines(p);
    } else if (peek(p)->kind == TOK_RBRACKET) {
      break;
    } else {
      base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_COMMA",
                    "Expected ',' between list items inside '[ ... ]'.");
      base_value_free(list);
      return NULL;
    }
  }

  if (peek(p)->kind != TOK_RBRACKET) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_RBRACKET",
                  "Expected closing ']' for list value.");
    base_value_free(list);
    return NULL;
  }
  advance(p);
  return list;
}

static BaseValue* parse_value(Parser* p) {
  const Token* t = peek(p);
  switch (t->kind) {
    case TOK_STRING:
      advance(p);
      return base_value_string(t->text);
    case TOK_NUMBER:
      advance(p);
      return base_value_number(strtod(t->text, NULL), t->text);
    case TOK_BOOL:
      advance(p);
      return base_value_bool(strcmp(t->text, "verum") == 0);
    case TOK_LBRACKET:
      return parse_list_value(p);
    case TOK_LBRACE: {
      BaseValue* obj = base_value_object();
      if (!obj) return NULL;
      if (parse_brace_entries(p, NULL, obj) != 0) {
        base_value_free(obj);
        return NULL;
      }
      return obj;
    }
    default:
      base_diag_add(p->diags, BASE_DIAG_ERROR, t->span, "E_EXPECT_VALUE",
                    "Expected string, number, boolean, list, or object value.");
      return NULL;
  }
}

/* Parses `(...)` parameter list on `comp` or argument list on `llamada_comp`.
 */
static int parse_paren_kv_list(Parser* p, BaseNode* node, BaseCompDef* def) {
  if (peek(p)->kind != TOK_LPAREN) return 0;
  advance(p); /* '(' */

  skip_newlines(p);
  while (peek(p)->kind != TOK_RPAREN && peek(p)->kind != TOK_EOF) {
    const Token* kt = peek(p);
    if (kt->kind != TOK_IDENT) {
      base_diag_add(p->diags, BASE_DIAG_ERROR, kt->span, "E_EXPECT_KEY",
                    "Expected parameter or argument name inside '('.");
      return -1;
    }
    advance(p);

    if (peek(p)->kind != TOK_COLON) {
      base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_COLON",
                    "Expected ':' after parameter or argument name.");
      return -1;
    }
    advance(p);

    BaseValue* val = parse_value(p);
    if (!val) return -1;

    if (node) {
      if (is_event_key(kt->text)) {
        const char* ev_str = base_value_as_str(val);
        base_node_set_evento(node, kt->text, ev_str ? ev_str : "");
        base_value_free(val);
      } else {
        base_node_set_prop(node, kt->text, val);
      }
    } else if (def) {
      base_comp_def_add_param(def, kt->text, val);
    } else {
      base_value_free(val);
    }

    skip_newlines(p);
    if (peek(p)->kind == TOK_COMMA) {
      advance(p);
      skip_newlines(p);
      if (peek(p)->kind != TOK_IDENT) {
        base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span,
                      "E_EXPECT_IDENT",
                      "Expected an identifier after the comma ','.");
      }
    } else if (peek(p)->kind == TOK_RPAREN) {
      break;
    } else {
      base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_UNKNOWN_CHAR",
                    "Expected ',' or ')'.");
      return -1;
    }
  }

  if (peek(p)->kind != TOK_RPAREN) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_RPAREN",
                  "Expected closing ')' in parameter/argument list.");
    return -1;
  }
  advance(p);
  return 0;
}

static BaseNode* parse_node_stmt(Parser* p);

static int parse_children_block(Parser* p, BaseNode* parent, BaseCompDef* def) {
  if (peek(p)->kind != TOK_INDENT) return 0;
  advance(p); /* INDENT */

  while (peek(p)->kind != TOK_DEDENT && peek(p)->kind != TOK_EOF) {
    skip_newlines(p);
    if (peek(p)->kind == TOK_DEDENT || peek(p)->kind == TOK_EOF) break;
    BaseNode* child = parse_node_stmt(p);
    if (!child) return -1;
    if (parent)
      base_node_add_hijo(parent, child);
    else if (def)
      base_comp_def_add_body(def, child);
    else
      base_node_free(child);
  }

  if (peek(p)->kind == TOK_DEDENT) advance(p);
  return 0;
}

/*
 * nodo : elemento | llamada_comp
 * elemento     : IDENT [ props_bloque ] [ ":" hijos_bloque ]
 * llamada_comp : IDENT "(" [ args ] ")" [ ":" hijos_bloque ]
 *
 * Purely syntactic, zero hardcoded element names.
 */
static BaseNode* parse_node_stmt(Parser* p) {
  const Token* name_tok = peek(p);
  if (name_tok->kind != TOK_IDENT) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, name_tok->span, "E_EXPECT_IDENT",
                  "Expected element or component identifier.");
    return NULL;
  }
  advance(p);

  char* node_name = dup_range(name_tok->text, strlen(name_tok->text));
  if (!node_name) return NULL;

  if (peek(p)->kind == TOK_DOUBLE_COLON) {
    advance(p); /* '::' */
    const Token* sub_tok = peek(p);
    if (sub_tok->kind != TOK_IDENT) {
      free(node_name);
      base_diag_add(p->diags, BASE_DIAG_ERROR, sub_tok->span, "E_EXPECT_IDENT",
                    "Expected component name after '::'.");
      return NULL;
    }
    advance(p);
    size_t qlen = strlen(name_tok->text) + 2 + strlen(sub_tok->text);
    char* qname = (char*)malloc(qlen + 1);
    if (!qname) {
      free(node_name);
      return NULL;
    }
    snprintf(qname, qlen + 1, "%s::%s", name_tok->text, sub_tok->text);
    free(node_name);
    node_name = qname;
  }

  int is_comp_call = (peek(p)->kind == TOK_LPAREN);
  BaseClase clase = is_comp_call ? BASE_CLASE_COMPONENTE : BASE_CLASE_ELEMENTO;
  BaseNode* node = base_node_new(clase, node_name, name_tok->span);
  free(node_name);
  if (!node) return NULL;

  if (is_comp_call) {
    if (parse_paren_kv_list(p, node, NULL) != 0) {
      base_node_free(node);
      return NULL;
    }
  } else if (peek(p)->kind == TOK_LBRACE) {
    if (parse_brace_entries(p, node, NULL) != 0) {
      base_node_free(node);
      return NULL;
    }
  }

  if (peek(p)->kind == TOK_COLON) {
    advance(p);
    if (peek(p)->kind == TOK_NEWLINE) advance(p);
    if (peek(p)->kind == TOK_INDENT) {
      if (parse_children_block(p, node, NULL) != 0) {
        base_node_free(node);
        return NULL;
      }
    }
  } else if (peek(p)->kind == TOK_NEWLINE) {
    advance(p);
  }

  return node;
}

static int parse_meta_block(Parser* p, BaseDoc* doc) {
  advance(p); /* 'meta' */
  if (peek(p)->kind != TOK_COLON) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_COLON",
                  "Expected ':' after 'meta'.");
    return -1;
  }
  advance(p);
  if (peek(p)->kind == TOK_NEWLINE) advance(p);
  if (peek(p)->kind != TOK_INDENT) return 0;
  advance(p);

  while (peek(p)->kind != TOK_DEDENT && peek(p)->kind != TOK_EOF) {
    skip_newlines(p);
    if (peek(p)->kind == TOK_DEDENT || peek(p)->kind == TOK_EOF) break;
    const Token* kt = peek(p);
    if (kt->kind != TOK_IDENT) {
      base_diag_add(p->diags, BASE_DIAG_ERROR, kt->span, "E_META_KEY",
                    "Expected metadata key name.");
      return -1;
    }
    advance(p);
    if (peek(p)->kind != TOK_COLON) {
      base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_COLON",
                    "Expected ':' after metadata key.");
      return -1;
    }
    advance(p);
    BaseValue* val = parse_value(p);
    if (!val) return -1;
    base_doc_add_meta(doc, kt->text, val);
    if (peek(p)->kind == TOK_NEWLINE) advance(p);
  }
  if (peek(p)->kind == TOK_DEDENT) advance(p);
  return 0;
}

static int parse_comp_def(Parser* p, BaseDoc* doc) {
  const Token* kw = advance(p); /* 'comp' */
  const Token* name_tok = peek(p);
  if (name_tok->kind != TOK_IDENT) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, name_tok->span, "E_COMP_NAME",
                  "Expected component name after 'comp'.");
    return -1;
  }
  advance(p);

  BaseCompDef* def = NULL;
  if (doc->dominio) {
    size_t qlen = strlen(doc->dominio) + 2 + strlen(name_tok->text);
    char* qname = (char*)malloc(qlen + 1);
    if (!qname) return -1;
    snprintf(qname, qlen + 1, "%s::%s", doc->dominio, name_tok->text);
    def = base_comp_def_new(qname, kw->span);
    free(qname);
  } else {
    def = base_comp_def_new(name_tok->text, kw->span);
  }
  if (!def) return -1;

  if (peek(p)->kind == TOK_LPAREN) {
    if (parse_paren_kv_list(p, NULL, def) != 0) {
      base_comp_def_free(def);
      return -1;
    }
  }

  if (peek(p)->kind != TOK_COLON) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_COLON",
                  "Expected ':' after component header.");
    base_comp_def_free(def);
    return -1;
  }
  advance(p);
  if (peek(p)->kind == TOK_NEWLINE) advance(p);

  if (parse_children_block(p, NULL, def) != 0) {
    base_comp_def_free(def);
    return -1;
  }

  return base_doc_add_comp_def(doc, def);
}

static int parse_lienzo_block(Parser* p, BaseDoc* doc) {
  advance(p); /* 'lienzo' */
  if (peek(p)->kind != TOK_COLON) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, peek(p)->span, "E_EXPECT_COLON",
                  "Expected ':' after 'lienzo'.");
    return -1;
  }
  advance(p);
  if (peek(p)->kind == TOK_NEWLINE) advance(p);
  if (peek(p)->kind != TOK_INDENT) return 0;
  advance(p);

  while (peek(p)->kind != TOK_DEDENT && peek(p)->kind != TOK_EOF) {
    skip_newlines(p);
    if (peek(p)->kind == TOK_DEDENT || peek(p)->kind == TOK_EOF) break;
    BaseNode* node = parse_node_stmt(p);
    if (!node) return -1;
    base_doc_add_node(doc, node);
  }
  if (peek(p)->kind == TOK_DEDENT) advance(p);
  return 0;
}

static int parse_dominio_decl(Parser* p, BaseDoc* doc) {
  const Token* kw = advance(p); /* 'dominio' */
  if (doc->dominio) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, kw->span, "E_DUP_DOMAIN",
                  "A file may declare only one 'dominio'.");
    return -1;
  }
  const Token* name_tok = peek(p);
  if (name_tok->kind != TOK_IDENT) {
    base_diag_add(p->diags, BASE_DIAG_ERROR, name_tok->span, "E_DOMAIN_NAME",
                  "Expected domain name after 'dominio'.");
    return -1;
  }
  advance(p);
  doc->dominio = dup_range(name_tok->text, strlen(name_tok->text));
  if (!doc->dominio) return -1;
  if (peek(p)->kind == TOK_NEWLINE) advance(p);
  return 0;
}

static int frontend_indent_parse(const char* source, size_t length,
                                 BaseDoc** out_doc, BaseDiagList* diags) {
  if (!source || !out_doc || !diags) return -1;
  *out_doc = NULL;

  TokenList tokens = {0};
  if (lex_indent_source(source, length, &tokens, diags) != 0) {
    token_list_free(&tokens);
    return -1;
  }

  BaseDoc* doc = base_doc_new();
  if (!doc) {
    token_list_free(&tokens);
    return -1;
  }

  Parser parser;
  parser.tokens = &tokens;
  parser.pos = 0;
  parser.diags = diags;

  while (peek(&parser)->kind != TOK_EOF) {
    skip_newlines(&parser);
    if (peek(&parser)->kind == TOK_EOF) break;

    const Token* tok = peek(&parser);
    if (tok->kind == TOK_IDENT && strcmp(tok->text, "dominio") == 0) {
      if (doc->meta_count > 0 || doc->nodos_count > 0) {
        base_diag_add(diags, BASE_DIAG_ERROR, tok->span, "E_DOMAIN_MIX",
                      "'dominio' files cannot contain 'meta:' or 'lienzo:'.");
        goto fail;
      }
      if (parse_dominio_decl(&parser, doc) != 0) goto fail;
    } else if (tok->kind == TOK_IDENT && strcmp(tok->text, "meta") == 0) {
      if (doc->dominio) {
        base_diag_add(diags, BASE_DIAG_ERROR, tok->span, "E_DOMAIN_MIX",
                      "'dominio' files cannot contain 'meta:'.");
        goto fail;
      }
      if (parse_meta_block(&parser, doc) != 0) goto fail;
    } else if (tok->kind == TOK_IDENT && strcmp(tok->text, "comp") == 0) {
      if (parse_comp_def(&parser, doc) != 0) goto fail;
    } else if (tok->kind == TOK_IDENT && strcmp(tok->text, "lienzo") == 0) {
      if (doc->dominio) {
        base_diag_add(diags, BASE_DIAG_ERROR, tok->span, "E_DOMAIN_MIX",
                      "'dominio' files cannot contain 'lienzo:'.");
        goto fail;
      }
      if (parse_lienzo_block(&parser, doc) != 0) goto fail;
    } else {
      base_diag_add(diags, BASE_DIAG_ERROR, tok->span, "E_EXPECT_TOPLEVEL",
                    "Expected top-level 'dominio', 'meta:', 'comp', or "
                    "'lienzo:' section.");
      goto fail;
    }
  }

  token_list_free(&tokens);
  *out_doc = doc;
  return 0;

fail:
  token_list_free(&tokens);
  base_doc_free(doc);
  return -1;
}

static const BaseFrontend INDENT_FRONTEND = {"indent", BASE_AST_VERSION,
                                             frontend_indent_parse};

const BaseFrontend* base_frontend_indent(void) { return &INDENT_FRONTEND; }
