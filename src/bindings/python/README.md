# `src/bindings/python/` — embedded Python 3 bindings

Wraps the planner model for Python code embedded in HPDL domains: a Python
function can inspect literals, terms, unification tables and state, and call
`siadex` helpers. Only compiled when `HPDL_PYTHON` resolves to Python 3
(`AUTO`/`ON`); with `OFF` or missing headers `PythonWrapper` becomes a no-op stub.

## Contents

| File | Type | Meaning |
|---|---|---|
| `pythonWrapper.hh/.cpp` | `PythonWrapper`, `pythonEngine()` | Interpreter session: initialise Python, load modules/files, queue Python function code during parsing and execute it at planning time, `exec()` and unification of Python results; `setEngine()` binds the session. |
| `pyDefFunction.hh/.cpp` | `PyDefFunction` | A `Literal` that is a PDDL/Python function definition (evaluates by calling Python). |
| `pyAPI.cpp` | `siadex` module | `PyMethodDef SiadexMethods`: `siadex` module functions (e.g. `ver`). |
| `pyLiteral.cpp` | `SdxLiteral` type | Python type wrapping a `Literal` (name, polarity, parameters, eval). |
| `pyTerm.cpp` | `SdxTerm` type | Python type wrapping a term (constant/variable, type checks, value). |
| `pyUTable.cpp` | `SdxUTable` type | Python type wrapping a `UnifierTable` (iterate candidate unifiers). |

## Single translation unit

`pythonWrapper.cpp` includes `pyAPI.cpp`, which includes `pyLiteral.cpp`, which
includes `pyUTable.cpp`, which includes `pyTerm.cpp`. That is intentional: all
C-API wrappers compile as one unit. That is why `CMakeLists.txt` removes
`pyAPI.cpp`, `pyLiteral.cpp`, `pyTerm.cpp`, `pyUTable.cpp` (and
`pythonWrapper.cpp` when Python is off) from the globbed source list — compiling
them separately would produce duplicate definitions at link time. Keep the files
in the same folder and keep the `py*.cpp` include chain (each file includes the
next one by name).
