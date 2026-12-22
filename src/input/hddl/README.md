# `src/input/hddl/` — native HDDL frontend

Reads IPC `.hddl` domain/problem files directly, with no translation to HPDL
and no `pandaPIparser`. It is a two-layer frontend: `sexp` reads the
parenthesised text into a generic S-expression tree, and `hddl` walks that tree
and **builds `Domain`/`Problem` through the same model API the HPDL grammar
uses**. Typing is native (no flattened `type_member_*` predicates needed).

## Contents

| File | Type | Meaning |
|---|---|---|
| `sexp.hh/.cpp` | `Node`, functions | Generic S-expression reader: `parse(text, forms, error)`, `atom`/`list` builders, `head`, `dump`, `lower`. Language-independent. |
| `hddl.hh/.cpp` | `looksLike`, `DomainInfo`, `Diagnostics`, `Builder` | HDDL frontend: `looksLike(text)` decides if the text is HDDL; `loadDomain`/`loadProblem` fill the model; compiles `(:goal ...)` into a task network. |

## What the frontend builds

- `(:task t :parameters ...)` + root `(:method ...)` → `CompoundTask` + `Method`s;
  `:ordered-subtasks` → sequential network, `:subtasks` + `:ordering` → partial
  order, `:subtasks` without order → parallel; method without subtasks → empty
  inline `noop-empty` action.
- `(:htn :tasks ...)` → the problem's goal task network.
- `(:goal (and ...))` → compiled by regression into a task network
  (`__goal_<k>_<pred>` tasks with `already` and per-action methods); requires the
  domain to have been read as HDDL (it needs action preconditions).
- Two engine requirements injected, not syntax: `(type_member_<type> ?v)` guards
  at the start of the precondition (plus their `:init` facts) and
  `(= ?a ?b)` → `(same ?a ?b)`.

## Warnings (dropped, with a message on stderr prefixed `(hddl)`)

`:constraints` of a method and of `:htn`, conditional effects `:when`,
`:forall` in `:goal`, and any part of the `:goal` that is not compilable.

## Adding here

Extend the `Builder` in `hddl.cpp` for new HDDL syntax; keep `sexp.{hh,cpp}`
language-agnostic. `looksLike()` is the only content test the loader registry
uses (`input/modelloader.cpp`).
