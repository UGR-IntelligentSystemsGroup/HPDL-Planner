# `src/core/lang/goals/` — goal / expression types

The precondition and condition vocabulary. Every goal is a `Goal` (an
`Expression`) that, given a `State` and a `Unifier` context, returns the table
of unifications that satisfy it. The parser builds these from an action/method
precondition, an axiom body or a problem goal.

## Contents

| File | Type | Meaning |
|---|---|---|
| `goal.hh` | `Goal` | Abstract base: polarity, optional `TimeInterval`, `test`/`testState`. |
| `literalgoal.hh/.cpp` | `LiteralGoal` | A positive/negative predicate literal to satisfy against the state. |
| `andGoal.hh/.cpp` | `AndGoal` | Conjunction of subgoals (`ContainerGoal`). |
| `orGoal.hh/.cpp` | `OrGoal` | Disjunction of subgoals (`ContainerGoal`). |
| `forallgoal.hh/.cpp` | `ForallGoal` | `forall` over a parameter list: holds if the body holds for all bindings. |
| `existsgoal.hh/.cpp` | `ExistsGoal` | `exists` over a parameter list. |
| `implyGoal.hh/.cpp` | `ImplyGoal` | Implication between two goals. |
| `comparationGoal.hh/.cpp` | `ComparationGoal` | Numeric comparison (`Comparator`, `Compare`) between `Evaluable`s. |
| `boundGoal.hh/.cpp` | `BoundGoal` | Temporal bound condition on a time point. |
| `cutgoal.hh` | `CutGoal` | Prunes alternatives in a search branch. |
| `printGoal.hh` | `PrintGoal` | Debug/print condition over parameters. |
| `sortgoal.hh` | `SortGoal` | Orders a parameter list by a criterion (`SortType`, `CriteriaF`). |

## Key points

- `AndGoal::isAndGoal()` and `OrGoal::isOrGoal()` are **not** `const` in this
  codebase (they do not override the `const` `Expression` ones), so walking a
  precondition by pointer type can lose the conjunction: use `dynamic_cast` or
  the non-const accessors when traversing.
- Goals compose: a `Goal` returns a `UnifierTable`; containers combine the
  tables of their children.
- `Goal` objects are session objects: construct them with the `Engine *`.

## Adding a goal kind

Create `mygoal.hh/.cpp` deriving from `Goal` (or `ContainerGoal`), implement
`test(State*, Unifier*, ...)`, `getTermId`, `compHasTerm`, `clone` and the
`print`/`toxml` hooks, then add the grammar rule in
`src/input/grammar/parser.yy` that constructs it.
