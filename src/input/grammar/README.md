# `src/input/grammar/` — HPDL grammar (bison/flex)

The HPDL frontend: a bison grammar (`parser.yy`) and a flex scanner
(`lexer.ll`) that read HPDL domain/problem text and build `Domain`/`Problem`
objects directly through the model API (the same API the HDDL frontend uses).
Its generated output is **versioned** in `generated/` so that building the
planner requires neither `flex` nor `bison`.

## Contents

| File | Meaning |
|---|---|
| `parser.yy` | Bison grammar (`%parse-param {Engine *}` / `{PAPI *}`): types, predicates, actions, tasks, methods, goals, effects, problem. |
| `lexer.ll` | Flex scanner rules for HPDL tokens (uses `MyLexer`, `input/hpdl/`). |
| `generated/parser.cpp`, `generated/parser.hh`, `generated/lexer.cpp` | Versioned flex/bison output; compiled by CMake instead of the generated-at-build copies. |
| `generated/grammar.sha256` | Fingerprint of `parser.yy` + `lexer.ll` that CMake compares at configure time (aborts if the grammar changed and `generated/` is stale). |

## Regenerating after a grammar change

```bash
sudo apt-get install -y flex bison
tools/regenerate_parser.sh
```

The script regenerates `generated/{parser.cpp,parser.hh,lexer.cpp}` and rewrites
`grammar.sha256`. The test `parser_reproducible` checks the output is byte-for-byte
what flex/bison produce and `gramatica_sincronizada` checks the hash. Never edit
`generated/` by hand.

## Key points

- The grammar is the historic HPDL frontend; the newer HDDL frontend
  (`src/input/hddl/`) does not go through bison and fills the same model.
- The grammar calls into the model (`Domain::addTask`, `CompoundTask`, `Method`,
  `TaskNetwork`, `Literal`, ...) and into `PAPI` for temporal settings and error
  reporting; it carries the `Engine *` explicitly (no globals).
- Quirks the grammar accepts: `:parameters` is followed by a loose list, `:tasks`
  may come in brackets, `:precondition ()` / `:effect ()` may be empty, `;`
  comments to end of line.
