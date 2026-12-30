# Test battery

Verifies that the project changes (modernised build, reorganisation into
subsystems, removal of dependencies, Python 3 port) have not altered the
planner's behaviour.

## How it is run

```bash
# with CTest (65 tests, granular)
./build.sh && ctest --test-dir build --output-on-failure

# or build and run in one go
make check

# or directly, without cmake
tests/run_tests.sh build/planner            # the whole battery
tests/run_tests.sh build/planner plan_blocks  # a single test
```

`run_tests.sh` exits with 0 if everything passes, 1 if something fails and 77 if the
test cannot be run in this environment (CTest marks it as *skipped* instead of as a
failure).

## What it covers

| Group | Tests | Protects against |
|---|---|---|
| Startup and CLI | `binario_existe`, `ayuda`, `sin_argumentos` | the binary not starting or the command-line interface changing |
| Parser | `parse_blocks`, `parse_move`, `parse_hddl` | a valid domain no longer parsing |
| Planning (golden) | `plan_blocks`, `plan_move`, `plan_hddl`, `plan_hddl_const`, `plan_goal_hddl`, `plan_goal_or`, `lack_goal_or`, `plan_goal_exists`, `lack_goal_exists`, `plan_goal_check`, `lack_goal_check`, `goal_unsupported_error`, `plan_bloques`, `plan_over_all`, `plan_over_all_and`, `determinismo` | the engine returning **another plan** unintentionally (`determinismo` uses `-s 7` and additionally requires that the option is not rejected and that the plan is not empty); `plan_over_all` / `plan_over_all_and` cover a durative action whose `:condition` uses `(over all ...)`, alone and inside an `(and ...)`, which used to die with SIGSEGV while parsing the domain |
| HDDL semantics (differential vs pandaPIparser) | `plan_hddl_constraints`, `lack_hddl_constraints`, `plan_hddl_constraint_typeof`, `lack_hddl_constraint_typeof`, `hddl_constraint_boolean`, `hddl_htn_constraints`, `hddl_constraint_unsupported_warns`, `boolean_negation_engine`, `plan_hddl_ordering_angle`, `lack_hddl_ordering_angle`, `hddl_ordering_forms`, `plan_hddl_ordering_single_angle`, `lack_hddl_ordering_single_angle`, `plan_hddl_ordering_single_prefix`, `lack_hddl_ordering_single_prefix`, `hddl_ordering_problem_single`, `hddl_ordering_bad_shape_warns`, `plan_hddl_head_const`, `lack_hddl_head_const`, `plan_hddl_narrow_sort`, `lack_hddl_narrow_sort`, `plan_hddl_method_param_shadow`, `lack_hddl_method_param_shadow`, `plan_hddl_htn_params`, `lack_hddl_htn_params`, `plan_hddl_types_multi`, `lack_hddl_types_multi`, `plan_hddl_htn_goal`, `lack_hddl_htn_goal`, `plan_numeric_hddl`, `plan_numeric_arith_hddl`, `plan_derived_hddl`, `hddl_derived_undeclared`, `plan_derived_numeric_hddl`, `plan_durative_hddl`, `plan_durative_numeric_hddl`, `plan_timed_initial_hddl`, `hddl_durative_section_read`, `hddl_ordering_empty_no_warn` | the native frontend accepting plans that HDDL does not allow: method `:constraints` dropped instead of conjoined to the precondition (now the whole boolean constraint language is enforced: `not (or ...)`, `not (and ...)`, `not (exists ...)`, and the problem's `:htn :constraints` through a synthetic root task, all covered by `hddl_constraint_boolean`, `hddl_htn_constraints` and `boolean_negation_engine` in HPDL too), a constraint outside the boolean language (`when ...`) warned and dropped (`hddl_constraint_unsupported_warns`), `:ordering` written as `(a < b)` ignored, `:ordering` with a single relation and no `(and ...)` ignored (in a method or in the problem's `:htn`), unknown `:ordering` shapes dropped without a warning, a constant in the `:task` head not constraining the task parameter, a method parameter typed narrower than the task parameter not checked, and a method parameter whose name matches a declared task parameter being bound to it even when the `:task` head carries a variable at that position (`plan_hddl_method_param_shadow`, `lack_hddl_method_param_shadow`, covering one and two colliding parameters). Each pair covers the HDDL that must plan (golden file) and the one that must not (`lack` on `:action `), and `hddl_ordering_forms` requires `(a < b)` and `(< a b)` to give the same plan. `plan_hddl_htn_params` / `lack_hddl_htn_params` cover a problem whose `:htn` declares `:parameters` without `:constraints` (they are bound as type-guarded locals of the synthetic root method; before, the network left them unbound and the run aborted with a runtime error). `plan_hddl_types_multi` / `lack_hddl_types_multi` cover multiple inheritance in `:types` (repeated declarations for one subtype and an `(either ...)` parent list) and a method parameter whose sort is narrower than the task parameter's (um-translog's valuable unload shape): the type guards and the subtask unification see the whole hierarchy and the method's narrower sort. `plan_hddl_htn_goal` / `lack_hddl_htn_goal` cover a problem with both `:htn` and `:goal` (and with `:htn :constraints`): the goal is an inline check task in parallel with the `:htn` network (the HPDL twin `htn-goal.hpdl` gives the same plan), the ignore warning is gone, and a goal the `:htn` does not reach or a negated goal falsified by the action blocks the plan (the base binary planned anyway). The `lack` fixtures list the subtasks in the order that would plan if the ordering were ignored, so they fail on a frontend that drops it. Conditional effects are built as the engine's `WhenEffect`/`ForallEffect` and compared with their HPDL twins (`plan_hddl_when_effect`, `hddl_when_effect_without_requirement`, `plan_hddl_forall_effect`, `hddl_nested_effects`): `:when` inside `:forall` and `:forall` inside `:when` both work (`:forall` inside `:when` only in HDDL: the HPDL grammar only admits literal effects there), and a domain that omits `:conditional-effects` warns once per kind and still plans. Sections or fields the frontend does not read warn instead of being dropped in silence (`hddl_method_effect_warns`: method `:effect` and `:causal-links`; `hddl_unknown_fields_warn`: unknown `:action`/`:task`/`:htn` fields and unknown problem sections, and `hddl_unknown_domain_section_warns`: unknown domain sections) and a method that mixes `:ordered-subtasks` with `:subtasks`/`:ordering` is an error (`hddl_both_subtasks_error`). The inline action that fills an empty method network is printed as `:inline` in the `-t` tree (`hddl_inline_tree`), not as a subtask, so the tree has no action that is not in the plan. Durative actions (HDDL 2.1) are read as the HPDL grammar reads them: `plan_durative_hddl` covers `:duration (= ?duration 5)`, an `(and (at start ...) (over all ...))` condition and `(at start ...)`/`(at end ...)` effects with a timed plan matching the HPDL twin `durative.hpdl` (plus a no-plan where `(over all (stable))` fails), `plan_durative_numeric_hddl` covers `:duration (= ?duration (f ?x))` against its HPDL twin, `plan_timed_initial_hddl` covers `(:init (at 5 (p o1)))` (the plan starts at 5) against the HPDL twin using `(between 5 and 500 (p o1))` (HDDL's `(at n (lit))` does not parse in the HPDL grammar) and the no-plan variants without the literal and with it negated, and `hddl_durative_section_read` requires `:durative-action` not to warn as an unsupported domain section. `hddl_ordering_empty_no_warn` covers an empty `:ordering ()` in a method and in the `:htn` (the HDDL 2.1 corpus writes `:ordering ( ) :constraints ( )`) and an `:ordering (and)` with no relations: both are an empty order, give the unordered plan and must not warn `:ordering con forma desconocida, se omite` (a malformed `:ordering` still warns, covered by `hddl_ordering_bad_shape_warns`). |
| Recursion and cycles | `plan_iteracion`, `ciclo_sin_avance` | cycle pruning killing legitimate recursion (a task repeating with progress) or no longer cutting a loop that makes no progress |
| State and undo | `plan_undo_readd` | the undo of an add-effect deleting a literal that was already true: an action that re-adds a fact already in the state (the HDDL frontend emits unconditional adds) lost the fact when its branch was undone, and a later method requiring it no longer unified (`Empty stack`). HDDL and its HPDL twin must both plan the surviving method |
| Empty networks | `plan_method_no_subtasks` | a HDDL method with no subtasks field at all (not even an empty `:ordered-subtasks (and)`) leaving the method network with no tasks: the replaced task vanished, its continuation was never unlocked and the planner returned an empty plan (0 actions, exit 0) instead of planning the rest, as `CleanShakerNull` in `barman-bdi` did. The frontend now fills it with the inline `noop-empty` task, the way the HPDL grammar fills `:tasks ()`, and both twins give the same plan |
| Agenda ordering | `plan_dup_agenda` | a parallel method network converging on the continuation of the parent method: `TaskNetwork::before()` dropped the ordering when the predecessor node had a larger index than the successor (children are appended after the parent's continuation), the continuation was expanded while a parallel task was pending, and the next expansion pushed the already expanded action node to the agenda (`Runtime error: Triying to expand an expanded task!`, exit 1 with no plan). `before()` is now a plain reachability walk and `replacePrimitive` only pushes nodes that can still be expanded (task headers and inline primitives) |
| Invalid inputs | `rechaza_goal_plano`, `rechaza_sintaxis`, `rechaza_dominio_incorrecto` | malformed domains/problems being accepted or a plan being produced with them |
| Search strategy | `search_dfs_por_defecto`, `search_desconocida` | `--search dfs` no longer being the same algorithm as the default and an unknown name being rejected listing the available ones without producing a plan |
| Output formats | `salida_texto` (`-o`), `salida_xml` (`-x`), `salida_xml_temporal` (`-x` with a temporal domain), `salida_json` (`-j`), `arbol` (`-t`), `arbol_hddl` (`-t` with HDDL), `tree_numbering`, `format_output`, `format_output_repeat`, `format_output_order`, `panda_valida` | text, XML or JSON output or the decomposition tree breaking; `salida_xml` requires the complete document (`</plan>` and actions) and `rc=0`, which also covers `-x` on a non-temporal domain (it died with SIGSEGV, rc 139, after `<plan ...>` until `045f9ca`); `arbol_hddl` covers that `-t` prints the tree with HDDL domains too; `tree_numbering` covers the task numbering of `-t` against `:ordering` (`Root:` in ordering order, the method children in the order the method network is written, so `pddldomains translate plan --from siadex` lines up the `Lista de tareas` with the decomposition); `panda_valida` validates the formatted plans with `pandaPIparser` (skipped if it is not installed) |
| Embedded Python | `plan_bloques` | the embedded interpreter no longer working (skipped if built without `python3-dev`) |
| Repo invariants | `includes_resueltos`, `gramatica_sincronizada`, `sin_python2`, `layout`, `sin_flex_bison_en_cmake`, `parser_reproducible`, `sin_bridge`, `sin_arbol_viejo`, `sin_hpdl_anidado`, `estandar_cpp23`, `sin_idioms_cpp98`, `sin_check_key`, `sin_codigo_muerto` | refactor regressions: orphan includes, `grammar/generated/` out of sync, a return to the Python 2 API, loss of the split by role (`src/core`, `src/input`, `src/output`, `src/bindings/python`), a return to requiring flex/bison, the return of the active-session bridge (`bridge.hh`), the return of the old trees (`include/`, `yacc/`, `generated/`, `src/hpdl/`), of the `hpdl/` package prefix, a return to a standard older than C++23 or to obsolete C++98 idioms (`bind1st`, `bind2nd`, `mem_fun`, `unary_function`, `random_shuffle`, `auto_ptr`, `ptr_fun`), the return of the `check_key()` integrity check (`src/core/common/check.cpp`), the return of removed dead code (the deleted dead-code tree, `Controlrules`, `ExpansionTree`, the PC2 preprocessor branches) |

The planning tests are compared against *golden* files in `tests/expected/`, generated
from manually verified runs. If a change alters a plan deliberately, the golden must be
updated.

## Adding a test

1. Add the fixture in `tests/fixtures/hpdl/` or `tests/fixtures/hddl/` according to its language.
2. Write the `t_mi_test()` function in `tests/run_tests.sh` (use the helpers
   `ok`, `no`, `skip`, `eq`, `has`, `lack`).
3. Add the name to the `TESTS` list of the script and to `HPDL_TESTS` in
   `CMakeLists.txt`.

### `:goal` compilation fixtures

The `goal-*` fixtures in `tests/fixtures/hddl/` cover the `(:goal ...)` compiler when
there is no `:htn`: `goal-or-*` (or, nested or, and a no-plan where neither disjunct
holds), `goal-exists-*` (a witness and no witness, plus a conjunction body),
`goal-check-*` (a negation that holds after the achiever, a negation the achiever
falsifies, object equality and a false equality) and `goal-forall-problem.hddl` (an
unsupported goal that must be an error and produce no plan file). `plan_goal_hddl`
keeps `blocks-goal` as the plain positive conjunction golden.

## Known limitations

- **Flat `:goal` with an HPDL domain.** The HDDL frontend compiles the `:goal` into a
  task network, but it needs the action preconditions, which it only knows if the
  domain has been read in HDDL. With an HPDL domain an error is emitted explaining that
  there the goal is written with `(:tasks-goal ...)` (previously the parser died with a
  segfault). The `rechaza_goal_plano` test covers that case.
- **The planner's exit code is 0 even when there are parse errors** (its `main` decides
  so). That is why the rejection tests check the error text instead of the return code.
- **The two streams of `-t`**: the decomposition tree (`Root:`, `===`, `###`) and the
  warnings go to stderr, and the `:action` lines of the plan to stdout. A
  `planner -t … > plan.txt` without `2>&1` produces an empty file; the tests use the
  `run` helper, which merges the two streams. `-t` emits the tree with HDDL domains too
  (`arbol_hddl`).
- **The `-x` output of a temporal domain is not deterministic**: `start-date` and each
  primitive's `start`/`end` are computed from the current time, so
  `salida_xml_temporal` checks the structure (`<plan>`, `<tcnm>`, actions and
  `</plan>`) and not the file byte by byte; `salida_xml` covers the non-temporal case.
- The planner is POSIX: the battery is meant for Linux/WSL.
