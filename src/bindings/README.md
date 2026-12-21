# `src/bindings/` — language bindings

Bindings that expose the planner model to another environment. Today there is
one: the optional embedded **Python 3** interpreter used to evaluate Python
functions written inside HPDL domains (e.g. `examples/bloques.hpdl`).
Everything here is compiled only when the build enables Python, so the planner
itself has no hard Python dependency.

## Contents

| Path | Meaning |
|---|---|
| `python/` | Embedded Python 3 bindings: `PythonWrapper` interpreter session and the C-API type wrappers (see `python/README.md`). |

## Build switch

CMake option `HPDL_PYTHON` (`AUTO` default, `ON`, `OFF`):

- `AUTO` enables the bindings only if Python 3 development headers are found;
- `ON` requires them (`find_package(Python3 REQUIRED COMPONENTS Development)`);
- `OFF` compiles the stubs instead (`pythonWrapper.hh` has a no-op fallback when
  `PYTHON_FOUND` is not defined).

When Python is off, `src/bindings/python/pythonWrapper.cpp` (and the
`pyAPI.cpp`/`pyLiteral.cpp`/`pyTerm.cpp`/`pyUTable.cpp` single-translation-unit
includes it pulls in) are removed from the source list. Domains that call
Python functions will not work then, but the build and all other features do.

## Adding a binding

A new binding is a new subfolder with its own wrapper; keep it behind a CMake
option and a compile definition, and expose the `Engine *` of the session to it
rather than a global.
