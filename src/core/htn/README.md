# `src/core/htn/` — HTN model

The Hierarchical Task Network structures: the task hierarchy (compound vs
primitive tasks), the methods that decompose a compound task, the task header
that identifies a task instance, and the task network (a DAG of tasks with
ordering constraints) that both methods and problems use.

## Contents

| File | Type | Meaning |
|---|---|---|
| `task.hh` | `Task` | Abstract base: an `Expression` + `Header`; ids, parameters, parent links, expansion-state fingerprint (`setExpansionState`). |
| `compoundtask.hh/.cpp` | `CompoundTask` | A task with a set of `Method`s to decompose it. |
| `primitivetask.hh/.cpp` | `PrimitiveTask` | An executable task: precondition `Goal`, `Effect`, optional duration (`TComparator`). |
| `taskheader.hh/.cpp` | `TaskHeader` | Lightweight task reference (id/params) used as network nodes and as stack frames of the agenda. |
| `method.hh/.cpp` | `Method` | A way to decompose a compound task: precondition, `TaskNetwork`; **renames its variables in the constructor** (`renameVars`). |
| `tasknetwork.hh/.cpp` | `TaskNetwork` | A DAG of tasks: `getNumOfNodes()` counts tasks, `succ`/`pred` ordering, artificial node `0` as entry/exit; rename/unify over the network. |

## Key points

- **Task identity.** A task instance is `(getId(), getParameters())`; the
  branch-pruning check compares that plus the state fingerprint. Methods in a
  `context` are clones, so index by `Method::getMetaId()`.
- **Method variables are renamed** in the `Method` constructor: its network
  lives in its own variable space and is matched **positionally** to the parent
  task's parameters.
- **Network nodes.** `getNumOfNodes()` counts tasks (`succ`/`pred` use indices
  `1..n`), while the artificial node `0` is both start and end (a cycle through
  all tasks): skip it when enumerating topological orders.
- **Cycle pruning.** `Task` stores an FNV-1a fingerprint of the state at
  expansion; `Plan::isRepeatedInBranch` prunes only repeated
  `(task, args, state)` in one branch (recursion that advances is preserved).

## Adding here

A new kind of task (beyond compound/primitive) extends `Task`, implements the
virtuals (`clone`, `print`, task-type predicates), and is produced by the
frontends (`src/input/hddl/hddl.cpp`, `src/input/grammar/parser.yy`).
