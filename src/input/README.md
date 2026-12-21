# `src/input/` — input port

The only code that turns a domain/problem source into the model
(`Domain` + `Problem`) the core works with. `PAPI` is the loader facade that the
rest of the program talks to; `ModelLoader` is the port each language frontend
implements, and `ModelLoaderRegistry` picks the frontend by the **content** of
the file (not its extension). Adding a new input language is a new `ModelLoader`
adapter, not a change in the core.

## Contents

| File | Type | Meaning |
|---|---|---|
| `papi.hh/.cpp` | `PAPI` | Facade: `parse`, `parse_domain`, `parse_problem` (file or stream), temporal configuration (`TimeUnit`, `getTFormat`, horizons), Python wrapper (`wpython`), `ModelLoaderRegistry loaders`; owns the model when not lent to an `Engine`. |
| `modelloader.hh/.cpp` | `ModelLoader`, `HddlLoader`, `HpdlLoader`, `ModelLoaderRegistry` | The port (`name`, `accepts(text)`, `loadDomain`, `loadProblem`) and the ordered registry: first adapter whose `accepts` returns true wins; `HpdlLoader` accepts everything as the historic fallback. |

## Subfolders

| Folder | Language | Frontend |
|---|---|---|
| `grammar/` | HPDL | Bison/flex grammar (`parser.yy`, `lexer.ll`) + `generated/` (versioned output). |
| `hpdl/` | HPDL | `MyLexer`: the lexer class the grammar uses. |
| `hddl/` | HDDL (IPC) | Native frontend: `sexp` (S-expression reader) + `hddl` (builder that fills `Domain`/`Problem`). |

## Key points

- The overload of `PAPI` is a normal `Engine` session object: `Engine::loadDomain`
  / `loadProblem` call PAPI and adopt the resulting pointers, so `PAPI` only
  lends them in that mode. Constructing `PAPI` without a shared `TermTable`
  makes it the owner.
- `PAPI` also carries the temporal settings (time unit, format, start, horizons)
  that the grammar/frontend read while parsing.
- Diagnostics go to the session error stream (`PAPI::errStream()`), not to a
  process-wide stream.
- The registry is what replaced the hardcoded `hddl::looksLike` branch in the
  old `papi.cpp` (F2 of the hexagonal refactor).

## Adding a language

1. Write a `ModelLoader` adapter (`name`, `accepts`, `loadDomain`, `loadProblem`)
   that fills `Domain`/`Problem` through the model API (as `hddl/` does).
2. Register it in the registry (order before `HpdlLoader`, which accepts all).
3. Add fixtures and a test in `tests/`.
