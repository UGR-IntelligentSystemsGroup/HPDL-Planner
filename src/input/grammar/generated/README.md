# `src/input/grammar/generated/` — versioned parser output

Generated output of the flex/bison HPDL grammar (`../parser.yy`, `../lexer.ll`).
**Do not edit these files by hand**: CMake checks their fingerprint against the
grammar at configure time (`grammar.sha256`) and aborts if the grammar changed
and `generated/` is stale. To update them after changing the grammar, run
`tools/regenerate_parser.sh` (needs `flex` and `bison`); the test
`parser_reproducible` verifies the output is byte-for-byte what flex/bison
produce.

| File | Meaning |
|---|---|
| `parser.cpp` | Generated bison parser (compiled by CMake instead of a build-time generation). |
| `parser.hh` | Generated token enum and parser declarations (`#include "parser.hh"`). |
| `lexer.cpp` | Generated flex scanner for HPDL. |
| `grammar.sha256` | `sha256(parser.yy) sha256(lexer.ll)` — the fingerprint CMake and the tests check. |
