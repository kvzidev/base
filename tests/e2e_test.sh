#!/bin/sh
set -eu

VIEWER="./build/base_viewer"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

PASS=0
FAIL=0

assert_ok() {
    name="$1"; shift
    if "$@"; then
        PASS=$((PASS + 1))
    else
        echo "FAIL: $name" >&2
        FAIL=$((FAIL + 1))
    fi
}

# 1. Valid multi-file site: root page + nested dominio file
mkdir -p "$TMP/valid/dominios"
cat > "$TMP/valid/dominios/contador.base" << 'EOF'
dominio Contador

comp Contador(inicio: 0):
  bloque:
    p { texto: "Desde dominio" }
    botón { texto: "Sumar" en_click: "incrementar" activo: verum }
EOF

cat > "$TMP/valid/index.base" << 'EOF'
meta:
  título: "E2E"
  versión: "0.1"

lienzo:
  bloque { id: "root" }:
    t1 { texto: "Hola BASE" }
    p:
      tramo { texto: "Ir " }
      enlace { texto: "aquí" destino: "https://example.com" }
    lista { ordenada: verum }:
      item { texto: "Uno" }
    img {
      fuentes: [
        { url: "a.avif" ancho: 1200 },
        { url: "b.webp" ancho: 800 }
      ]
      sino: "fallback.png"
      alt: "Portada"
    }
    Contador::Contador(inicio: 5)
EOF

OUT_JSON="$("$VIEWER" --ast-expandido "$TMP/valid/index.base")"
assert_ok "valid --ast-expandido JSON & domain expansion" python3 - << PY
import json, sys
ast = json.loads("""$OUT_JSON""")
assert ast["modo"] == "expandido", ast["modo"]
children = ast["nodos"][0]["hijos"]
# Expanded Contador::Contador should be the last child of root bloque
expanded = children[-1]
assert expanded.get("origen") == "Contador::Contador", expanded
assert expanded.get("expandido") is True, expanded
# Button default/bool must serialize as JSON true
boton = expanded["hijos"][1]
assert boton["props"]["activo"] is True, boton["props"]
# img keeps full fuentes list and sino
img = children[3]
assert len(img["props"]["fuentes"]) == 2
assert img["props"]["sino"] == "fallback.png"
PY

# 2. Duplicate dominio across sibling files must fail with E_DUP_DOMAIN
mkdir -p "$TMP/dup/sub"
cat > "$TMP/dup/a.base" << 'EOF'
dominio Dup
comp Uno():
  p { texto: "a" }
EOF
cat > "$TMP/dup/sub/b.base" << 'EOF'
dominio Dup
comp Dos():
  p { texto: "b" }
EOF
cat > "$TMP/dup/index.base" << 'EOF'
lienzo:
  Dup::Uno()
EOF

DUP_ERR="$("$VIEWER" --ast-expandido "$TMP/dup/index.base" 2>&1 || true)"
assert_ok "duplicate domain rejected with E_DUP_DOMAIN" sh -c 'printf "%s" "$1" | grep -q "E_DUP_DOMAIN"' _ "$DUP_ERR"

# 3. Cross-file cycle A::X -> B::Y -> A::X must fail with E_COMP_CYCLE
mkdir -p "$TMP/cycle"
cat > "$TMP/cycle/a.base" << 'EOF'
dominio A
comp X():
  B::Y()
EOF
cat > "$TMP/cycle/b.base" << 'EOF'
dominio B
comp Y():
  A::X()
EOF
cat > "$TMP/cycle/index.base" << 'EOF'
lienzo:
  A::X()
EOF

CYC_ERR="$("$VIEWER" --ast-expandido "$TMP/cycle/index.base" 2>&1 || true)"
assert_ok "cross-file cycle rejected with E_COMP_CYCLE" sh -c 'printf "%s" "$1" | grep -q "E_COMP_CYCLE"' _ "$CYC_ERR"

echo "BASE E2E suite: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]