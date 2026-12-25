#!/usr/bin/env bash
# Regenera src/input/grammar/generated/{parser.cpp,parser.hh,lexer.cpp}
# from the grammar (src/input/grammar/{parser.yy,lexer.ll}).
# Only needed if you modify the grammar.
# Requires: flex and bison  (sudo apt-get install -y flex bison)
set -euo pipefail
cd "$(dirname "$0")/.."

GRAMMAR=src/input/grammar
GEN="$GRAMMAR/generated"

bison -o "$GEN/parser.cpp" --defines="$GEN/parser.hh" "$GRAMMAR/parser.yy"
flex  -o "$GEN/lexer.cpp" "$GRAMMAR/lexer.ll"
rm -f "$GEN/parser.output"

# grammar fingerprint: the build compares it to detect a stale generated/
python3 - <<'PY'
import hashlib
h = lambda p: hashlib.sha256(open(p, 'rb').read()).hexdigest()
g = 'src/input/grammar'
open(g + '/generated/grammar.sha256', 'w').write(
    '%s %s\n' % (h(g + '/parser.yy'), h(g + '/lexer.ll')))
PY

echo "$GEN actualizado."
