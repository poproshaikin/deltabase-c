# Plan: scalar functions as computed values (and why `NEXTVAL` is not the first one to build)

This is a design note, not a work order yet -- written down because the decision matters
before any code exists, not after.

The trigger was `NEXTVAL`. The question was how hard it would be to add, and the honest
answer split it into two unrelated-sized problems:

- `SELECT NEXTVAL(seq)` as its own statement-like construct: cheap, same shape as
  `CREATE SEQUENCE` (see `doc/SCOPE_AND_LIMITS.md` LIM-078). The increment-and-log logic
  already exists in `row_preprocessor.cpp:90-100` for `AUTOINCREMENT` and only needs
  extracting into a method.
- `NEXTVAL` usable as a general expression (`INSERT ... VALUES (NEXTVAL(seq))`, `WHERE`,
  `SET`): not cheap, because the engine has no concept of "a value produced by a function
  call" anywhere a value is currently expected. `parse_insert`'s `VALUES` loop does
  `match_or_throw(SqlTokenType::LITERAL)`; `WHERE`/`SET` expressions are `BinaryExpr` with
  `SqlToken` leaves, either `IDENTIFIER` or `LITERAL`. A function call does not fit either
  shape today.

So the real question this note answers: is a general "scalar function" mechanism the right
prerequisite for `NEXTVAL`, and if so, what does it actually need to look like.

---

## Design decisions

### D1 -- Aggregates are not a function-call mechanism, and don't generalize into one

It looks like they should be: `count(x)` is lexically `identifier(...)`, same as a function
call. But `to_aggregate_kind` (`sql/parser.cpp`) is a string match against six hardcoded
names, `SelectItem = std::variant<SqlToken, AggregateCall>` has exactly two alternatives, and
`AggregateCall`'s one argument must be a bare column, not an expression (see `SCOPE_AND_LIMITS.md`
LIM-022). The form is recognised **only** inside the `SELECT` list, and `AggregateNodeExecutor`
accumulates over a group of rows -- it has no notion of "the value of this call for one row".

A function like `NEXTVAL` or `substring` returns one value for one row; an aggregate returns
one value for a group of rows. Reusing the aggregate machinery would mean bending a
row-at-a-time concept through a row-group-at-a-time pipeline. Not worth it: a function call
needs its own AST node.

### D2 -- Purity is not an afterthought; it is the reason this needs a plan at all

Scalar functions split into two kinds that must not share one bucket:

- **Pure** (`substring`, `length`, `coerce`, ...): same inputs always give the same output,
  no interaction with storage or the transaction. Safe to evaluate anywhere an expression is
  currently allowed, any number of times, in any order.
- **Impure** (`nextval`, and anything like it later): has a side effect (advances a sequence,
  writes a WAL record) and must execute **exactly once** per logical call.

This distinction already matters to existing code, not just to a hypothetical future. The
planner's `estimate_selectivity`/`choose_scan_type` (`std_planner.cpp`) inspect a `WHERE`
condition to cost it, without executing it -- safe today only because a condition can hold
nothing but literals and columns. If a `WHERE` clause could legally contain `nextval(seq)`,
cost estimation looking at it "just to plan" would advance the sequence with no row actually
read. The general pattern -- some code walks an expression tree to analyse it rather than run
it -- will only grow (query rewriting, constant folding, `EXPLAIN`), so the gate belongs in
the type system from the first impure function, not retrofitted after the first silent
double-evaluation bug.

PostgreSQL encodes exactly this as a function's volatility: `IMMUTABLE` / `STABLE` /
`VOLATILE`. Not cargo-culted here -- independently necessary for the same reason.

```cpp
enum class FunctionVolatility { Pure, Impure };
```

### D3 -- One AST node, one evaluator extension, one placement rule

- `struct FunctionCallExpr { SqlToken name; std::vector<AstNode> args; };`, recognised
  wherever `VALUES`, `WHERE`, `SET` currently demand a literal or identifier.
- `Pure` calls dispatch through `Evaluator`, which already walks an expression tree for
  `WHERE` (`evaluator.cpp`) -- extending it to resolve a `FunctionCallExpr` into a `DataToken`
  is a dispatch table keyed by name, nothing structurally new.
- `Impure` calls are rejected by the semantic analyzer everywhere **except** `INSERT ...
  VALUES`, where the row-construction pipeline already executes once per row inside a
  transaction (`row_preprocessor.cpp`) -- the one place "exactly once, with a transaction" is
  already true by construction.

---

## Work order, if and when this gets built

1. `FunctionCallExpr` in the AST; parser recognises it in `VALUES` only, to start.
2. `Pure` dispatch in `Evaluator`; implement `length`/`substring` first -- zero coupling to
   storage or transactions, so they prove the plumbing without risking a correctness bug if
   something is wrong.
3. Extend recognition to `WHERE`/`SET` for `Pure` calls once (2) is solid.
4. The volatility gate in the semantic analyzer: `Impure` calls rejected outside `VALUES`.
5. `nextval` as the first and, for now, only `Impure` function -- see the `NEXTVAL` note
   above for the reusable increment-and-log logic.

Suggested split: (a) pure functions end to end, (b) the volatility gate plus `nextval`, so
the gate is tested against a real impure function rather than only in the abstract.

## Known limitations after this work

- No user-defined functions; the dispatch table is closed, like aggregates.
- No function overloading by argument type beyond what `coerce` makes explicit.
- `Impure` functions remain confined to `INSERT ... VALUES`; not `UPDATE ... SET`, not as a
  default value, not in `WHERE` -- each of those is a separate "is exactly-once true here"
  argument that this plan does not make.
- `NEXTVAL`'s own SQL surface (can it appear outside `VALUES`, e.g. `SELECT NEXTVAL(seq)` as
  a standalone scalar query) is a separate, smaller decision layered on top of this -- see
  the alternative scope ("Scope A") discussed when this note was written.
