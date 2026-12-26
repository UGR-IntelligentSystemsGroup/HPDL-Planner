# `tools/` — utilities

Helper scripts that are not part of the planner binary. They run with the
system's `bash`/`python3` and are meant to be invoked from the repository root.

| File | What it does |
|---|---|
| `format_output.py` | Converts the decomposition tree printed by `planner -t` into the task-tree format the `pandaPIparser` validator expects (then verify with `pandaPIparser -v domain.hddl problem.hddl plan.txt`). |
| `regenerate_parser.sh` | Regenerates the HPDL grammar output after a change to `src/input/grammar/parser.yy` or `lexer.ll`: runs `bison` + `flex` into `src/input/grammar/generated/` and rewrites `grammar.sha256`. |
| `pddldomains_battery.py` | Regression battery over the PDDLDomains catalog (v1.4.0) and its HPDL+ decomposition checker (S0-S5): translates HDDL collections to HPDL (`translate --to hpdl`), runs the planner on the HPDL and on the original HDDL, validates each plan with pandaPIparser and the checker, and writes `battery.csv` plus the per-case artifacts. See `docs/pddldomains-battery.md`. |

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

```bash
# regression battery: run inside WSL, from the repo root
# (needs a built planner and a PDDLDomains checkout at ~/pddldomains-repo)
python3 tools/pddldomains_battery.py ~/hpdl-bat/build/planner /tmp/battery
python3 tools/pddldomains_battery.py ~/hpdl-bat/build/planner /tmp/battery \
    --collection ipc-2020-htn-partial-order/transport --problem p01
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
- `pddldomains_battery.py` uses only the Python standard library and the
  `pddldomains` CLI of the catalog; the reference environment is Linux/WSL,
  where `--memory` is enforced with `RLIMIT_AS` (on macOS the script also runs
  but `--memory` is ignored with a note). Defaults: dataset `htn-smoke-test`,
  60 s and 4096 MB per planner run, `--seed 1`; writes `OUTPUT/battery.csv`
  and keeps `out.txt`, `plan.txt`, `plan-timed.txt` and the validator JSON
  (with validator stderr in separate `.stderr.txt` files) of every case.
  Tracks: `hpdl`, `hddl-native`, `hpdl-plus` (unsupported), `repo` (the
  repository's own `ctest` and `tests/test_siadex.py`). It is not hooked into
  `ctest` because the catalog tracks depend on the external `pddldomains`
  CLI/pandaPIparser/VAL; run it directly. Exit status is 1 when any case fails
  (`error`/`parse-error` result or an `invalid` verdict). Known expected
  failures and caveats are in `docs/pddldomains-battery.md`.
