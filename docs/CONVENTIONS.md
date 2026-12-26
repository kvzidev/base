# `.base` File Conventions (v0.1)

- **Encoding:** UTF-8 (LF line endings).
- **Extension:** `.base`.
- **Indentation:** Use **2 spaces** per nesting level. Never use tabs (`E_INDENT_TAB`).
- **File Kinds:**
  - **Page file:** Optional `meta:`, optional `comp Name(params):` declarations, and `lienzo:`.
  - **Domain file:** Starts with `dominio Name`, followed by `comp Name(params):` declarations (no `meta:` or `lienzo:`). Domain components are invoked as `Domain::Comp(...)`. Duplicate `dominio` names within the same site tree are rejected (`E_DUP_DOMAIN`).
- **Properties and Objects:** Place element properties and nested objects inside `{ ... }`. Separate entries with **spaces or newlines only**. Duplicate keys are rejected (`E_DUP_KEY`).
- **Lists and Parameters/Arguments:** Use `[ ... ]` for lists and `( ... )` for `comp` parameters and call arguments. **Commas are required** between items (an optional trailing comma is allowed).
- **Booleans:** Use `verum` and `falso` in `.base` files (serialized as JSON `true` / `false` in AST output).
- **Comments:** Only block comments are supported, delimited by `/;` and `;/`.
- **Strings:** Always double-quote text literals. BASE has no string interpolation, values like `"{inicio}"` are plain literal strings.
- **Events:** Prefix declarative signal bindings with `en_` (e.g., `en_click: "incrementar"`). Use concise, inert signal IDs, never code snippets.
