#!/usr/bin/env bash
# Regenera src/input/grammar/generated/{parser.cpp,parser.hh,lexer.cpp}
# a partir de la gramatica (src/input/grammar/{parser.yy,lexer.ll}).
# Solo hace falta ejecutarlo si modificas la gramatica.
# Requiere: flex y bison  (sudo apt-get install -y flex bison)
set -euo pipefail
cd "$(dirname "$0")/.."

GRAMMAR=src/input/grammar
GEN="$GRAMMAR/generated"

bison -o "$GEN/parser.cpp" --defines="$GEN/parser.hh" "$GRAMMAR/parser.yy"
flex  -o "$GEN/lexer.cpp" "$GRAMMAR/lexer.ll"
rm -f "$GEN/parser.output"

# huella de la gramatica: el build la compara para detectar generated/ obsoleto
python3 - <<'PY'
import hashlib
h = lambda p: hashlib.sha256(open(p, 'rb').read()).hexdigest()
g = 'src/input/grammar'
open(g + '/generated/grammar.sha256', 'w').write(
    '%s %s\n' % (h(g + '/parser.yy'), h(g + '/lexer.ll')))
PY

echo "$GEN actualizado."
