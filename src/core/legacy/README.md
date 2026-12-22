# `src/core/legacy/` — dead code kept for reference

Code that is no longer part of the planner but is kept so the historical
behaviour can be consulted. It exists in the tree only for reference: nothing
in the build uses it, no live path calls it.

## Contents

| File | Type | Meaning |
|---|---|---|
| `constraints/tcnm-pc2.hh/.cpp` | `STP` (PC2) | Path-consistency temporal network variant (PC2). |
| `constraints/tcnm-pc2-cl.hh/.cpp` | `STP` (PC2-CL) | PC2 with chronological list. |
| `planner/replan.hh/.cpp` | `RePlan` | Incremental repair/selection over `oldDecisions`; no caller in `src/`. |
| `planner/oldDecision.hh/.cpp` | `OldDecision` | Stored decision used by `RePlan`. |

## Build status

- `constraints/tcnm-pc2.cpp` and `tcnm-pc2-cl.cpp` are **explicitly excluded**
  from the CMake sources (see `CMakeLists.txt`); the headers are still included
  by `core/lang/effects/timeLineLitEffect.cpp`, `core/planner/plan.cpp` and
  `stacknode.cpp` only for the `STP` type/guards, but the active propagation
  network is the AC3 one in `core/constraints/` (`USE_AC3`).
- `planner/oldDecision.cpp` and `replan.cpp` are **explicitly excluded** from the
  CMake sources as well: they had no caller (`RePlan` was never wired into the
  search), so the binary carries none of their symbols.

## Adding here

Don't. This folder is a reference archive: new work goes in `core/constraints/`
or `core/planner/search/`. If a file here is still reachable from live code
(only the PC2 headers' `STP` declaration is), leave it alone unless removing the
dead reference too.
