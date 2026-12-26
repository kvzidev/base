# BASE Technical Specification - v0.1

## 1. Purpose and Scope

BASE is a declarative **structure** language for interfaces and documents. It defines node hierarchy, structural properties, reusable components, and inert event hooks, without embedded styling or executable logic. Any host engine may read BASE, validate against `CompBase`, expand components into a self-contained AST, and render it.

## 2. Syntax Frontend (Indentation + Brace Properties)

- Spaces only for indentation; tabs are rejected (`E_INDENT_TAB`).
- Dedentation must match an existing outer block level (`E_INDENT_MISMATCH`).
- Block comments are delimited by `/;` and `;/` (`E_UNTERMINATED_COMMENT` if unclosed).
- Element properties (`props_bloque`) and nested objects (`objeto_valor`) live inside `{ ... }`. Entries are separated by **spaces or newlines only**. Duplicate keys are rejected (`E_DUP_KEY`).
- List values `[ ... ]`, component parameters, and call arguments `( ... )` **require** commas between items (an optional trailing comma is allowed).
- Values may be strings, numbers, booleans (`verum` / `falso` in `.base` files), lists, or nested objects. Strings are plain literals with no interpolation.
- Arbitrary extra properties are allowed on any element unless they violate a built-in property's type check.

### File Kinds
- **Page file:** Optional `meta:`, optional local `comp Name(params):` declarations, and `lienzo:`.
- **Domain file:** Starts with `dominio Name`, followed by `comp Name(params):` declarations (cannot contain `meta:` or `lienzo:`, `E_DOMAIN_MIX`). Domain components are registered and invoked under their qualified name `Domain::Comp(...)`. Duplicate domain names in the same site tree are rejected (`E_DUP_DOMAIN`).

## 3. Shared AST Contract (`0.1`)

Every node has one of two classes:
- `elemento` - built-in or registered tag (`bloque`, `p`, `tramo`, `lista`, `item`, `t1`–`t4`, `botón`, `enlace`, `img`, ...).
- `componente` - user-defined component invocation (`Name(args)` or `Domain::Name(args)`).

Documents serialize as UTF-8 JSON with booleans encoded as standard JSON `true` / `false`. Pre-expanded output (`--ast-expandido`) resolves all local and domain component calls into a single self-contained tree (`modo: "expandido"`), tagging expanded roots with `origen` and `expandido: true`. Cyclic expansion is rejected (`E_COMP_CYCLE`), as is exceeding the maximum expansion depth (`E_COMP_DEPTH`).

```jsonc
{
  "versión": "0.1",
  "modo": "directo | expandido",
  "meta": {},
  "componentes": {},
  "nodos": [
    {
      "clase": "elemento | componente",
      "tipo": "palabra",
      "props": {},
      "eventos": {},
      "hijos": [],
      "origen": "Domain::Comp", // present on expanded nodes
      "expandido": true         // present on expanded nodes
    }
  ]
}

```

## 4. `CompBase` Contract and Built-In Elements

`CompBase` (`include/base_comp_base.h`) is the abstract base contract (not usable directly in `.base` files). All concrete built-in elements live in `include/base_elements.h` / `src/base_elements.c`. Styling concerns (sizes, spacing, colors, typography) are intentionally excluded from `CompBase`.

| Element | AST `clase` | Children | Default Props | Structural Role & Validation |
| --- | --- | --- | --- | --- |
| `bloque` | `elemento` | Yes | `dirección: "vertical"` | Generic container (`dirección` must be string) |
| `p` | `elemento` | Yes | `texto: ""` | Paragraph; flat `texto` string or inline child elements |
| `tramo` | `elemento` | No | `texto: ""` | Inline text run inside `p` (`texto` must be string) |
| `lista` | `elemento` | Yes | `ordenada: falso` | List container (`ordenada` must be bool) |
| `item` | `elemento` | Yes | `texto: ""` | List item (`texto` must be string) |
| `t1`–`t4` | `elemento` | Yes | `texto: ""` | Headings level 1–4 (`texto` must be string) |
| `botón` | `elemento` | Yes | `texto: ""`, `activo: verum` | Focusable trigger (`texto` string, `activo` bool) |
| `enlace` | `elemento` | Yes | `texto: ""`, `destino: ""` | Focusable hyperlink (`texto` and `destino` strings) |
| `img` | `elemento` | No | `alt: ""`, `sino: ""`, `fuentes: []` | Responsive image sources + fallback (`fuentes` list of URL strings or `{ url ancho }` objects) |

Validation enforces:

* Children on leaf elements (`allows_children == 0`) are rejected (`E_NO_CHILDREN`).
* Mismatched types on built-in properties are rejected (`E_PROP_TYPE`).
* Event bindings (`en_*`) must be inert signal ID strings; executable script syntax (`;`, `{`, `}`, `=>`, `function `, `javascript:`) is rejected (`E_SCRIPT_EVENT`).
