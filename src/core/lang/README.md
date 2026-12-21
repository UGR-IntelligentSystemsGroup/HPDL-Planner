# `src/core/lang/` — domain language

The vocabulary the model is made of: literals (predicates and fluents),
functions, axioms, the containers for goals and effects, and the text meta-tag.
The concrete goal and effect types live in the `goals/` and `effects/`
subfolders.

## Contents

| File | What it is |
|---|---|
| `literal.hh/.cpp` | `Literal`: a predicate (name id, parameters, polarity), base of goals/effects that are literals. |
| `fluentLiteral.hh/.cpp` | `FluentLiteral`: a literal evaluated as a numeric expression (also a `Literal`). |
| `fluentConstant.hh` | `FluentConstant`: a constant numeric value. |
| `fluentNumber.hh` | `FluentNumber`: a literal number value. |
| `fluentVar.hh` | `FluentVar`: a numeric variable resolved through the unifier/state. |
| `fluentOperator.hh/.cpp` | `FluentOperator`: `+ - * / abs sqrt pow` over evaluables (`Operation`). |
| `function.hh/.cpp` | `Function`: fluent function value stored in the state (also a `LiteralEffect`). |
| `axiom.hh/.cpp` | `Axiom`: a derived predicate with a goal and optional Python code. |
| `containerGoal.hh` | `ContainerGoal`: interface for goals holding subgoals (`addGoal`). |
| `containerEffect.hh` | `ContainerEffect`: interface for effects holding sub-effects. |
| `textTag.hh/.cpp` | `TextTag` and `processTextTag()`: text meta-property with parameter substitution. |
| `goals/` | Concrete goal/expression types (`and`, `or`, `forall`, `exists`, ...). |
| `effects/` | Concrete effect types (`and`, `forall`, `when`, fluent, temporal). |

## Key rules

- `Literal` is a `Header`; goals and effects extend `Literal` (so they are
  literals too) and/or `Expression`. Multiple inheritance is virtual through
  `SessionObject`, so the most-derived constructor initialises the session.
- Goals and effects are evaluated against a `State` with a `Unifier` context and
  return a `UnifierTable` (goals) or mutate the state (effects).
- Numeric expressions are `Evaluable`s and share `eval`/`evaltp`.

## Adding here

- New goal kind: add `goals/mygoal.{hh,cpp}`, derive from `Goal` (or
  `ContainerGoal`), implement `test`/`testState`/`getTermId`/`hasTerm`/`clone`,
  and teach the parser (`src/input/grammar/parser.yy`) to build it.
- New effect kind: add `effects/myEffect.{hh,cpp}`, derive from `Effect` (or
  `ContainerEffect`), implement `apply`, and wire it in the parser.
