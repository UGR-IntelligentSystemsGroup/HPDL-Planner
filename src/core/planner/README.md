# `src/core/planner/` — the search engine

The planning process itself: `Plan` owns the search state (agenda stack, task
network, partial plan, temporal network, limits, statistics), `State` is the
world state, `StackNode` the context frames of the agenda, `Causal`/
`CausalTable` the causal links between tasks, `Selector` the branching policy
at the four backtracking points, and `controlrules` the `(! ...)` / `(:random)`
control rules. The search algorithm is plugged in from `search/`.

## Contents

| File | Type | Meaning |
|---|---|---|
| `plan.hh/.cpp` | `Plan` | Owns `stack`, `tasknetwork`, `plan` (`TPlan`), `stp`, limits/flags, statistics; `solve()` runs the configured `SearchStrategy`; `printPlan`, `toxml`, `getStatistics`. Branch cycle pruning (`isRepeatedInBranch` in `plan.cpp`). |
| `stacknode.hh/.cpp` | `StackNode` | One agenda context frame: pending tasks, methods, unifiers, undo list, offspring, causal links. |
| `state.hh/.cpp` | `State` | Set of literals (hash table) with add/remove and unification lookups; the world state. |
| `causal.hh/.cpp` | `Causal` | A causal link between a producer effect and a consumer literal (`Protection`). |
| `causalTable.hh/.cpp` | `CausalTable` | Double hash table of causal links per task (produced/consumed). |
| `selector.hh/.cpp` | `Selector` | Branching policy: `selectFromAgenda`, `selectTask`, `selectMethod`, `selectUnification` (default returns constants; subclass to change). |
| `controlrules.hh/.cpp` | `Controlrules` | Interprets `(! ...)` / `(:random ...)` control rules in the domain. |
| `expansiontree.hh/.cpp` | `ExpansionTree` | Post-mortem decomposition tree of a solved plan (`-t`). |
| `search/` | ports | Search algorithm (`SearchStrategy` + `DepthFirstSearch`), `Frontier`, `Heuristic`, `SearchConfig`, `PlanSearchAccess`. |

## Key points

- `Plan` is owned by `Engine::createPlan()` and is the sole friend of
  `PlanSearchAccess`, which exposes the few internals the DFS adapter needs
  (`stack`, `stack_copy`, `tasknetwork`, `domain`, `stp`, `nodeCounter`,
  `expand`, `startTime`).
- `Plan` owns the injected strategy/frontier/heuristic (setter deletes the
  previous, destructor frees, `0` releases); `setSelector` is **non-owning** —
  do not confuse the two ownership rules.
- `Selector` is **not** the search algorithm: it is the branching policy inside
  one context. New algorithms go in `search/`.
- `FLAG_*` fields on `Plan` are the historical CLI limits
  (`FLAG_EXPANSIONS_LIMIT`, `FLAG_DEPTH_LIMIT`, `FLAG_TLIMIT`, `FLAG_VERBOSE`,
  `FLAG_TREE`); `SearchConfig` is the value-object seam that copies them.
- The term table grows until a backtrack (`LIMIT_GARBAGE`): a search that only
  descends grows memory by ~1 KB per node.

## Adding here

- New search algorithm → `search/` (see its README).
- New branching policy → subclass `Selector` and hand it to `Plan`.
- New planner-state metric → collect it in `Plan` and expose it through
  `PlanStatistics` (`src/output/planwriter.hh`).
