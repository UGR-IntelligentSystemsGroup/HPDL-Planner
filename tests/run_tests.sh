#!/usr/bin/env bash
# ---------------------------------------------------------------------------
# Bateria de tests de HPDL-Planner.
#
#   tests/run_tests.sh <ruta_al_binario> [nombre_test|all]
#
# Sale con 0 si todo pasa, 1 si algo falla y 77 si el test no se puede
# ejecutar en este entorno (CTest lo interpreta como SKIP).
#
# Pensada para Linux/WSL (el planificador es POSIX).
# ---------------------------------------------------------------------------
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${1:-$ROOT/build/planner}"
ONLY="${2:-all}"
FIX="$ROOT/tests/fixtures"
FIX_HPDL="$FIX/hpdl"
FIX_HDDL="$FIX/hddl"
EXP="$ROOT/tests/expected"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# timeout es de POSIX; en Windows/git-bash puede no existir
if command -v timeout >/dev/null 2>&1; then TMO="timeout 60"; else TMO=""; fi

PASS=0; FAIL=0; SKIP=0
ok()   { echo "  PASS  $1"; PASS=$((PASS+1)); }
no()   { echo "  FAIL  $1"; echo "        $2"; FAIL=$((FAIL+1)); }
skip() { echo "  SKIP  $1  ($2)"; SKIP=$((SKIP+1)); }
eq()   { local a b
        a="$(printf '%s' "$2" | tr -d '\r')"; b="$(printf '%s' "$3" | tr -d '\r')"
        if [ "$a" = "$b" ]; then ok "$1"; else no "$1" "esperado:
$b
        obtenido:
$a"; fi; }
has()  { case "$2" in *"$3"*) ok "$1";; *) no "$1" "no aparece <<$3>> en:
$(printf '%s' "$2" | head -5)";; esac; }
lack() { case "$2" in *"$3"*) no "$1" "no deberia aparecer <<$3>> en:
$(printf '%s' "$2" | head -5)";; *) ok "$1";; esac }

# El planificador puede morir por señal con entradas invalidas (ver
# tests/README.md). Se ejecuta en un grupo cuyo stderr se descarta, de modo que
# el aviso "Segmentation fault" del shell no ensucie la salida de la bateria,
# pero SI se conserva la salida del propio planificador.
# Se normalizan los finales de linea: segun como se configure el checkout en
# Windows los ficheros golden pueden llegar con CRLF.
run()  { { $TMO "$BIN" "$@" 2>&1; } 2>/dev/null | tr -d '\r'; }  # stdout+stderr
plan() { run "$@" | grep -E '^:action ' || true; }      # solo las acciones

# --------------------------------------------------------------------------
# 1-3  arranque y linea de ordenes
# --------------------------------------------------------------------------
t_binario_existe() {
    if [ -x "$BIN" ]; then ok "el binario existe y es ejecutable ($BIN)"
    else no "el binario existe" "no encontrado o sin permiso: $BIN"; fi
}
t_ayuda() {
    local out; out="$(run --help)"
    has "help: imprime la sintaxis" "$out" "Syntax:"
    has "help: lista las opciones" "$out" "--problem_file"
}
t_sin_argumentos() {
    local out; out="$(run)"
    has "sin argumentos: error de dominio" "$out" "Undefined domain file"
}

# --------------------------------------------------------------------------
# 4-5  el parser acepta los dominios validos
# --------------------------------------------------------------------------
t_parse_blocks() {
    local out; out="$(run -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl")"
    lack "blocks: parsea sin errores" "$out" "error:"
}
t_parse_move() {
    local out; out="$(run -d "$FIX_HPDL/move.hpdl" -p "$FIX_HPDL/move-problem.hpdl")"
    lack "move: parsea sin errores" "$out" "error:"
}

# --------------------------------------------------------------------------
# 6-8  planificacion: el plan coincide con el esperado (regresion)
# --------------------------------------------------------------------------
t_plan_blocks() {
    local got; got="$(plan -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl")"
    eq "blocks: plan esperado" "$got" "$(cat "$EXP/blocks.plan")"
}
t_plan_move() {
    local got; got="$(plan -d "$FIX_HPDL/move.hpdl" -p "$FIX_HPDL/move-problem.hpdl")"
    eq "move: plan esperado" "$got" "$(cat "$EXP/move.plan")"
}
t_plan_hddl() {
    local got; got="$(plan -d "$FIX_HDDL/blocks-hddl.hddl" -p "$FIX_HDDL/blocks-hddl-problem.hddl")"
    eq "hddl: plan esperado (dominio y problema en HDDL)" "$got" "$(cat "$EXP/blocks-hddl.plan")"
}
t_plan_hddl_const() {
    local got; got="$(plan -d "$FIX_HDDL/const-hddl.hddl" -p "$FIX_HDDL/const-hddl-problem.hddl")"
    eq "hddl: constante del dominio ligada por guardas de tipo" \
       "$got" "$(cat "$EXP/const-hddl.plan")"
}
t_plan_goal_hddl() {
    local got; got="$(plan -d "$FIX_HDDL/blocks-goal.hddl" -p "$FIX_HDDL/blocks-goal-problem.hddl")"
    eq "hddl: :goal compilado a red de tareas (sin :htn)" \
       "$got" "$(cat "$EXP/blocks-goal.plan")"
}
t_plan_iteracion() {
    # Recursion legitima: la tarea se repite con los mismos argumentos pero el
    # estado avanza entre iteraciones (a1, a2, fin). La poda de ciclos no debe
    # confundirla con un ciclo infinito.
    local got; got="$(plan -d "$FIX_HPDL/iteracion.hpdl" -p "$FIX_HPDL/iteracion-problem.hpdl")"
    eq "iteracion: recursion con progreso da su plan" \
       "$got" "$(cat "$EXP/iteracion.plan")"
}
t_ciclo_sin_avance() {
    # Recursion que no cambia el estado: se poda y no hay plan (sin colgarse).
    local out; out="$(run -d "$FIX_HPDL/ciclo.hpdl" -p "$FIX_HPDL/ciclo-problem.hpdl")"
    lack "ciclo: un bucle que no avanza no da plan" "$out" ":action "
}
t_parse_hddl() {
    local out; out="$(run -d "$FIX_HDDL/blocks-hddl.hddl" -p "$FIX_HDDL/blocks-hddl-problem.hddl")"
    lack "hddl: parsea sin errores" "$out" "error:"
    lack "hddl: no se confunde con HPDL roto" "$out" "HDDL to HPDL"
}
t_plan_bloques() {
    local out; out="$(run -d "$ROOT/examples/bloques.hpdl" -p "$ROOT/examples/bloques-problem.hpdl")"
    if case "$out" in *"without Python support"*) true;; *) false;; esac; then
        skip "bloques: plan esperado (necesita Python embebido)" "compilado sin python3-dev"
        return
    fi
    eq "bloques: plan esperado" "$(printf '%s\n' "$out" | grep -E '^:action ')" "$(cat "$EXP/bloques.plan")"
}

# --------------------------------------------------------------------------
# 9  determinismo con semilla fija
# --------------------------------------------------------------------------
t_determinismo() {
    local a b out
    out="$(run -s 7 -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl")"
    # -s tiene que ser una opcion corta valida (op_cortas en main.cpp): si getopt
    # la rechaza el plan sale vacio y "" == "" pasaria el test sin planificar.
    lack "determinismo: -s <n> no se rechaza como opcion invalida" "$out" "invalid option"
    a="$(printf '%s\n' "$out" | grep -E '^:action ' || true)"
    b="$(plan -s 7 -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl")"
    if [ -n "$a" ]; then
        ok "determinismo: misma semilla produce un plan (no vacio)"
    else
        no "determinismo: misma semilla produce un plan (no vacio)" "el plan esta vacio"
    fi
    eq "misma semilla -> mismo plan" "$a" "$b"
}

# --------------------------------------------------------------------------
# 10-12  entradas invalidas: se rechazan y no se produce plan
# --------------------------------------------------------------------------
t_rechaza_goal_plano() {
    local out; out="$(run -d "$ROOT/examples/blocks.hpdl" -p "$FIX_HPDL/flat-goal-problem.hpdl")"
    has  "goal plano: se explica por que no se puede compilar" "$out" "no se puede compilar el :goal"
    lack "goal plano: no se genera plan" "$out" ":action "
}
t_rechaza_sintaxis() {
    local out; out="$(run -d "$FIX_HPDL/broken.hpdl" -p "$ROOT/examples/blocks-problem.hpdl")"
    has  "sintaxis: error detectado" "$out" "syntax error"
    has  "sintaxis: se contabiliza el error" "$out" "1 errors"
    lack "sintaxis: no se genera plan" "$out" ":action "
}
t_rechaza_dominio_incorrecto() {
    local out; out="$(run -d "$ROOT/examples/blocks.hpdl" -p "$FIX_HPDL/mismatch-problem.hpdl")"
    has  "dominio incorrecto: se avisa" "$out" "The problem requires the domain"
    lack "dominio incorrecto: no se genera plan" "$out" ":action "
}

# --------------------------------------------------------------------------
# 13-15  formatos de salida
# --------------------------------------------------------------------------
t_salida_texto() {
    run -o "$TMP/plan.txt" -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl" >/dev/null
    if [ ! -f "$TMP/plan.txt" ]; then no "salida -o: se crea el fichero" "no existe $TMP/plan.txt"; return; fi
    local got; got="$(grep -E '^:action ' "$TMP/plan.txt" || true)"
    eq "salida -o: mismo plan que por pantalla" "$got" "$(cat "$EXP/blocks.plan")"
}
t_salida_json() {
    run -j "$TMP/plan.json" -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl" >/dev/null
    if [ ! -f "$TMP/plan.json" ]; then no "salida -j: se crea el fichero" "no existe $TMP/plan.json"; return; fi
    local out; out="$(cat "$TMP/plan.json")"
    has "salida -j: lista las acciones del plan" "$out" '"name": "pick-up"'
    has "salida -j: parametros de la accion" "$out" '"parameters": ["a", "b"]'
    has "salida -j: estadisticas primitives" "$out" '"primitives": 2'
    if command -v python3 >/dev/null 2>&1; then
        python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); assert [a["name"] for a in d["plan"]]==["pick-up","stack"]; assert d["statistics"]["primitives"]==2' "$TMP/plan.json" \
            && ok "salida -j: json valido" || no "salida -j: json valido" "no parsea o acciones inesperadas"
    fi
}
t_salida_xml() {
    local rc=0
    { $TMO "$BIN" --seed 1 -x "$TMP/plan.xml" -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl" >/dev/null 2>&1; } 2>/dev/null || rc=$?
    if [ ! -f "$TMP/plan.xml" ]; then no "salida -x: se crea el fichero" "no existe $TMP/plan.xml"; return; fi
    local out; out="$(cat "$TMP/plan.xml")"
    has "salida -x: es XML" "$out" "<plan "
    has "salida -x: refleja las 2 acciones del plan" "$out" 'primitives="2"'
    # El fichero tiene que estar completo: antes se truncaba tras <plan ...> y
    # el proceso moria con SIGSEGV (rc=139) al serializar un stp nulo.
    has "salida -x: cierra el documento </plan>" "$out" "</plan>"
    has "salida -x: incluye la accion pick-up" "$out" '<primitive name="pick-up"'
    has "salida -x: incluye la accion stack" "$out" '<primitive name="stack"'
    eq "salida -x: el planificador termina sin senal (rc=0)" "$rc" "0"
}
# -x en un dominio temporal: el documento incluye la red temporal <tcnm>, las
# acciones y el cierre. La hora de inicio es la actual, asi que se comprueba la
# estructura y no el fichero entero.
t_salida_xml_temporal() {
    local rc=0
    { $TMO "$BIN" --seed 1 -x "$TMP/temporal.xml" -d "$FIX_HPDL/temporal.hpdl" -p "$FIX_HPDL/temporal-problem.hpdl" >/dev/null 2>&1; } 2>/dev/null || rc=$?
    if [ ! -f "$TMP/temporal.xml" ]; then no "salida -x temporal: se crea el fichero" "no existe $TMP/temporal.xml"; return; fi
    local out; out="$(cat "$TMP/temporal.xml")"
    has "salida -x temporal: es XML" "$out" "<plan "
    has "salida -x temporal: incluye la red temporal tcnm" "$out" "<tcnm "
    has "salida -x temporal: incluye la accion move" "$out" '<primitive name="move"'
    has "salida -x temporal: incluye la accion scan" "$out" '<primitive name="scan"'
    has "salida -x temporal: cierra el documento </plan>" "$out" "</plan>"
    eq "salida -x temporal: el planificador termina sin senal (rc=0)" "$rc" "0"
}
t_arbol() {
    local out; out="$(run -t -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl")"
    has "arbol -t: cabecera Root" "$out" "Root:"
    has "arbol -t: separador para format_output.py" "$out" "###"
}
# -t tambien imprime el arbol de descomposicion con dominios HDDL (el arbol va
# por stderr: hay que unir los dos flujos, como hace run).
t_arbol_hddl() {
    local out; out="$(run -t -d "$FIX_HDDL/blocks-hddl.hddl" -p "$FIX_HDDL/blocks-hddl-problem.hddl")"
    has "arbol -t HDDL: cabecera Root" "$out" "Root:"
    has "arbol -t HDDL: separador para format_output.py" "$out" "###"
    has "arbol -t HDDL: lista de tareas" "$out" "Lista de tareas:"
}

# --------------------------------------------------------------------------
# 16  tools/format_output.py
# --------------------------------------------------------------------------
t_format_output() {
    if ! command -v python3 >/dev/null 2>&1; then
        skip "format_output.py" "no hay python3"; return
    fi
    run -t -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl" > "$TMP/tree.txt"
    local got; got="$(python3 "$ROOT/tools/format_output.py" "$TMP/tree.txt" 2>&1 || true)"
    eq "format_output.py: arbol en formato pandaPIparser" "$got" "$(cat "$EXP/format_output.blocks")"
}
# Subtareas repetidas: cada ocurrencia recibe su id (antes se comia el 2)
t_format_output_repeat() {
    if ! command -v python3 >/dev/null 2>&1; then
        skip "format_output.py repeat" "no hay python3"; return
    fi
    run -t -d "$FIX_HPDL/repeat.hpdl" -p "$FIX_HPDL/repeat-problem.hpdl" > "$TMP/repeat.tree"
    local got; got="$(python3 "$ROOT/tools/format_output.py" "$TMP/repeat.tree" 2>/dev/null || true)"
    eq "format_output.py: subtareas repetidas conservan sus ids" "$got" "$(cat "$EXP/format_output.repeat")"
    has "format_output.py: m-main lista 1 2 3" "$got" "m-main 1 2 3"
}
# Orden de expansion: los ids de las hojas siguen la traza, no el nombre
t_format_output_order() {
    if ! command -v python3 >/dev/null 2>&1; then
        skip "format_output.py order" "no hay python3"; return
    fi
    run -t -d "$FIX_HPDL/order.hpdl" -p "$FIX_HPDL/order-problem.hpdl" > "$TMP/order.tree"
    local got; got="$(python3 "$ROOT/tools/format_output.py" "$TMP/order.tree" 2>/dev/null || true)"
    eq "format_output.py: ids en orden de expansion" "$got" "$(cat "$EXP/format_output.order")"
    has "format_output.py: sub -> m-sub 5" "$got" "2 sub a -> m-sub 5"
}

panda_parser() {
    if command -v pandaPIparser >/dev/null 2>&1; then command -v pandaPIparser; return; fi
    if [ -x "$HOME/tools/pandaPIparser/pandaPIparser" ]; then
        echo "$HOME/tools/pandaPIparser/pandaPIparser"; return
    fi
}
# pandaPIparser valida los planes formateados de los dos dominios de repro
t_panda_valida() {
    if ! command -v python3 >/dev/null 2>&1; then
        skip "pandaPIparser valida los planes" "no hay python3"; return
    fi
    local P; P="$(panda_parser)"
    if [ -z "$P" ]; then
        skip "pandaPIparser valida los planes" "pandaPIparser no encontrado"; return
    fi
    local d res
    for d in repeat order; do
        run -t -d "$FIX_HPDL/$d.hpdl" -p "$FIX_HPDL/$d-problem.hpdl" > "$TMP/$d.tree"
        python3 "$ROOT/tools/format_output.py" "$TMP/$d.tree" > "$TMP/$d.plan" 2>/dev/null || true
        res="$({ "$P" -v "$FIX_HDDL/$d.hddl" "$FIX_HDDL/$d-problem.hddl" "$TMP/$d.plan" 2>&1 || true; } | tr -d '\r' | sed -e 's/\x1b\[[0-9;]*m//g' | tail -1)"
        has "$d: pandaPIparser valida el plan formateado" "$res" "Plan verification result: true"
    done
    # Control negativo: el plan con el id comido se rechaza
    sed 's/m-main 1 2 3/m-main 1 3/' "$TMP/repeat.plan" > "$TMP/repeat-bad.plan"
    res="$({ "$P" -v "$FIX_HDDL/repeat.hddl" "$FIX_HDDL/repeat-problem.hddl" "$TMP/repeat-bad.plan" 2>&1 || true; } | tr -d '\r' | sed -e 's/\x1b\[[0-9;]*m//g' | tail -1)"
    has "control negativo: plan con id comido rechazado" "$res" "Plan verification result: false"
}

# --------------------------------------------------------------------------
# Estrategia de busqueda (puerto SearchStrategy, core/planner/search/)
# --------------------------------------------------------------------------
# La DFS explicita (--search dfs) es el mismo algoritmo que el defecto: el
# plan que produce es byte a byte el mismo que el de una ejecucion sin la
# bandera.
t_search_dfs_por_defecto() {
    run --seed 1 -o "$TMP/def.txt" -d "$ROOT/examples/blocks.hpdl" \
        -p "$ROOT/examples/blocks-problem.hpdl" >/dev/null
    run --seed 1 -o "$TMP/dfs.txt" --search dfs -d "$ROOT/examples/blocks.hpdl" \
        -p "$ROOT/examples/blocks-problem.hpdl" >/dev/null
    if [ ! -f "$TMP/def.txt" ] || [ ! -f "$TMP/dfs.txt" ]; then
        no "search: --search dfs da el mismo plan que el defecto" \
           "no se genero alguno de los planes"; return
    fi
    if cmp -s "$TMP/def.txt" "$TMP/dfs.txt"; then
        ok "search: --search dfs da el mismo plan que el defecto"
    else
        no "search: --search dfs da el mismo plan que el defecto" \
           "los planes difieren"
    fi
}
# Un nombre desconocido se rechaza con la lista de estrategias y no se planifica.
t_search_desconocida() {
    local out
    out="$({ "$BIN" --search whatever -d "$ROOT/examples/blocks.hpdl" \
        -p "$ROOT/examples/blocks-problem.hpdl" -o "$TMP/nope.txt" 2>&1; } | tr -d '\r')"
    has  "search: nombre desconocido se rechaza" "$out" "unknown search strategy 'whatever'"
    has  "search: se listan las estrategias disponibles" "$out" "dfs"
    lack "search: nombre desconocido no genera plan" "$out" ":action "
    if [ -f "$TMP/nope.txt" ] && [ -s "$TMP/nope.txt" ]; then
        no "search: nombre desconocido no escribe fichero de plan" \
           "$TMP/nope.txt tiene contenido"
    else
        ok "search: nombre desconocido no escribe fichero de plan"
    fi
    out="$({ "$BIN" --search list 2>&1; } | tr -d '\r')"
    has "search: --search list lista las estrategias" "$out" "Available search strategies: dfs"
}

# --------------------------------------------------------------------------
# 17-21  invariantes estructurales (protegen el refactor y la limpieza)
# --------------------------------------------------------------------------
t_includes_resueltos() {
    local bad=""
    while IFS= read -r inc; do
        [ -f "$ROOT/src/$inc" ] || bad="$bad $inc"
    done < <(grep -rhoE '#include "[a-z][^"]+\.hh"' "$ROOT/src" 2>/dev/null \
             | grep -v '^#include "parser.hh"' | sed 's/#include "//; s/"$//' | sort -u)
    if [ -z "$bad" ]; then ok "todos los #include \"core|input|output|bindings/...\" resuelven bajo src/"
    else no "todos los #include por rol resuelven bajo src/" "huerfanos:$bad"; fi
}
t_gramatica_sincronizada() {
    local stamp hp hl
    local g="$ROOT/src/input/grammar"
    stamp="$(cat "$g/generated/grammar.sha256" 2>/dev/null | tr -d '\r\n ')"
    hp="$(sha256sum "$g/parser.yy" | cut -d' ' -f1)"
    hl="$(sha256sum "$g/lexer.ll"  | cut -d' ' -f1)"
    eq "generated/ corresponde a la gramatica" "$stamp" "$hp$hl"
}
t_sin_python2() {
    local hits
    hits="$(grep -rlE 'python2\.7|PyString_|PyInt_|Py_InitModule|PyObject_HEAD_INIT' \
            "$ROOT/src" 2>/dev/null | sed "s|$ROOT/||" | tr '\n' ' ')"
    eq "sin restos de la API de Python 2" "$hits" ""
}
t_layout() {
    local missing="" d
    # el nucleo (hexagono): todo lo que el motor necesita, sin I/O
    for d in common lang lang/goals lang/effects htn domain planner planner/search constraints unify undo \
             engine debug legacy/constraints legacy/planner; do
        [ -d "$ROOT/src/core/$d" ] || missing="$missing src/core/$d"
    done
    # puertos y adaptadores: entrada (frontend HPDL/HDDL), salida (PlanWriter) y bindings
    for d in input input/grammar input/grammar/generated input/hpdl input/hddl output bindings/python; do
        [ -d "$ROOT/src/$d" ] || missing="$missing src/$d"
    done
    for f in main.cpp input/papi.hh input/papi.cpp input/modelloader.hh input/modelloader.cpp \
             input/grammar/parser.yy input/grammar/lexer.ll \
             output/planwriter.hh output/planwriter.cpp output/planwriters.hh \
             output/xmlwriter.hh output/xmlwriter.cpp \
             core/lang/textTag.hh core/lang/textTag.cpp \
             core/planner/search/searchstrategy.hh core/planner/search/searchstrategy.cpp \
             core/planner/search/dfssearch.hh core/planner/search/dfssearch.cpp \
             core/planner/search/frontier.hh core/planner/search/frontier.cpp \
             core/planner/search/heuristic.hh core/planner/search/heuristic.cpp \
             core/planner/search/searchconfig.hh core/planner/search/planaccess.hh \
             core/planner/search/planaccess.cpp; do
        [ -f "$ROOT/src/$f" ] || missing="$missing src/$f"
    done
    if [ -z "$missing" ]; then ok "el arbol se divide en core/, input/, output/ y bindings/python/"
    else no "el arbol se divide en core/, input/, output/ y bindings/python/" "faltan:$missing"; fi
}
t_sin_flex_bison_en_cmake() {
    if grep -qE 'find_package\(\s*(FLEX|BISON)' "$ROOT/CMakeLists.txt"; then
        no "el build no exige flex ni bison" "CMakeLists.txt los busca"
    else ok "el build no exige flex ni bison (usa grammar/generated/)"; fi
}
t_sin_bridge() {
    local hits
    if [ -e "$ROOT/src/core/engine/bridge.hh" ]; then
        no "sin puente de sesion activa" "src/core/engine/bridge.hh existe"; return
    fi
    hits="$(grep -rnE 'bridge\.hh|\berrflow\b|\bidCounter\b|\bparser_api\b|\bcurrent_plan\b' \
            "$ROOT/src" 2>/dev/null | sed "s|$ROOT/||" | tr '\n' ' ')"
    eq "sin restos del puente (bridge.hh, errflow, idCounter, parser_api, current_plan)" "$hits" ""
}

# Los arboles anteriores (include/, yacc/, generated/ en la raiz y el arbol
# intermedio src/hpdl/) no deben quedar: una copia rezagada enganaria a quien
# lea el repo.
t_sin_arbol_viejo() {
    local sobra=""
    [ -e "$ROOT/include" ]   && sobra="$sobra include/"
    [ -e "$ROOT/yacc" ]      && sobra="$sobra yacc/"
    [ -e "$ROOT/generated" ] && sobra="$sobra generated/"
    [ -e "$ROOT/src/planner.cpp" ] && sobra="$sobra src/planner.cpp"
    [ -e "$ROOT/src/hpdl" ]  && sobra="$sobra src/hpdl/"
    if [ -z "$sobra" ]; then ok "sin restos de los arboles viejos (include/, yacc/, generated/, src/planner.cpp, src/hpdl/)"
    else no "sin restos de los arboles viejos (include/, yacc/, generated/, src/planner.cpp, src/hpdl/)" "siguen:$sobra"; fi
}
# El prefijo de paquete hpdl/ desaparece: los #include van por rol.
t_sin_hpdl_anidado() {
    local hits=""
    hits="$(grep -rnE '#include "hpdl/|hpdl/parser/|hpdl/common/|hpdl/planner/' "$ROOT/src" "$ROOT/tools" "$ROOT/README.md" "$ROOT/tests/README.md" 2>/dev/null |
            sed "s|$ROOT/||" | tr '\n' ' ')"
    if [ -n "$hits" ]; then no "sin restos de rutas hpdl/ anidadas" "$hits"
    else ok "sin restos de rutas hpdl/ anidadas"; fi
}

# --------------------------------------------------------------------------
# 22  el parser versionado es reproducible con flex+bison
# --------------------------------------------------------------------------
t_parser_reproducible() {
    if ! command -v flex >/dev/null 2>&1 || ! command -v bison >/dev/null 2>&1; then
        skip "generated/ reproducible con flex+bison" "no hay flex/bison"; return
    fi
    # Se regenera en una copia con las MISMAS rutas relativas que usa
    # tools/regenerate_parser.sh: bison/flex graban la ruta de salida en las
    # directivas #line, asi que comparar contra otra ruta daria falsos fallos.
    local g="src/input/grammar"
    mkdir -p "$TMP/repo/$g/generated"
    cp -r "$ROOT/$g/parser.yy" "$ROOT/$g/lexer.ll" "$TMP/repo/$g/"
    ( cd "$TMP/repo" \
      && bison -o "$g/generated/parser.cpp" --defines="$g/generated/parser.hh" "$g/parser.yy" 2>/dev/null \
      && flex  -o "$g/generated/lexer.cpp" "$g/lexer.ll" 2>/dev/null ) \
      || { no "generated/ reproducible con flex+bison" "fallo al regenerar"; return; }
    local bad="" f
    for f in parser.cpp parser.hh lexer.cpp; do
        diff -q "$TMP/repo/$g/generated/$f" "$ROOT/$g/generated/$f" >/dev/null || bad="$bad $f"
    done
    if [ -z "$bad" ]; then ok "generated/ es byte a byte lo que produce flex+bison"
    else no "generated/ es byte a byte lo que produce flex+bison" "difieren:$bad"; fi
}

# --------------------------------------------------------------------------
# 23  estandar C++23 y sin idiomas C++98 obsoletos
# --------------------------------------------------------------------------
t_estandar_cpp23() {
    local std req
    std="$(grep -E '^[[:space:]]*set\(CMAKE_CXX_STANDARD[[:space:]]+23\)' "$ROOT/CMakeLists.txt" || true)"
    req="$(grep -E '^[[:space:]]*set\(CMAKE_CXX_STANDARD_REQUIRED[[:space:]]+ON\)' "$ROOT/CMakeLists.txt" || true)"
    if [ -n "$std" ] && [ -n "$req" ]; then
        ok "CMakeLists.txt fija CMAKE_CXX_STANDARD 23 con CMAKE_CXX_STANDARD_REQUIRED ON"
    else
        no "CMakeLists.txt fija CMAKE_CXX_STANDARD 23 con CMAKE_CXX_STANDARD_REQUIRED ON" \
           "std=<<$std>> required=<<$req>>"
    fi
}
t_sin_idioms_cpp98() {
    local hits
    hits="$(grep -rnE 'bind1st|bind2nd|mem_fun|unary_function|binary_function|random_shuffle|auto_ptr|ptr_fun' \
            "$ROOT/src" 2>/dev/null | sed "s|$ROOT/||" | tr '\n' ' ')"
    eq "sin idiomas C++98 obsoletos en src/ (incluido el parser generado)" "$hits" ""
}

# La comprobacion de integridad check_key() era codigo heredado con caducidad
# (2029-12-31 23:00 UTC): no debe volver ni el fichero ni sus funciones.
t_sin_check_key() {
    local hits
    if [ -e "$ROOT/src/core/common/check.cpp" ]; then
        no "sin la comprobacion de integridad check_key()" "src/core/common/check.cpp existe"; return
    fi
    hits="$(grep -rnE '\b(check_key|check_crc|extract_date)\b' "$ROOT/src" 2>/dev/null \
            | sed "s|$ROOT/||" | tr '\n' ' ')"
    eq "sin restos de check_key/check_crc/extract_date en src/" "$hits" ""
}

# --------------------------------------------------------------------------
TESTS="binario_existe ayuda sin_argumentos parse_blocks parse_move plan_blocks plan_move
plan_hddl plan_hddl_const plan_goal_hddl plan_iteracion ciclo_sin_avance parse_hddl plan_bloques determinismo rechaza_goal_plano rechaza_sintaxis rechaza_dominio_incorrecto
salida_texto salida_xml salida_xml_temporal salida_json arbol arbol_hddl format_output format_output_repeat format_output_order
panda_valida search_dfs_por_defecto search_desconocida includes_resueltos gramatica_sincronizada
sin_python2 layout sin_flex_bison_en_cmake parser_reproducible sin_bridge sin_arbol_viejo
sin_hpdl_anidado estandar_cpp23 sin_idioms_cpp98 sin_check_key"

if [ "$ONLY" = "all" ]; then
    echo "== HPDL-Planner: bateria de tests =="
    echo "   binario: $BIN"
    for t in $TESTS; do "t_$t"; done
    echo
    echo "== resultados: $PASS ok, $FAIL fallos, $SKIP omitidos =="
    [ "$FAIL" -eq 0 ] || exit 1
    [ "$SKIP" -gt 0 ] && [ "$PASS" -eq 0 ] && exit 77
    exit 0
else
    if ! echo "$TESTS" | grep -qw "$ONLY"; then
        echo "test desconocido: $ONLY"; exit 2
    fi
    "t_$ONLY"
    [ "$FAIL" -eq 0 ] || exit 1
    [ "$SKIP" -gt 0 ] && [ "$PASS" -eq 0 ] && exit 77
    exit 0
fi
