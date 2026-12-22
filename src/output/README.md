# `src/output/` — output port

Adapters that render a solved `Plan` on a stream. A writer never searches: it
reads what `Plan` and `PlanStatistics` expose and formats it. The CLI picks the
format with `-o` (text), `-x` (XML) or `-j` (JSON).

## Contents

| File | Type | Meaning |
|---|---|---|
| `planwriter.hh` | `PlanWriter`, `TextPlanWriter`, `XmlPlanWriter`, `JsonPlanWriter`, `PlanStatistics`, `createPlanWriter()` | Output port + the three adapters and the factory for a format name (`"text"`, `"xml"`, `"json"`). |
| `planwriter.cpp` | adapters | Implementations: text = historical `Plan::printPlan`, XML = historical `Plan::toxml`, JSON = plain actions + statistics. |
| `planwriters.hh` | convenience | Includes `planwriter.hh`. |
| `xmlwriter.hh/.cpp` | `XmlWriter` | Low-level XML writer: tag open/close, escaping, indentation and a flush; used by `XmlPlanWriter` and by the model's `toxml` methods. |

## Key points

- `PlanStatistics` is the second half of the writer input: primitives, inlines,
  planning ticks, nodes, expansions, inferences and seconds — extracted from
  `Plan::getStatistics()` so a writer never touches planner internals.
- Text and XML adapters delegate to the pre-existing `Plan` print methods, which
  keeps their output byte-identical to the historical binary; JSON is new.
- `createPlanWriter(name)` returns `0` for an unknown name and the caller owns
  the returned writer.
- XML note: `-x` writes the temporal network (`<tcnm>`) only when the domain is
  timed (`stp` is allocated in `Plan::solve` for timed domains only); on a
  non-temporal domain the document is `<plan>` + `<tasks>` + `</plan>`. Until
  this guard, `Plan::toxml` dereferenced the null `stp` and the process died
  with SIGSEGV after writing only the opening `<plan ...>` tag.

## Adding a format

Implement `PlanWriter` in a new adapter in `planwriter.hh/.cpp`, add its name to
`createPlanWriter()`, expose the CLI flag in `main.cpp`, and add a
`salida_*` test in `tests/run_tests.sh` + `CMakeLists.txt`.
