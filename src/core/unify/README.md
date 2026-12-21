# `src/core/unify/` — unification

Term unification for the planner: matching two parameter vectors (a task's
parameters against a state literal, a method's parameters against its parent
task) and recording the resulting variable substitutions. `Unifier` is a set of
substitutions, `UnifierTable` is a list of candidate `Unifier`s, and `unify`
holds the matching algorithms.

## Contents

| File | Type | Meaning |
|---|---|---|
| `unify.hh/.cpp` | free functions | `unify(engine, v1, v2)` (boolean match, asymmetric by type subtyping) and the variant that fills a `Unifier`. |
| `unifier.hh/.cpp` | `Unifier` | Persistent-ish substitution table: `setSubstitution`/`getSubstitution`, type substitution (`ApplyVarSubstitution`), keys, clone/print. |
| `unifierTable.hh/.cpp` | `UnifierTable` | Collection of candidate `Unifier`s returned by every goal `test` / candidate search. |

## Key points

- Unification is **asymmetric**: the type of an element of `v1` must be a
  subtype of a type of the element it is compared to in `v2`; argument order
  matters.
- Candidate unifiers are enumerated by walking the state's literal table, a
  `std::unordered_multimap`: bucket iteration order **is** DFS order, so never
  swap the container type or hash without expecting behaviour changes.
- Construct `Unifier` with the session (`Unifier(engine)`); a default-constructed
  `Unifier` without a session segfaults in `unify3`.
- `UnifierTable` owns the `Unifier`s it holds; callers iterate it and clone when
  keeping a candidate.

## Adding here

A new matching rule (e.g. a new value kind) is implemented as a `unify3`
overload/helper in `unify.cpp` and reflected in `Unifier::getSubstitution`.
Keep the existing signatures: goals/effects call them.
