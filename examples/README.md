# Examples

| Domain | Problem | Description | With the default build |
|---|---|---|---|
| `blocks.hpdl` | `blocks-problem.hpdl` | Minimal HTN Blocksworld. Plan: `(pick-up a)`, `(stack a b)`. | **Yes** |
| `bloques.hpdl` | `bloques-problem.hpdl` | Original project example (blocks, in Spanish), with `:fluents`, `:derived-predicates` and a function defined in Python. | **Yes, if Python 3 is detected** |

## `bloques.hpdl` and the Python interpreter

It uses the function

```
(:functions
  (igual ?x ?y) { return ?x == ?y }
)
```

which is evaluated with the embedded Python interpreter. HPDL has no equality goal
between terms (the `=` token in the grammar is only numeric comparison), so this domain
cannot be written without Python.

The support is **auto-detected**: with the Python 3 headers present it is compiled, and
if not it is disabled. To be sure:

```bash
sudo apt-get install python3-dev
cmake -S . -B build -DHPDL_PYTHON=ON     # ON | AUTO (default) | OFF
cmake --build build -j
./build/planner -d examples/bloques.hpdl -p examples/bloques-problem.hpdl
```

Plan it produces (6 actions):

```
:action (desapilar C B)
:action (dejar C)
:action (desapilar B A)
:action (dejar B)
:action (coger A)
:action (apilar A C)
```

If you build without Python, `bloques.hpdl` fails with
`Parser compiled without Python support. Install python and recompile.`

## Usage

```bash
# minimal example
./build/planner -d examples/blocks.hpdl -p examples/blocks-problem.hpdl

# decomposition tree (pandaPIparser validator format)
./build/planner -t -d examples/blocks.hpdl -p examples/blocks-problem.hpdl > plan.txt
python3 tools/format_output.py plan.txt

# dump the plan to XML
./build/planner -x plan.xml -d examples/blocks.hpdl -p examples/blocks-problem.hpdl
```

> Remember: the problem's goal goes as a task network
> (`(:tasks-goal :tasks (...))`), not as a flat PDDL *goal*.
