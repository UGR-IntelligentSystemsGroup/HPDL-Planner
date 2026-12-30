# `src/input/hddl/` — native HDDL frontend

Reads IPC `.hddl` domain/problem files directly, with no translation to HPDL
and no `pandaPIparser`. It is a two-layer frontend: `sexp` reads the
parenthesised text into a generic S-expression tree, and `hddl` walks that tree
and **builds `Domain`/`Problem` through the same model API the HPDL grammar
uses**. Typing is native (no flattened `type_member_*` predicates needed).

## Contents

| File | Type | Meaning |
|---|---|---|
| `sexp.hh/.cpp` | `Node`, functions | Generic S-expression reader: `parse(text, forms, error)`, `atom`/`list` builders, `head`, `dump`, `lower`. Language-independent. |
| `hddl.hh/.cpp` | `looksLike`, `DomainInfo`, `Diagnostics`, `Builder` | HDDL frontend: `looksLike(text)` decides if the text is HDDL; `loadDomain`/`loadProblem` fill the model; compiles `(:goal ...)` into a task network. |

## What the frontend builds

- `(:task t :parameters ...)` + root `(:method ...)` → `CompoundTask` + `Method`s;
  `:ordered-subtasks` → sequential network, `:subtasks` + `:ordering` → partial
  order (`(< id1 id2)` and `(id1 < id2)` are both read), `:subtasks` without order
  → parallel; method without subtasks → empty inline `noop-empty` action (the
  `-t` tree prints it as `:inline`, the same lines the HPDL frontend prints for
  its inlines: `(:inline ())` in the method network and `:action (:inline)` in
  the task list).
- A method's `:constraints` are one more conjunct of the method precondition, after
  its own precondition (where `pandaPIparser` writes them). The constraint
  language is the whole **boolean** goal description: `and`, `or`, `not` of
  anything (`not (or ...)`, `not (and ...)`, `not (exists ...)`,
  `not (forall ...)`, `not (= ...)`, `not (typeof ...)`), `imply`, `exists`,
  `forall`, `=`, predicate atoms and the comparisons (`<`, `<=`, `>`, `>=`,
  `!=`), all built through `Builder::goal` (so `not` flips the polarity of the
  goal). `(typeof ?v - T)` is the only HDDL-specific form: it becomes the
  `(type_member_<T> ?v)` literal (negated when the constraint is), in any
  position of the formula.
- `:when` and `:forall` effects of an action are the engine's `WhenEffect` and
  `ForallEffect`. `Builder::effect` recurses: the condition of a `:when` is a goal
  built with `Builder::goal` in the action's variable scope and its body is another
  effect (`and` of literals included); a `:forall` adds its typed variables to the
  `ForallEffect` (the same `quantifiedVariables` helper the `forall`/`exists` goals
  use) and builds the body effect. Both nestings are built: `:when` inside `:forall`
  (which the HPDL grammar accepts too) and `:forall` inside `:when` (which the HPDL
  grammar does **not** accept: its `cond_effect` only admits literal effects, so that
  nesting only comes from HDDL). HDDL corpora often omit `:conditional-effects` from
  `:requirements`: the file is not rejected, the effects are built and one warning per
  kind is printed (`uso de :when sin declarar :conditional-effects`,
  `uso de :forall en efecto sin declarar :conditional-effects`).
- A constant in the `:task` head, `(:task (t c))`, adds `(same ?atParam c)` to the
  method precondition and binds the matching method parameter to the task parameter;
  a method parameter whose sort is narrower than the task parameter's adds a
  `(type_member_<sort> ?atParam)` guard at the start of the precondition and the
  task parameter variable is specialized to that narrower sort, so the subtasks
  unify with its actions. The `.hddl` `:types` section keeps every parent of a
  type (several declarations for the same subtype and `(either ...)` lists), and
  the `type_member_<T>` facts follow the full domain hierarchy. The declared-name
  fallback for a method parameter only applies when the `:task` head
  carries a constant at that position; otherwise a method parameter named like a
  declared task parameter is a method local (as in colouring's `next_line`).
- `(:htn :tasks ...)` → the problem's goal task network. Its `:constraints C`
  hold when the initial network is chosen; they are encoded as the precondition
  of the only method of a synthetic root compound task `hddl_root` whose
  subtasks are the `:htn` network, and the goal network is the single task
  `(hddl_root)`. The `:htn :parameters` are the locals of that method (type
  guards included), so `C` and the network resolve their variables in the same
  scope; the synthetic root is built the same way when the `:htn` has
  `:parameters` and no `:constraints` (the method precondition is just the type
  guards of those parameters).
- `(:goal ...)` → compiled by regression into a task network: `__goal_<k>_<pred>` for
  ground positive atoms, `__goal_or_<k>` (one method per disjunct) for `or`,
  `__goal_exists_<k>` (typed parameters, variable achievers `__goal_v<k>_<pred>` for the
  witness) for `exists`, and `__goal_chk_<k>` check tasks (precondition only, empty
  network) for `not` and object equality. Plain positive goals keep the parallel
  network; a goal with checks is chained achievers-then-checks. Requires the domain to
  have been read as HDDL (it needs action preconditions). When the problem has both
  `:htn` and `:goal`, the `:htn` network is kept and the goal is added to the goal
  network at the outer level, in parallel with the network tasks (or with the synthetic
  root task), as an inline primitive task whose precondition is the goal formula and
  with no effect, the same encoding the HPDL translation uses; the ignore warning is
  gone and the goal has to hold at the end.
- Numeric fluents as the HPDL grammar builds them: `(:functions ...)` → `PyDefFunction`
  with typed parameters (value type `number` by default, `- T` or `- (either ...)`
  honoured, duplicate name+arity is `Conflicting function definition`), numeric
  expressions → `Evaluable` trees (`FluentNumber`, `FluentVar`/`FluentConstant`,
  `FluentOperator` for `+ - * / :pow :abs :sqrt`, `FluentLiteral` for a function
  application with typed arguments), comparisons → `ComparationGoal` (in preconditions,
  method `:constraints` and the `:htn :constraints`), `increase`/`decrease`/`assign`/
  `scale-up`/`scale-down` → `FluentEffect` and `(= (f ...) n)` in `:init` → the engine
  `Function`. HDDL declares `:numeric-fluents`/`:fluents` in `:requirements` and the
  frontend does not validate requirements (the engine has no flag for them).
- `(:derived (q ?x - T) <goal>)` → the engine `Axiom` keyed by the id of the declared
  predicate `q`, with its typed parameters and the body built through `Builder::goal`
  (the whole goal language, numeric comparisons included). An undeclared predicate is an
  error (`predicado no declarado: ...`), as is a head that matches no declared literal
  (`(1) No matching predicate`).
- `(:durative-action a :parameters ... :duration D :condition C :effect E)` builds the
  same `PrimitiveTask` as `:action` plus the grammar's `durative_action_def` pieces:
  - `:duration` -> `setTConstraints`, the `sdur_constraint` list `(= ?duration e)`,
    `(<= ...)`, `(>= ...)`, `(< ...)`, `(> ...)` (`?start`/`?end` variants too), inside
    `(and ...)` or `()` (empty), over the numeric `Evaluable` of `e` (`FluentNumber`,
    arithmetic, `FluentLiteral`); the operators are the `*_DUR`/`*_START`/`*_END`
    constants of `core/htn/primitivetask.hh`;
  - `:condition` -> `setPrecondition`, where `(at start G)`, `(at end G)`,
    `(over all G)` and `(between t1 and t2 G)` build the inner goal through
    `Builder::goal` and attach a `TimeInterval` (`Goal::setTime`) with `ATSTART`/`ATEND`
    (or the number) as `FluentNumber`, the grammar's `timed_goal`/`time_specifier`;
  - `:effect` -> `setEffect`, where `(at start e)`, `(at end e)` and `(at <n> e)` are the
    literal or `FluentEffect` of `e` with `setTime` (`TimeStamped`), the grammar's
    `timed_effect`; an `(and ...)` nests them. A timed body that is not a literal or a
    numeric effect (`(at end (and ...))`, `:when`, `:forall`) is an error.
  - The domain is marked temporal: `:durative-actions`/`:timed-initial-literals` in
    `:requirements` (or a durative action / timed initial literal read) calls
    `Domain::addRequirement(":durative-actions")`, which sets `Domain::isTimed()`.
  - Timed wrappers are only recognised in a durative action's `:condition`/`:effect` and
    in `:init`; the predicate `at` of the corpus (`(at ?x - locatable ?v - location)`) is
    told apart by shape (`kids[1]` is `start`, `end` or a number and `kids[2]` a list),
    so `(at ?x ?l)` stays a literal.
- `(:init (at 5 (p o1)))` -> the literal with `setTime(new FluentNumber(engine, 5))`;
  `(:init (between t1 and t2 [and every g] (p o1)))` -> a `TimeLineLiteralEffect` with
  `setInterval(t1, t2)` and `setGap(g)` (the grammar's `init_el` timed branches).
- Two engine requirements injected, not syntax: `(type_member_<type> ?v)` guards
  at the start of the precondition (plus their `:init` facts) and
  `(= ?a ?b)` → `(same ?a ?b)`.

## Warnings (dropped, with a message on stderr prefixed `(hddl)`)

A constraint (of a method or of the problem's `:htn`) whose form is outside the
boolean condition language — a conditional effect `when ...`, a numeric
function, an undeclared predicate, a malformed node — is dropped with
`restriccion no soportada, se omite: <dump>`. Also: an `:ordering` relation with
conditional effects `:when` in an `:action`. `:when`/`:forall` effects used without
declaring `:conditional-effects` warn once per kind (`uso de :when sin declarar
:conditional-effects`, `uso de :forall en efecto sin declarar
:conditional-effects`) instead of being rejected.

Nothing is dropped in silence. A top-level section of the domain outside the set the
frontend reads (`:requirements`, `:types`, `:constants`, `:predicates`, `:functions`,
`:derived`, `:action`, `:durative-action`, `:task`, `:method`) warns `seccion del dominio
no soportada, se omite: <dump>`: a domain `:constraints` or an invented section.
Every keyword field a section does not read is reported: a method `:effect` (the SHOP2 pre-effect) warns `metodo m: efecto de
metodo no soportado, se omite: <dump>`, `:causal-links` warns `metodo m:
:causal-links no soportado, se omite`, and any other field outside the known set
of `:action` (`:parameters`, `:precondition`, `:effect`), `:method` (`:task`,
`:parameters`, `:precondition`, `:constraints`, `:subtasks`,
`:ordered-subtasks`, `:ordered-tasks`, `:tasks`, `:ordering`), `:task`
(`:parameters`) or the problem's `:htn` (`:parameters`, `:constraints`,
`:tasks`, `:subtasks`, `:ordered-subtasks`, `:ordered-tasks`, `:ordering`) warns
`campo desconocido, se omite: <key> <dump>`. An unknown problem section
(`:metric`, ...) warns `seccion del problema no soportada, se omite: <dump>`.

An empty `:ordering ()` (or `(and)` with no relations) is an empty order, not a malformed one: it makes no link and does not warn. `:ordering con forma desconocida, se omite: <dump>` is only for a value that is neither `and` nor a relation or for a child of `and` that is not a relation.

A method carrying `:ordered-subtasks` (or `:ordered-tasks`) **and**
`:subtasks`/`:ordering`/`:tasks` is an error (`metodo m: :ordered-subtasks y
:subtasks a la vez`): HDDL makes them alternatives and preferring the ordered
section would plan a network the file does not describe. No `.hddl` of the
PDDLDomains catalog (1438 files) mixes both forms.

## Errors in the `:goal`

A part of the `:goal` outside the compiled language is an **error**, not a
warning: `parte del :goal no compilable a tareas (<reason>): <dump>` (the
supported language: positive atoms, `or`, `exists` over a positive
conjunction, `not` of an atom, object equality). The old
`parte del :goal no compilable a tareas, se omite: <dump>` warning is gone, so
no goal section is silently weakened.

## Adding here

Extend the `Builder` in `hddl.cpp` for new HDDL syntax; keep `sexp.{hh,cpp}`
language-agnostic. `looksLike()` is the only content test the loader registry
uses (`input/modelloader.cpp`).
