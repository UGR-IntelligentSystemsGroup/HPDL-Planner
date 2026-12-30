#!/usr/bin/env bash
# ---------------------------------------------------------------------------
# Test battery for HPDL-Planner.
#
#   tests/run_tests.sh <ruta_al_binario> [nombre_test|all]
#
# Exits with 0 if everything passes, 1 if something fails and 77 if the test cannot
# run in this environment (CTest interprets it as SKIP).
#
# Intended for Linux/WSL (the planner is POSIX).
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

# timeout is POSIX; on Windows/git-bash it may not exist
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

# The planner can die by signal on invalid inputs (see
# tests/README.md). It is run in a group whose stderr is discarded, so that
# the shell's "Segmentation fault" notice does not pollute the battery output,
# but the planner's own output IS kept.
# Line endings are normalized: depending on how the checkout is configured on
# Windows the golden files may arrive with CRLF.
run()  { { $TMO "$BIN" "$@" 2>&1; } 2>/dev/null | tr -d '\r'; }  # stdout+stderr
plan() { run "$@" | grep -E '^:action ' || true; }      # actions only

# --------------------------------------------------------------------------
# 1-3  startup and command line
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
# 4-5  the parser accepts valid domains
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
# 6-8  planning: the plan matches the expected one (regression)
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
t_plan_goal_or() {
    # :goal (and (p o1) (or (dead o1) (r o1))): only the second disjunct of the
    # or can be achieved; the first one cannot (dead is never produced).
    local got; got="$(plan -d "$FIX_HDDL/goal-boolean-hddl.hddl" -p "$FIX_HDDL/goal-or-problem.hddl")"
    eq "hddl: :goal con or anidado en and da su plan" \
       "$got" "$(cat "$EXP/goal-or.plan")"
    got="$(plan -d "$FIX_HDDL/goal-boolean-hddl.hddl" -p "$FIX_HDDL/goal-or-nested-problem.hddl")"
    eq "hddl: :goal con or anidado en or da su plan" \
       "$got" "$(cat "$EXP/goal-or-nested.plan")"
}
t_lack_goal_or() {
    # Neither disjunct can be achieved although p can: the goal is enforced,
    # not reduced to the conjuncts outside the or. On the base binary this
    # plans (a-p o1) after warning and dropping the or.
    local got; got="$(plan -d "$FIX_HDDL/goal-boolean-hddl.hddl" -p "$FIX_HDDL/goal-or-noplan.hddl")"
    lack "hddl: :goal or con disyuntos inalcanzables no da plan" "$got" ":action "
}
t_plan_goal_exists() {
    # exists (?x - thing) (done ?x): only o2 is ready, so o2 is the witness.
    local got; got="$(plan -d "$FIX_HDDL/goal-exists-hddl.hddl" -p "$FIX_HDDL/goal-exists-problem.hddl")"
    eq "hddl: :goal exists elige el testigo y da su plan" \
       "$got" "$(cat "$EXP/goal-exists.plan")"
    got="$(plan -d "$FIX_HDDL/goal-exists-and-hddl.hddl" -p "$FIX_HDDL/goal-exists-and-problem.hddl")"
    eq "hddl: :goal exists con cuerpo (and ...) da su plan" \
       "$got" "$(cat "$EXP/goal-exists-and.plan")"
}
t_lack_goal_exists() {
    # No object is ready: no witness exists and there is no plan.
    local got; got="$(plan -d "$FIX_HDDL/goal-exists-hddl.hddl" -p "$FIX_HDDL/goal-exists-noplan.hddl")"
    lack "hddl: :goal exists sin testigo no da plan" "$got" ":action "
}
t_plan_goal_check() {
    # (not (q o1)) holds initially and stays true after the achiever; the
    # equality checks (= o1 o1) and (not (= o1 o2)) hold.
    local got; got="$(plan -d "$FIX_HDDL/goal-check-hddl.hddl" -p "$FIX_HDDL/goal-check-not-problem.hddl")"
    eq "hddl: :goal (not (r o1)) se comprueba despues del logro, con plan" \
       "$got" "$(cat "$EXP/goal-check-not.plan")"
    got="$(plan -d "$FIX_HDDL/goal-check-hddl.hddl" -p "$FIX_HDDL/goal-check-eq-problem.hddl")"
    eq "hddl: :goal igualdad y negacion de igualdad, con plan" \
       "$got" "$(cat "$EXP/goal-check-eq.plan")"
    got="$(plan -d "$FIX_HDDL/goal-boolean-hddl.hddl" -p "$FIX_HDDL/goal-not-init-problem.hddl")"
    eq "hddl: :goal (not (q o1)) ya cierta al inicio, plan vacio" "$got" ""
}
t_lack_goal_check() {
    # (p o1) is only achievable together with q (a-pq): the negation holds
    # initially but becomes false after the achiever, and the check runs after
    # the achievers, so the goal is not met. The base binary planned (a-pq o1)
    # after warning and dropping the not. Same for a false equality.
    local got; got="$(plan -d "$FIX_HDDL/goal-check-hddl.hddl" -p "$FIX_HDDL/goal-check-not-noplan.hddl")"
    lack "hddl: :goal (not (q o1)) que el logro invalida no da plan" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/goal-check-hddl.hddl" -p "$FIX_HDDL/goal-check-eq-noplan.hddl")"
    lack "hddl: :goal (= o1 o2) falsa no da plan" "$got" ":action "
}
t_goal_unsupported_error() {
    # Anything the compiler does not support is an error, never a silently
    # dropped part: on the base binary (forall in :goal) warned and planned
    # (a-p o1). The diagnostic and the plan-file absence are asserted, not the
    # exit code (main exits 0 also on parse errors, see tests/README.md).
    local out rc=0
    { $TMO "$BIN" --seed 1 -d "$FIX_HDDL/goal-boolean-hddl.hddl" \
        -p "$FIX_HDDL/goal-forall-problem.hddl" -o "$TMP/forall.txt" >/dev/null 2>"$TMP/forall.err"; } 2>/dev/null || rc=$?
    out="$(cat "$TMP/forall.err" | tr -d '\r')"
    has  "hddl: :goal con forall es error" "$out" \
         "parte del :goal no compilable a tareas (forall no soportado): (forall (?y - thing) (q ?y))"
    has  "hddl: el error del :goal se contabiliza" "$out" "1 errors 1 warnings parsing problem file"
    if [ -e "$TMP/forall.txt" ]; then
        lack "hddl: :goal con forall no escribe fichero de plan" "$(cat "$TMP/forall.txt")" ":action "
        no "hddl: :goal con forall no escribe fichero de plan" "existe $TMP/forall.txt"
    else
        ok "hddl: :goal con forall no escribe fichero de plan"
    fi
}
t_plan_derived_hddl() {
    # (:derived (q ?x - thing) (p ?x)) builds the engine Axiom the HPDL
    # grammar builds, keyed by the id of the declared predicate `q`: the action
    # requires `q`, only `p` is in :init and the axiom has to fire. It used to
    # be dropped with no warning (Empty stack). The HPDL twin must agree.
    local hddl hpdl got
    hddl="$(plan -d "$FIX_HDDL/derived-hddl.hddl" -p "$FIX_HDDL/derived-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/derived.hpdl" -p "$FIX_HPDL/derived-problem.hpdl")"
    eq "hddl: :derived construye el axioma y la accion se aplica" "$hddl" \
       "$(cat "$EXP/derived.plan")"
    eq "hddl: :derived coincide con su gemelo HPDL" "$hddl" "$hpdl"
    got="$(plan -d "$FIX_HDDL/derived-hddl.hddl" -p "$FIX_HDDL/derived-hddl-noplan.hddl")"
    lack "hddl: :derived sin el hecho base no da plan" "$got" ":action "
    got="$(plan -d "$FIX_HPDL/derived.hpdl" -p "$FIX_HPDL/derived-noplan.hpdl")"
    lack "hpdl: :derived sin el hecho base no da plan" "$got" ":action "
}
t_hddl_unknown_domain_section_warns() {
    # A top-level section of the domain outside the set the frontend reads
    # (an invented one, a domain :constraints, a :durative-action) warns
    # instead of being dropped in silence; the plan does not change.
    local out got
    out="$(run -d "$FIX_HDDL/unknown-domain-section-hddl.hddl" -p "$FIX_HDDL/unknown-domain-section-hddl-problem.hddl")"
    has "hddl: seccion del dominio desconocida avisa" "$out" \
        "seccion del dominio no soportada, se omite: (:funky (zz))"
    has "hddl: :constraints del dominio avisa" "$out" \
        "seccion del dominio no soportada, se omite: (:constraints (forall (?x - thing) (p ?x)))"
    got="$(plan -d "$FIX_HDDL/unknown-domain-section-hddl.hddl" -p "$FIX_HDDL/unknown-domain-section-hddl-problem.hddl")"
    eq "hddl: la seccion desconocida no cambia el plan" "$got" \
       "$(cat "$EXP/unknown-domain-section-hddl.plan")"
    # the sections the frontend does read must not warn
    lack "hddl: los campos leidos no avisan" "$out" "seccion del dominio no soportada, se omite: (:predicates"
    lack "hddl: el :derived leido no avisa" "$out" "seccion del dominio no soportada, se omite: (:derived"
}
t_hddl_derived_undeclared() {
    # A :derived on a predicate that :predicates does not declare is an error,
    # not an axiom silently dropped.
    local out
    out="$(run -d "$FIX_HDDL/derived-undeclared-hddl.hddl" -p "$FIX_HDDL/derived-undeclared-hddl-problem.hddl")"
    has "hddl: :derived de predicado no declarado es error" "$out" \
        "predicado no declarado: \`q'"
    lack "hddl: :derived de predicado no declarado no planifica" "$out" ":action "
}
t_plan_derived_numeric_hddl() {
    # The body of a :derived is a Builder::goal: a conjunction with a numeric
    # comparison over a function declared in :functions is built there too, so
    # the derived predicate depends on the numeric state.
    local got
    got="$(plan -d "$FIX_HDDL/derived-numeric-hddl.hddl" -p "$FIX_HDDL/derived-numeric-hddl-problem.hddl")"
    eq "hddl: :derived con cuerpo numerico, plan" "$got" "$(cat "$EXP/derived-numeric.plan")"
    got="$(plan -d "$FIX_HDDL/derived-numeric-hddl.hddl" -p "$FIX_HDDL/derived-numeric-hddl-noplan.hddl")"
    lack "hddl: :derived numerico sin el hecho base no da plan" "$got" ":action "
}
t_plan_numeric_hddl() {
    # Numeric fluents in the native HDDL frontend: (:functions ...) declares
    # the PyDefFunction the HPDL grammar declares, (>= (fuel) 5) is a
    # ComparationGoal over FluentLiteral/FluentNumber, decrease/increase are
    # FluentEffects and (= (fuel) 10) in :init is the engine Function. The
    # HDDL domain and its HPDL twin must give the same plan.
    local hddl hpdl got
    hddl="$(plan -d "$FIX_HDDL/numeric-hddl.hddl" -p "$FIX_HDDL/numeric-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/numeric.hpdl" -p "$FIX_HPDL/numeric-problem.hpdl")"
    eq "hddl: funciones numericas y efectos decrease/increase, plan" "$hddl" \
       "$(cat "$EXP/numeric.plan")"
    eq "hddl: numerico coincide con su gemelo HPDL" "$hddl" "$hpdl"
    got="$(plan -d "$FIX_HDDL/numeric-hddl.hddl" -p "$FIX_HDDL/numeric-hddl-noplan.hddl")"
    lack "hddl: sin combustible suficiente no hay plan" "$got" ":action "
    got="$(plan -d "$FIX_HPDL/numeric.hpdl" -p "$FIX_HPDL/numeric-noplan.hpdl")"
    lack "hpdl: sin combustible suficiente no hay plan" "$got" ":action "
    # a numeric comparison in the problem's :htn :constraints goes through the
    # same Builder::goal/constraintGoal as a method :constraints
    got="$(plan -d "$FIX_HDDL/numeric-hddl.hddl" -p "$FIX_HDDL/numeric-htn-constraints-hddl-problem.hddl")"
    eq "hddl: :constraints numerica del :htn, plan" "$got" "$(cat "$EXP/numeric.plan")"
    got="$(plan -d "$FIX_HDDL/numeric-hddl.hddl" -p "$FIX_HDDL/numeric-htn-constraints-hddl-noplan.hddl")"
    lack "hddl: :constraints numerica del :htn insatisfacible no da plan" "$got" ":action "
}
t_plan_numeric_arith_hddl() {
    # Arithmetic over functions, a comparison between two functions, assign and
    # scale-up/scale-down effects, a decimal initial value and a numeric
    # method :constraints condition: the HDDL frontend builds the same
    # FluentOperator/FluentEffect/FluentNumber objects as the grammar.
    local hddl hpdl got
    hddl="$(plan -d "$FIX_HDDL/numeric-arith-hddl.hddl" -p "$FIX_HDDL/numeric-arith-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/numeric-arith.hpdl" -p "$FIX_HPDL/numeric-arith-problem.hpdl")"
    eq "hddl: aritmetica, assign, scale-up/down y restriccion numerica, plan" "$hddl" \
       "$(cat "$EXP/numeric-arith.plan")"
    eq "hddl: aritmetica numerica coincide con su gemelo HPDL" "$hddl" "$hpdl"
    got="$(plan -d "$FIX_HDDL/numeric-arith-hddl.hddl" -p "$FIX_HDDL/numeric-arith-hddl-noplan.hddl")"
    lack "hddl: expresion numerica insatisfacible no da plan" "$got" ":action "
}
# --------------------------------------------------------------------------
# Durative actions and timed initial literals (HDDL 2.1)
# --------------------------------------------------------------------------
t_plan_durative_hddl() {
    # :durative-action with :duration (= ?duration 5), a timed condition
    # (and (at start ...) (over all ...)) and timed effects (at start ...) /
    # (at end ...): the frontend builds the same PrimitiveTask, duration
    # constraints, TimeInterval and timed effects as the HPDL grammar, and the
    # domain becomes temporal (Domain::isTimed via :durative-actions). The plan
    # carries start/end timestamps and matches the HPDL twin.
    local hddl hpdl got
    hddl="$(plan -d "$FIX_HDDL/durative-hddl.hddl" -p "$FIX_HDDL/durative-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/durative.hpdl" -p "$FIX_HPDL/durative-problem.hpdl")"
    eq "hddl: accion durativa con marcas de tiempo, plan" "$hddl" \
       "$(cat "$EXP/durative.plan")"
    eq "hddl: accion durativa coincide con su gemelo HPDL" "$hddl" "$hpdl"
    got="$(plan -d "$FIX_HDDL/durative-hddl.hddl" -p "$FIX_HDDL/durative-hddl-noplan.hddl")"
    lack "hddl: (over all ...) insatisfacible no da plan" "$got" ":action "
    got="$(plan -d "$FIX_HPDL/durative.hpdl" -p "$FIX_HPDL/durative-noplan.hpdl")"
    lack "hpdl: (over all ...) insatisfacible no da plan" "$got" ":action "
}
t_plan_durative_numeric_hddl() {
    # :duration (= ?duration (f ?x)): the duration expression is a fluent_exp
    # (FluentLiteral) evaluated by the engine when the action is scheduled.
    local hddl hpdl
    hddl="$(plan -d "$FIX_HDDL/durative-numeric-hddl.hddl" -p "$FIX_HDDL/durative-numeric-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/durative-numeric.hpdl" -p "$FIX_HPDL/durative-numeric-problem.hpdl")"
    eq "hddl: duracion numerica (= ?duration (f ?x)), plan" "$hddl" \
       "$(cat "$EXP/durative-numeric.plan")"
    eq "hddl: duracion numerica coincide con su gemelo HPDL" "$hddl" "$hpdl"
}
t_plan_timed_initial_hddl() {
    # (:init (at 5 (p o1))): the timed initial literal is the grammar's timed
    # init_el (literal with setTime(FluentNumber(5))), and the domain becomes
    # temporal: the plan can only start at t=5. The predicate `at` of the
    # corpus ((at package-0 city-loc-1)) is still read as a predicate.
    local hddl hpdl got
    hddl="$(plan -d "$FIX_HDDL/timed-initial-hddl.hddl" -p "$FIX_HDDL/timed-initial-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/timed-initial.hpdl" -p "$FIX_HPDL/timed-initial-problem.hpdl")"
    eq "hddl: literal inicial temporal (at 5 ...), plan desde t=5" "$hddl" \
       "$(cat "$EXP/timed-initial-hddl.plan")"
    eq "hddl: literal inicial temporal coincide con su gemelo HPDL (between)" "$hddl" "$hpdl"
    got="$(plan -d "$FIX_HDDL/timed-initial-hddl.hddl" -p "$FIX_HDDL/timed-initial-hddl-noplan.hddl")"
    lack "hddl: sin el literal inicial temporal no hay plan" "$got" ":action "
    got="$(plan -d "$FIX_HPDL/timed-initial.hpdl" -p "$FIX_HPDL/timed-initial-noplan.hpdl")"
    lack "hpdl: sin el literal inicial temporal no hay plan" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/timed-initial-hddl.hddl" -p "$FIX_HDDL/timed-initial-late-hddl-problem.hddl")"
    lack "hddl: literal inicial temporal negado no da plan" "$got" ":action "
}
t_hddl_durative_section_read() {
    # :durative-action is a section the frontend reads: it must not warn
    # `seccion del dominio no soportada, se omite`.
    local out
    out="$(run -d "$FIX_HDDL/durative-hddl.hddl" -p "$FIX_HDDL/durative-hddl-problem.hddl")"
    lack "hddl: :durative-action ya no avisa como seccion no soportada" "$out" \
         "seccion del dominio no soportada, se omite: (:durative-action"
}
t_plan_hddl_constraints() {
    # The method :constraints are a conjunct of the method precondition; on
    # (t o1 o2) the constraint (not (= ?x ?y)) holds and the plan exists.
    local got; got="$(plan -d "$FIX_HDDL/constraints-hddl.hddl" -p "$FIX_HDDL/constraints-hddl-problem.hddl")"
    eq "hddl: :constraints del metodo en la precondicion, con plan" \
       "$got" "$(cat "$EXP/constraints-hddl.plan")"
}
t_lack_hddl_constraints() {
    # On (t o1 o1) the constraint (not (= ?x ?y)) is false: the method must not
    # apply and no plan may be produced (it used to plan (a o1 o1)).
    local got; got="$(plan -d "$FIX_HDDL/constraints-hddl.hddl" -p "$FIX_HDDL/constraints-hddl-noplan.hddl")"
    lack "hddl: :constraints (not (= ?x ?y)) impide el plan" "$got" ":action "
}
t_plan_hddl_constraint_typeof() {
    # (typeof ?x - sub) and its negation become the type_member_sub literal.
    local got; got="$(plan -d "$FIX_HDDL/constraint-typeof-hddl.hddl" -p "$FIX_HDDL/constraint-typeof-hddl-problem.hddl")"
    eq "hddl: :constraints (typeof ?x - sub), con plan" \
       "$got" "$(cat "$EXP/constraint-typeof-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/constraint-typeof-hddl.hddl" -p "$FIX_HDDL/constraint-typeof-hddl-negated-problem.hddl")"
    eq "hddl: :constraints (not (typeof ?x - sub)), con plan" \
       "$got" "$(cat "$EXP/constraint-typeof-hddl-negated.plan")"
}
t_lack_hddl_constraint_typeof() {
    local got; got="$(plan -d "$FIX_HDDL/constraint-typeof-hddl.hddl" -p "$FIX_HDDL/constraint-typeof-hddl-noplan.hddl")"
    lack "hddl: (typeof ?x - sub) impide el plan con un objeto de su supertipo" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/constraint-typeof-hddl.hddl" -p "$FIX_HDDL/constraint-typeof-hddl-negated-noplan.hddl")"
    lack "hddl: (not (typeof ?x - sub)) impide el plan con un objeto sub" "$got" ":action "
}
t_plan_hddl_ordering_angle() {
    # :ordering written as (s2 < s1); the subtasks are listed in the opposite
    # order, so only the link s2 -> s1 makes the plan possible.
    local got; got="$(plan -d "$FIX_HDDL/ordering-angle-hddl.hddl" -p "$FIX_HDDL/ordering-angle-hddl-problem.hddl")"
    eq "hddl: :ordering (s2 < s1) ordena las subtareas" \
       "$got" "$(cat "$EXP/ordering-hddl.plan")"
}
t_lack_hddl_ordering_angle() {
    # The reversed link (s2 < s1 with s2 = b, s1 = a) forces b before a, and b
    # needs what a produces. The subtasks are listed as a, b, so a frontend
    # that ignored the ordering would still plan it and this test must fail.
    local got; got="$(plan -d "$FIX_HDDL/ordering-angle-hddl.hddl" -p "$FIX_HDDL/ordering-angle-hddl-noplan.hddl")"
    lack "hddl: :ordering (b < a) bloquea el plan" "$got" ":action "
}
t_hddl_ordering_forms() {
    local angle prefix
    angle="$(plan -d "$FIX_HDDL/ordering-angle-hddl.hddl" -p "$FIX_HDDL/ordering-angle-hddl-problem.hddl")"
    prefix="$(plan -d "$FIX_HDDL/ordering-prefix-hddl.hddl" -p "$FIX_HDDL/ordering-prefix-hddl-problem.hddl")"
    eq "hddl: (s2 < s1) y (< s2 s1) dan el mismo plan" "$angle" "$prefix"
    eq "hddl: la forma (< s2 s1) da el plan esperado" \
       "$prefix" "$(cat "$EXP/ordering-hddl.plan")"
}
t_plan_hddl_ordering_single_angle() {
    # :ordering with a single relation and no (and ...): (s2 < s1).
    local got; got="$(plan -d "$FIX_HDDL/ordering-single-angle-hddl.hddl" -p "$FIX_HDDL/ordering-single-angle-hddl-problem.hddl")"
    eq "hddl: :ordering (s2 < s1) sin and ordena las subtareas" \
       "$got" "$(cat "$EXP/ordering-hddl.plan")"
}
t_lack_hddl_ordering_single_angle() {
    # Single relation without and, reversed link: b before a. The subtasks of
    # m-blocked are listed as a, b so ignoring the ordering would plan.
    local got; got="$(plan -d "$FIX_HDDL/ordering-single-angle-hddl.hddl" -p "$FIX_HDDL/ordering-single-angle-hddl-noplan.hddl")"
    lack "hddl: :ordering (s2 < s1) sin and bloquea el plan invertido" "$got" ":action "
}
t_plan_hddl_ordering_single_prefix() {
    # :ordering with a single prefix relation and no (and ...): (< s2 s1).
    local got; got="$(plan -d "$FIX_HDDL/ordering-single-prefix-hddl.hddl" -p "$FIX_HDDL/ordering-single-prefix-hddl-problem.hddl")"
    eq "hddl: :ordering (< s2 s1) sin and ordena las subtareas" \
       "$got" "$(cat "$EXP/ordering-hddl.plan")"
}
t_lack_hddl_ordering_single_prefix() {
    local got; got="$(plan -d "$FIX_HDDL/ordering-single-prefix-hddl.hddl" -p "$FIX_HDDL/ordering-single-prefix-hddl-noplan.hddl")"
    lack "hddl: :ordering (< s2 s1) sin and bloquea el plan invertido" "$got" ":action "
}
t_hddl_ordering_problem_single() {
    # The :ordering of the problem's :htn accepts the same single-relation
    # forms without and: (s2 < s1) and (< s2 s1), and blocks the reversed one.
    local angle prefix blocked
    angle="$(plan -d "$FIX_HDDL/ordering-htn-single-hddl.hddl" -p "$FIX_HDDL/ordering-htn-single-problem.hddl")"
    prefix="$(plan -d "$FIX_HDDL/ordering-htn-single-hddl.hddl" -p "$FIX_HDDL/ordering-htn-single-prefix-problem.hddl")"
    blocked="$(plan -d "$FIX_HDDL/ordering-htn-single-hddl.hddl" -p "$FIX_HDDL/ordering-htn-single-noplan.hddl")"
    eq "hddl: :ordering del :htn (s2 < s1) sin and ordena las tareas" \
       "$angle" "$(cat "$EXP/ordering-hddl.plan")"
    eq "hddl: :ordering del :htn (< s2 s1) sin and ordena las tareas" \
       "$prefix" "$(cat "$EXP/ordering-hddl.plan")"
    lack "hddl: :ordering del :htn bloquea el plan invertido" "$blocked" ":action "
}
t_hddl_ordering_empty_no_warn() {
    # An empty :ordering — `()` in a method or in the problem's :htn (the HDDL
    # 2.1 corpus writes `:ordering ( ) :constraints ( )`), or `(and)` with no
    # relations — is an empty order: no link, and no `:ordering con forma
    # desconocida` warning. The plan is the one of the unordered network. A
    # malformed :ordering still warns (covered separately by
    # hddl_ordering_bad_shape_warns).
    local out got
    out="$(run -d "$FIX_HDDL/ordering-empty-hddl.hddl" -p "$FIX_HDDL/ordering-empty-hddl-problem.hddl")"
    lack "hddl: :ordering () en el metodo y en el :htn no avisa" "$out" \
         ":ordering con forma desconocida"
    got="$(plan -d "$FIX_HDDL/ordering-empty-hddl.hddl" -p "$FIX_HDDL/ordering-empty-hddl-problem.hddl")"
    eq "hddl: :ordering () da el plan de la red sin ordenar" "$got" \
       "$(cat "$EXP/ordering-hddl.plan")"
    out="$(run -d "$FIX_HDDL/ordering-empty-hddl.hddl" -p "$FIX_HDDL/ordering-empty-hddl-and-problem.hddl")"
    lack "hddl: :ordering (and) sin relaciones no avisa" "$out" \
         ":ordering con forma desconocida"
    got="$(plan -d "$FIX_HDDL/ordering-empty-hddl.hddl" -p "$FIX_HDDL/ordering-empty-hddl-and-problem.hddl")"
    eq "hddl: :ordering (and) sin relaciones da el mismo plan" "$got" \
       "$(cat "$EXP/ordering-hddl.plan")"
}
t_hddl_ordering_bad_shape_warns() {
    # An ordering child that is not a relation, and an :ordering value that is
    # neither and nor a relation, warn instead of being silently dropped; the
    # valid relation still applies.
    local out
    out="$(run -d "$FIX_HDDL/ordering-bad-shape-hddl.hddl" -p "$FIX_HDDL/ordering-bad-shape-hddl-problem.hddl")"
    has "hddl: :ordering con hijo que no es relacion avisa" \
        "$out" ":ordering con forma desconocida, se omite: (junk s1)"
    has "hddl: :ordering con atomo suelto avisa" \
        "$out" ":ordering con forma desconocida, se omite: oops"
    has "hddl: :ordering con forma desconocida no impide el plan" \
        "$out" ":action (a o1)"
    out="$(run -d "$FIX_HDDL/ordering-bad-shape-hddl.hddl" -p "$FIX_HDDL/ordering-bad-shape-hddl-bad-problem.hddl")"
    has "hddl: :ordering que no es relacion ni and avisa" \
        "$out" ":ordering con forma desconocida, se omite: (bogus (s1 < s2))"
}
t_hddl_constraint_boolean() {
    # The method :constraints is the whole boolean constraint language now, and
    # the constraint is enforced (not dropped): each pair has the HDDL that
    # must plan (the constraint holds at the method choice) and the one that
    # must not (the constraint is false).
    local got
    got="$(plan -d "$FIX_HDDL/constraint-not-or-hddl.hddl" -p "$FIX_HDDL/constraint-not-or-hddl-problem.hddl")"
    eq "hddl: :constraints (not (or (done ?x))), con plan" \
       "$got" "$(cat "$EXP/constraint-not-or-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/constraint-not-or-hddl.hddl" -p "$FIX_HDDL/constraint-not-or-hddl-noplan.hddl")"
    lack "hddl: :constraints (not (or (done ?x))) impide el plan con (done o1)" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/constraint-not-and-hddl.hddl" -p "$FIX_HDDL/constraint-not-and-hddl-problem.hddl")"
    eq "hddl: :constraints (not (and (p ?x) (q ?x))), con plan (solo p)" \
       "$got" "$(cat "$EXP/constraint-not-and-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/constraint-not-and-hddl.hddl" -p "$FIX_HDDL/constraint-not-and-hddl-noplan.hddl")"
    lack "hddl: :constraints (not (and (p ?x) (q ?x))) impide el plan con p y q" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/constraint-not-exists-hddl.hddl" -p "$FIX_HDDL/constraint-not-exists-hddl-problem.hddl")"
    eq "hddl: :constraints (not (exists (?y) (done ?y))), con plan sin testigo" \
       "$got" "$(cat "$EXP/constraint-not-exists-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/constraint-not-exists-hddl.hddl" -p "$FIX_HDDL/constraint-not-exists-hddl-noplan.hddl")"
    lack "hddl: :constraints (not (exists (?y) (done ?y))) impide el plan con testigo" "$got" ":action "
}
t_hddl_htn_constraints() {
    # The :constraints of the problem's :htn hold when the initial network is
    # chosen: (not (= o1 o1)) is false and blocks the plan, (not (= o1 o2))
    # holds, and the :htn :parameters are locals of the synthetic root method.
    local got
    got="$(plan -d "$FIX_HDDL/htn-constraints-hddl.hddl" -p "$FIX_HDDL/htn-constraints-hddl-problem.hddl")"
    eq "hddl: :htn :constraints (not (= o1 o2)), con plan" \
       "$got" "$(cat "$EXP/htn-constraints-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/htn-constraints-hddl.hddl" -p "$FIX_HDDL/htn-constraints-hddl-noplan.hddl")"
    lack "hddl: :htn :constraints (not (= o1 o1)) impide el plan" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/htn-constraints-hddl.hddl" -p "$FIX_HDDL/htn-constraints-params-problem.hddl")"
    eq "hddl: :htn :parameters y :constraints sobre la variable del parametro, con plan" \
       "$got" "$(cat "$EXP/htn-constraints-hddl.plan")"
}
t_boolean_negation_engine() {
    # The engine truth of every boolean goal form used by the constraints: a
    # negated conjunction is the disjunction of the negated conjuncts, a
    # negated existential holds when no witness satisfies the body and a
    # negated implication is (and a (not b)).
    local got
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-problem.hpdl")"
    eq "engine: (not (and (p ?x) (q ?x))) con solo p, con plan" \
       "$got" "$(cat "$EXP/boolean-constraints.plan")"
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-noplan.hpdl")"
    lack "engine: (not (and (p ?x) (q ?x))) con p y q impide el plan" "$got" ":action "
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-exists-problem.hpdl")"
    eq "engine: (not (exists (?y) (p ?y))) sin testigo, con plan" \
       "$got" "$(cat "$EXP/boolean-constraints.plan")"
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-exists-noplan.hpdl")"
    lack "engine: (not (exists (?y) (p ?y))) con testigo impide el plan" "$got" ":action "
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-forall-problem.hpdl")"
    eq "engine: (not (forall (?y) (p ?y))) con contraejemplo, con plan" \
       "$got" "$(cat "$EXP/boolean-constraints.plan")"
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-forall-noplan.hpdl")"
    lack "engine: (not (forall (?y) (p ?y))) sin contraejemplo impide el plan" "$got" ":action "
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-imply-problem.hpdl")"
    eq "engine: (not (imply (p ?x) (q ?x))) con p y no q, con plan" \
       "$got" "$(cat "$EXP/boolean-constraints.plan")"
    got="$(plan -d "$FIX_HPDL/boolean-constraints.hpdl" -p "$FIX_HPDL/boolean-constraints-imply-noplan.hpdl")"
    lack "engine: (not (imply (p ?x) (q ?x))) con p y q impide el plan" "$got" ":action "
}
t_hddl_constraint_unsupported_warns() {
    # The constraint language is the full boolean one; what remains outside it
    # is a conditional effect (when ...), which is not a condition: it warns
    # and is dropped, and the method still plans.
    local out
    out="$(run -d "$FIX_HDDL/constraint-unsupported-hddl.hddl" -p "$FIX_HDDL/constraint-unsupported-hddl-problem.hddl")"
    has "hddl: :constraints (when ...) avisa" \
        "$out" "restriccion no soportada, se omite: (when (done ?x) (ok ?x))"
    has "hddl: la restriccion omitida no impide el plan" "$out" ":action (a o1)"
}
t_plan_hddl_when_effect() {
    # A :when effect of an action is built as the engine's WhenEffect (the
    # condition is a goal in the action scope, the body another effect). The
    # HDDL domain and its HPDL twin must give the same plan; the old frontend
    # warned and dropped the effect (Empty stack).
    local hddl hpdl
    hddl="$(plan -d "$FIX_HDDL/when-effect-hddl.hddl" -p "$FIX_HDDL/when-effect-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/when-effect.hpdl" -p "$FIX_HPDL/when-effect-problem.hpdl")"
    eq "hddl: efecto :when, plan" "$hddl" "$(cat "$EXP/when-effect.plan")"
    eq "hddl: efecto :when coincide con su gemelo HPDL" "$hddl" "$hpdl"
}
t_hddl_when_effect_without_requirement() {
    # Real HDDL corpora often omit :conditional-effects: the effects are built
    # anyway, one warning per kind (not per occurrence) and the plan is the
    # same as with the requirement declared.
    local out fw ff got
    out="$(run -d "$FIX_HDDL/when-effect-noreq-hddl.hddl" -p "$FIX_HDDL/when-effect-noreq-hddl-problem.hddl")"
    has "hddl: :when sin :conditional-effects avisa" \
        "$out" "uso de :when sin declarar :conditional-effects"
    has "hddl: :forall en efecto sin :conditional-effects avisa" \
        "$out" "uso de :forall en efecto sin declarar :conditional-effects"
    fw="$(printf '%s\n' "$out" | grep -c "uso de :when sin declarar" || true)"
    ff="$(printf '%s\n' "$out" | grep -c "uso de :forall en efecto sin declarar" || true)"
    eq "hddl: un solo aviso de :when por dominio" "$fw" "1"
    eq "hddl: un solo aviso de :forall por dominio" "$ff" "1"
    got="$(printf '%s\n' "$out" | grep -E '^:action ' || true)"
    eq "hddl: el aviso de :conditional-effects no impide el plan" \
       "$got" "$(cat "$EXP/when-effect-noreq-hddl.plan")"
}
t_plan_hddl_forall_effect() {
    # A :forall effect quantifies over every constant of its type: the plan
    # applies b to o2, which only holds if the forall body was applied to the
    # whole type. HDDL and its HPDL twin must agree.
    local hddl hpdl
    hddl="$(plan -d "$FIX_HDDL/forall-effect-hddl.hddl" -p "$FIX_HDDL/forall-effect-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/forall-effect.hpdl" -p "$FIX_HPDL/forall-effect-problem.hpdl")"
    eq "hddl: efecto :forall, plan" "$hddl" "$(cat "$EXP/forall-effect.plan")"
    eq "hddl: efecto :forall coincide con su gemelo HPDL" "$hddl" "$hpdl"
}
t_hddl_nested_effects() {
    # Both nestings of conditional effects: a :when inside a :forall (which
    # the HPDL grammar also accepts) and a :forall inside a :when (which the
    # HPDL grammar does not accept; only the HDDL frontend builds it). The
    # condition of the :when is checked for every candidate, so the variant
    # without the precondition fails.
    local got
    got="$(plan -d "$FIX_HDDL/nested-effect-hddl.hddl" -p "$FIX_HDDL/nested-effect-hddl-problem.hddl")"
    eq "hddl: :when dentro de :forall, plan" "$got" "$(cat "$EXP/nested-effect-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/nested-effect-hddl.hddl" -p "$FIX_HDDL/nested-effect-hddl-noplan.hddl")"
    lack "hddl: :when dentro de :forall respeta la condicion" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/when-forall-hddl.hddl" -p "$FIX_HDDL/when-forall-hddl-problem.hddl")"
    eq "hddl: :forall dentro de :when, plan" "$got" "$(cat "$EXP/when-forall-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/when-forall-hddl.hddl" -p "$FIX_HDDL/when-forall-hddl-noplan.hddl")"
    lack "hddl: :forall dentro de :when respeta la condicion" "$got" ":action "
}
t_hddl_method_effect_warns() {
    # A method :effect (the SHOP2 pre-effect) and :causal-links are not read by
    # the frontend: they warn instead of being dropped in silence, and the
    # method still plans its network.
    local out
    out="$(run -d "$FIX_HDDL/method-effect-hddl.hddl" -p "$FIX_HDDL/method-effect-hddl-problem.hddl")"
    has "hddl: :effect de metodo avisa" \
        "$out" "metodo m: efecto de metodo no soportado, se omite: (and (q1 ?x))"
    has "hddl: :causal-links del metodo avisa" \
        "$out" "metodo m: :causal-links no soportado, se omite"
    eq "hddl: los campos no soportados del metodo no cambian el plan" \
       "$(plan -d "$FIX_HDDL/method-effect-hddl.hddl" -p "$FIX_HDDL/method-effect-hddl-problem.hddl")" \
       "$(cat "$EXP/method-effect-hddl.plan")"
}
t_hddl_unknown_fields_warn() {
    # Any keyword field outside the known set of :action, :task or the
    # problem's :htn, and any unknown problem section, warn instead of being
    # ignored silently; the plan is the same.
    local out
    out="$(run -d "$FIX_HDDL/unknown-fields-hddl.hddl" -p "$FIX_HDDL/unknown-fields-hddl-problem.hddl")"
    has "hddl: campo desconocido en :action avisa" \
        "$out" "accion a: campo desconocido, se omite: :cost 3"
    has "hddl: campo desconocido en :task avisa" \
        "$out" "tarea t: campo desconocido, se omite: :cost 2"
    has "hddl: campo desconocido en :htn avisa" \
        "$out" ":htn: campo desconocido, se omite: :bogus (x)"
    has "hddl: seccion del problema no soportada avisa" \
        "$out" "seccion del problema no soportada, se omite: (:metric total-cost)"
    eq "hddl: los campos desconocidos no cambian el plan" \
       "$(plan -d "$FIX_HDDL/unknown-fields-hddl.hddl" -p "$FIX_HDDL/unknown-fields-hddl-problem.hddl")" \
       "$(cat "$EXP/unknown-fields-hddl.plan")"
}
t_hddl_both_subtasks_error() {
    # :ordered-subtasks and :subtasks/:ordering are alternatives in HDDL: a
    # method with both is an error, not a silent preference for the ordered
    # one, and the domain does not plan.
    local out
    out="$(run -d "$FIX_HDDL/both-subtasks-hddl.hddl" -p "$FIX_HDDL/both-subtasks-hddl-problem.hddl")"
    has "hddl: :ordered-subtasks y :subtasks a la vez es error" \
        "$out" "metodo m: :ordered-subtasks y :subtasks a la vez"
    lack "hddl: el metodo con las dos formas no planifica" "$out" ":action "
}
t_hddl_inline_tree() {
    # A method without subtasks is filled with the inline action `noop-empty`:
    # `-t` prints it as `:inline` (in the method network and in the task list)
    # like the HPDL frontend's inlines, not as a subtask, so a converter does
    # not count an action that is not in the plan. The plan does not change.
    local out got
    out="$(run -t -d "$FIX_HDDL/empty-method-hddl.hddl" -p "$FIX_HDDL/empty-method-hddl-problem.hddl")"
    has "hddl: la red de un metodo vacio imprime (:inline ())" "$out" "(:inline ())"
    has "hddl: la lista de tareas imprime la accion inline como (:inline)" \
        "$out" ":action (:inline)"
    lack "hddl: noop-empty ya no aparece en el arbol" "$out" "noop-empty"
    got="$(plan -d "$FIX_HDDL/empty-method-hddl.hddl" -p "$FIX_HDDL/empty-method-hddl-problem.hddl")"
    eq "hddl: la accion inline no aparece en el plan" "$got" "$(cat "$EXP/empty-method-hddl.plan")"
}
t_plan_hddl_head_const() {
    # (:task (t c1)): the method parameter is the task parameter and the plan
    # applies the action to the constant.
    local got; got="$(plan -d "$FIX_HDDL/head-const-hddl.hddl" -p "$FIX_HDDL/head-const-hddl-problem.hddl")"
    eq "hddl: constante en la cabecera :task, con plan" \
       "$got" "$(cat "$EXP/head-const-hddl.plan")"
}
t_lack_hddl_head_const() {
    # (:task (t c1)) with the goal task (t o1): the method must not apply.
    local got; got="$(plan -d "$FIX_HDDL/head-const-hddl.hddl" -p "$FIX_HDDL/head-const-hddl-noplan.hddl")"
    lack "hddl: constante en la cabecera :task impide el plan con otro objeto" "$got" ":action "
}
t_plan_hddl_narrow_sort() {
    # The method declares (?x - sub) for a task parameter declared (?x - thing).
    local got; got="$(plan -d "$FIX_HDDL/narrow-sort-hddl.hddl" -p "$FIX_HDDL/narrow-sort-hddl-problem.hddl")"
    eq "hddl: tipo del parametro del metodo mas estrecho, con plan" \
       "$got" "$(cat "$EXP/narrow-sort-hddl.plan")"
}
t_lack_hddl_narrow_sort() {
    local got; got="$(plan -d "$FIX_HDDL/narrow-sort-hddl.hddl" -p "$FIX_HDDL/narrow-sort-hddl-noplan.hddl")"
    lack "hddl: tipo del parametro del metodo mas estrecho impide el plan" "$got" ":action "
}
t_plan_hddl_method_param_shadow() {
    # A method parameter whose name matches a declared task parameter is a
    # method local unless the :task head passes a constant at that position
    # (colouring's next_line shape). The two-parameter fixture collides with
    # two declared names at different positions.
    local got
    got="$(plan -d "$FIX_HDDL/method-param-shadow-hddl.hddl" -p "$FIX_HDDL/method-param-shadow-hddl-problem.hddl")"
    eq "hddl: parametro del metodo que oculta el nombre de un parametro de la tarea es local, con plan" \
       "$got" "$(cat "$EXP/method-param-shadow-hddl.plan")"
    got="$(plan -d "$FIX_HDDL/method-param-two-hddl.hddl" -p "$FIX_HDDL/method-param-two-hddl-problem.hddl")"
    eq "hddl: dos parametros del metodo que ocultan nombres de la tarea, con plan" \
       "$got" "$(cat "$EXP/method-param-two-hddl.plan")"
}
t_lack_hddl_method_param_shadow() {
    local got
    got="$(plan -d "$FIX_HDDL/method-param-shadow-hddl.hddl" -p "$FIX_HDDL/method-param-shadow-hddl-noplan.hddl")"
    lack "hddl: parametro del metodo local sin precondicion no da plan" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/method-param-two-hddl.hddl" -p "$FIX_HDDL/method-param-two-hddl-noplan.hddl")"
    lack "hddl: dos parametros locales sin precondicion no dan plan" "$got" ":action "
}
t_plan_hddl_htn_params() {
    # The :htn :parameters without :constraints (satellite's p02 shape): the
    # synthetic root method declares them as type-guarded locals, so the
    # network variables are bound instead of failing with unbound vars.
    local got
    got="$(plan -d "$FIX_HDDL/htn-params-hddl.hddl" -p "$FIX_HDDL/htn-params-hddl-problem.hddl")"
    eq "hddl: :htn :parameters sin :constraints se ligan como locales del metodo raiz, con plan" \
       "$got" "$(cat "$EXP/htn-params-hddl.plan")"
}
t_lack_hddl_htn_params() {
    # No object of type mode: the type guard of ?mode1 has no fact to match.
    local got
    got="$(plan -d "$FIX_HDDL/htn-params-hddl.hddl" -p "$FIX_HDDL/htn-params-hddl-noplan.hddl")"
    lack "hddl: :htn :parameters sin objeto de su tipo no da plan" "$got" ":action "
}
t_plan_hddl_types_multi() {
    # Multiple inheritance in :types (repeated declarations and an (either ...)
    # list) and the narrower method sort (um-translog's valuable unload shape):
    # the guard fact uses the full type hierarchy and the task variable is
    # specialized so the subtask unifies with the Armored action parameter.
    local got
    got="$(plan -d "$FIX_HDDL/types-multi-hddl.hddl" -p "$FIX_HDDL/types-multi-hddl-problem.hddl")"
    eq "hddl: herencia multiple en :types y tipo mas estrecho del metodo, con plan" \
       "$got" "$(cat "$EXP/types-multi-hddl.plan")"
}
t_lack_hddl_types_multi() {
    local got
    got="$(plan -d "$FIX_HDDL/types-multi-hddl.hddl" -p "$FIX_HDDL/types-multi-hddl-noplan.hddl")"
    lack "hddl: objeto que no es del subtipo no da plan" "$got" ":action "
}
t_plan_hddl_htn_goal() {
    # Both :htn and :goal: the :goal is an inline check task in parallel with
    # the :htn network (the same encoding as the HPDL translation), no longer
    # ignored with a warning. The :goal with :htn :constraints is added at the
    # outer level next to the synthetic root task.
    local out got
    out="$(run -d "$FIX_HDDL/htn-goal-hddl.hddl" -p "$FIX_HDDL/htn-goal-hddl-problem.hddl")"
    lack "hddl: :htn y :goal ya no avisa de ignorar el :goal" "$out" "se ignora"
    got="$(plan -d "$FIX_HDDL/htn-goal-hddl.hddl" -p "$FIX_HDDL/htn-goal-hddl-problem.hddl")"
    eq "hddl: :htn con :goal se planifica y el :goal se comprueba" \
       "$got" "$(cat "$EXP/htn-goal-hddl.plan")"
    eq "hddl: :htn con :goal coincide con su gemelo HPDL" "$got" \
       "$(plan -d "$FIX_HPDL/htn-goal.hpdl" -p "$FIX_HPDL/htn-goal-problem.hpdl")"
    got="$(plan -d "$FIX_HDDL/htn-constraints-hddl.hddl" -p "$FIX_HDDL/htn-goal-constraints-hddl-problem.hddl")"
    eq "hddl: :htn :constraints y :goal juntos, el :goal se anade al nivel raiz" \
       "$got" "$(cat "$EXP/htn-goal-constraints.plan")"
}
t_lack_hddl_htn_goal() {
    # The :htn network is satisfiable but the :goal is not reached: the inline
    # check fails and there is no plan (the base binary planned (a o1)).
    local got
    got="$(plan -d "$FIX_HDDL/htn-goal-hddl.hddl" -p "$FIX_HDDL/htn-goal-hddl-noplan.hddl")"
    lack "hddl: :goal no alcanzado por el :htn impide el plan" "$got" ":action "
    got="$(plan -d "$FIX_HDDL/htn-constraints-hddl.hddl" -p "$FIX_HDDL/htn-goal-constraints-hddl-noplan.hddl")"
    lack "hddl: :goal negado que la accion falsifica impide el plan" "$got" ":action "
}
# A durative action whose :condition is (over all ...) used to die with SIGSEGV
# (rc 139) while parsing the domain, before any planning: TimeInterval was built
# without the engine and setStart(double) dereferenced a null engine. The first
# fixture also checks that the interval is respected: stop deletes the literal
# protected by work, so the temporal network has to place stop after work.
t_plan_over_all() {
    local got; got="$(plan -d "$FIX_HPDL/over-all.hpdl" -p "$FIX_HPDL/over-all-problem.hpdl")"
    eq "over all: condicion (over all ...) da su plan" \
       "$got" "$(cat "$EXP/over-all.plan")"
}
t_plan_over_all_and() {
    # (and (at start ...) (over all ...)) in the same :condition
    local got; got="$(plan -d "$FIX_HPDL/over-all-and.hpdl" -p "$FIX_HPDL/over-all-and-problem.hpdl")"
    eq "over all: (and (at start ...) (over all ...)) da su plan" \
       "$got" "$(cat "$EXP/over-all-and.plan")"
}
t_tree_numbering() {
    # The `-t` output is read by tools that take the task ids from the tree:
    # pddldomains `translate plan --from siadex` numbers the children of a
    # method in the order its network is written and checks them against the
    # `Lista de tareas`, and takes the root tasks of the plan from the `Root:`
    # line (pandaPIparser checks that order against the HDDL :ordering). Both
    # have to enumerate the tasks in the order the tree prints them (the
    # ordering order), not the declaration order.
    local out got
    out="$(run -t --seed 1 -d "$FIX_HDDL/print-root-order-hddl.hddl" -p "$FIX_HDDL/print-root-order-hddl-problem.hddl")"
    has "hddl: la linea Root respeta el :ordering" "$out" "Root:1-0-"
    got="$(plan --seed 1 -d "$FIX_HDDL/print-root-order-hddl.hddl" -p "$FIX_HDDL/print-root-order-hddl-problem.hddl")"
    eq "hddl: las raices ordenadas dan su plan" "$got" "$(cat "$EXP/print-root-order.plan")"
    out="$(run -t --seed 1 -d "$FIX_HDDL/print-method-order-hddl.hddl" -p "$FIX_HDDL/print-method-order-hddl-problem.hddl")"
    has "hddl: la lista de tareas numera las subtareas en el orden de la red" \
        "$out" "[1] <i> :unexpanded (b)"
    has "hddl: la lista de tareas sigue el orden de la red" \
        "$out" "[2] <i> :unexpanded (a)"
    lack "hddl: la lista de tareas ya no usa el orden de declaracion" \
        "$out" "[1] <i> :unexpanded (a)"
    got="$(plan --seed 1 -d "$FIX_HDDL/print-method-order-hddl.hddl" -p "$FIX_HDDL/print-method-order-hddl-problem.hddl")"
    eq "hddl: el metodo con :ordering invertido da su plan" "$got" "$(cat "$EXP/print-method-order.plan")"
}
t_plan_dup_agenda() {
    # A parallel method network that converges on the continuation of its
    # parent method used to push the already expanded action node of the first
    # branch to the agenda (TaskNetwork::before() lost ordering constraints
    # whose predecessor had a larger node index, so the continuation ran while
    # another parallel task was pending). Selecting that node threw
    # `Runtime error: Triying to expand an expanded task!`. Both frontends
    # must plan the three actions in an order that respects the method.
    local hddl hpdl out
    hddl="$(plan -d "$FIX_HDDL/dup-agenda-hddl.hddl" -p "$FIX_HDDL/dup-agenda-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/dup-agenda.hpdl" -p "$FIX_HPDL/dup-agenda-problem.hpdl")"
    out="$(run -d "$FIX_HDDL/dup-agenda-hddl.hddl" -p "$FIX_HDDL/dup-agenda-hddl-problem.hddl")"
    lack "hddl: la red paralela convergente no expande una tarea ya expandida" \
       "$out" "Triying to expand an expanded task!"
    eq "hddl: red paralela convergente da su plan" "$hddl" \
       "$(cat "$EXP/dup-agenda.plan")"
    eq "hddl: red paralela convergente coincide con su gemelo HPDL" "$hddl" "$hpdl"
}
t_plan_undo_readd() {
    # Undoing an action whose add-effect re-added a literal that was already
    # true (unconditional adds: what the HDDL frontend emits, and legal in
    # HPDL too) used to delete the fact from the state: the second method of
    # `top`, which requires it, no longer unified and the problem ended with
    # `Empty stack`. Both frontends must plan m-good and agree.
    local hddl hpdl
    hddl="$(plan -d "$FIX_HDDL/undo-readd-hddl.hddl" -p "$FIX_HDDL/undo-readd-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/undo-readd.hpdl" -p "$FIX_HPDL/undo-readd-problem.hpdl")"
    eq "hddl: deshacer un add de un literal ya cierto conserva el hecho" \
       "$hddl" "$(cat "$EXP/undo-readd.plan")"
    eq "hddl: deshacer un add coincide con su gemelo HPDL" "$hddl" "$hpdl"
}
t_plan_method_no_subtasks() {
    # A method without subtasks (no :subtasks/:ordered-subtasks field at all,
    # the pattern of CleanShakerNull in barman-bdi) is an empty network: the
    # native frontend fills it with the inline action like the HPDL grammar
    # does for `:tasks ()`. Without the filler the replaced task vanished and
    # the continuation was never unlocked: the plan came out empty (0 actions,
    # no error).
    local hddl hpdl
    hddl="$(plan -d "$FIX_HDDL/method-no-subtasks-hddl.hddl" -p "$FIX_HDDL/method-no-subtasks-hddl-problem.hddl")"
    hpdl="$(plan -d "$FIX_HPDL/method-no-subtasks.hpdl" -p "$FIX_HPDL/method-no-subtasks-problem.hpdl")"
    eq "hddl: metodo sin subtareas no corta el plan" \
       "$hddl" "$(cat "$EXP/method-no-subtasks.plan")"
    eq "hddl: metodo sin subtareas coincide con su gemelo HPDL" "$hddl" "$hpdl"
}
t_plan_iteracion() {
    # Legitimate recursion: the task repeats with the same arguments but the
    # state advances between iterations (a1, a2, fin). The cycle pruning must not
    # confuse it with an infinite cycle.
    local got; got="$(plan -d "$FIX_HPDL/iteracion.hpdl" -p "$FIX_HPDL/iteracion-problem.hpdl")"
    eq "iteracion: recursion con progreso da su plan" \
       "$got" "$(cat "$EXP/iteracion.plan")"
}
t_ciclo_sin_avance() {
    # Recursion that does not change the state: it is pruned and no plan is produced (without hanging).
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
# 9  determinism with a fixed seed
# --------------------------------------------------------------------------
t_determinismo() {
    local a b out
    out="$(run -s 7 -d "$ROOT/examples/blocks.hpdl" -p "$ROOT/examples/blocks-problem.hpdl")"
    # -s must be a valid short option (op_cortas in main.cpp): if getopt
    # rejects it the plan comes out empty and "" == "" would pass the test without planning.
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
# 10-12  invalid inputs: they are rejected and no plan is produced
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
# 13-15  output formats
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
    # The file must be complete: it used to be truncated after <plan ...> and
    # the process died with SIGSEGV (rc=139) while serializing a null stp.
    has "salida -x: cierra el documento </plan>" "$out" "</plan>"
    has "salida -x: incluye la accion pick-up" "$out" '<primitive name="pick-up"'
    has "salida -x: incluye la accion stack" "$out" '<primitive name="stack"'
    eq "salida -x: el planificador termina sin senal (rc=0)" "$rc" "0"
}
# -x on a temporal domain: the document includes the temporal network <tcnm>, the
# actions and the closing tag. The start time is the current one, so the
# structure is checked and not the whole file.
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
# -t also prints the decomposition tree with HDDL domains (the tree goes
# through stderr: the two streams must be merged, as run does).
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
# Repeated subtasks: each occurrence gets its id (it used to swallow the 2)
t_format_output_repeat() {
    if ! command -v python3 >/dev/null 2>&1; then
        skip "format_output.py repeat" "no hay python3"; return
    fi
    run -t -d "$FIX_HPDL/repeat.hpdl" -p "$FIX_HPDL/repeat-problem.hpdl" > "$TMP/repeat.tree"
    local got; got="$(python3 "$ROOT/tools/format_output.py" "$TMP/repeat.tree" 2>/dev/null || true)"
    eq "format_output.py: subtareas repetidas conservan sus ids" "$got" "$(cat "$EXP/format_output.repeat")"
    has "format_output.py: m-main lista 1 2 3" "$got" "m-main 1 2 3"
}
# Expansion order: leaf ids follow the trace, not the name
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
# pandaPIparser validates the formatted plans of the two repro domains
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
    # Negative control: the plan with the swallowed id is rejected
    sed 's/m-main 1 2 3/m-main 1 3/' "$TMP/repeat.plan" > "$TMP/repeat-bad.plan"
    res="$({ "$P" -v "$FIX_HDDL/repeat.hddl" "$FIX_HDDL/repeat-problem.hddl" "$TMP/repeat-bad.plan" 2>&1 || true; } | tr -d '\r' | sed -e 's/\x1b\[[0-9;]*m//g' | tail -1)"
    has "control negativo: plan con id comido rechazado" "$res" "Plan verification result: false"
}

# --------------------------------------------------------------------------
# Search strategy (SearchStrategy port, core/planner/search/)
# --------------------------------------------------------------------------
# The explicit DFS (--search dfs) is the same algorithm as the default: the
# plan it produces is byte for byte the same as the one of a run without the
# flag.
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
# An unknown name is rejected with the list of strategies and nothing is planned.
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
# 17-21  structural invariants (protect the refactor and the clean-up)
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
    # the core (hexagon): everything the engine needs, without I/O
    for d in common lang lang/goals lang/effects htn domain planner planner/search constraints unify undo \
             engine debug; do
        [ -d "$ROOT/src/core/$d" ] || missing="$missing src/core/$d"
    done
    # ports and adapters: input (HPDL/HDDL frontend), output (PlanWriter) and bindings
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

# The old trees (include/, yacc/, generated/ at the root and the intermediate
# src/hpdl/) must not remain: a stale copy would mislead whoever
# reads the repo.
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
# The hpdl/ package prefix disappears: #include paths go by role.
t_sin_hpdl_anidado() {
    local hits=""
    hits="$(grep -rnE '#include "hpdl/|hpdl/parser/|hpdl/common/|hpdl/planner/' "$ROOT/src" "$ROOT/tools" "$ROOT/README.md" "$ROOT/tests/README.md" 2>/dev/null |
            sed "s|$ROOT/||" | tr '\n' ' ')"
    if [ -n "$hits" ]; then no "sin restos de rutas hpdl/ anidadas" "$hits"
    else ok "sin restos de rutas hpdl/ anidadas"; fi
}

# --------------------------------------------------------------------------
# 22  the versioned parser is reproducible with flex+bison
# --------------------------------------------------------------------------
t_parser_reproducible() {
    if ! command -v flex >/dev/null 2>&1 || ! command -v bison >/dev/null 2>&1; then
        skip "generated/ reproducible con flex+bison" "no hay flex/bison"; return
    fi
    # It is regenerated in a copy with the SAME relative paths used by
    # tools/regenerate_parser.sh: bison/flex record the output path in the
    # #line directives, so comparing against another path would give false failures.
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
# 23  C++23 standard and no obsolete C++98 idioms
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

# The integrity check check_key() was legacy code with an expiry date
# (2029-12-31 23:00 UTC): neither the file nor its functions must come back.
t_sin_check_key() {
    local hits
    if [ -e "$ROOT/src/core/common/check.cpp" ]; then
        no "sin la comprobacion de integridad check_key()" "src/core/common/check.cpp existe"; return
    fi
    hits="$(grep -rnE '\b(check_key|check_crc|extract_date)\b' "$ROOT/src" 2>/dev/null \
            | sed "s|$ROOT/||" | tr '\n' ' ')"
    eq "sin restos de check_key/check_crc/extract_date en src/" "$hits" ""
}

# The legacy folder, Controlrules, ExpansionTree and the never-enabled PC2
# branches were removed: none of them may come back, not even in comments.
t_sin_codigo_muerto() {
    local hits
    if [ -e "$ROOT/src/core/legacy" ]; then
        no "sin codigo muerto (legacy, Controlrules, ExpansionTree, PC2)" "src/core/legacy existe"; return
    fi
    hits="$(grep -rnE 'RePlan|OldDecision|Controlrules|ExpansionTree|USE_PC2|__tcnm_pc2_cl' "$ROOT/src" 2>/dev/null \
            | sed "s|$ROOT/||" | tr '\n' ' ')"
    eq "sin restos de codigo muerto (legacy, Controlrules, ExpansionTree, PC2)" "$hits" ""
}

# --------------------------------------------------------------------------
TESTS="binario_existe ayuda sin_argumentos parse_blocks parse_move plan_blocks plan_move
plan_hddl plan_hddl_const plan_goal_hddl plan_hddl_constraints lack_hddl_constraints
plan_goal_or lack_goal_or plan_goal_exists lack_goal_exists
plan_goal_check lack_goal_check goal_unsupported_error
plan_numeric_hddl plan_numeric_arith_hddl
plan_durative_hddl plan_durative_numeric_hddl plan_timed_initial_hddl hddl_durative_section_read
plan_derived_hddl hddl_derived_undeclared plan_derived_numeric_hddl
hddl_unknown_domain_section_warns
plan_hddl_constraint_typeof lack_hddl_constraint_typeof plan_hddl_ordering_angle lack_hddl_ordering_angle
hddl_ordering_forms plan_hddl_ordering_single_angle lack_hddl_ordering_single_angle
plan_hddl_ordering_single_prefix lack_hddl_ordering_single_prefix hddl_ordering_problem_single
hddl_ordering_empty_no_warn hddl_ordering_bad_shape_warns hddl_constraint_boolean hddl_htn_constraints hddl_constraint_unsupported_warns
boolean_negation_engine
plan_hddl_when_effect hddl_when_effect_without_requirement plan_hddl_forall_effect hddl_nested_effects
hddl_method_effect_warns hddl_unknown_fields_warn hddl_both_subtasks_error
hddl_inline_tree
plan_hddl_head_const lack_hddl_head_const plan_hddl_narrow_sort lack_hddl_narrow_sort
plan_hddl_method_param_shadow lack_hddl_method_param_shadow
plan_hddl_htn_params lack_hddl_htn_params
plan_hddl_types_multi lack_hddl_types_multi
plan_hddl_htn_goal lack_hddl_htn_goal
plan_iteracion plan_over_all plan_over_all_and ciclo_sin_avance parse_hddl plan_bloques determinismo rechaza_goal_plano rechaza_sintaxis rechaza_dominio_incorrecto
salida_texto salida_xml salida_xml_temporal salida_json arbol arbol_hddl format_output format_output_repeat format_output_order
panda_valida search_dfs_por_defecto search_desconocida includes_resueltos gramatica_sincronizada
sin_python2 layout sin_flex_bison_en_cmake parser_reproducible sin_bridge sin_arbol_viejo
sin_hpdl_anidado estandar_cpp23 sin_idioms_cpp98 sin_check_key sin_codigo_muerto plan_undo_readd plan_method_no_subtasks plan_dup_agenda tree_numbering"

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
