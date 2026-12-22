# `src/core/engine/` — Engine session

The session object that replaced the process-wide globals of the old parser
(domain interface, error stream, id counter, parser API pointer and current
plan). An `Engine` owns one loaded model, its error stream, its plan and its id
counter, and the model objects it creates point back to it through
`SessionObject`. Two `Engine`s can coexist in one process.

## Contents

| File | Type | Meaning |
|---|---|---|
| `engine.hh/.cpp` | `Engine` | Session: owns/creates `TermTable`, `PAPI`, `Domain`, `Problem`, `Plan`; `loadDomain/loadProblem/parse` delegate to PAPI and adopt the model; `takeId`, `err()`, `createPlan()`. |
| `engineDomain.cpp` | `Engine` methods | Domain read/write API used by the Python bindings and the debugger (`getTypes`, `getPredicates`, `getTasksNames`, `getName`, `printDomain`, ...). |
| `sessionobject.hh` | `SessionObject` | Virtual base (`Engine *engine`) of every model/undo/planner object; diamonds (a `Task` is `Expression` and `Header`) still keep exactly one `Engine *`. |

## Key points

- `Engine` is the owner: the `TermTable` and model it adopts are freed in its
  destructor; `PAPI` only lends the pointers. The `Plan` is **not** freed there
  yet (its destructor touches terms already collected from the term table, a
  known open issue).
- `SessionObject` uses **virtual** inheritance on purpose; only the most-derived
  constructor initialises `SessionObject(engine)`, intermediate constructors
  just forward the pointer.
- `Engine::getCurrentPlan()` / `setCurrentPlan()` is the replacement for the
  old current-plan global; `errStream()` is the replacement for the old error
  stream global.
- History: this is F1 of the hexagonal refactor (remove global state) and F3
  (explicit `Engine *` through grammar, parser, planner, debugger). The old
  active-session bridge header is gone; the invariant tests `sin_bridge` and
  `layout` protect it.

## Adding here

A new process-wide resource belongs on `Engine` (constructor/destructor
ownership), not in a file-static. Pass `Engine *` explicitly down the call
chain; never reintroduce a global accessor.
