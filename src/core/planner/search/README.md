# `src/core/planner/search/` — search ports

The seam between `Plan` and the search algorithm. `Plan::solve()` initialises
the model, state and temporal network and then hands the whole search to the
configured `SearchStrategy`; the algorithm decides which context to expand,
when to backtrack and when the search is over. `Plan` exposes only the few
internals an adapter needs through `PlanSearchAccess`.

## Contents

| File | Type | Meaning |
|---|---|---|
| `searchstrategy.hh/.cpp` | `SearchStrategy`, `SearchStrategies` | Algorithm port (`name()`, `search(Plan*)`) and its registry/factory by name (`create`, `names`). |
| `dfssearch.hh/.cpp` | `DepthFirstSearch` | Default adapter (`"dfs"`): the historical `Plan::mainLoop()` loop, moved verbatim. |
| `frontier.hh/.cpp` | `Frontier`, `LifoFrontier`, `FifoFrontier`, `Frontiers` | Open-list port (`push`/`pop`/`empty`/`size`) with LIFO and FIFO adapters and a registry. |
| `heuristic.hh/.cpp` | `Heuristic`, `ZeroHeuristic`, `Heuristics` | Node-evaluation port (`evaluate(plan, context)`, 0 = no guidance); default `"zero"`. |
| `searchconfig.hh` | `SearchConfig` | Value object: strategy/frontier/heuristic names plus limits and flags (defaults `dfs`/`lifo`/`zero`, no limits). |
| `planaccess.hh/.cpp` | `PlanSearchAccess` | The only `friend` of `Plan`: narrow accessors to `stack`, `stack_copy`, `tasknetwork`, `domain`, `stp`, `plan`, `expand`, `nodeCounter`, `startTime`. |

## Rules

- `SearchStrategy` is the algorithm; `Selector` (`core/planner/selector.hh`) is
  the branching policy inside a context — do not conflate them.
- `Plan` **owns** the injected strategy/frontier/heuristic (setter deletes the
  previous, destructor frees, `0` releases). `setSelector` is non-owning.
- DFS still uses `Plan::stack` as its open list (it is also the context chain
  read by `getContext()`/`getCurrentAgenda()` and the tree copy), so
  `LifoFrontier` is detached: a new algorithm that wants a real open list is
  where migrating off `Plan::stack` gets decided.
- CLI: `--search <name>` (default `dfs`; `--search list` lists names; unknown
  names are rejected listing the available ones).

## Adding an algorithm

1. Add `mysearch.hh/.cpp` implementing `SearchStrategy` in this folder.
2. Register it in `SearchStrategies::create()` (and add its name to
   `names()`) in `searchstrategy.cpp`.
3. Use `PlanSearchAccess` for anything beyond the public `Plan` API; use the
   `Frontier`/`Heuristic` ports if the algorithm needs them.
4. Add a test to `tests/run_tests.sh` + `CMakeLists.txt`.
