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
  order (`(< id1 id2)` and `(id1 < id2)` are both read), `:subtasks` without order
  → parallel; method without subtasks → empty inline `noop-empty` action.
- A method's `:constraints` are one more conjunct of the method precondition, after
  its own precondition (where `pandaPIparser` writes them). The constraint
  language is the whole **boolean** goal description: `and`, `or`, `not` of
  anything (`not (or ...)`, `not (and ...)`, `not (exists ...)`,
  `not (forall ...)`, `not (= ...)`, `not (typeof ...)`), `imply`, `exists`,
  `forall`, `=`, predicate atoms and the comparisons (`<`, `<=`, `>`, `>=`,
  `!=`), all built through `Builder::goal` (so `not` flips the polarity of the
  goal). `(typeof ?v - T)` is the only HDDL-specific form: it becomes the
  `(type_member_<T> ?v)` literal (negated when the constraint is), in any
  position of the formula.
- A constant in the `:task` head, `(:task (t c))`, adds `(same ?atParam c)` to the
  method precondition and binds the matching method parameter to the task parameter;
  a method parameter whose sort is narrower than the task parameter's adds a
  `(type_member_<sort> ?atParam)` guard at the start of the precondition.
- `(:htn :tasks ...)` → the problem's goal task network. Its `:constraints C`
  hold when the initial network is chosen; they are encoded as the precondition
  of the only method of a synthetic root compound task `hddl_root` whose
  subtasks are the `:htn` network, and the goal network is the single task
  `(hddl_root)`. The `:htn :parameters` are the locals of that method (type
  guards included), so `C` and the network resolve their variables in the same
  scope.
- `(:goal (and ...))` → compiled by regression into a task network
  (`__goal_<k>_<pred>` tasks with `already` and per-action methods); requires the
  domain to have been read as HDDL (it needs action preconditions).
- Two engine requirements injected, not syntax: `(type_member_<type> ?v)` guards
  at the start of the precondition (plus their `:init` facts) and
  `(= ?a ?b)` → `(same ?a ?b)`.

## Warnings (dropped, with a message on stderr prefixed `(hddl)`)

A constraint (of a method or of the problem's `:htn`) whose form is outside the
boolean condition language — a conditional effect `when ...`, a numeric
function, an undeclared predicate, a malformed node — is dropped with
`restriccion no soportada, se omite: <dump>`. Also: an `:ordering` relation with
an unknown form, conditional effects `:when` in an `:action`, `:forall` in
`:goal`, and any part of the `:goal` that is not compilable.

## Adding here

Extend the `Builder` in `hddl.cpp` for new HDDL syntax; keep `sexp.{hh,cpp}`
language-agnostic. `looksLike()` is the only content test the loader registry
uses (`input/modelloader.cpp`).
