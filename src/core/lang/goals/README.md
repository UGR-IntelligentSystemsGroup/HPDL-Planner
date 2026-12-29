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
- **Polarity.** A goal has its own `polarity` sign and `getUnifiers` receives the
  `inheritPolarity` of its parent; the effective sign is affirmed when both
  agree (an even number of `not`s). The polarity is copied on `clone()` and
  printed (`(not ...)`) and exported (`polarity="negated"`) by `print`/`toxml`.
  The negated forms are the logical negation, not a negation of each child:
  - `AndGoal` negated, `(not (and a b))` = `(or (not a) (not b))`: the children
    are evaluated as written and the negation holds when the conjunction has no
    unifier from the context (it returns one unifier, a copy of the context, and
    leaves no bindings behind, like `OrGoal` negated).
  - `OrGoal` negated, `(not (or a b))` = `(and (not a) (not b))`: every child
    must fail; one context unifier.
  - `ExistsGoal` negated, `(not (exists (?x) body))` = `(forall (?x) (not body))`:
    holds when no binding of the quantified variable satisfies the body; one
    context unifier (the same shape `ForallGoal` uses for its negated branch).
  - `ForallGoal` negated: holds when some binding of the variable is a
    counterexample; one context unifier.
  - `ImplyGoal` negated, `(not (imply a b))` = `(and a (not b))`: the antecedent
    must hold and the consequent fail under the same bindings; one context
    unifier.
  - `LiteralGoal` negated does not unify with any positive state literal (and
    leaves the negated causal link when a negated literal is found).

## Adding a goal kind

Create `mygoal.hh/.cpp` deriving from `Goal` (or `ContainerGoal`), implement
`test(State*, Unifier*, ...)`, `getTermId`, `compHasTerm`, `clone` and the
`print`/`toxml` hooks, then add the grammar rule in
`src/input/grammar/parser.yy` that constructs it.
