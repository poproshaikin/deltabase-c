# Scope and Limits

This is the responsibility contract of the engine: what it promises, how far the
promise reaches, and what happens past that point. It is not a user guide.

Every row has a stable `LIM-nnn` identifier. The identifier never changes and the
row is never deleted -- when a limit is lifted, its **Status** changes instead, so
the table doubles as a history of where the boundaries used to be.

## Statuses

| Status | Meaning |
|---|---|
| **Guaranteed** | Promised behaviour. A test must assert it. |
| **Bounded** | Works up to a stated number; past it the engine fails with a named error code. |
| **Rejected** | Deliberately not supported, refused with a named error code. |
| **Undefined** | Outcome unknown or known to be wrong. This is the list of future bugs, not a feature list. |

`Undefined` is the valuable column. A row leaves it by becoming `Bounded` (the
failure gets a name), `Rejected` (the input gets refused) or `Guaranteed` (the
case gets implemented and tested). Rows marked *(unverified)* are inferred from
the code but not yet exercised by a probe or a test.

---

## SQL surface

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-001 | Guaranteed | — | Supported statements: `SELECT`, `INSERT`, `UPDATE`, `DELETE`, `CREATE TABLE`, `ALTER TABLE`, `DROP TABLE`, `CREATE INDEX`, `DROP INDEX`, `CREATE DATABASE`, `CREATE SCHEMA`, `BEGIN`, `COMMIT`, `ROLLBACK` |
| LIM-002 | Guaranteed | — | A request carries exactly one statement; a trailing `;` is accepted |
| LIM-003 | Rejected | SYNTAX_ERROR | Trailing input after a complete statement is refused ("Unexpected tokens after statement"), so statement batches in one request are not accepted |
| LIM-004 | Rejected | UNSUPPORTED_STATEMENT | SQL comments (`--`, `/* */`) are not recognised by the lexer |
| LIM-005 | Rejected | SYNTAX_ERROR | `JOIN` in any form |
| LIM-006 | Rejected | SYNTAX_ERROR | Subqueries, in any clause |
| LIM-007 | Rejected | SYNTAX_ERROR | `UNION`, `INTERSECT`, `EXCEPT` |
| LIM-008 | Rejected | SYNTAX_ERROR | `DISTINCT` (including `COUNT(DISTINCT x)`) |
| LIM-009 | Rejected | SYNTAX_ERROR | Column aliases (`SELECT x AS y`); `AS` is not a keyword |
| LIM-010 | Rejected | SYNTAX_ERROR | Table aliases (`FROM t AS x`) |
| LIM-011 | Rejected | SYNTAX_ERROR | Qualified column references (`t.col`); a column reference is a bare identifier. `schema.table` *is* supported for the table itself |
| LIM-012 | Rejected | SYNTAX_ERROR | Views, triggers, stored procedures, window functions, `CASE`, scalar functions |
| LIM-013 | Rejected | SYNTAX_ERROR | Prepared statements and parameter placeholders; every value is an inline literal |
| LIM-014 | Guaranteed | — | `SELECT` list is either `*` or a list of columns and aggregate calls; `*` may not be mixed with named items |
| LIM-015 | Guaranteed | COLUMN_COUNT_MISMATCH | `INSERT ... VALUES` accepts any number of row tuples. Every tuple must have the same arity as the column list, checked before execution, so a bad tuple inserts nothing at all |
| LIM-016 | Guaranteed | — | `UPDATE` and `DELETE` without `WHERE` affect every live row |
| LIM-017 | Guaranteed | — | `ORDER BY` supports several keys, each `ASC` (default) or `DESC` |
| LIM-018 | Rejected | SYNTAX_ERROR | `ORDER BY` by ordinal (`ORDER BY 1`) or by an expression; keys must be column identifiers |
| LIM-019 | Rejected | SYNTAX_ERROR | `NULLS FIRST` / `NULLS LAST`; null placement is fixed, see LIM-046 |
| LIM-020 | Guaranteed | — | `LIMIT` and `OFFSET` take non-negative integer literals and may be used together or separately |
| LIM-021 | Guaranteed | — | Aggregates: `COUNT(*)`, `COUNT(col)`, `SUM`, `AVG`, `MIN`, `MAX`. Aggregate names stay ordinary identifiers, so a column may be called `count` |
| LIM-022 | Rejected | UNSUPPORTED_STATEMENT | Expressions inside an aggregate argument (`SUM(a + b)`); the argument is a single column |
| LIM-023 | Guaranteed | — | `GROUP BY` takes one or more column names |
| LIM-024 | Rejected | AMBIGUOUS_COLUMN | A bare column in the select list of a grouped query that is not a grouping key |
| LIM-025 | Rejected | UNSUPPORTED_STATEMENT | `ORDER BY` combined with grouping or aggregation |
| LIM-026 | Guaranteed | — | `HAVING` has exactly the shape `<aggregate> <comparison> <literal>`; the aggregate need not appear in the select list |
| LIM-027 | Rejected | UNSUPPORTED_STATEMENT | `HAVING` on a bare column, on several conditions joined by `AND`/`OR`, or comparing two aggregates |
| LIM-028 | Guaranteed | — | `information_schema.tables` is readable (table_catalog, table_schema, table_name, table_type, column_count, index_count, total_rows, live_rows) |
| LIM-029 | Rejected | TABLE_NOT_EXISTS | `information_schema` contains no other virtual table -- no `columns`, `indexes` or `schemata` |

## Expressions and predicates

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-030 | Guaranteed | — | `WHERE` supports `==`, `!=`, `<`, `<=`, `>`, `>=`, `IS`, `AND`, `OR` and parentheses |
| LIM-031 | Guaranteed | — | `=` and `==` both mean equality in `WHERE` and `HAVING`; the parser rewrites assignment to equality there. `=` keeps its assignment meaning in `UPDATE ... SET`, where `==` is refused |
| LIM-032 | Rejected | UNEXPECTED_TOKEN | `NOT` in `WHERE`. The parser has a branch for it, but the lexer classifies `not` as a keyword, so the branch is unreachable |
| LIM-033 | Rejected | UNEXPECTED_TOKEN | Negative literals (`WHERE x == -5`); `-` is lexed as an operator and no unary minus exists |
| LIM-034 | Rejected | SYNTAX_ERROR | `LIKE`, `IN`, `BETWEEN`, `EXISTS` |
| LIM-173 | Rejected | INVALID_COMPARISON | `IS` may only be compared against `NULL`. The analyzer also keeps a guard against an assignment reaching a `WHERE` clause, which the parser no longer produces (LIM-031) |
| LIM-035 | Rejected | SYNTAX_ERROR | Arithmetic in any expression. `+ - * /` are lexed but no evaluator handles them |
| LIM-036 | Guaranteed | — | A comparison may be column-to-literal, column-to-column, or literal-to-literal |
| LIM-037 | Rejected | UNSUPPORTED_STATEMENT | A comparison whose left side is not a column is refused. The check runs before index selection, so the outcome does not depend on whether the table has an index |
| LIM-038 | Guaranteed | — | A comparison between incomparable types (e.g. `TEXT` with `INTEGER`) yields false rather than an error |

## Types and NULL

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-039 | Guaranteed | — | Four data types: `INTEGER`, `REAL`, `BOOL`, `TEXT`. No `DATE`, `TIME`, `DECIMAL`, `BLOB`, `UUID`, arrays or user types |
| LIM-040 | Bounded | — | `INTEGER` is 32-bit signed: it is stored as a C `int`, not as 64-bit. Values are limited to ±2 147 483 647 |
| LIM-041 | Rejected | TYPE_MISMATCH | A numeric literal that does not fit its type is refused. `std::stoi`/`std::stod` are wrapped, so an out-of-range or malformed literal no longer escapes as `std::out_of_range` |
| LIM-042 | Bounded | TYPE_MISMATCH | `SUM` over an `INTEGER` column accumulates in a `double`; a total outside the 32-bit range is refused instead of being narrowed silently. `SUM` over `REAL` and `AVG` are unaffected |
| LIM-043 | Guaranteed | — | `REAL` is an IEEE-754 double |
| LIM-044 | Guaranteed | — | Numeric literals accept an exponent (`1e3`, `2.5e-2`), which makes the literal `REAL`. There is no hex form, and a leading sign is not part of a literal (LIM-033) |
| LIM-045 | Guaranteed | — | Implicit coercion exists only between `INTEGER` and `REAL`, widening to `REAL`. Every other mixed pair is incomparable |
| LIM-046 | Guaranteed | — | Two different notions of comparison coexist by design: `WHERE` uses `DataToken::compare`, while sorting and index keys use `compare_ordered`, which gives `NULL` a rank -- last in `ASC`, first in `DESC` -- so that the comparator is a strict weak ordering and `std::sort` is not undefined |
| LIM-047 | Guaranteed | — | `NULL` propagates through aggregates per the standard: `COUNT(*)` counts rows, `COUNT(col)` counts non-null values, `SUM`/`MIN`/`MAX` over no non-null input yield `NULL`, `AVG` is always `REAL` |
| LIM-048 | Guaranteed | — | `AVG` and `SUM` require an `INTEGER` or `REAL` argument, checked by the analyzer |
| LIM-049 | **Undefined** | — | `WHERE` is two-valued, not three-valued: `x == NULL` is **true** when `x` is null, and `x != NULL` is false. SQL requires `UNKNOWN`, which filters the row out. Confirmed: `select * from t where amount == null` returns the null row |
| LIM-050 | **Undefined** | — | `IS` and `==` are the same operation in the evaluator, so `IS NOT NULL` has no spelling and `IS` carries no special null semantics |
| LIM-051 | Guaranteed | — | `TEXT` is compared as raw bytes, lexicographically, shorter prefix first. UTF-8 passes through untouched |
| LIM-052 | Rejected | — | No collations, no case-insensitive comparison, no `UPPER`/`LOWER`, no locale awareness |
| LIM-053 | Guaranteed | — | `BOOL` literals are `true`/`false`; the string `'1'` also converts to true |
| LIM-054 | Guaranteed | — | Bare identifiers are folded to lower case, so unquoted names are case-insensitive |
| LIM-055 | Guaranteed | — | A double-quoted identifier is folded to lower case exactly like a bare one, so `"Name"` and `name` are the same name |
| LIM-056 | Guaranteed | SYNTAX_ERROR | A string literal is delimited by single quotes and an embedded quote is written doubled (`'it''s'`). An unterminated literal is a syntax error, not a bare `std::runtime_error`. There are no backslash escapes |

## Catalog and DDL

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-057 | Guaranteed | — | `CREATE DATABASE` creates the directory layout and its own metadata; it runs on a detached provider with no catalog |
| LIM-058 | Rejected | UNSUPPORTED_STATEMENT | `DROP DATABASE`, `ALTER DATABASE` |
| LIM-059 | Guaranteed | — | `CREATE SCHEMA`; the default schema is `common`. `CREATE DATABASE` plans and executes the implicit `common` schema the same way |
| LIM-060 | Guaranteed | SCHEMA_NOT_EMPTY | `DROP SCHEMA` is supported and refuses a schema that still has tables; there is no `CASCADE` form and no `ALTER SCHEMA` |
| LIM-061 | Guaranteed | SCHEMA_NOT_EXISTS, TABLE_EXISTS, TABLE_NOT_EXISTS, COLUMN_EXISTS, COLUMN_NOT_EXISTS | Object existence is validated before execution and reported with a dedicated code |
| LIM-062 | Guaranteed | — | `ALTER TABLE` supports `ADD COLUMN`, `RENAME TO` (the table) and `DROP COLUMN`; several operations may appear in one statement |
| LIM-063 | Rejected | UNSUPPORTED_STATEMENT | `ALTER COLUMN`: changing a type, renaming a column, adding or dropping a constraint after creation |
| LIM-064 | Guaranteed | — | `ADD COLUMN` rewrites every data page in two phases: the metadata is updated first, then the pages, so an interrupted run is redone by recovery |
| LIM-065 | Guaranteed | FOREIGN_KEY_VIOLATION | Dropping a table or column that another table references is refused |
| LIM-066 | Rejected | — | No `TRUNCATE`, no `VACUUM`, no `ANALYZE`, no `EXPLAIN` |
| LIM-067 | Guaranteed | — | Table metadata lives in a single `.meta` file per table, cached by `CatalogCache` and flushed under the WAL rule |

## Constraints and sequences

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-068 | Guaranteed | — | Supported constraints: `NOT NULL`, `DEFAULT`, `AUTOINCREMENT`, `PRIMARY KEY`, `UNIQUE`, `FOREIGN KEY ... REFERENCES` |
| LIM-069 | Rejected | SYNTAX_ERROR | `CHECK` constraints. The error code `CHECK_VIOLATION` exists but nothing raises it |
| LIM-070 | Rejected | MULTIPLE_PK, NULLABLE_PK | At most one primary key per table, and it may not be nullable |
| LIM-071 | Guaranteed | — | A primary key implies `NOT NULL` and creates a unique B+ tree index automatically |
| LIM-072 | Rejected | UNSUPPORTED_STATEMENT | Composite (multi-column) primary keys, unique constraints and indexes. Every key is a single column |
| LIM-073 | Guaranteed | NOT_NULL_VIOLATION, UNIQUE_VIOLATION | `NOT NULL` and `UNIQUE` are enforced on every insert and update |
| LIM-074 | Bounded | — | `UNIQUE` is checked by scanning the table for the value, not through the index, so each insert into a unique column costs O(N) |
| LIM-075 | Guaranteed | FOREIGN_KEY_VIOLATION | A foreign key is enforced on insert: a value absent from the parent table is refused. Confirmed by probe |
| LIM-076 | Guaranteed | — | `ON DELETE CASCADE` removes the referencing rows. Confirmed by probe |
| LIM-077 | Guaranteed | INVALID_AUTOINCREMENT_TYPE | `AUTOINCREMENT` requires `INTEGER` and is backed by a persisted sequence file |
| LIM-078 | Guaranteed | SEQUENCE_NOT_EXISTS, SEQUENCE_EXISTS, SEQUENCE_IN_USE | `CREATE SEQUENCE`/`DROP SEQUENCE` are supported, schema-qualified like a table. `DROP SEQUENCE` refuses a sequence still backing an `AUTOINCREMENT` column. There is still no `NEXTVAL`, `ALTER SEQUENCE`, or any way to read/advance a standalone sequence from SQL -- a sequence not attached to a column is inert |
| LIM-079 | Bounded | — | A sequence value is a 32-bit int, consistent with LIM-040 |

## Indexes

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-080 | Guaranteed | — | `CREATE INDEX` / `DROP INDEX` build and drop a B+ tree over one column, with 64 keys per leaf and per internal node |
| LIM-081 | **Undefined** | — | The equality fast path in `DQLService::index_scan` requires the left node to be `COLUMN_IDENTIFIER`, but a `WHERE` expression always carries `IDENTIFIER` (only `UPDATE ... SET` is rewritten, in `semantic_analyzer.cpp:713`). The fast path is therefore dead code and **every** index scan walks the whole leaf chain |
| LIM-082 | **Undefined** | — | `IndexBPlusTree::find` returns at most **one** `RowPtr`, so an index can never report more than one matching row. Today the cost model assigns selectivity 1.0 to a non-unique index, which makes it unreachable for equality; if that constant changed, equality through a non-unique index would silently drop rows |
| LIM-083 | Bounded | — | The B+ tree supports `remove` (`DELETE` and the old value of an `UPDATE` on an indexed column both call it), matching the entry by key **and** `RowPtr` so a non-unique index removes the right one among duplicates. It is lazy: no borrowing from a sibling, no merging leaves or internal nodes, no root collapse -- a leaf only ever shrinks, so the tree never gets smaller once grown. Confirmed: a leaf keeps the correct single survivor after deleting one of two rows sharing a key, and after an `UPDATE` of an indexed column |
| LIM-084 | **Undefined** | — | The leaf-chain walk in `DQLService::index_scan` keeps a page pointer across `pager.get_page()` calls, which is the same pointer-lifetime hazard as LIM-098 |
| LIM-085 | Rejected | UNSUPPORTED_STATEMENT | No multi-column, partial, expression, covering, descending or hash indexes; no index-only scans |
| LIM-086 | Bounded | — | An index page is 4 KiB (`MAX_IP_SIZE`) |
| LIM-087 | **Undefined** | — | An index scan materialises its full result in memory before the first row is returned, so it is not a cursor and `LIMIT` cannot stop it early |
| LIM-171 | Guaranteed | GENERIC | Index page ids are unique within an index file. `last_page` is part of the on-disk format, so the allocator survives a reload; `create_page` refuses an id that already exists; and the leaf walk in `index_scan` tracks visited pages and refuses a cyclic chain rather than spinning forever while holding the database lock |
| LIM-172 | Bounded | — | No on-disk structure carries a format version. A format change makes existing files unreadable, which surfaces as a deserialization failure on attach rather than as misread data |

## Query planning and execution

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-088 | Guaranteed | — | Execution follows the Volcano model: every operator implements `open` / `next` / `close` and pulls from its child |
| LIM-089 | Guaranteed | — | Plan shape for a select: scan → filter → (sort by grouping keys → aggregate) → sort → project → limit. An aggregate node emits the final row shape, so nothing above it resolves column names |
| LIM-090 | Guaranteed | — | `ORDER BY` with `LIMIT`/`OFFSET` uses a bounded max-heap over `limit + offset` rows: O(k) memory and O(N log k) time instead of sorting everything |
| LIM-091 | Guaranteed | — | Sorting is stable: equal keys keep their arrival order, with the row id as the final tiebreaker |
| LIM-092 | Bounded | — | `ORDER BY` and `GROUP BY` are pipeline breakers: they read their whole input before producing a row. Only the `LIMIT` case is bounded, see LIM-090 |
| LIM-093 | Guaranteed | — | Grouping is done by sorting, not hashing, so output comes out in grouping-key order. There is no `HashAggregate` |
| LIM-094 | **Undefined** | — | The planner's selectivity estimates are three hard-coded constants -- 0.1 for equality on a unique index, 0.3 for a range, 1.0 otherwise -- with no statistics behind them, so plan choice on real data is guesswork |
| LIM-095 | **Undefined** | — | `total_rows` never decreases, because deleted rows are only flagged. Cost estimates therefore drift further from reality the more a table is rewritten |
| LIM-096 | Guaranteed | — | A sequential scan streams to the client when the estimate reaches 2048 rows, and is materialised below that |
| LIM-097 | Guaranteed | COLUMN_NOT_EXISTS | `ProjectionNodeExecutor::open` raises on a column it cannot resolve instead of asserting, so the check survives an `NDEBUG` build. Unreachable through SQL today, since the analyzer rejects unknown columns first |
| LIM-098 | Guaranteed | — | Projection preserves the order of the select list, so `select b, a` returns `b` first |

## Memory

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-099 | Bounded | MEMORY_BUDGET_EXCEEDED | Every query gets a `work_mem` budget, 64 MiB by default, reserved through RAII handles at the four accumulation sites (sequential scan, index scan, sort, limit) and released on `close` |
| LIM-100 | Guaranteed | — | Exceeding the budget fails the query loudly instead of exhausting the machine's memory |
| LIM-101 | **Undefined** | — | There is no spill to disk: no external merge sort and no spillable row store. A sort or a grouping over a dataset larger than `work_mem` cannot succeed at all, it can only fail cleanly |
| LIM-102 | Bounded | — | The budget counts the in-memory footprint of accumulated rows only. Buffer-pool pages, catalog caches and the WAL record cache are outside it, so total process memory is not bounded by `work_mem` |
| LIM-103 | **Undefined** | — | `FileWalManager` keeps every WAL record it has ever read or written in memory (`flushed_` plus `dirty_`), so WAL memory grows with the log and is never trimmed |

## Storage and pages

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-104 | Bounded | — | A data page is 32 KiB including its header (3×UUID + 2×RowId + row count + LSN) |
| LIM-105 | Bounded | — | A row must fit in one page: there is no overflow page and no out-of-line storage, so a `TEXT` value is limited by the page size |
| LIM-106 | Guaranteed | — | A page holds its rows deserialised in memory, as a `std::vector<DataRow>` |
| LIM-107 | **Undefined** | — | A pointer returned by the buffer pool stays valid only until the next page load; the invariant is not enforced because pages are not pinned. The id-based `get_table_page_ids` API makes the correct usage possible but nothing prevents the wrong one |
| LIM-108 | Bounded | — | The page cache holds 10 000 pages by default (`page_cache_size`), evicted LRU |
| LIM-176 | **Undefined** | — | `DROP TABLE` and `DROP SCHEMA` never delete the table's/schema's files from disk on a live run -- only `catalog_.delete_*` (in-memory) runs, plus the WAL record. The physical directory (`io_.delete_mt`/`delete_ms`) is only removed if the process later crashes and recovery replays that `DELETE_TABLE`/`DELETE_SCHEMA` record. Confirmed: dropping a table on a running process leaves its data directory on disk permanently |
| LIM-177 | Guaranteed | — | `Transaction::undo_one` now has an overload for `DropSequenceRecord`, mirroring its sibling `DropIndexRecord`: a rollback appends a `CLR_DROP_SEQUENCE` and restores the sequence in the catalog. Confirmed: dropping a sequence inside an explicit transaction, then rolling back, lets the same sequence be dropped again (`SEQUENCE_NOT_EXISTS` would fire otherwise), and `wal_dump` shows the `CLR_DROP_SEQUENCE` record right after the rollback |
| LIM-178 | Guaranteed | — | Deleting from the index is undo-safe in both senses: an active transaction's rollback restores the removed entry (`Transaction::undo_one` + `CLR_DELETE_INDEX_ENTRY`), and so does crash recovery's undo of a loser transaction, which is a dedicated exception carved out of the otherwise "redo-only" treatment the rest of `WALIndexRecord` gets. Confirmed: `wal_dump` shows a `CLR_DELETE_INDEX_ENTRY` written for a `DELETE` rolled back inside an explicit transaction, and the entry is back in the leaf afterward |
| LIM-179 | **Undefined** | — | `WriteIndexPageRecord` and `SetIndexRootRecord` -- the records behind every `insert`, leaf split and root creation -- are still never undone, online or during crash recovery; both paths treat the whole of `WALIndexRecord` as "redo-only" except for the one case (`DeleteIndexEntryRecord`) carved out for LIM-178. A rolled-back `INSERT` therefore still leaves its index-side structural changes (new pages, a new root) in place, same as before -- confirmed live: a leaf split inside a transaction survives that transaction's rollback. Harmless today for the reason given at LIM-083 (stale entries are filtered by the `OBSOLETE` flag, and `UNIQUE` is checked by a table scan, not through the index, LIM-074) but not a decision, just an unclosed gap |
| LIM-109 | **Undefined** | — | `DELETE` only sets an `OBSOLETE` flag. Space is never reclaimed, dead rows stay on the page forever and there is no compaction, so a table that is rewritten repeatedly grows without bound |
| LIM-110 | **Undefined** | — | Data pages and index pages carry **no checksum**. CRC32 protects only the control file and WAL records, so a torn or corrupted page is read back as valid data |
| LIM-111 | Guaranteed | — | Each table keeps its data pages as individual UUID-named files under `data/<db>/<schema>/tables/<table>/data/` |

## Transactions and isolation

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-112 | Guaranteed | — | Isolation is serializable, by strict two-phase locking at **whole-database** granularity: one shared/exclusive lock for everything, released only at commit or rollback |
| LIM-113 | Guaranteed | — | An explicit transaction takes the exclusive lock at `BEGIN`, so a read-only explicit transaction blocks every other session for its whole duration |
| LIM-114 | Guaranteed | — | A statement outside a transaction takes a shared lock, so concurrent readers do not block each other |
| LIM-115 | Bounded | — | A streamed `SELECT` holds its shared lock until the stream is exhausted or destroyed, so a client that stops reading blocks all writers until it disconnects |
| LIM-116 | Rejected | MULTIPLE_BEGIN, NO_ACTIVE_TXN | Nested `BEGIN`, and `COMMIT`/`ROLLBACK` with no transaction in progress |
| LIM-117 | Rejected | — | No savepoints, no `SET TRANSACTION`, no isolation-level choice, no read-only transactions |
| LIM-118 | Guaranteed | — | A write statement outside an explicit transaction runs in an implicit transaction that commits on success and rolls back on any exception |
| LIM-119 | Guaranteed | — | Rollback walks the transaction's WAL chain backwards and writes a compensation record (CLR) for each undoable change |
| LIM-120 | Guaranteed | — | No deadlock is possible between transactions, because there is exactly one lock and no lock ordering to get wrong |
| LIM-121 | **Undefined** | — | `WholeDbLockManager` stores one mode per transaction id, and `std::shared_mutex` cannot be upgraded. A shared-to-exclusive upgrade inside one transaction would overwrite the recorded mode and self-deadlock. No current path does this, so the hazard is structural, not reachable *(unverified)* |
| LIM-122 | Rejected | DB_LOCKED | Row-, page- and table-level locking; MVCC; snapshot isolation. Concurrency is one writer for the whole database |

## WAL and durability

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-123 | Guaranteed | — | Every change is logged before it is applied, with a before-image and an after-image, under a monotonically increasing 64-bit LSN |
| LIM-124 | Guaranteed | — | `COMMIT` returns only after the commit record is `fsync`'d, so a committed transaction survives a crash |
| LIM-125 | Guaranteed | — | The WAL rule holds on the DML path: each statement makes its log durable *before* the page is written, and the background flusher only writes pages whose LSN is already durable |
| LIM-126 | Bounded | — | Durability is paid per statement: every insert, update and delete performs its own `fsync`. There is no group commit and no asynchronous commit, so write throughput is bounded by disk flush latency |
| LIM-127 | Bounded | — | A WAL segment holds 1000 records and is named by its LSN range; segments are appended to and never truncated or recycled |
| LIM-128 | Guaranteed | — | Each WAL record carries a CRC32, verified on read |
| LIM-129 | Bounded | — | Dirty pages are flushed every 30 s (`checkpoint_interval_ms`), and only up to the durable LSN |
| LIM-130 | **Undefined** | — | `FlushCoordinator`'s destructor calls the unbounded `flush()`, which ignores the durable LSN. On shutdown a page may therefore reach disk ahead of its log record *(unverified)* |

## Recovery

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-131 | Guaranteed | — | Recovery is ARIES-shaped: scan the log, collect the commit and rollback sets, REDO everything committed or compensated, then UNDO the losers |
| LIM-132 | Guaranteed | — | Recovery is idempotent: it may be interrupted and re-run, because UNDO writes CLRs and REDO is driven by page LSNs |
| LIM-133 | Guaranteed | — | The control file records the last checkpoint LSN and is CRC32-protected; corruption is detected on read |
| LIM-134 | Rejected | — | No point-in-time recovery, no log archiving, no replication, no backup tooling |
| LIM-135 | **Undefined** | — | Recovery assumes the WAL is the only incomplete part of the database. Because data pages carry no checksum (LIM-110), a torn page is not detected and not repaired |

## Processes and concurrency

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-136 | Guaranteed | DB_LOCKED | A database is held by one process at a time, enforced with a non-blocking `flock` on a lock file. A second process is refused rather than left to corrupt it |
| LIM-137 | Guaranteed | — | Within one process, several sessions share one `StorageServiceProvider` per database through `StorageRegistry` |
| LIM-138 | Guaranteed | — | The server runs one detached thread per connection and one `Engine` per session, keyed by UUID |
| LIM-139 | Bounded | — | There is no connection limit, no thread pool and no backpressure: every accepted socket becomes a thread |
| LIM-140 | Rejected | — | No query cancellation except for a stream in progress (`CANCEL_STREAM`); no statement timeout |

## Network and protocol

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-141 | Guaranteed | — | Message types: `PING`, `PONG`, `QUERY`, `CREATE_DB`, `ATTACH_DB`, `CANCEL_STREAM`, `CLOSE` |
| LIM-142 | Guaranteed | — | Results are streamed to the client in chunks, and a stream may be cancelled mid-flight |
| LIM-143 | **Undefined** | — | There is **no authentication and no authorisation**: anyone who can open the port can attach any database and run any statement. There are no users, roles or grants |
| LIM-144 | Rejected | — | No TLS; the wire protocol is plaintext |
| LIM-145 | Guaranteed | — | The protocol is custom and binary; it is not the PostgreSQL or MySQL wire protocol, so no third-party client can connect |
| LIM-146 | Guaranteed | — | A session thread catches `std::exception`, so a failing query ends that session's statement without taking the server down |
| LIM-147 | Rejected | — | No connection pooling, no session parameters, no `SET` of any kind |

## CLI and tools

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-148 | Guaranteed | — | The CLI reads one statement per line through linenoise, with `.c <db>` to connect and `.q` to quit |
| LIM-149 | Guaranteed | — | The CLI catches `EngineException` and, separately, any other `std::exception`, so an error that escapes the engine's codes is reported as `ERR: internal` instead of terminating the process |
| LIM-150 | Guaranteed | — | Dump tools exist for each on-disk structure: `wal_dump`, `dp_dump`, `mt_dump`, `index_dump` |
| LIM-151 | Rejected | — | No `\d`-style introspection commands, no output formats other than the ASCII table, no script files, no transcript |

## Configuration

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-152 | **Undefined** | — | `Config`'s constructors are private and there is no configuration file or command-line switch, so `work_mem`, `page_cache_size` and `checkpoint_interval_ms` can only be changed by editing the source or from tests |
| LIM-153 | Guaranteed | — | The data directory is derived from the executable's location, not from an environment variable |
| LIM-154 | Guaranteed | — | Defaults: `work_mem` 64 MiB, `page_cache_size` 10 000 pages, `checkpoint_interval_ms` 30 000, default schema `common` |

## Platform

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-155 | Guaranteed | — | Target platform is Linux with GCC and C++20; the build is CMake plus Ninja |
| LIM-156 | Bounded | — | Durability and the single-process guarantee rely on POSIX `fsync` and `flock`. A Windows path exists for the file lock but is not tested |
| LIM-157 | **Undefined** | — | The on-disk format assumes a little-endian host: integers and doubles are compared and stored byte-wise with no conversion, so a database file is not portable across endianness |
| LIM-158 | Bounded | — | External dependencies are `libuuid` and the bundled `linenoise-ng` |
| LIM-159 | Rejected | — | No client driver yet; the planned C# ADO.NET provider does not exist |

## Semantic validation

These rows exist so that every error code the engine can raise is accounted for.

| ID | Status | Error code | Statement |
|---|---|---|---|
| LIM-160 | Guaranteed | DB_NOT_ATTACHED | Every statement except `CREATE DATABASE` requires an attached database |
| LIM-161 | Guaranteed | DB_EXISTS, DB_NOT_EXISTS | Creating a database that exists, or attaching one that does not, is refused before any file is touched |
| LIM-162 | Guaranteed | SCHEMA_EXISTS | Creating a schema that already exists is refused |
| LIM-163 | Guaranteed | INDEX_EXISTS, INDEX_NOT_EXISTS | Creating an index that exists, or dropping one that does not, is refused |
| LIM-164 | Guaranteed | COLUMN_COUNT_MISMATCH | With an explicit column list, the number of values must match it exactly; without one, the values may be fewer than the table's columns but never more |
| LIM-165 | Guaranteed | TYPE_MISMATCH | Each inserted or assigned literal must be compatible with its column's type, and a `HAVING` literal with the aggregate's result type |
| LIM-166 | Guaranteed | REF_TABLE_NOT_EXISTS, REF_COLUMN_NOT_EXISTS | A foreign key must name an existing table and column |
| LIM-167 | Guaranteed | REF_COLUMN_TYPE_MISMATCH | A foreign key's two columns must have the same type; there is no coercion across a reference |
| LIM-168 | Guaranteed | REF_COLUMN_NOT_UNIQUE | A foreign key may only reference a unique column |
| LIM-169 | Guaranteed | REF_COLUMN_NOT_NULL | `ON DELETE SET NULL` is refused when the referencing column is `NOT NULL`, since the action could not be carried out. `ON DELETE` supports `CASCADE`, `RESTRICT` and `SET NULL` |
| LIM-170 | Guaranteed | — | Validation runs fully before planning: an invalid statement touches no data and writes no WAL record |

---

## How to read the Undefined rows

There are twenty-one of them, in four groups. The groups matter more than the
individual rows, because each group has one kind of fix.

1. **Silent wrong answers** -- LIM-049, LIM-050. The engine answers and the
   answer deviates from SQL. These need a decision first (match the standard, or
   declare a dialect), then a test either way.
2. **Unenforced invariants** -- LIM-084, LIM-107, LIM-121, LIM-130. The code is
   correct today only because no caller currently does the wrong thing. Pinning
   buffer-pool pages (LIM-107) has the widest reach.
3. **Broken mechanisms** -- LIM-081. Not a missing feature: code that exists
   and does the wrong thing. The equality fast path never runs, so every index
   scan walks the whole leaf chain.
4. **Structural gaps** -- LIM-082, LIM-087, LIM-094, LIM-095, LIM-101,
   LIM-103, LIM-109, LIM-110, LIM-135, LIM-143, LIM-152, LIM-157, LIM-176. A mechanism is
   missing rather than broken: index delete, an index cursor, statistics,
   spilling, space reclamation, WAL cache trimming, page checksums,
   authentication, runtime configuration, endianness independence.

## Keeping this file honest

The table is meant to be checked by the build rather than by reading. Three
links to the code, none of them implemented yet:

- every value in `EngineException::Code` must appear in some row (today all 36 do);
- every `Rejected` and `Bounded` row must have a `TEST(limits, LIM_nnn_…)`;
- every `Undefined` row must be anchored by a `// LIM-nnn` comment at the site in
  `src/` that it describes.
