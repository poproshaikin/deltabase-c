# Plan: undoing a B+-tree insert (`SCOPE_AND_LIMITS.md` LIM-179)

Not a "recovery doesn't work" problem. REDO of an index mutation already works: a
crash that happens after commit replays `WriteIndexPageRecord`/`SetIndexRootRecord`
correctly, via plain LSN-gated snapshot overwrite (`redo_index`). The gap is
specifically UNDO -- reverting an *uncommitted* insert, either through a live
`rollback` or through crash recovery's loser-transaction pass. `DeleteIndexEntryRecord`
already closed this for delete (LIM-178); insert is still open.

---

## Design decisions

### D1 -- `SetIndexRootRecord` first: nothing structural blocks it

```cpp
struct SetIndexRootRecord { IndexId index_id; IndexPageId before; IndexPageId after; };
```

It already carries `before`. Undo is one line: `file.root_page = record.before`.
Same shape as the `DeleteIndexEntryRecord` fix already shipped: a new `undo_one`,
a new `CLR_SET_INDEX_ROOT`, the same carve-out in `RecoveryManager::undo()`'s
loser pass. Do this first -- it is cheap and fully independent of D2.

### D2 -- `WriteIndexPageRecord`: logical undo, not physical

`WriteIndexPageRecord` is an after-only page snapshot, used for three different
kinds of change: content of an existing page (has a "before"), only `.parent` of
an existing page (has a "before", but not for `.data`), and an entirely new page
from `create_page()` (no "before" exists at all, and `IIndexPager` has no
page-removal primitive to undo the creation itself).

**Rejected: physical before-image undo.** Give the record an optional `before`
(data + parent pair), add a `delete_page` primitive to `IIndexPager`, add a CLR,
distinguish the three cases on undo. Touches the stable, tested insert path
(`insert_into_leaf`, both `split_*_and_propagate`, `insert_into_parent`) and adds
real structural surface (page removal) for a benefit that is otherwise harmless
garbage. More code, more risk, for a case that doesn't need to be exact.

**Chosen: reuse `remove()` as the compensating action.** The compensation for
"inserted `{key, row_ptr}`" is "remove `{key, row_ptr}`" -- exactly what LIM-178
already built and already made undo-safe. This mirrors how row-level undo
already works in this codebase: undoing `InsertRecord` doesn't reconstruct the
page's prior bytes, it flags the row `OBSOLETE` (`CLRInsertRecord`). Logical
compensation, not physical replay, is the established pattern here.

One new record, `InsertIndexEntryRecord` (`index_id`, `index_page_id`, `key`,
`row_ptr`), logged once per call to `IndexBPlusTree::insert()` -- alongside, not
instead of, the existing `WriteIndexPageRecord`/`SetIndexRootRecord` calls, which
keep doing their job for REDO. It needs no CLR of its own: `undo_one` builds a
pager + tree and calls `tree.remove(key, row_ptr, txn)`, which already generates
its own `DeleteIndexEntryRecord` and CLR.

A split's extra pages (new leaf, new internal node, new root) are left behind as
garbage after a rollback -- the same already-accepted kind of garbage as
LIM-083 (dead entries, no shrink). What changes is that the *key* is gone, which
is the part that was actually wrong before.

### D3 -- `InsertIndexEntryRecord` must be excluded from REDO

This is the detail most likely to be gotten wrong. If crash recovery's normal
REDO pass ever replayed `InsertIndexEntryRecord` by re-running the logical
insert, it would duplicate the key: the matching `WriteIndexPageRecord` has
*already* reconstructed the correct post-insert leaf from its physical snapshot.
`InsertIndexEntryRecord` exists purely to give undo something to act on and must
be a no-op on REDO -- not registered in `WALIndexRecord`, and not reachable from
the top-level `redo()` dispatcher at all, the way `BeginTxnRecord`/`CommitTxnRecord`/
`RollbackTxnRecord` already aren't. Verify this precisely against the dispatcher
before shipping, not by assumption.

---

## Work order

1. `SetIndexRootRecord` undo: online (`Transaction::undo_one`) and the loser-pass
   carve-out in `RecoveryManager::undo()`. Independent of everything below.
2. `InsertIndexEntryRecord`: the struct, and the one log call at the top of
   `IndexBPlusTree::insert()`.
3. `Transaction::undo_one(const InsertIndexEntryRecord&)`: construct `BPIndexPager`
   + `IndexBPlusTree` over `r.index_id`, call `remove(r.key, r.row_ptr, txn)`.
4. The same carve-out in `RecoveryManager::undo()`'s loser pass. No need for a
   full `IndexBPlusTree` there -- the existing `remove_from_leaf` static helper
   (written for LIM-178) is enough, since lazy delete doesn't need a path.
5. Confirm D3 explicitly: `InsertIndexEntryRecord` must not appear in any variant
   the main `redo()` dispatcher visits.
6. Test: `begin; insert (forces a split); rollback;` -- `index_dump` should show
   the key gone and the split's extra pages still present. Both are correct.

## Known limitations after this work

- Structural garbage from a rolled-back split (extra leaf, extra internal node,
  an unnecessarily-created root) is never reclaimed, during this work or after.
  Consistent with LIM-083's existing "no shrink" limitation -- a deliberate
  non-goal, not a gap this plan is meant to close.
- Does not touch the harder physical-undo machinery D2 rejected; if a future
  need for byte-exact undo of index pages appears (unlikely, since nothing here
  requires it), that is a separate decision, not an extension of this plan.
