#!/usr/bin/env python3
"""Regression battery for SIADEX over the PDDLDomains catalog and its HPDL+ checker.

The battery drives the SIADEX binary over problems taken from the PDDLDomains
catalog (https://github.com/Leontes/PDDLDomains, v1.4.0) and decides whether the
plans and their decompositions are correct with the catalog's own tools
(`pddldomains`: pandaPIparser, VAL and the HPDL+ decomposition checker,
conditions S0-S5).  It does not modify the planner: it only measures it.

Tracks
------
hpdl           HDDL collection translated with `pddldomains translate --to hpdl`;
               the planner reads the generated `.hpdl`; the plan is converted to
               the IPC hierarchical plan over the original HDDL and validated
               twice: pandaPIparser (`validate --task`) and the HPDL+ checker
               (`validate --hierarchy full`, S0-S5).
hddl-native    The planner reads the original `.hddl` directly (native HDDL
               frontend).  Its plan is converted with `translate plan --from
               siadex` (no map: the names are already the HDDL ones), validated
               with pandaPIparser, translated to the HPDL names through
               `translate plan --from hddl --map traduccion.json --timed` and
               checked with the decomposition checker.  Its action sequence is
               compared with the `hpdl` track one (same seed).
hpdl-plus      The `hpdl+/` collections of the catalog are HPDL+ (processes,
               events, continuous effects): the translator refuses them and
               SIADEX does not read them.  Recorded as `unsupported`, not as a
               failure.
repo           The repository's own corpus (`examples/*.hpdl` and the
               `tests/fixtures/**` pairs) run through the same planner options;
               it has no catalog entry, so its validation is the repository's
               own `ctest` / `tests/test_siadex.py`, reported in `checker_detail`.

Result classification (same rules as `pddldomains siadex`):
  plan         a plan was printed (`###` line); see the validation columns
  no-plan      `[Error]: Empty stack`
  time         timeout (exit 124 / 137)
  memory       `bad_alloc` under the memory limit (RLIMIT_AS)
  parse-error  the planner reports `N errors ... parsing`, or a translator step
               of the battery failed
  error        anything else (e.g. a crash: exit 128 + signal)
  unsupported  HPDL+ collection (processes/events), not a SIADEX failure
A case is OK only when `result=plan`, `ipc_valid=valid` and
`decomposition=valid`.

Per-case artifacts under OUTPUT/cases/<track>/<collection>/<problem>/:
  out.txt                 planner stderr followed by stdout (`-t`, so the
                          decomposition tree and the plan are both there)
  plan.txt                IPC hierarchical plan over the original HDDL
                          (hpdl track) or over the HDDL names (hddl-native)
  plan-timed.txt          timed hierarchical plan in HPDL names, the input of
                          the HPDL+ checker
  validate-ipc.json       `pddldomains validate --task ... --format json`
                          stdout (pure JSON)
  validate-ipc.stderr.txt validator stderr, when there is any
  validate-hierarchy.json `pddldomains validate --hierarchy full --format json`
                          stdout (pure JSON)
  validate-hierarchy.stderr.txt validator stderr, when there is any
  translate.log           translator output when the translation failed
The HDDL -> HPDL translation of each collection is cached under
OUTPUT/translated/<collection>/ and reused on later runs.

CSV (OUTPUT/battery.csv, `;` separated):
  collection;problem;track;result;actions;seconds;ipc_valid;decomposition;checker_detail

Exit status: 0 when no case failed, 1 when at least one case failed, 2 for a
setup error. A failed case is one with result `error` or `parse-error`,
`ipc_valid=invalid` or `decomposition=invalid`; `no-plan`, `time`, `memory`
and `unsupported` are outcomes, and `unchecked` is reported but not a failure.
All cases still run and the CSV/artifacts are written before returning 1.

Usage (with the planner and ~/pddldomains-repo already built; the reference
environment is Linux/WSL, and `--memory` is only enforced on Linux):

  python3 tools/pddldomains_battery.py ~/hpdl-bat-build/planner /tmp/battery
  python3 tools/pddldomains_battery.py ~/hpdl-bat-build/planner /tmp/battery \\
      --dataset htn-total-order --tracks hpdl,hddl-native
  python3 tools/pddldomains_battery.py ~/hpdl-bat-build/planner /tmp/battery \\
      --collection ipc-2020-htn-partial-order/transport --problem p01

Known expected failures (reason also appended to `checker_detail` when the
run does not produce a plan):
- ipc-2020-htn-partial-order/pcp and ipc-2023-htn-partial-order/colouring need
  interleaving in `[ ]`; SIADEX runs `[ ]` in written order without
  backtracking over the order (`<>` interleaves but explodes the search).
- Partial-order `[ ]` losses in general are not regressions of the engine;
  SIADEX puts dependent events at the same instant and the checker separates
  them by epsilon = 0.01 (the `--timed` conversion does the same).
- In the checker, S2 can be left unchecked for observing steps without a
  known instant and S3 is left unchecked when a constraint expression depends
  on functions that the world changes; `unchecked` is reported separately and
  never counted as `valid`.

See docs/pddldomains-battery.md for the full description and tools/README.md
for the invocation from the repository root.
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

try:  # POSIX only; the planner needs Linux/WSL anyway
    import resource
except ImportError:  # pragma: no cover
    resource = None

DEFAULT_DATASET = "htn-smoke-test"
DEFAULT_TIME = 60.0
DEFAULT_MEMORY_MB = 4096
DEFAULT_SEED = 1
DEFAULT_VALIDATOR_TIME = 300.0
TRACKS = ("hpdl", "hddl-native", "hpdl-plus", "repo")
CSV_HEADER = (
    "collection",
    "problem",
    "track",
    "result",
    "actions",
    "seconds",
    "ipc_valid",
    "decomposition",
    "checker_detail",
)

#: Expected no-plan/failure cases and why (the reason goes to checker_detail).
KNOWN_LIMITATIONS = (
    (
        "ipc-2020-htn-partial-order/pcp",
        "known limitation: needs interleaving in [ ] (SIADEX runs [ ] in written order, no backtracking over the order)",
    ),
    (
        "ipc-2023-htn-partial-order/colouring",
        "known limitation: needs interleaving in [ ] (SIADEX runs [ ] in written order, no backtracking over the order)",
    ),
)


#: Repository fixtures whose no-plan result is the point of the fixture.
REPO_EXPECTED_NO_PLAN = {
    (
        "tests/fixtures/hpdl",
        "ciclo",
    ): "expected: cycle-pruning fixture (the loop makes no progress, no plan)",
}


class BatteryError(RuntimeError):
    """A setup problem of the battery itself (not a planner result)."""


@dataclass
class Case:
    collection: str
    problem: str
    domain: Path
    problem_file: Path


@dataclass
class Row:
    collection: str
    problem: str
    track: str
    result: str = "-"
    actions: int = 0
    seconds: str = "-"
    ipc_valid: str = "-"
    decomposition: str = "-"
    checker_detail: str = ""

    def as_list(self) -> list[str]:
        return [
            self.collection,
            self.problem,
            self.track,
            self.result,
            str(self.actions),
            self.seconds,
            self.ipc_valid,
            self.decomposition,
            self.checker_detail,
        ]


@dataclass
class RunResult:
    rc: int
    output: str
    stdout: str
    stderr: str
    seconds: float
    timed_out: bool = False


@dataclass
class ToolResult:
    rc: int
    stdout: str
    stderr: str
    timed_out: bool = False

    @property
    def log(self) -> str:
        return self.stderr + self.stdout


def clean_field(text: str, limit: int = 500) -> str:
    """One CSV field: no `;` (the separator), no line breaks, bounded length."""
    value = " ".join(str(text).replace(";", ",").split())
    value = value.replace('"', "'")
    if len(value) > limit:
        value = value[: limit - 1] + "…"
    return value


def normalise_atom(text: str) -> str:
    return " ".join(text.lower().split())


def known_limitation(collection: str) -> str:
    for prefix, reason in KNOWN_LIMITATIONS:
        if collection == prefix or collection.startswith(prefix + "/"):
            return reason
    return ""


def rlimit_as_supported() -> bool:
    """RLIMIT_AS is only enforced on Linux.

    On macOS setrlimit(RLIMIT_AS) aborts the child (the dynamic loader and the
    shared libraries already reserve more virtual memory than a small limit),
    so the memory cap is skipped there and `--memory` becomes a no-op.
    """
    return resource is not None and sys.platform.startswith("linux")


FAILED_RESULTS = ("error", "parse-error")


def is_failure(row: Row) -> bool:
    """A case is failed when the planner crashed/errored or a verdict is invalid."""
    return (
        row.result in FAILED_RESULTS
        or row.ipc_valid == "invalid"
        or row.decomposition == "invalid"
    )


def signal_name(rc: int) -> str:
    try:
        return signal.Signals(rc - 128).name
    except (ValueError, TypeError):
        return "unknown"


def classify(run: RunResult) -> str:
    """Result of one planner run; the same rules as pddldomains.siadex.classify."""
    output = run.output
    if re.search(r"^[1-9]\d* errors .*parsing", output, re.MULTILINE):
        return "parse-error"
    if re.search(r"^###$", output, re.MULTILINE):
        return "plan"
    if "bad_alloc" in output:
        return "memory"
    if run.rc in (124, 137):
        return "time"
    if "Empty stack" in output:
        return "no-plan"
    return "error"


def stdout_actions(text: str) -> list[str]:
    """The actions of a SIADEX plan (stdout part, after `###`).

    The tree lines of stderr start with `[n]`, so an anchored `:action (` only
    matches the plan, also when both streams are concatenated in out.txt.
    """
    return [
        normalise_atom(match.group(1))
        for match in re.finditer(r"^:action \(([^()]*)\)", text, re.MULTILINE)
    ]


def ipc_plan_actions(text: str) -> list[str]:
    """The actions of an IPC hierarchical plan.

    The plan format writes the actions first (`<n> <action> <args...>`), then
    the `root` line and the decompositions, whose lines also start with a
    number; only the lines before `root` are actions.
    """
    actions = []
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith("root"):
            break
        match = re.match(r"^\d+\s+(.*\S)$", stripped)
        if match:
            actions.append(normalise_atom(match.group(1)))
    return actions


def has_times(text: str) -> bool:
    return bool(
        re.search(r"^:action \(.*\)\s+start:\s*\S+\s+end:\s*\S+", text, re.MULTILINE)
    )


class PddlDomains:
    """The `pddldomains` CLI of a catalog checkout, run from its root."""

    def __init__(self, root: Path):
        self.root = root
        exe = root / ".venv" / "bin" / "pddldomains"
        self.exe = exe if exe.is_file() else Path("pddldomains")

    def run(self, args: list[str], timeout: float = 300.0) -> ToolResult:
        command = [str(self.exe), *map(str, args)]
        try:
            done = subprocess.run(
                command,
                cwd=str(self.root),
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
                timeout=timeout,
                check=False,
            )
        except subprocess.TimeoutExpired:
            return ToolResult(124, "", f"timeout after {timeout:g}s", timed_out=True)
        except FileNotFoundError as error:
            raise BatteryError(f"cannot run pddldomains ({self.exe}): {error}") from error
        return ToolResult(done.returncode, done.stdout or "", done.stderr or "")


class Battery:
    def __init__(self, args: argparse.Namespace):
        self.args = args
        self.planner = Path(args.planner).expanduser().resolve()
        if not self.planner.is_file():
            raise BatteryError(f"planner binary not found: {self.planner}")
        self.output = Path(args.output).expanduser().resolve()
        self.cases_dir = self.output / "cases"
        suffix = ""
        if args.durative:
            suffix += "-durative"
        if args.parallel != "brackets":
            suffix += f"-{args.parallel}"
        self.translated = self.output / ("translated" + suffix)
        self.logs_dir = self.output / "logs"
        self.csv_path = self.output / "battery.csv"
        self.tracks = [t.strip() for t in args.tracks.split(",") if t.strip()]
        if not self.tracks:
            raise BatteryError("no tracks selected")
        for track in self.tracks:
            if track not in TRACKS:
                raise BatteryError(
                    f"unknown track '{track}' (choose from {', '.join(TRACKS)})"
                )
        self.pddl = PddlDomains(Path(args.pddldomains_root).expanduser().resolve())
        self.rows: list[Row] = []
        self.repo_tests = ("not run", "not run")
        self._translate_cache: dict[str, tuple[Path | None, str]] = {}
        self._hpdl_plus_map: dict[str, str] | None = None

    # -- catalog helpers ---------------------------------------------------

    def _catalog_root(self) -> Path:
        return self.pddl.root / "dominios"

    def _parse_dataset(self, text: str) -> list[Case]:
        catalog = self._catalog_root().resolve()
        cases: list[Case] = []
        seen: set[tuple[str, str]] = set()
        for line in text.splitlines():
            parts = line.strip().split()
            if len(parts) < 2:
                continue
            domain, problem = Path(parts[0]), Path(parts[1])
            try:
                collection = domain.parent.resolve().relative_to(catalog).as_posix()
            except ValueError:
                continue
            key = (collection, problem.stem)
            if key in seen:
                continue
            seen.add(key)
            cases.append(Case(collection, problem.stem, domain, problem))
        return cases

    def select_cases(self) -> list[Case]:
        args = self.args
        cases: list[Case] = []
        if args.collection:
            for collection in args.collection:
                result = self.pddl.run(["dataset", args.dataset, "--collection", collection])
                found = self._parse_dataset(result.stdout) if result.rc == 0 else []
                if not found:
                    fallback = self.pddl.run(
                        [
                            "dataset",
                            "--collection",
                            collection,
                            "--per-collection",
                            "1",
                            "--order",
                            "smallest",
                        ]
                    )
                    found = self._parse_dataset(fallback.stdout)
                    if not found:
                        detail = clean_field(fallback.log or result.log)
                        raise BatteryError(
                            f"no problems selected for collection {collection} "
                            f"(dataset {args.dataset}): {detail}"
                        )
                cases.extend(found)
        else:
            result = self.pddl.run(["dataset", args.dataset])
            if result.rc != 0:
                raise BatteryError(
                    f"cannot read dataset {args.dataset}: {clean_field(result.log)}"
                )
            cases = self._parse_dataset(result.stdout)
        if args.problem:
            wanted = set(args.problem)
            cases = [case for case in cases if case.problem in wanted]
        unique: dict[tuple[str, str], Case] = {}
        for case in cases:
            unique.setdefault((case.collection, case.problem), case)
        return sorted(unique.values(), key=lambda c: (c.collection, c.problem))

    def hpdl_plus_map(self) -> dict[str, str]:
        """Smallest problem of each HPDL+ collection of the catalog."""
        if self._hpdl_plus_map is None:
            result = self.pddl.run(
                [
                    "dataset",
                    "--collection",
                    "hpdl+/*",
                    "--per-collection",
                    "1",
                    "--order",
                    "smallest",
                ]
            )
            self._hpdl_plus_map = {
                case.collection: case.problem for case in self._parse_dataset(result.stdout)
            }
        return self._hpdl_plus_map

    @staticmethod
    def translated_files(translation: Path, problem: str) -> tuple[Path, Path] | None:
        """The HPDL domain and problem of one problem of a translated collection.

        A collection may use one domain per problem; the translation map names
        it in `problems[<problem>]["domain"]` (default `domain.hpdl`).
        """
        problem_file = translation / f"{problem}.hpdl"
        if not problem_file.is_file():
            return None
        try:
            mapping = json.loads((translation / "traduccion.json").read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            mapping = {}
        entry = (mapping.get("problems") or {}).get(problem) or {}
        domain_file = translation / (entry.get("domain") or "domain.hpdl")
        if not domain_file.is_file():
            return None
        return domain_file, problem_file

    # -- running the planner and the validations -------------------------

    def run_planner(self, domain: Path, problem: Path, out_path: Path) -> RunResult:
        command = [
            str(self.planner),
            "--seed",
            str(self.args.seed),
            "-t",
            "-d",
            str(domain),
            "-p",
            str(problem),
        ]
        preexec = None
        if self.args.memory and rlimit_as_supported():
            limit = int(self.args.memory) * 1024 * 1024

            def preexec():  # noqa: ANN001 - setrlimit in the child
                resource.setrlimit(resource.RLIMIT_AS, (limit, limit))

        started = time.monotonic()
        process = subprocess.Popen(
            command,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            errors="replace",
            preexec_fn=preexec,
        )
        timed_out = False
        try:
            stdout, stderr = process.communicate(
                timeout=self.args.time if self.args.time > 0 else None
            )
            rc = process.returncode
        except subprocess.TimeoutExpired:
            process.kill()
            stdout, stderr = process.communicate()
            rc = 124
            timed_out = True
        elapsed = time.monotonic() - started
        if rc < 0:  # killed by a signal: the shell convention 128 + signal
            rc = 128 - rc
        stdout = stdout or ""
        stderr = stderr or ""
        # The tree of -t goes to stderr and the plan to stdout; keep both, in
        # that order, as pddldomains does.
        out_path.write_text(stderr + stdout, encoding="utf-8")
        return RunResult(rc, stderr + stdout, stdout, stderr, elapsed, timed_out)

    def _translate_options(self) -> list[str]:
        options = ["--to", "hpdl"]
        if self.args.durative:
            options.append("--durative")
        if self.args.parallel != "brackets":
            options += ["--parallel", self.args.parallel]
        return options

    def translate_collection(self, collection: str) -> tuple[Path | None, str]:
        if collection in self._translate_cache:
            return self._translate_cache[collection]
        destination = self.translated / collection
        map_file = destination / "traduccion.json"
        if (
            not self.args.force_translate
            and map_file.is_file()
            and (destination / "domain.hpdl").is_file()
        ):
            self._translate_cache[collection] = (destination, "")
            return destination, ""
        if destination.exists():
            shutil.rmtree(destination)
        result = self.pddl.run(
            ["translate", *self._translate_options(), collection, "-o", str(self.translated)],
            timeout=max(self.args.validator_time, 300.0),
        )
        if result.rc != 0 or not map_file.is_file():
            lines = [line.strip() for line in result.log.splitlines() if line.strip()]
            error = lines[-1] if lines else f"translate exited {result.rc}"
            self._translate_cache[collection] = (None, error)
            return None, error
        self._translate_cache[collection] = (destination, "")
        return destination, ""

    def convert_siadex_plan(
        self, output: Path, mapping: Path | None, destination: Path
    ) -> tuple[bool, str]:
        args = ["translate", "plan", "--from", "siadex", str(output)]
        if mapping is not None:
            args += ["--map", str(mapping)]
        args += ["-o", str(destination)]
        result = self.pddl.run(args, timeout=self.args.validator_time)
        if result.rc != 0 or not destination.is_file():
            lines = [line.strip() for line in result.log.splitlines() if line.strip()]
            return False, lines[-1] if lines else f"translate plan exited {result.rc}"
        return True, ""

    def convert_timed_plan(
        self, output: Path, ipc_plan: Path, mapping: Path, destination: Path,
        task: str,
    ) -> tuple[bool, str]:
        """Timed hierarchical plan in HPDL names, the input of the checker.

        For a temporal plan (SIADEX prints start/end) only the SIADEX output
        carries the times, so that is converted; for an instantaneous plan the
        IPC plan over the HDDL is converted and the actions placed at k*0.01.
        `--task` tells the converter which problem of the map to take the
        spelling and the auxiliary root task from when the map holds several.
        """
        text = output.read_text(encoding="utf-8", errors="replace")
        if has_times(text):
            args = ["translate", "plan", "--from", "siadex", str(output), "--timed"]
        else:
            args = [
                "translate",
                "plan",
                "--from",
                "hddl",
                str(ipc_plan),
                "--map",
                str(mapping),
                "--task",
                task,
                "--timed",
            ]
        args += ["-o", str(destination)]
        result = self.pddl.run(args, timeout=self.args.validator_time)
        if result.rc != 0 or not destination.is_file():
            lines = [line.strip() for line in result.log.splitlines() if line.strip()]
            return False, lines[-1] if lines else f"translate plan --timed exited {result.rc}"
        return True, ""

    @staticmethod
    def _parse_verdicts(result: ToolResult, log_path: Path) -> dict | None:
        # Keep validate-*.json valid JSON: stdout only, stderr in a sibling file.
        log_path.write_text(result.stdout, encoding="utf-8")
        if result.stderr:
            log_path.with_name(log_path.stem + ".stderr.txt").write_text(
                result.stderr, encoding="utf-8"
            )
        try:
            data = json.loads(result.stdout)
        except (json.JSONDecodeError, TypeError):
            return None
        if isinstance(data, list):
            return data[0] if data else None
        return data if isinstance(data, dict) else None

    def validate_ipc(
        self, collection: str, problem: str, plan: Path, case_dir: Path
    ) -> tuple[str, str]:
        result = self.pddl.run(
            [
                "validate",
                "--task",
                f"{collection}/{problem}",
                "--format",
                "json",
                str(plan),
            ],
            timeout=self.args.validator_time,
        )
        entry = self._parse_verdicts(result, case_dir / "validate-ipc.json")
        if entry is None:
            lines = [line.strip() for line in result.log.splitlines() if line.strip()]
            return "error", "validate --task failed: " + (
                lines[-1] if lines else f"rc={result.rc}"
            )
        world = entry.get("world") or {}
        verdict = str(world.get("verdict", "error"))
        tool = world.get("tool", "")
        value = world.get("value")
        detail = f"pandaPIparser {verdict}"
        if isinstance(value, (int, float)):
            detail += f" value={value:g}"
        if tool and tool != "pandaPIparser":
            detail += f" ({tool})"
        if world.get("message"):
            detail += f": {world['message']}"
        return verdict, detail

    def validate_hierarchy(
        self, domain: Path, problem: Path, plan: Path, case_dir: Path
    ) -> tuple[str, str]:
        result = self.pddl.run(
            [
                "validate",
                "--hierarchy",
                "full",
                "--format",
                "json",
                str(domain),
                str(problem),
                str(plan),
            ],
            timeout=self.args.validator_time,
        )
        entry = self._parse_verdicts(result, case_dir / "validate-hierarchy.json")
        if entry is None:
            lines = [line.strip() for line in result.log.splitlines() if line.strip()]
            return "error", "validate --hierarchy full failed: " + (
                lines[-1] if lines else f"rc={result.rc}"
            )
        details: list[str] = []
        world = entry.get("world") or {}
        if world:
            tool = world.get("tool", "VAL")
            label = "VAL primitive part" if tool == "primitive" else str(tool)
            text = f"{label} {world.get('verdict', '?')}"
            value = world.get("value")
            if isinstance(value, (int, float)):
                text += f" value={value:g}"
            if world.get("message"):
                text += f": {world['message']}"
            details.append(text)
        hierarchy = entry.get("hierarchy")
        if not hierarchy:
            return "error", ", ".join(details + ["no hierarchy verdict in the output"])
        verdict = str(hierarchy.get("verdict", "error"))
        conditions = hierarchy.get("conditions") or {}
        condition_text = " ".join(f"{name}={value}" for name, value in conditions.items())
        details.append(f"conditions {condition_text}" if condition_text else "no conditions")
        observed = hierarchy.get("observed")
        if observed:
            details.append(
                "S2 observed valid={valid} invalid={invalid} unchecked={unchecked}".format(
                    valid=observed.get("valid", 0),
                    invalid=observed.get("invalid", 0),
                    unchecked=observed.get("unchecked", 0),
                )
            )
        for label, key in (("problems", "problems"), ("unchecked", "unchecked")):
            lines = hierarchy.get(key) or []
            if lines:
                details.append(f"{label}: " + " | ".join(str(line) for line in lines))
        return verdict, ", ".join(details)

    # -- case processing ---------------------------------------------------

    def _case_dir(self, track: str, collection: str, problem: str) -> Path:
        directory = self.cases_dir / track / Path(*collection.split("/")) / problem
        if directory.exists():
            shutil.rmtree(directory)
        directory.mkdir(parents=True, exist_ok=True)
        return directory

    def _failure_detail(self, run: RunResult, result: str, collection: str) -> str:
        parts: list[str] = []
        if result == "parse-error":
            candidates = [
                line.strip()
                for line in run.output.splitlines()
                if "error" in line.lower() and line.strip()
            ]
            parts.append(candidates[0] if candidates else "parse error")
        elif result == "no-plan":
            parts.append("Empty stack")
        elif result == "time":
            parts.append(f"timeout after {self.args.time:g}s")
        elif result == "memory":
            parts.append("bad_alloc under the memory limit")
        elif result == "error":
            if run.rc >= 128:
                parts.append(f"planner exited {run.rc} ({signal_name(run.rc)})")
            else:
                parts.append(f"planner exited {run.rc}")
            tail = [line.strip() for line in run.output.strip().splitlines() if line.strip()]
            if tail:
                parts.append(tail[-1])
        reason = known_limitation(collection)
        if reason:
            parts.append(reason)
        return ", ".join(parts)

    def _finish_non_plan(self, row: Row, run: RunResult, result: str) -> Row:
        row.result = result
        row.actions = len(stdout_actions(run.output))
        row.seconds = f"{run.seconds:.2f}"
        row.ipc_valid = "-"
        row.decomposition = "-"
        row.checker_detail = clean_field(self._failure_detail(run, result, row.collection))
        return row

    def _check_plan(
        self, row: Row, case_dir: Path, out_path: Path, ipc_plan: Path,
        mapping: Path, hpdl_domain: Path, hpdl_problem: Path, task: str,
    ) -> str:
        """Runs the HPDL+ checker on a produced plan; fills decomposition and
        returns the hierarchy detail (the caller merges the IPC detail)."""
        timed_plan = case_dir / "plan-timed.txt"
        ok, error = self.convert_timed_plan(out_path, ipc_plan, mapping, timed_plan, task)
        if not ok:
            row.result = "parse-error"
            row.decomposition = "-"
            return f"translate plan --timed: {error}"
        verdict, detail = self.validate_hierarchy(hpdl_domain, hpdl_problem, timed_plan, case_dir)
        row.decomposition = verdict
        return detail

    def run_hpdl_case(self, case: Case) -> Row:
        row = Row(case.collection, case.problem, "hpdl")
        case_dir = self._case_dir("hpdl", case.collection, case.problem)
        translation, error = self.translate_collection(case.collection)
        if translation is None:
            (case_dir / "translate.log").write_text(error + "\n", encoding="utf-8")
            if case.collection in self.hpdl_plus_map():
                row.result = "unsupported"
                row.ipc_valid = "n/a"
                row.decomposition = "n/a"
                row.checker_detail = clean_field(
                    "HPDL+ collection (processes/events), SIADEX does not read it, "
                    f"translate --to hpdl: {error}"
                )
                return row
            row.result = "parse-error"
            row.checker_detail = clean_field(f"translate --to hpdl: {error}")
            return row

        files = self.translated_files(translation, case.problem)
        if files is None:
            row.result = "parse-error"
            row.checker_detail = clean_field(
                f"translated domain or problem for {case.problem} not found in {translation}"
            )
            return row
        domain, problem = files

        out_path = case_dir / "out.txt"
        run = self.run_planner(domain, problem, out_path)
        result = classify(run)
        if result != "plan":
            return self._finish_non_plan(row, run, result)

        row.result = "plan"
        row.actions = len(stdout_actions(run.output))
        row.seconds = f"{run.seconds:.2f}"

        ipc_plan = case_dir / "plan.txt"
        ok, error = self.convert_siadex_plan(out_path, translation / "traduccion.json", ipc_plan)
        if not ok:
            row.result = "parse-error"
            row.checker_detail = clean_field(f"translate plan --from siadex: {error}")
            return row
        verdict, ipc_detail = self.validate_ipc(case.collection, case.problem, ipc_plan, case_dir)
        row.ipc_valid = verdict
        hierarchy_detail = self._check_plan(
            row, case_dir, out_path, ipc_plan, translation / "traduccion.json",
            domain, problem, f"{case.collection}/{case.problem}",
        )
        row.checker_detail = clean_field(f"{ipc_detail} | {hierarchy_detail}")
        return row

    def _hpdl_verdicts(self, collection: str, problem: str) -> str:
        """The hpdl track's verdicts of a problem, read from its case logs."""
        base = self.cases_dir / "hpdl" / Path(*collection.split("/")) / problem
        ipc = decom = "?"
        try:
            data = json.loads((base / "validate-ipc.json").read_text(encoding="utf-8"))
            entry = data[0] if isinstance(data, list) else data
            ipc = str(entry["world"]["verdict"])
        except (OSError, json.JSONDecodeError, KeyError, IndexError, TypeError):
            pass
        try:
            data = json.loads((base / "validate-hierarchy.json").read_text(encoding="utf-8"))
            entry = data[0] if isinstance(data, list) else data
            decom = str(entry["hierarchy"]["verdict"])
        except (OSError, json.JSONDecodeError, KeyError, IndexError, TypeError):
            pass
        return f"hpdl track ipc={ipc}, decomposition={decom}"

    def run_native_case(self, case: Case) -> Row:
        row = Row(case.collection, case.problem, "hddl-native")
        case_dir = self._case_dir("hddl-native", case.collection, case.problem)
        out_path = case_dir / "out.txt"
        run = self.run_planner(case.domain, case.problem_file, out_path)
        result = classify(run)
        if result != "plan":
            return self._finish_non_plan(row, run, result)

        row.result = "plan"
        native_actions = stdout_actions(run.output)
        row.actions = len(native_actions)
        row.seconds = f"{run.seconds:.2f}"

        # Compare the action sequence with the hpdl track (same seed).
        details: list[str] = []
        hpdl_plan = (
            self.cases_dir / "hpdl" / Path(*case.collection.split("/")) / case.problem / "plan.txt"
        )
        same_as_hpdl = False
        if hpdl_plan.is_file():
            hpdl_actions = ipc_plan_actions(
                hpdl_plan.read_text(encoding="utf-8", errors="replace")
            )
            same_as_hpdl = hpdl_actions == native_actions
            details.append(
                f"actions-match-hpdl={'yes' if same_as_hpdl else 'no'} "
                f"(native={len(native_actions)} hpdl={len(hpdl_actions)})"
            )
        else:
            details.append("actions-match-hpdl=n/a (no hpdl plan)")

        ipc_plan = case_dir / "plan.txt"
        ok, error = self.convert_siadex_plan(out_path, None, ipc_plan)
        if not ok:
            row.result = "parse-error"
            details.append(f"translate plan --from siadex: {error}")
            if same_as_hpdl:
                details.append(
                    "native plan identical to the hpdl plan; "
                    + self._hpdl_verdicts(case.collection, case.problem)
                )
            row.checker_detail = clean_field(" | ".join(details))
            return row

        verdict, ipc_detail = self.validate_ipc(case.collection, case.problem, ipc_plan, case_dir)
        row.ipc_valid = verdict
        details.insert(0, ipc_detail)

        translation, error = self.translate_collection(case.collection)
        if translation is None:
            row.decomposition = "n/a"
            details.append(f"checker not run, translate --to hpdl failed: {error}")
            row.checker_detail = clean_field(" | ".join(details))
            return row
        hpdl_files = self.translated_files(translation, case.problem)
        if hpdl_files is None:
            row.decomposition = "n/a"
            details.append("checker not run, translated domain or problem not found")
            row.checker_detail = clean_field(" | ".join(details))
            return row
        hpdl_domain, hpdl_problem = hpdl_files
        hierarchy_detail = self._check_plan(
            row, case_dir, out_path, ipc_plan, translation / "traduccion.json",
            hpdl_domain, hpdl_problem, f"{case.collection}/{case.problem}",
        )
        details.append(hierarchy_detail)
        row.checker_detail = clean_field(" | ".join(details))
        return row

    def run_hpdl_plus_case(self, case: Case) -> Row:
        row = Row(case.collection, case.problem, "hpdl-plus")
        case_dir = self._case_dir("hpdl-plus", case.collection, case.problem)
        destination = self.translated / case.collection
        if destination.exists():
            shutil.rmtree(destination)
        result = self.pddl.run(
            ["translate", *self._translate_options(), case.collection, "-o", str(self.translated)],
            timeout=max(self.args.validator_time, 300.0),
        )
        lines = [line.strip() for line in result.log.splitlines() if line.strip()]
        message = lines[-1] if lines else f"translate exited {result.rc}"
        (case_dir / "translate.log").write_text(result.log, encoding="utf-8")
        row.result = "unsupported"
        row.ipc_valid = "n/a"
        row.decomposition = "n/a"
        row.checker_detail = clean_field(
            "HPDL+ collection (processes/events), SIADEX does not read it, "
            f"translate --to hpdl: {message}"
        )
        return row

    # -- repository corpus -------------------------------------------------

    def _repo_root(self) -> Path:
        return Path(__file__).resolve().parent.parent

    def repo_cases(self) -> list[Case]:
        root = self._repo_root()
        cases: list[Case] = []
        examples = root / "examples"
        if examples.is_dir():
            for domain in sorted(examples.glob("*.hpdl")):
                if domain.name.endswith("-problem.hpdl"):
                    continue
                problem = examples / f"{domain.stem}-problem.hpdl"
                if problem.is_file():
                    cases.append(Case("examples", domain.stem, domain, problem))
        fixtures = root / "tests" / "fixtures"
        for sub in ("hpdl", "hddl", "ipc2020-transport"):
            directory = fixtures / sub
            if not directory.is_dir():
                continue
            if sub == "ipc2020-transport":
                domain, problem = directory / "domain.hpdl", directory / "problem.hpdl"
                if domain.is_file() and problem.is_file():
                    cases.append(
                        Case("tests/fixtures/ipc2020-transport", "problem", domain, problem)
                    )
                continue
            extension = ".hpdl" if sub == "hpdl" else ".hddl"
            for domain in sorted(directory.glob(f"*{extension}")):
                if domain.name.endswith(f"-problem{extension}"):
                    continue
                problem = directory / f"{domain.stem}-problem{extension}"
                if problem.is_file():
                    cases.append(Case(f"tests/fixtures/{sub}", domain.stem, domain, problem))
        return cases

    def run_repo_tests(self) -> None:
        repo = self._repo_root()
        build = self.planner.parent
        ctest_summary = "ctest not run (no CTestTestfile.cmake next to the planner)"
        if (build / "CTestTestfile.cmake").is_file():
            try:
                done = subprocess.run(
                    ["ctest", "--test-dir", str(build)],
                    capture_output=True, text=True, encoding="utf-8", errors="replace",
                    timeout=1800, check=False,
                )
                log = done.stdout + done.stderr
                self.logs_dir.mkdir(parents=True, exist_ok=True)
                (self.logs_dir / "ctest.log").write_text(log, encoding="utf-8")
                match = re.search(r"(\d+)% tests passed, (\d+) tests failed out of (\d+)", log)
                if match:
                    percent, failed, total = (int(match.group(i)) for i in (1, 2, 3))
                    if failed == 0:
                        ctest_summary = f"ctest {total}/{total} passed"
                    else:
                        ctest_summary = f"ctest {failed} failed of {total} ({percent}% passed)"
                else:
                    ctest_summary = f"ctest exited {done.returncode}"
            except (OSError, subprocess.TimeoutExpired) as error:
                ctest_summary = f"ctest not run ({error})"
        siadex_summary = "test_siadex.py not run"
        test_py = repo / "tests" / "test_siadex.py"
        if test_py.is_file():
            try:
                done = subprocess.run(
                    [sys.executable, str(test_py), "--planner", str(self.planner)],
                    cwd=str(repo), capture_output=True, text=True, encoding="utf-8",
                    errors="replace", timeout=900, check=False,
                )
                log = done.stdout + done.stderr
                self.logs_dir.mkdir(parents=True, exist_ok=True)
                (self.logs_dir / "test_siadex.log").write_text(log, encoding="utf-8")
                match = re.search(r"Ran (\d+) tests?", log)
                count = match.group(1) if match else "?"
                ok = done.returncode == 0 and "FAILED" not in log
                siadex_summary = f"test_siadex {count} tests {'OK' if ok else 'FAILED'}"
            except (OSError, subprocess.TimeoutExpired) as error:
                siadex_summary = f"test_siadex.py not run ({error})"
        self.repo_tests = (ctest_summary, siadex_summary)

    def run_repo_case(self, case: Case) -> Row:
        row = Row(case.collection, case.problem, "repo")
        case_dir = self._case_dir("repo", case.collection, case.problem)
        out_path = case_dir / "out.txt"
        run = self.run_planner(case.domain, case.problem_file, out_path)
        result = classify(run)
        row.result = result
        row.actions = len(stdout_actions(run.output))
        row.seconds = f"{run.seconds:.2f}"
        row.ipc_valid = "n/a"
        row.decomposition = "n/a"
        ctest_summary, siadex_summary = self.repo_tests
        detail = (
            "repo corpus (no PDDLdomains catalog), validated by the repository tests: "
            f"{ctest_summary}, {siadex_summary}"
        )
        if result != "plan":
            detail += ", " + self._failure_detail(run, result, case.collection)
            expected = REPO_EXPECTED_NO_PLAN.get((case.collection, case.problem))
            if expected:
                detail += ", " + expected
        row.checker_detail = clean_field(detail)
        return row

    # -- orchestration -----------------------------------------------------

    def write_csv(self) -> None:
        temporary = self.csv_path.with_suffix(".csv.tmp")
        with temporary.open("w", encoding="utf-8", newline="") as handle:
            writer = csv.writer(handle, delimiter=";", lineterminator="\n")
            writer.writerow(CSV_HEADER)
            for row in self.rows:
                writer.writerow(
                    [
                        value if isinstance(value, int) else clean_field(value)
                        for value in row.as_list()
                    ]
                )
        temporary.replace(self.csv_path)

    def report(self, row: Row, index: int, total: int) -> None:
        print(
            f"[{index}/{total}] {row.track:12s} {row.collection}/{row.problem}: "
            f"{row.result} actions={row.actions} {row.seconds}s "
            f"ipc={row.ipc_valid} decomp={row.decomposition}",
            flush=True,
        )

    def run(self) -> int:
        self.output.mkdir(parents=True, exist_ok=True)
        self.write_csv()
        self.logs_dir.mkdir(parents=True, exist_ok=True)
        if self.args.memory and not rlimit_as_supported():
            print(
                f"note: --memory {self.args.memory} MB is only enforced with "
                f"RLIMIT_AS on Linux; ignored on {sys.platform}",
                file=sys.stderr,
                flush=True,
            )

        dataset_cases: list[Case] = []
        if {"hpdl", "hddl-native"} & set(self.tracks):
            try:
                dataset_cases = self.select_cases()
            except BatteryError as error:
                print(f"error: {error}", file=sys.stderr)
                return 2
            if not dataset_cases:
                print("error: the selection has no problems", file=sys.stderr)
                return 2
        hpdl_plus_ids = set(self.hpdl_plus_map()) if (
            {"hpdl", "hpdl-plus", "hddl-native"} & set(self.tracks)
        ) else set()

        jobs: list[tuple[str, Case]] = []
        if "hpdl" in self.tracks:
            jobs.extend(("hpdl", case) for case in dataset_cases)
        if "hddl-native" in self.tracks:
            jobs.extend(
                ("hddl-native", case)
                for case in dataset_cases
                if case.collection not in hpdl_plus_ids
            )
        if "hpdl-plus" in self.tracks:
            selected = {case.collection for case in dataset_cases}
            for collection, problem in sorted(self.hpdl_plus_map().items()):
                if collection in selected and "hpdl" in self.tracks:
                    continue  # already recorded as unsupported by the hpdl track
                jobs.append(("hpdl-plus", Case(collection, problem, Path(), Path())))
        if "repo" in self.tracks:
            if self.args.repo_tests != "skip":
                self.run_repo_tests()
            jobs.extend(("repo", case) for case in self.repo_cases())

        total = len(jobs)
        summary: dict[str, dict[str, int]] = {}
        for index, (track, case) in enumerate(jobs, start=1):
            if track == "hpdl":
                row = self.run_hpdl_case(case)
            elif track == "hddl-native":
                row = self.run_native_case(case)
            elif track == "hpdl-plus":
                row = self.run_hpdl_plus_case(case)
            else:
                row = self.run_repo_case(case)
            self.rows.append(row)
            self.write_csv()
            self.report(row, index, total)
            bucket = summary.setdefault(track, {})
            bucket[row.result] = bucket.get(row.result, 0) + 1

        ok = sum(
            1
            for row in self.rows
            if row.result == "plan" and row.ipc_valid == "valid" and row.decomposition == "valid"
        )
        invalid = [
            row for row in self.rows if row.result == "plan" and row.decomposition == "invalid"
        ]
        unchecked = [
            row for row in self.rows if row.result == "plan" and row.decomposition == "unchecked"
        ]
        failed = [row for row in self.rows if is_failure(row)]
        print(
            f"summary: cases={len(self.rows)} ok={ok} failed={len(failed)} "
            + " | ".join(
                f"{track}: "
                + ", ".join(f"{name}={count}" for name, count in sorted(counts.items()))
                for track, counts in summary.items()
            ),
            flush=True,
        )
        print(f"CSV: {self.csv_path}", flush=True)
        if failed:
            print(f"failed cases: {len(failed)}:", flush=True)
            for row in failed:
                print(
                    f"  {row.collection}/{row.problem} [{row.track}]: "
                    f"result={row.result} ipc={row.ipc_valid} decomp={row.decomposition}",
                    flush=True,
                )
        if invalid:
            print(f"decomposition INVALID: {len(invalid)} case(s):", flush=True)
            for row in invalid:
                print(
                    f"  {row.collection}/{row.problem} [{row.track}]: {row.checker_detail}",
                    flush=True,
                )
        if unchecked:
            print(f"decomposition UNCHECKED: {len(unchecked)} case(s):", flush=True)
            for row in unchecked:
                print(
                    f"  {row.collection}/{row.problem} [{row.track}]: {row.checker_detail}",
                    flush=True,
                )
        return 1 if failed else 0


def parse_tracks(value: str) -> str:
    names = [name.strip() for name in value.split(",") if name.strip()]
    unknown = [name for name in names if name not in TRACKS]
    if unknown:
        raise argparse.ArgumentTypeError(
            f"unknown track(s) {', '.join(unknown)}; choose from {', '.join(TRACKS)}"
        )
    return ",".join(names)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Regression battery for SIADEX over the PDDLDomains catalog "
        "(HPDL+ decomposition checker, conditions S0-S5).",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=(
            "tracks: hpdl (translated HPDL), hddl-native (native HDDL frontend), "
            "hpdl-plus (HPDL+ collections, unsupported), repo (repository corpus).\n"
            "The planner binary needs Linux/WSL; run the battery inside WSL."
        ),
    )
    parser.add_argument("planner", help="path to the SIADEX planner binary")
    parser.add_argument("output", help="output directory for artifacts and battery.csv")
    parser.add_argument(
        "--dataset",
        default=DEFAULT_DATASET,
        help=f"PDDLDomains dataset definition (default: {DEFAULT_DATASET})",
    )
    parser.add_argument(
        "--collection",
        action="append",
        default=[],
        metavar="COLLECTION",
        help="restrict the selection to this collection (repeatable); its smallest "
        "problem is used, as the smoke-test dataset does",
    )
    parser.add_argument(
        "--problem",
        action="append",
        default=[],
        metavar="NAME",
        help="restrict the selection to this problem name (repeatable)",
    )
    parser.add_argument(
        "--time",
        type=float,
        default=DEFAULT_TIME,
        metavar="S",
        help=f"wall-clock limit per planner run in seconds (default: {DEFAULT_TIME:g})",
    )
    parser.add_argument(
        "--memory",
        type=int,
        default=DEFAULT_MEMORY_MB,
        metavar="MB",
        help="virtual memory limit per planner run, RLIMIT_AS in MB; only "
        "enforced on Linux, ignored on macOS/other platforms "
        f"(default: {DEFAULT_MEMORY_MB}; 0 = no limit)",
    )
    parser.add_argument("--seed", type=int, default=DEFAULT_SEED, help="planner seed (default: 1)")
    parser.add_argument(
        "--pddldomains-root",
        default=os.environ.get("PDDLDOMAINS_REPO", str(Path.home() / "pddldomains-repo")),
        metavar="DIR",
        help="PDDLDomains checkout with .venv/bin/pddldomains "
        "(default: $PDDLDOMAINS_REPO or ~/pddldomains-repo)",
    )
    parser.add_argument(
        "--tracks",
        type=parse_tracks,
        default=",".join(TRACKS),
        help=f"comma-separated tracks to run (default: {','.join(TRACKS)})",
    )
    parser.add_argument(
        "--durative",
        action="store_true",
        help="translate with `--durative` (instantaneous actions become durative); "
        "translations are cached under OUTPUT/translated-durative/",
    )
    # note: the cache directory gets a suffix for every non-default option
    parser.add_argument(
        "--parallel",
        choices=("brackets", "angles"),
        default="brackets",
        help="how `translate --to hpdl` writes an unordered network: [ ] (brackets, "
        "default) or < > (angles, SIADEX tries every order)",
    )
    parser.add_argument(
        "--force-translate",
        action="store_true",
        help="ignore the cached HDDL -> HPDL translations under OUTPUT/translated/",
    )
    parser.add_argument(
        "--validator-time",
        type=float,
        default=DEFAULT_VALIDATOR_TIME,
        metavar="S",
        help=f"timeout for translator/validator calls in seconds (default: {DEFAULT_VALIDATOR_TIME:g})",
    )
    parser.add_argument(
        "--repo-tests",
        choices=("auto", "skip"),
        default="auto",
        help="run ctest and tests/test_siadex.py for the repo track (default: auto)",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        battery = Battery(args)
    except BatteryError as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    return battery.run()


if __name__ == "__main__":
    sys.exit(main())
