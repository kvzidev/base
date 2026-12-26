# BASE (`libbase`)

BASE is a declarative **structure** markup language written in C11. It defines document hierarchy, typed structural properties, modular components (`comp` and `dominio`), and inert event hooks, strictly separated from styling and executable logic.

A page `.base` file contains optional `meta:`, optional `comp` declarations, and `lienzo:`. Reusable library files start with `dominio Name` and export `comp` definitions invoked as `Name::Comp(...)` without imports.

## Build & Test

Requires a C11 compiler (`gcc`/`cc`), `make`, and `python3` (for the E2E suite).

```bash
make all
make test
make e2e
```

Outputs:

* `build/base_viewer` - CLI harness / pre-expander (also scans sibling/nested `dominio` files)
* `build/base_test` - C conformance test suite

## Viewer Usage

```bash
# Pre-expanded, self-contained AST JSON (recommended for browsers/clients)
./build/base_viewer --ast-expandido tests/fixtures/valid_site.base

# Direct AST JSON (without expanding component calls)
./build/base_viewer --ast tests/fixtures/valid_site.base

# Minimal layout dump (debug/preview)
./build/base_viewer tests/fixtures/valid_site.base

# Minimal SVG preview
./build/base_viewer --svg --width 800 tests/fixtures/valid_site.base > preview.svg
```

## Minimal C API Usage

```c
#include "base.h"

BaseDiagList diags;
base_diag_list_init(&diags);

BaseDoc *doc = NULL;
if (base_frontend_indent()->parse(src, len, &doc, &diags) == 0) {
    BaseRegistry reg;
    base_registry_init(&reg);
    base_registry_register_builtins(&reg);
    if (base_registry_register_doc_defs(&reg, doc, &diags) == 0 &&
        base_validate_doc(&reg, doc, &diags) == 0) {
        BaseDoc *expanded = base_doc_expand(doc, &diags);
        if (expanded) {
            char *json = base_ast_to_json(expanded);
            /* Consume `expanded->nodos` directly or send `json` to a client */
            free(json);
            base_doc_free(expanded);
        }
    }
    base_registry_free(&reg);
    base_doc_free(doc);
}
base_diag_list_free(&diags);
```

## Documentation

* [`docs/CONVENTIONS.md`](docs/CONVENTIONS.md) - `.base` authoring rules and formatting conventions
* [`docs/SPEC.md`](https://www.google.com/search?q=docs/SPEC.md) - technical specification, AST contract, and `CompBase` built-ins
* [`docs/INTEGRATION.md`](https://www.google.com/search?q=docs/INTEGRATION.md) - embedding guide (CLI subprocess, C API, custom elements, diagnostic codes)
* [`docs/grammar.kvms`](https://www.google.com/search?q=docs/grammar.kvms) - formal grammar
* [`docs/JSON_SCHEMA.json`](https://www.google.com/search?q=docs/JSON_SCHEMA.json) - AST JSON Schema

## Scope Boundaries

* **Included:** Indentation + `{ ... }` parser with `Segmento` line/column diagnostics, `/; ... ;/` block comments, `verum`/`falso` booleans (JSON `true`/`false`), typed values (strings, numbers, booleans, lists, nested objects), `dominio` modularity, abstract `CompBase` registry with 12 built-in elements (`bloque`, `p`, `tramo`, `lista`, `item`, `t1`–`t4`, `botón`, `enlace`, `img`), leaf/type/duplicate/inert-event validation, cycle-guarded component expansion (`--ast-expandido`), web playground, and unit + E2E tests.
* **Excluded by design:** No embedded scripts or logic runtime, no string interpolation/parameter substitution, no styling DSL or visual defaults in core `CompBase`, and no tables or form inputs in v0.1.
