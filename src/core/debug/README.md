# `src/core/debug/` — integrated debugger

An interactive debugger that runs inside the search. With `-g`, `main.cpp`
creates a `Debugger` (which is a `Selector` subclass) and installs it with
`plan->setSelector(debugger)`, so it sits at every backtracking decision and
can stop at breakpoints and inspect or steer the state.

## Contents

| File | Type | Meaning |
|---|---|---|
| `debugger.hh/.cpp` | `Debugger` | `Selector` + `SessionObject`: prompt and command loop, breakpoints (`setBreakpoint`, `enableBreakpoint`, `disableBreakpoint`, `testBreakpoints`), state/agenda/plan/term-table printing, `eval` goal, `apply` effect, `selectFromAgenda`/`selectTask`/`selectMethod`/`selectUnification` overrides, graph viewer hooks (`dotPath`, `viewerCommand`). |

## Key points

- Because it derives from `Selector`, enabling the debugger replaces the
  default branching policy (`Selector`): it can both inspect and choose what the
  search does next.
- It reads the current `Plan`, `StackNode`, `State`, `TaskNetwork` and
  `CausalTable`; it does not own them.
- `setFReadLine` injects the line reader so the debugger shell can be driven
  non-interactively in tests; it includes `input/hpdl/MyLexer.hh` for its
  command tokenizer.
- Diagnostics go through the session error stream (`SessionObject::errStream`).

## Adding here

New commands go in the `Debugger` command handling in `debugger.cpp`; keep the
debugger out of normal runs (only instantiated for `-g`) so search performance
is unaffected.
