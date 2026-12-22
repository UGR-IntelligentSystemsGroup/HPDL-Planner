# `src/core/` — the hexagon

Everything the planner engine needs to work on a model, with no knowledge of
files, command-line flags, output formats or input languages. The model
(`Domain`, `Problem`, tasks, literals, goals, effects) and the search (`Plan`,
`State`, causal links, unification, temporal network, undo log) live here. An
input frontend (`src/input/`) only has to fill `Domain`/`Problem`; an output
adapter (`src/output/`) only reads a solved `Plan`.

## Subsystems

| Folder | Responsibility |
|---|---|
| `common/` | Base types: `Term`, `Type`, `TermTable`, symbol classes, `ParameterContainer`, `Header`, `Meta`/`Tag`, constants, clock, evaluable/expression/unifiable interfaces. |
| `lang/` | Domain language: `Literal`, `Fluent*`, `Function`, `Axiom`, `TextTag`, plus `goals/` and `effects/`. |
| `htn/` | HTN model: `Task`, `CompoundTask`, `PrimitiveTask`, `TaskHeader`, `Method`, `TaskNetwork`. |
| `domain/` | `Domain` (types, predicates, actions, tasks, methods, axioms) and `Problem` (objects, initial state, goal task network, metainfo). |
| `engine/` | Session: `Engine` owns the model, error stream, plan and id counter; `SessionObject` is the virtual base pointing to its `Engine`. |
| `planner/` | The search: `Plan`, `StackNode`, `State`, `Causal`/`CausalTable`, `Controlrules`, `ExpansionTree`, `Selector`, and the `search/` ports. |
| `constraints/` | Temporal constraint network: `STP`/TCNM with AC3 propagation, `TimeInterval`, `TimeStamped`. |
| `unify/` | Unification of terms (`unify`, `unifier`, `unifierTable`). |
| `undo/` | Backtracking undo log (`UndoElement` and the `undo*` change records). |
| `debug/` | Integrated debugger (`Debugger`, used by `-g`). |
| `legacy/` | Dead code kept for reference; not built. |

## Dependency direction

- `common/` is the bottom layer; `lang/` builds on it; `htn/` builds on `lang/`;
  `domain/` holds `htn/` objects; `planner/` drives a `Domain` + `Problem`.
- Lower layers may include higher-level interfaces they are parameterised by
  (e.g. `Expression` is a `Unifiable`, a `Task` is both `Expression` and
  `Header`), so the graph is a lattice rather than a strict chain.
- `core/` must not know about files or formats. It does not include CLI parsing
  or `main.cpp`; the plan is rendered by `output/planwriter` or by the `toxml`
  methods of the model objects.
- `input/` depends on `core/`; `core/` must never depend on `input/`'s
  language-specific frontends.

## Adding code here

Pick the folder by role: a new goal kind goes in `lang/goals/`, a new effect
kind in `lang/effects/`, a new search algorithm in `planner/search/` (see that
folder's README), a new domain primitive in `common/`. Keep headers next to
sources and include them as `core/<subsystem>/<file>.hh`.
