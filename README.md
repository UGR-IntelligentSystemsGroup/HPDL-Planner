# HPDL-Planner

**HTN** (Hierarchical Task Network) planner/optimizer with partial-order compound
tasks, temporal and numeric planning. The input language is **HPDL**, but it also
reads **HDDL** (the IPC competition one) directly, with no prior translation:
see [HDDL](#hddl).

Reference paper: <https://www.aaai.org/Papers/ICAPS/2006/ICAPS06-007.pdf>

---

## Building and running

**Requirements** (the only ones): `cmake` >= 3.20 and a C++23 compiler (`g++` >= 13 or `clang++` >= 17).

```bash
sudo apt-get install -y cmake g++
```

> `flex`, `bison` and `libfl-dev` are not needed: the parser and scanner are shipped
> already generated in `src/input/grammar/generated/`, and the `FlexLexer.h` they need
> is in `third_party/flex/`.
> You only need them if you modify the grammar (see *Regenerating the grammar*).

### Linux / WSL

```bash
./build.sh                                                                  # -> build/planner
./build/planner -d examples/blocks.hpdl -p examples/blocks-problem.hpdl
```

Or with `make`:

```bash
make                 # builds -> build/planner
make example         # builds and solves the minimal example
make run ARGS="-d mi_dominio.hpdl -p mi_problema.hpdl"
make distclean       # removes build/
```

### Windows

The code uses POSIX APIs (`getopt.h`, `pthread.h`), so it is built inside **WSL**
(recommended) or any Linux/container:

```powershell
wsl -e bash -lc "cd /mnt/c/ruta/al/HPDL-Planner && ./build.sh"
wsl -e bash -lc "cd /mnt/c/ruta/al/HPDL-Planner && ./build/planner -d examples/blocks.hpdl -p examples/blocks-problem.hpdl"
```

---

## Usage

```
planner [options] --domain_file (-d) <domain.hpdl> --problem_file (-p) <problem.hpdl>
planner --help
```

| Option | Effect |
|---|---|
| `-v[1-3]` | verbosity level on screen |
| `-t` | prints the plan's decomposition tree |
| `-g` | built-in debugger |
| `-o <file>` | writes the plan as plain text |
| `-x <file>` | writes the plan as XML (plan and temporal network if the domain is temporal) |
| `-j <file>` | writes the plan as JSON (actions and statistics) |
| `--time_limit <s>` / `--depth_limit <n>` / `--expansions_limit <n>` | limits |
| `-s <n>` / `--seed <n>` | random seed |
| `--search <name>` | search strategy (`dfs` by default; `--search list` lists the available ones) |

In **HPDL** domains the problem states its goal as an HTN task network
(`(:tasks-goal ...)`); in **HDDL** domains the PDDL `(:goal ...)` is compiled into a task
network (see [HDDL](#hddl)):

```
(:tasks-goal
   :tasks (make-on a b))
```

`tools/format_output.py` converts the output of `-t` into the decomposition tree in the
pandaPIparser validator format:

```bash
# the -t tree goes to stderr: both streams must be merged with 2>&1
./build/planner -t -d examples/blocks.hpdl -p examples/blocks-problem.hpdl > plan.txt 2>&1
python3 tools/format_output.py plan.txt
```

`-t` prints the tree for both HPDL and HDDL domains (the tree goes to stderr and the
`:action` lines of the plan to stdout).

The example domains/problems are in `examples/` (see `examples/README.md`).

---

## HDDL

The planner recognises the HDDL format by the structure of the file, so it is enough
to pass it the domain and the problem exactly as they come from the competition (or from
`unified_planning`): neither `pandaPIparser` nor any flag is needed.

```bash
./build/planner -d domain.hddl -p instance.1.pb.hddl -o plan.txt
```

### Input architecture

The input is split into layers; the **planning core** (`core/planner/`,
`core/constraints/`, `core/unify/`, `core/undo/`) only knows `Domain` and `Problem` and
does not change when a language is added:

```
        text                          IR (internal structures)      core
  ─────────────────────           ─────────────────────────────   ─────────────
  HPDL ──[input/grammar/parser.yy]──┐
                                     ├──▶ Domain + Problem ────────▶  Plan, agenda,
  HDDL ──[sexp]──[hddl]──────────────┘       (types, tasks,           causality,
          lexer    builder              methods, initial network)    constraints
```

- `input/hddl/sexp.{hh,cpp}`: generic S-expression reader (only builds the tree).
- `input/hddl/hddl.{hh,cpp}`: HDDL frontend. **Builds `Domain`/`Problem` by calling the
  same API as the HPDL grammar** (`Domain::addTask/addLiteral/addType`,
  `CompoundTask`, `Method`, `TaskNetwork`, `TermTable`...). It generates no
  intermediate text and does not re-parse anything.
- `input/grammar/parser.yy` + `input/grammar/lexer.ll`: HPDL frontend (bison/flex),
  writes into the same structures.
- **`ModelLoader` port** (`input/modelloader.hh`): each language is an adapter with
  `accepts(text)` and `loadDomain`/`loadProblem`. `ModelLoaderRegistry::select` walks
  the registry in order and picks the first one that accepts the text. Adapters:
  `HddlLoader` (`accepts` uses `hddl::looksLike`) and `HpdlLoader` (the bison/flex
  grammar, which always accepts as the default case). `PAPI::loadDomain/loadProblem`
  (`input/papi.cpp`) reads the file and delegates to the registry; it no longer decides
  the frontend on its own.

Adding a third language (for example JSON from an LLM) would be another frontend that
fills `Domain`/`Problem`; nothing in the core changes.

### Equivalences and decisions

| HDDL | Internal structure |
|---|---|
| `(:task t :parameters (...))` + `(:method ...)` at the root | `CompoundTask` + its `Method`s |
| `:task (t ?a ?b)` of a method | the arguments are mapped to the task's parameters; a method parameter named like a declared task parameter is a method local unless the `:task` head carries a constant at that position |
| `:ordered-subtasks` | sequential network (`TaskNetwork::link` in a chain) |
| `:subtasks` + `:ordering` | partial-order network (`link` for each `<`) |
| `:subtasks` with no ordering | parallel network |
| `:ordering ()` or `:ordering (and)` with no relations | empty order (no link, no warning; the HDDL 2.1 corpus writes `:ordering ( ) :constraints ( )`); a malformed `:ordering` still warns |
| `(:htn :tasks ...)` in the problem | goal task network; its `:parameters` are locals of the synthetic root task `hddl_root` (with `:constraints` as its precondition, or just their type guards when there are no `:constraints`) |
| `(:goal ...)` in the problem | compiled task network (see below); with `:htn` also present it is an inline check task in parallel with the `:htn` network |
| object typing | real engine types, not flattened; `:types` keeps every parent of a type (several declarations per subtype and `(either ...)` lists) |
| method with no subtasks (`:ordered-subtasks (and)`) | empty action `noop-empty` (inline; the `-t` tree prints it as `:inline`) |
| `:when cond effect` in an action's `:effect` | the engine's `WhenEffect` (the condition is a goal in the action scope, the body another effect) |
| `:forall (?v - T) effect` in an action's `:effect` | the engine's `ForallEffect` (the quantified variables with their types) |
| `(:functions (f ?x - T) ...)` | the `PyDefFunction` the HPDL grammar declares (typed parameters, value type `number` by default, `- T` or `- (either ...)` honoured), in `ldictionary` + literal table |
| `(>= (fuel) 5)`, `(= (f ?x) 10)`, `(+ (level ?x) 5)` | the grammar's `Evaluable` tree: `FluentLiteral`, `FluentOperator`, `FluentNumber`, `FluentVar`/`FluentConstant`, in a `ComparationGoal` |
| `(increase|decrease|assign|scale-up|scale-down (f ...) exp)` | the engine's `FluentEffect` with the matching `FOperation` |
| `(= (fuel-left v1) 10)` in `:init` | the engine's `Function` with the value (`setValue`), added to the initial state |
| `(:derived (q ?x - T) <goal>)` | the engine's `Axiom` keyed by the declared predicate id, its typed parameters and the body as a `Builder::goal` (an undeclared predicate is an error) |
| `(:durative-action a ...)` | a `PrimitiveTask` with `tConstraints` from `:duration`, the timed `:condition` subgoals and the timed `:effect`s; the domain is marked temporal (`:durative-actions`) |
| `:duration (= ?duration e)` (also `<=`, `>=`, `<`, `>`, `(and ...)`, `()`) | the grammar's `sdur_constraint` list: `setTConstraints` of `EQ_DUR`/`LEQ_DUR`/… over the `Evaluable` of `e` (a number, arithmetic or a function application; `?start`/`?end` constraints too) |
| `(at start G)`, `(at end G)`, `(over all G)`, `(between t1 and t2 G)` in a durative `:condition` | the inner goal with a `TimeInterval` (`Goal::setTime`): `ATSTART`/`ATEND`/numbers as the grammar's `time_point` builds them |
| `(at start e)`, `(at end e)`, `(at <n> e)` in a durative `:effect` | the literal/numeric effect with `setTime` (`TimeStamped`), the grammar's `timed_effect` |
| `(at 5 (p o1))`, `(between t1 and t2 (p o1))` in `:init` | the initial literal with `setTime(FluentNumber(5))`, or a `TimeLineLiteralEffect` with its interval (`(and every g)` gap); the domain becomes temporal |

Two things are **not** syntax translation but engine requirements:

- **Type guards.** `Plan` does not rename a method's local variables when expanding
  it: only those appearing in a **positive** literal of its precondition end up bound.
  For the rest, `(type_member_<type> ?v)` is synthesised in the precondition and its
  facts in `:init` (the same thing `pandaPIparser` does, and for the same reason). The
  guards go first, which is the order in which the engine takes advantage of the type
  constraint.
- **`same`.** HPDL cannot express equality between objects, so `(= ?a ?b)` becomes
  `(same ?a ?b)` with `(same x x)` in `:init`.

Conditional effects are not translation either: `:when` and `:forall` effects of an
`:action` become the engine's `WhenEffect` and `ForallEffect`, so they compose inside an
`and` and with each other (`:when` inside `:forall`, and `:forall` inside `:when` — the
latter only in HDDL: the HPDL grammar only admits literal effects as the body of a
`:when`). The requirement is not enforced: real HDDL corpora often omit
`:conditional-effects`, so the domain is read anyway and one warning per kind is printed
(`uso de :when sin declarar :conditional-effects`).

**Numeric fluents** are built through the same objects as the HPDL grammar:
`(:functions ...)` declares `PyDefFunction`s with typed parameters (value type `number`
unless `- T`/`- (either ...)` says otherwise, a second definition with the same name and
arity is an error), numeric expressions are `Evaluable` trees (`FluentNumber`,
`FluentVar`/`FluentConstant`, `FluentOperator` for `+ - * / :pow :abs :sqrt`,
`FluentLiteral` for a function application),
comparisons in preconditions, method `:constraints` and the `:htn :constraints` become
`ComparationGoal`s, the five numeric effects become `FluentEffect`s and `(= (f ...) n)`
in `:init` is the engine `Function`. `:requirements` is not validated (a `:numeric-fluents`
or `:fluents` entry is not needed and does not change anything: the engine has no flag
for it). `:metric` stays a problem section the frontend does not read and warns
`seccion del problema no soportada, se omite`.

**Durative actions and timed initial literals** (HDDL 2.1) are read as the HPDL grammar
reads them: `:durative-action` builds the same `PrimitiveTask` as `:action`, with
`setTConstraints` from `:duration` (`(= ?duration e)`, `(<= ...)`, `(>= ...)`, `(< ...)`,
`(> ...)`, `(and ...)` of them, `()` empty; `?start`/`?end` variants too), `:condition`
subgoals wrapped in `(at start …)`/`(at end …)`/`(over all …)`/`(between t1 and t2 …)`
turned into the inner goal plus a `TimeInterval` (`Goal::setTime`) and `:effect` entries
wrapped in `(at start …)`/`(at end …)`/`(at <n> …)` turned into the literal or numeric
effect with `setTime`. `:init` accepts `(at 5 (p o1))` (the literal with
`setTime(FluentNumber(5))`) and `(between t1 and t2 [and every g] (p o1))` (a
`TimeLineLiteralEffect`); any of them (or `:durative-actions`/`:timed-initial-literals` in
`:requirements`) makes the domain temporal through `Domain::addRequirement(":durative-actions")`,
which is what `Domain::isTimed()` reads. A predicate named `at` (the corpus declares
`(at ?x - locatable ?v - location)`) is told apart by shape: the timed wrappers have the
time point as `kids[1]` (`start`, `end`, or a number) and a list as `kids[2]`, so a plain
`(at ?x ?l)` stays the predicate in `:init` and in a non-durative `:condition`. Timed
wrappers are only recognised in a durative action's `:condition`/`:effect` and in `:init`;
in a plain `:action` or a method `(at ?a)` is the predicate. A timed effect whose body is
not a literal or a numeric effect (`(at end (and ...))`, a `:when`, a `:forall`) is an
error, as the grammar's `timed_effect` only admits `p_effect`.

**Derived predicates** are not dropped any more: `(:derived (q ?x - T) <goal>)` builds
the engine's `Axiom` (parameters typed, body through `Builder::goal`, so the full goal
language works in it including numeric comparisons) and adds it to the domain's axiom
table, which is what `LiteralGoal` consults. The predicate must be declared in
`:predicates`: an undeclared one is an error (`predicado no declarado`), and a head whose
parameters do not match any declared literal of that name is the grammar's
`(1) No matching predicate`.

Ignored with a warning: nothing is dropped in silence. Method `:effect` and
`:causal-links`, fields outside the known set of `:action`/`:method`/`:task`/`:htn`,
unknown problem sections and **unknown domain sections** warn instead of being ignored,
and a method that mixes `:ordered-subtasks` with `:subtasks`/`:ordering` is an error
(HDDL makes them alternatives). The domain sections the frontend reads are exactly
`:requirements`, `:types`, `:constants`, `:predicates`, `:functions`, `:derived`,
`:action`, `:durative-action`, `:task` and `:method`: anything else, a domain-level
`:constraints` included, warns `seccion del dominio no soportada, se omite`.
Method `:constraints` are **not** ignored: they are a conjunct of the method
precondition, and the problem's `:htn :constraints` go through the synthetic root task
`hddl_root`.

### PDDL `:goal`

If the problem carries `(:goal ...)` instead of `(:htn ...)`, the frontend **compiles it
into a task network** by regression, which is the only thing the engine knows how to
plan:

- for each ground positive atom, `__goal_<k>_<predicate>` is created; each such task
  has an `already` method (its precondition is the atom itself, empty network) and one
  method per action that produces that literal, requiring as **subtasks** the positive
  preconditions of the action (compiled the same way, recursively) and then the action;
- `(or a b ...)` (any arity, nested): `__goal_or_<k>` with **one method per disjunct**
  (empty precondition, subtasks = that disjunct's network, parallel when it is a
  conjunction);
- `(exists (?x - T) (p ?x))` (a positive conjunction of atoms whose terms are the
  quantified variables or constants): `__goal_exists_<k>` with one typed parameter per
  quantified variable; its method regresses the body through synthetic
  `__goal_v<k>_<pred>` achiever tasks whose parameters are variables (the witness), so
  the quantifier binds it and the action is applied to it;
- `(not (atom))`, `(= a b)`, `(not (= a b))` (and `(same a b)`): **checks**, not
  achievements: `__goal_chk_<k>` with one method whose precondition is the literal
  (built through `Builder::goal`, so `=` becomes `same`) and an empty (`noop-empty`,
  inline) network.

Plain positive conjunctive goals keep the historical parallel network and names
(`__goal_<k>_<pred>`). A goal with checks is compiled to a **chain**: achievers first,
checks last, every step linked to the next. This relies on the engine expanding in
network order: a task is only pushed to the agenda once its predecessors are expanded
(`TaskNetwork::replaceTN` / `replacePrimitive` add only the successors of the replaced
task, and `dfssearch` removes a task that has predecessors in the agenda), so the checks
are evaluated on the final state. `not`/`=` inside an `or` is rejected (no sound
encoding); anything else outside the list above (`forall`, `imply`, numeric comparisons,
unknown predicates, a negated or compound formula, free variables) is an **error**
(`parte del :goal no compilable a tareas (...)`), never a silently dropped part. A
`chain` of literals in progress cuts cycles and recursion is bounded to 6 levels (what
cannot be compiled is left as a normal condition).

The compilation needs the action preconditions, so it is **only available with domains
read in HDDL**; with an HPDL domain an error is emitted explaining that there the goal
is written with `(:tasks-goal ...)`. When the problem has both `:htn` and `:goal`, the
`:htn` network is kept and the `:goal` is added in parallel as an inline check task
(precondition = the goal formula, no effect), sibling of the `:htn` tasks or of the
synthetic root task (the same encoding the HPDL translation uses): the check must hold
at the end and no warning is printed.

```bash
# domain and problem in classic PDDL/HDDL: only :goal, no :htn
./build/planner -d blocks.hddl -p problema.hddl -o plan.txt
```

### Status with the `unified_planning` IPC benchmarks

28 HDDL instances passed as they are (30 s cap): **18 solved** (17 with actions and
`2020-to-Robot`, whose plan is empty: its HTN no longer requires anything) and 10
without a plan. The same battery translated to HPDL with the support script gives the
same verdict.

Those left without a plan do not fail on reading: in the cases reviewed (Snake,
Factories-simple, Woodworking) the native frontend trace matches that of the equivalent
`.hpdl`. The problem is search: in `2020-to-Factories-simple` the recursion
(`m_get_resource` -> `construct_factory` -> `m_get_resource`) exhausts the stack; in the
`*-Learned` and `GTOHP` ones the real goal is in the flat `:goal`, which those problems
accompany with an `:htn` (and then the `:htn` wins).

The order of the guards influences the search (it is a heuristic, not semantics): with
the guards at the end Childsnack and Entertainment find no plan; with them at the
beginning, Snake loses it. It is left at the beginning, as in pandaPIparser.

To disable the HDDL frontend there is `PAPI::setHddlInput(false)`; from the command line
there is no option because detection is automatic. Warnings go to stderr with the
`(hddl)` prefix.

---

## Code structure

```
src/main.cpp                 main (CLI entry point)
src/core/                    the hexagon: what the engine needs, without knowing about files
src/input/                   input port + adapters (HPDL and HDDL frontends)
src/output/                  output port + adapters (text, XML, JSON)
src/bindings/python/         embedded Python 3 interpreter (optional, auto-detected)
third_party/flex/            FlexLexer.h (avoids depending on the libfl-dev package)
examples/                    example domains and problems
tests/fixtures/{hpdl,hddl}/  fixtures per language (ipc2020-transport/ separate)
tools/                       utilities (format_output.py, regenerate_parser.sh)
build/                       generated by CMake (ignored by git)
```

The tree is organised by **architectural role**, not by file type: headers live next to
their implementation (`.hh` + `.cpp` in the same folder).

| Package (`src/`) | Role | Contents |
|---|---|---|
| `core/common/` | core | base: terms, types, term table, symbols, meta, constants |
| `core/lang/` | core | domain language: literals, fluents, functions, axioms, `textTag` |
| `core/lang/goals/` | core | goal types (`and`, `or`, `forall`, `exists`, `imply`, `sort`, ...) |
| `core/lang/effects/` | core | effect types (`and`, `forall`, `when`, fluents, temporal) |
| `core/htn/` | core | tasks, methods and task networks |
| `core/domain/` | core | domain and problem |
| `core/planner/` | core | engine: plan, agenda (`stacknode`), causality, search ports |
| `core/planner/search/` | core (ports) | search strategy (`SearchStrategy` + `DepthFirstSearch`), open list (`Frontier`: `LifoFrontier`, `FifoFrontier`), heuristic (`Heuristic` + `ZeroHeuristic`) and `SearchConfig` |
| `core/constraints/` | core | temporal constraint network (TCNM/AC3) |
| `core/unify/` | core | term unification |
| `core/undo/` | core | undo state changes |
| `core/engine/` | core | session (`Engine`), active planning state |
| `core/debug/` | core | built-in debugger |
| `input/` | port + adapters | `papi` and `modelloader`: the loading facade and its frontend registry |
| `input/grammar/` | HPDL adapter | bison/flex grammar (`parser.yy`, `lexer.ll`) and `generated/` |
| `input/hpdl/` | HPDL adapter | HPDL lexer (`MyLexer`) |
| `input/hddl/` | HDDL adapter | native HDDL frontend (`sexp` + `hddl`) |
| `output/` | port + adapters | `PlanWriter` (text, XML, JSON), `xmlwriter` |

### Search strategy

The search algorithm is a port (`core/planner/search/searchstrategy.hh`):

- **`SearchStrategy`** (`searchstrategy.hh`): `search(Plan *)` runs the whole search
  over an already initialised plan. The `SearchStrategies` registry resolves it by name
  (`create`, `names`). Default adapter: **`DepthFirstSearch`** (`dfssearch.hh/.cpp`),
  SIADEX's historical DFS (the old `Plan::mainLoop`), byte for byte the same as before
  the port.
- **`Frontier`** (`frontier.hh`): open-list contract with the adapters `LifoFrontier`
  (default, DFS order) and `FifoFrontier` (BFS order), and its `Frontiers` registry. The
  current DFS still uses `Plan::stack` as its open list: it is also the context chain
  read by `getContext()` / `getCurrentAgenda()`, so the port is ready for the strategies
  that need it without touching the default behaviour.
- **`Heuristic`** (`heuristic.hh`): evaluation of a context (`evaluate`, 0 = no
  guidance) for future best-first / IDA*. Default adapter: **`ZeroHeuristic`**.
- **`SearchConfig`** (`searchconfig.hh`): strategy name, open list and heuristic, plus
  the usual limits and flags. `Plan::configureSearch(cfg)` resolves the names against
  the registries, injects the objects and copies the limits. `Plan` owns the injected
  objects (it frees them in its destructor or when replacing them);
  `setSearchStrategy` / `setFrontier` / `setHeuristic` accept 0 to free them.

To add a new algorithm it is enough to implement `SearchStrategy`, register it in
`SearchStrategies` (and its name in `names()`) and use the `Frontier` / `Heuristic`
ports if it needs them. `--search <name>` chooses the strategy on the command line;
`--search list` lists them and an unknown name is rejected with the list of available
ones (exit code 1, no plan). The DFS adapter accesses the `Plan` internals the loop
needs (`stack`, `stack_copy`, `tasknetwork`, `domain`, `stp`, `nodeCounter`, `TSTART`
and `solve(StackNode *)`) only through `PlanSearchAccess` (`planaccess.hh`), which is
`Plan`'s only `friend`.

The `#include`s are **qualified by role** (`#include "core/planner/plan.hh"`,
`#include "input/papi.hh"`, `#include "output/planwriter.hh"`) instead of by bare name,
so it is enough to add `src/` to the *include path*.

---

## Tests

Integration test battery (62 tests, no external dependencies), meant to detect
regressions in the build, the parser, the planning and the repo structure:

```bash
./build.sh && ctest --test-dir build --output-on-failure   # with CTest
make check                                                 # builds and runs everything
tests/run_tests.sh build/planner                           # without cmake
```

Details of what it covers (and of its known limitations) in `tests/README.md`.

---

## Known limitations

- **Exit code 0 even when there are parse errors** (or the domain file does not
  exist): `main` ends with `EXIT_SUCCESS` and, if parsing failed, there is no plan. You
  have to look at the error messages or the plan file, not the return code.

---

## Regenerating the grammar

`src/input/grammar/generated/` is versioned so that building does not require `flex` or
`bison`. So that out-of-sync parsers are not compiled, the build compares the
fingerprint of `input/grammar/parser.yy` and `input/grammar/lexer.ll` with
`grammar/generated/grammar.sha256` and aborts if they do not match.

After modifying the grammar:

```bash
sudo apt-get install -y flex bison
tools/regenerate_parser.sh
```

---

## Maintenance notes

- **Building requires no extra dependencies**: cmake + compiler, and nothing else.
- **Embedded Python interpreter (optional, auto-detected).** Needed by
  `examples/bloques.hpdl` (its `(igual ?x ?y)` function). If the Python 3 headers are
  present it is compiled; if not, it is disabled without breaking the build. It is
  controlled with `-DHPDL_PYTHON=AUTO|ON|OFF` (default `AUTO`):

  ```bash
  sudo apt-get install python3-dev          # enables the support
  cmake -S . -B build -DHPDL_PYTHON=ON      # or force it / disable it with OFF
  ```
- The embedded interpreter was ported from **Python 2.7 (EOL) to Python 3**.
- **No readline**: the code was removed, and it was dead anyway (there was a
  home-grown line reader that was already in use).
- **C++23** standard, tested with `g++ 14` (and `g++ 13`), Bison 3.8 and Flex 2.6.
- *Out-of-source* build: it leaves no `parser.cpp` / `lexer.cpp` inside the source tree.

---

## Citation

```bibtex
@inproceedings{fdez2006bringing,
  title={Bringing users and planning technology together. Experiences in SIADEX},
  author={Fdez-Olivares, Juan and Castillo, Luis and Garc{\i}a-P{\'e}rez, Oscar and Palao, Francisco},
  year={2006}
}
```
