# `tools/` — utilities

Helper scripts that are not part of the planner binary. They run with the
system's `bash`/`python3` and are meant to be invoked from the repository root.

| File | What it does |
|---|---|
| `format_output.py` | Converts the decomposition tree printed by `planner -t` into the task-tree format the `pandaPIparser` validator expects (then verify with `pandaPIparser -v domain.hddl problem.hddl plan.txt`). |
| `regenerate_parser.sh` | Regenerates the HPDL grammar output after a change to `src/input/grammar/parser.yy` or `lexer.ll`: runs `bison` + `flex` into `src/input/grammar/generated/` and rewrites `grammar.sha256`. |

## Usage

```bash
# decomposition tree -> pandaPIparser-plan format
./build/planner -t -d examples/blocks.hpdl -p examples/blocks-problem.hpdl > plan.txt
python3 tools/format_output.py plan.txt
```

```bash
# only after editing the grammar (needs flex and bison)
sudo apt-get install -y flex bison
tools/regenerate_parser.sh
```

## Notes

- `format_output.py` matches primitive leaf tasks to `:action` lines by
  expansion order first, falling back to name matching when the trace does not
  line up; it warns on stderr in that case.
- `regenerate_parser.sh` must be run from the repo root; the build checks
  `grammar.sha256` at configure time and aborts if the grammar and `generated/`
  disagree. Test `parser_reproducible` guards reproducibility.
- Tests that exercise these scripts live in `tests/run_tests.sh`
  (`format_output*`, `panda_valida`, `gramatica_sincronizada`).
