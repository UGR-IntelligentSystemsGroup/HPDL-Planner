# `src/input/hpdl/` — HPDL lexer class

`MyLexer` is the flex lexer class the HPDL grammar (`src/input/grammar/lexer.ll`)
drives. It extends `yyFlexLexer` (from the vendored `third_party/flex/FlexLexer.h`)
and adds the input-source stack (nested `#include`-style file switching), the
current line number, error/warning reporting through the session error stream,
and the shared HPDL keyword/string hash tables.

## Contents

| File | Type | Meaning |
|---|---|---|
| `MyLexer.hh` | `MyLexer` | `yyFlexLexer` subclass: `lineNum`, `LexerError`/`LexerWarning`, `setFileName`, `switchTo(file)` / restore for sources, `str_hash` typedef (`icaseDJBHash`). |
| `MyLexer.cpp` | `MyLexer` methods | Implementation of the file stack, error reporting and helpers used by the generated scanner. |

## Key points

- The scanner rules themselves belong to `src/input/grammar/lexer.ll`; this
  class provides everything the rules call that is not pure flex.
- It reports through the owning session (`Engine` / `PAPI`), so error messages
  land in the session's error stream.
- It is included by `grammar/generated/lexer.cpp` (and by `parser.cpp`) and by
  the debugger's command tokenizer.

## Don't confuse it

`input/hddl/` does **not** use this lexer: the HDDL frontend reads its text
with the S-expression reader (`input/hddl/sexp.hh`).
