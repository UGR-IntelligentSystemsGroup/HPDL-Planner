# `src/core/constraints/` — temporal constraint network

The Simple Temporal Network (STN) behind temporal planning. It tracks the time
points of a plan and propagates bounds so that ordering, durations and time
windows stay consistent; it is the temporal network that `Plan` allocates only
for timed domains (`:duration`), and the one `-x` renders in XML.

## Contents

| File | Type | Meaning |
|---|---|---|
| `tcnm.hh` | forward decl | `class STP;` — the single forward declaration that `stacknode.hh` and other headers include so they do not pull the whole network. |
| `tcnm-ac3.hh/.cpp` | `STP` | Temporal constraint network with **AC3** propagation: bounds matrix, add-constraint, backtracking undo, consistency check. |
| `timeInterval.hh/.cpp` | `TimeInterval` | A `[start, end]` time interval (with tolerance), attached to goals/effects and literals. |
| `timeStamped.hh` | `TimeStamped` | Mixin giving a `TimeInterval` to a literal effect / fluent effect. |

## Build status

- `CMakeLists.txt` defines `USE_AC3` for the planner target, so `Plan`,
  `StackNode` and `timeLineLitEffect.cpp` include `tcnm-ac3.hh` under
  `#ifdef USE_AC3`. The PC2 variants live in `core/legacy/constraints/` and their
  `.cpp` files are excluded from the build.
- `STP` is the type of `Plan::stp`; the plan's schedule is read from the
  earliest start times of the STP. There is no makespan optimiser — the first
  plan found is scheduled at earliest times.

## Adding here

A new propagation network is a `STP`-compatible class compiled under its own
`#ifdef` in this folder (as AC3 is under `USE_AC3`), then selected from `Plan`.
Do not build the legacy PC2 files: they are an archive.
