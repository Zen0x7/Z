---
title: Statements and control flow
description: Expressions, branches, loops, labels, jumps, switches and returns.
navigation:
  title: Statements
---

# Statements and control flow

## Expression statements

An expression followed by `;` is a statement. Expression statements include assignment, indexed assignment, `write` calls and calls to user-defined functions.

## Branches

```zlang
if (<boolean-expression>) {
    <statements>
} else {
    <statements>
}
```

The `else` clause is optional. An `else` branch may contain another `if`, forming an `else if` chain that emits as native C. The condition must be `boolean`.

## Loops

```zlang
while (<boolean-expression>) { <statements> }
do { <statements> } while (<boolean-expression>);
for (int32 index = 0; index < 3; index += 1) { <statements> }
repeat (2U) { <statements> }
foreach (value in values) { <statements> }
foreach (index in 0U..3U) { <statements> }
```

A `while` and `do while` condition must be `boolean`. A `repeat` count must be `uint32` and is equivalent to a counted loop from `0` to `count - 1`. A `for` loop uses native C initialization, condition and update clauses. A range `start..end` is an exclusive `uint32` range.

A `foreach` over a rank-N array takes either N index names or N index names followed by one value name.

```zlang
foreach (row, col in square) { <statements> }
foreach (index, item in values) { <statements> }
```

The value variable is a fresh local of the element type. Assigning to it does not modify the array. Every loop emits native C control flow.

## Switches

```zlang
switch (value) {
    case 1:
        write("one");
    default:
        write("other");
}
```

The selector may be `int32`, `uint32`, `int64`, `uint64`, `boolean` or an enum. Case expressions must have the selector's type. Case bodies do not fall through; the emitter inserts `break;` at the end of each case and default clause.

## Labels and jumps

```zlang
outer:
while (running) {
    jump done;
}

done:
write("done");
```

A label is a statement marker. `jump label;` emits native C `goto`. Labels are function-scoped. `break label;` and `continue label;` target a labelled enclosing loop; unlabelled forms target the innermost loop or switch.

## Returns and loop jumps

```zlang
return <expression>;
break;
continue;
```

A non-void function must return a value whose type matches the declared return type. A void function must return without a value. A `return` outside a function is `ZLANG1004`.

Unlabelled `break` is valid inside `switch`, `while`, `do while`, `repeat`, `foreach` or `for`. Unlabelled `continue` is valid inside loops. Labelled forms require a label on an enclosing loop. Every jump target must belong to the same function. Duplicate `case` values, duplicate `match` patterns and more than one `default` clause are diagnostics. Other invalid jumps are `ZLANG1004` or `ZLANG2003` when the label is undeclared.

## Logical operators

`!`, `&&` and `||` require boolean operands. Bitwise `&`, `|`, `^` and `~` require matching integral operands. Shifts take an integral left operand and a `uint32` count. Ternary `?:` requires a `boolean` condition and identical branch types. `match` arms use literal, enum or variant patterns. Non-variant selectors require a final `default` arm; variant selectors may omit it when every constructor is covered. Parentheses may group any expression. `&&` and `||` short-circuit in generated C. Reads that exist only under a short-circuit operator stay inline so trap timing is unchanged.

## Locks

```zlang
synchronized(gate) { <statements> }
unique_lock(gate) { <statements> }
shared_lock(gate) { <statements> }
```

Mutex order is the declaration order of the mutex objects. Acquiring a mutex whose order is lower
than or equal to one already held is `ZLANG3018`, including when the acquisition happens in a called
function. Holding `first` and acquiring `second` (declared later) is the valid direction.

`synchronized` and `unique_lock` take a `mutex` or `shared_mutex` and emit an exclusive lock.
`shared_lock` takes a `shared_mutex` and emits a shared/read lock. Every block has one matching
unlock at block exit. `return` and `jump` inside a lock block are rejected so the unlock cannot be
skipped. Locks are not reentrant.

## Atomics

Atomic scalar values use `load(order)`, `store(value, order)`, `exchange(value, order)` and
`compare_exchange(expected, desired, order)`. Orders are `relaxed`, `consume`, `acquire`,
`release`, `acq_rel` and `seq_cst`. Each operation emits the matching C11 `atomic_*_explicit`
form. `compare_exchange` returns `boolean`; `load` and `exchange` return the scalar type.

## Threads

```zlang
import { thread, spawn, join } from "@stdlib/concurrent";

stack result_type<thread, status_code> started = spawn task(move payload);
stack thread worker = started.get();
join worker;
```

`spawn` starts a declared function on a new thread and returns `result_type<thread, status_code>`.
Arguments are copied into a generated context or moved from heap handles. `join` waits for the thread
and returns `result_type<void, status_code>`. `thread` is the only joinable execution handle. Every
thread must be joined in the same function; an unjoined thread is `ZLANG3012`. Detached threads are
not part of this contract.

## Execution domains

`executor` is an `io_context`-like object. It does not create a thread. A thread calls `run()` on it;
`stop()` asks that loop to return. `post(target, task, ...)` publishes a task to an executor or to a
strand made with `make_strand(executor)`. Two tasks posted to the same strand run in order. A
`work_guard` keeps the executor polling while it is held. `after(executor, delay, task, ...)` posts a
timer handler back to the executor.

Every constructor and operation returns a result:

```zlang
import { executor, make_strand, post, after, work_guard } from "@stdlib/concurrent";

stack result_type<executor, status_code> created = executor();
stack executor pool = created.get();
stack result_type<strand, status_code> ordered_result = make_strand(pool);
stack strand ordered = ordered_result.get();
stack result_type<work_guard, status_code> guard_result = work_guard();
stack work_guard guard = guard_result.get();
guard.keep(pool);
post(pool, task, 1U);
post(ordered, task, 2U);
after(pool, 5U, stop_task, pool);
```

Executors and strands are posting targets, not threads. `join` accepts only a `thread`; a borrowed
heap owner that crosses into an executor or strand task without `move` is `ZLANG3016`.
