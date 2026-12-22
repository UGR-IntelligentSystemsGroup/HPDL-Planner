# `src/core/domain/` — Domain and Problem

The model of one planning task, independent of any input language. A `Domain`
holds the type hierarchy, predicates, actions (primitive tasks), compound tasks
with their methods, axioms and fluents; a `Problem` holds the objects, the
initial state, the goal task network and its metainfo. Frontends (`src/input/`)
fill these two objects; the planner (`src/core/planner/`) consumes them.

## Contents

| File | Type | Meaning |
|---|---|---|
| `domain.hh/.cpp` | `Domain` | Types, `LiteralTable` (predicates), `TaskTable` (tasks), `AxiomTable`, fluent/function tables, type relations; add/lookup API used by the parsers. |
| `problem.hh/.cpp` | `Problem` | Objects, initial `State`, initial goal `TaskNetwork`, name, metainfo; delegates to its `Domain`. |

## Key points

- `Domain` is the single source of truth for symbol tables: predicates and
  tasks are stored in `std::unordered_multimap` keyed by name id (`LiteralTable`,
  `TaskTable`) — iteration order there is search order, so do not swap the
  container casually.
- `Domain` also keeps `TypeRelations`, `LDictionary` and the fluent tables.
- `Problem` owns its initial `State` and the goal `TaskNetwork` (the
  `(:tasks-goal ...)` / `(:htn ...)` of the input, or the `:goal` compiled by
  the HDDL frontend).
- Both are `SessionObject`s: constructed with the `Engine *` that owns them.

## Who depends on it

`core/planner/` (`Plan`, `State`), `core/htn/` (tasks reference the domain),
`input/` (frontends build it) and `core/engine/engineDomain.cpp` (model
inspection API). `Domain` and `Problem` must not depend on `input/`'s grammar.

## Adding here

New model-level attributes (types, relations, tables) are added to `Domain`;
the corresponding parser rules go in `src/input/grammar/parser.yy` for HPDL and
`src/input/hddl/hddl.cpp` for HDDL.
