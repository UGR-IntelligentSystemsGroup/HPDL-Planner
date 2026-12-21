# `src/` — planner source tree

This is the whole planner implementation. The tree is split by **architectural
role**, not by file type, and every package's headers (`.hh`) live next to their
implementation (`.cpp`). The include root is `src/`, so `#include` always names
the role: `#include "core/planner/plan.hh"`, `#include "input/papi.hh"`,
`#include "output/planwriter.hh"`.

```
src/
├── main.cpp        command-line entry point (options, wiring, plan output)
├── core/           the hexagon: the planner itself, knows nothing about files
│   ├── common/       base types (terms, types, symbol tables, expressions)
│   ├── lang/         domain language (literals, fluents, goals, effects, axioms)
│   ├── htn/          HTN model (tasks, methods, task networks)
│   ├── domain/       Domain and Problem
│   ├── engine/       Engine session (model ownership, error stream, ids)
│   ├── planner/      Plan, State, causal links, search ports (`search/`)
│   ├── constraints/  temporal constraint network (STN, TCNM/AC3)
│   ├── unify/        unification
│   ├── undo/         backtracking undo log
│   ├── debug/        integrated debugger (`-g`)
│   └── legacy/       dead code kept for reference (not built)
├── input/          input port + adapters (PAPI facade, ModelLoader registry,
│                   HPDL grammar, native HDDL frontend)
├── output/         output port + adapters (PlanWriter, XmlWriter)
└── bindings/       optional embedded Python 3 bindings (`python/`)
```

## Role split

| Role | Directories | Rule |
|---|---|---|
| Hexagon core | `core/` | Owns the model and the search. Must not know about files, CLI flags or output formats. |
| Input port | `input/` | The only code that turns text into a `Domain`/`Problem`. Depends on `core/`; `core/` must not depend on it. |
| Output port | `output/` | Renders a solved `Plan` as text, XML or JSON on a stream. |
| Bindings | `bindings/` | Optional embedded interpreter for Python-defined functions in HPDL domains. |
| Entry point | `main.cpp` | Parses the CLI, builds an `Engine`, loads the model, configures the search and writes the plan. |

## Key types

- `Plan` (`core/planner/plan.hh`) — `solve()` runs the search through the configured
  `SearchStrategy` (`core/planner/search/`); the branching policy at the four
  backtracking points is the `Selector` (`core/planner/selector.hh`).
- `Engine` (`core/engine/engine.hh`) — owns the loaded `Domain`, `Problem`,
  `TermTable`, error stream and id counter; every model object is a `SessionObject`
  pointing back to its `Engine`.
- `PAPI` (`input/papi.hh`) — loader facade; `ModelLoaderRegistry`
  (`input/modelloader.hh`) picks the frontend (HDDL or HPDL) by file content.
- `PlanWriter` (`output/planwriter.hh`) — `TextPlanWriter`, `XmlPlanWriter`,
  `JsonPlanWriter`.

## Conventions

- New headers go next to their `.cpp` in the folder whose role they fit.
- Includes are role-qualified (`core/...`, `input/...`, `output/...`); a bare
  `#include "parser.hh"` is the only exception (generated grammar, resolved via
  the include path).
- Nothing under `core/` may include CLI or formatting code; output goes through
  `PlanWriter` or the `toxml`/`print` hooks the model already exposes.
