# Embedding & Integration Guide (v0.1)

BASE is designed to be embedded into a host engine, browser, or build pipeline. It produces a validated, optionally pre-expanded AST with no runtime dependencies beyond standard C11 (and POSIX `dirent.h`/`sys/stat.h` only in the `base_viewer` CLI for folder scanning).

## 1. Option A - Subprocess / CLI (Any Language)

Build the binary with `make all`, then invoke `base_viewer` on a root page file:

```sh
./build/base_viewer --ast-expandido path/to/index.base
```

| Flag | Output |
| --- | --- |
| `--ast-expandido` | Self-contained UTF-8 JSON AST with all local and `dominio` components expanded (`modo: "expandido"`). **Recommended for clients/browsers.** |
| `--ast` | Direct JSON AST without expanding component calls (`modo: "directo"`). |
| `--layout` | Minimal text layout dump (debug/preview). |
| `--svg` | Minimal SVG preview. |

### Exit Codes & Diagnostics

* `0` - Success (`stdout` holds the JSON/output).
* `1` - Parse, validation, domain, or expansion error (`stderr` holds one line per diagnostic: `[CODE] line:col: message`).
* `2` - Invalid CLI usage.

## 2. Option B - Embedding the C Library Directly

Compile these core files into your host binary with `-std=c11 -Iinclude` (zero POSIX directory dependencies):

* `src/base_span.c`
* `src/base_ast.c`
* `src/base_comp_base.c`
* `src/base_elements.c`
* `src/base_registry.c`
* `src/base_layout.c` *(optional if you only consume the AST)*
* `src/base_frontend_indent.c`

### Minimal Pipeline

```c
#include "base.h"
#include <stdio.h>
#include <stdlib.h>

int run_base(const char *src, size_t len) {
    BaseDiagList diags;
    base_diag_list_init(&diags);

    /* 1. Parse source into AST */
    BaseDoc *doc = NULL;
    if (base_frontend_indent()->parse(src, len, &doc, &diags) != 0) {
        goto fail;
    }

    /* 2. Optional: merge `comp_defs` from any `dominio` files you loaded */

    /* 3. Register built-ins + declared components, then validate */
    BaseRegistry reg;
    base_registry_init(&reg);
    base_registry_register_builtins(&reg);
    if (base_registry_register_doc_defs(&reg, doc, &diags) != 0 ||
        base_validate_doc(&reg, doc, &diags) != 0) {
        base_registry_free(&reg);
        goto fail;
    }

    /* 4. Expand all component calls (catches cycles and max depth) */
    BaseDoc *expanded = base_doc_expand(doc, &diags);
    if (!expanded) {
        base_registry_free(&reg);
        goto fail;
    }

    /* 5. Walk `expanded->nodos` directly OR serialize to JSON */
    char *json = base_ast_to_json(expanded);
    if (json) {
        fputs(json, stdout);
        free(json);
    }

    base_doc_free(expanded);
    base_registry_free(&reg);
    base_doc_free(doc);
    base_diag_list_free(&diags);
    return 0;

fail:
    for (size_t i = 0; i < diags.count; i++) {
        fprintf(stderr, "[%s] %zu:%zu: %s\n",
                diags.items[i].code,
                diags.items[i].span.start_line,
                diags.items[i].span.start_col,
                diags.items[i].message);
    }
    base_doc_free(doc);
    base_diag_list_free(&diags);
    return 1;
}
```

## 3. Multi-File `dominio` Resolution

The core library never touches the filesystem, your host controls how files are fetched or loaded:

1. Parse each `dominio` `.base` file with `base_frontend_indent()->parse(...)`.
2. Check that `sub->dominio` is non-NULL and reject duplicate domain names (`E_DUP_DOMAIN`).
3. Transfer `sub->comp_defs[i]` (already qualified as `"Dominio::Comp"`) into the root page's `doc` via `base_doc_add_comp_def(root_doc, sub->comp_defs[i])`, then set `sub->comp_defs_count = 0` before calling `base_doc_free(sub)`.
4. Run `base_registry_register_doc_defs`, `base_validate_doc`, and `base_doc_expand` as usual.

For browser or remote clients, pre-expand on the server/build step and send only the `--ast-expandido` JSON so the client never needs access to your source directory layout.

## 4. Extending with Custom `CompBase` Elements

Hosts can register custom elements alongside the built-ins by embedding `CompBase` as the first struct member, initializing it with `comp_base_init(...)`, and passing it to `base_registry_register(&reg, &elem.base)`. Implement `CompBaseOps.validate` for any custom structural/type checks and `CompBaseOps.destroy` if heap-allocated.

## 5. Diagnostic Codes

| Code | Meaning |
| --- | --- |
| `E_LEX_CHAR` | Unexpected character outside strings/comments |
| `E_INDENT_TAB` | Tab character used for indentation |
| `E_INDENT_MISMATCH` | Dedentation does not match any outer block |
| `E_INDENT_DEPTH` | Maximum indentation depth exceeded |
| `E_UNTERMINATED_COMMENT` | Block comment `/;` missing closing `;/` |
| `E_UNTERMINATED_STR` | String literal missing closing `"` |
| `E_EXPECT_KEY` / `E_EXPECT_COLON` / `E_EXPECT_VALUE` / `E_EXPECT_COMMA` | Syntax error in `{ ... }`, `[ ... ]`, or `( ... )` |
| `E_DUP_KEY` | Duplicate property, event, or object key in `{ ... }` |
| `E_DUP_DOMAIN` | Duplicate `dominio` declaration across files or within one file |
| `E_DOMAIN_MIX` | `dominio` file contains `meta:` or `lienzo:` |
| `E_DUP_COMP` | Duplicate `comp` definition |
| `E_UNKNOWN_COMP` | Element or component not registered in `BaseRegistry` |
| `E_NO_CHILDREN` | Child nodes provided on a leaf element (`allows_children == 0`) |
| `E_PROP_TYPE` | Built-in property value has the wrong type |
| `E_SCRIPT_EVENT` | Event binding (`en_*`) contains executable script syntax |
| `E_COMP_CYCLE` | Cyclic component expansion (`A → B → A`) |
| `E_COMP_DEPTH` | Maximum component expansion depth exceeded |
