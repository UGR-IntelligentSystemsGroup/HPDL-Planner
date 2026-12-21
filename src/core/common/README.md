# `src/core/common/` — base types

The bottom layer of the hexagon: the types every other subsystem is built on.
Terms (constants and variables), user-defined types, the term table that
interns them, the parameter container that holds a symbol's argument list, and
the abstract interfaces for anything that can be printed, evaluated,
unified or compared.

## Contents

| File | What it is |
|---|---|
| `term.hh` | `Term`: abstract base of constants and variables (id, types, print/clone). |
| `constantsymbol.hh/.cpp` | `ConstantSymbol`: a named constant with its types. |
| `variablesymbol.hh/.cpp` | `VariableSymbol`: a planning-time variable bound by unification, with type/value undo support. |
| `type.hh/.cpp` | `Type`: user-defined type with a sub/supertype hierarchy (`vctype`). |
| `termTable.hh/.cpp` | `TermTable`: interns constants and variables per session; garbage limit (`LIMIT_GARBAGE`) collected on backtrack. |
| `parameterContainer.hh/.cpp` | `ParameterContainer`: argument list (`KeyList` of `pkey`) plus print/clone/xml helpers. |
| `header.hh/.cpp` | `Header`: a `ParameterContainer` with a name id and meta id (`id`, `metaid`); base of literals, tasks, axioms. |
| `tag.hh`, `meta.hh` | `Tag` and `Meta`/`MetaTH`: meta-properties attached to model elements. |
| `constants.hh` | Shared header: common `#include`s, `icaseDJBHash`/`ieqstr` hash functors, print functors, forward declarations. |
| `clock.hh/.cpp` | `Pocima::Chronometer` family: real-time / CPU-time chronometers used for the time limit and statistics. |
| `check.cpp` | `check_crc()`, `extract_date()`, `check_key()`: legacy licence/expiry check on an embedded blob (called by `main.cpp` at startup). |
| `displayElement.hh` | `DisplayElement`: named/polarity/goal wrapper shown by the debugger. |
| `evaluable.hh` | `Evaluable`: interface of values usable in numeric/comparison expressions (`eval`, `evaltp`, clone). |
| `expression.hh` | `Expression`: base of goals and effects (`isGoal`, `isEffect`, `print`, `toxml`). |
| `unifiable.hh` | `Unifiable`: interface for objects a unification substitution can be applied to. |

## Key types and rules

- `Term`, `Type`, `TermTable`, `ParameterContainer`, `Header`, `Evaluable`,
  `Expression`, `Unifiable` are the interfaces that the rest of `core/` extends.
- All objects derive (virtually) from `SessionObject` and carry their `Engine`.
- `TermTable` is per-session: never cache a term id across sessions; the table
  is the single place constants/variables get their integer ids.
- `constants.hh` is included by nearly every file; adding a global there means
  touching the whole build.

## Adding here

Add a new concrete symbol/evaluable subclass as a `.hh`/`.cpp` pair, derive it
from the relevant interface (`Term`, `Evaluable`, ...), and forward the
`Engine *` to `SessionObject`.
