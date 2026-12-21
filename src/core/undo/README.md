# `src/core/undo/` — backtracking undo log

Records every mutation the search makes so it can be reverted when DFS
backtracks. A `UndoElement` knows how to `undo()` itself; effects, unification
and the causal links push the right element onto the `VUndo` vector of the
current `StackNode`. This is why backtracking does not copy the state.

## Contents

| File | Type | Meaning |
|---|---|---|
| `undoElement.hh` | `UndoElement` | Abstract base: `print`, `undo`, `clone`, `isUndo*()` predicates; session (`SessionObject`). |
| `undoARLiteralState.hh/.cpp` | `UndoARLiteralState` | Added/removed literal in the `State` (`UndoARLiteralState`); records `added` flag and time. |
| `undoChangeValue.hh/.cpp` | `UndoChangeValue`, `ValueChangeable` | Old value of an element that holds values (variable/literal); `ValueChangeable` is the setter interface. |
| `undoChangeType.hh` | `UndoChangeType`, `TypeChangeable` | Restore the type list of an object (`TypeChangeable` exposes `getTypeRef`). |
| `undoChangeProducer.hh` | `UndoChangeProducer` | Restore which task produced a literal (two tasks may produce the same literal). |
| `undoChangeTime.hh` | `UndoChangeTime` | Restore the time stamp of a `TimeStamped` object. |
| `undoCLinks.hh/.cpp` | `UndoCLinks` | Remove a task's causal links from the causal structure on backtrack. |

## Key points

- Each `UndoElement` must store everything it needs to undo itself (no
  arguments to `undo()`).
- Undo elements are owned by the `StackNode` context; cloning (`clone()`) is
  used to keep undo history with a copied context.
- The control flow is: apply effect → push undo → later, on backtrack, pop and
  call `undo()` in reverse.
- `UndoChangeValue`/`ValueChangeable`/`TypeChangeable` are the hook points a
  new mutable attribute must implement if the search must revert it.

## Adding here

A new reversible mutation adds a `undoMyThing.hh/.cpp` deriving from
`UndoElement` with its `undo()`/`print()`/`clone()`, and the mutating code
pushes a new instance onto the context's `VUndo`.
