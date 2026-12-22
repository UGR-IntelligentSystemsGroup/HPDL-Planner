# `src/core/lang/effects/` — effect types

The action/method effect vocabulary. Every effect is an `Effect` (an
`Expression`) that, given a `State`, a `Unifier` context and an undo vector,
mutates the state and records enough on the undo log to backtrack it.

## Contents

| File | Type | Meaning |
|---|---|---|
| `effect.hh` | `Effect` | Abstract base: `apply(State*, VUndo*, Unifier*)`, predicates (`isAndEffect`, ...). |
| `literaleffect.hh/.cpp` | `LiteralEffect` | Adds or deletes a literal (also a `Literal`, `TimeStamped`). |
| `andEffect.hh/.cpp` | `AndEffect` | Conjunction of effects (`ContainerEffect`). |
| `foralleffect.hh/.cpp` | `ForallEffect` | `forall` over parameters: applies the body for every binding. |
| `wheneffect.hh/.cpp` | `WhenEffect` | Conditional effect: `when` condition then effect. |
| `fluentEffect.hh/.cpp` | `FluentEffect` | Numeric assignment/update of a fluent (`FOperation`, `TimeStamped`). |
| `timeLineLitEffect.hh/.cpp` | `TimeLineLiteralEffect` | Timed literal effect (timeline / temporal domain support). |

## Key points

- `apply()` both changes the state and pushes undo records: a fully reverted
  branch must leave the state as before.
- `FluentEffect` and `LiteralEffect` carry a `TimeStamped` time interval for
  temporal domains; the `STP` in `core/constraints/` is the temporal network.
- As with goals, `AndEffect::isAndEffect()` is not `const`; prefer
  `dynamic_cast` when walking nested effects through a `const` pointer.
- Effects are also used by the PDDL `:goal` compiler (`src/input/hddl/`), which
  reads action preconditions and effects.

## Adding an effect kind

Create `myEffect.hh/.cpp` deriving from `Effect` (or `ContainerEffect`),
implement `apply`, `clone`, `print`/`toxml` and the `is*Effect()` predicates,
then add the grammar rule in `src/input/grammar/parser.yy`.
