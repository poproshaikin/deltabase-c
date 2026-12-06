//
// Created by poproshaikin on 3/23/26.
//

#include "recovery_manager.hpp"

#include "type_traits.hpp"

#include <algorithm>

namespace
{
    using namespace types;

    bool
    remove_from_leaf(IndexFile& file, IndexPageId page_id, const DataToken& key, const RowPtr& row_ptr)
    {
        for (auto& page : file.pages)
        {
            if (page.id != page_id || !page.is_leaf)
                continue;

            auto& leaf = std::get<LeafIndexNode>(page.data);
            for (size_t i = 0; i < leaf.keys.size(); ++i)
            {
                if (DataToken::compare_ordered(leaf.keys[i], key) != 0 || leaf.rows[i] != row_ptr)
                    continue;

                leaf.keys.erase(leaf.keys.begin() + static_cast<long>(i));
                leaf.rows.erase(leaf.rows.begin() + static_cast<long>(i));
                return true;
            }
            return false;
        }
        return false;
    }

    void
    insert_into_leaf(IndexFile& file, IndexPageId page_id, const DataToken& key, const RowPtr& row_ptr)
    {
        for (auto& page : file.pages)
        {
            if (page.id != page_id || !page.is_leaf)
                continue;

            auto& leaf = std::get<LeafIndexNode>(page.data);
            size_t pos = 0;
            while (pos < leaf.keys.size() && DataToken::compare_ordered(leaf.keys[pos], key) < 0)
                ++pos;

            if (pos < leaf.keys.size() &&
                DataToken::compare_ordered(leaf.keys[pos], key) == 0 && leaf.rows[pos] == row_ptr)
                return;

            leaf.keys.insert(leaf.keys.begin() + static_cast<long>(pos), key);
            leaf.rows.insert(leaf.rows.begin() + static_cast<long>(pos), row_ptr);
            return;
        }
    }
}

namespace recovery
{
    using namespace types;

    RecoveryManager::RecoveryManager(wal::IWALManager& wal, storage::IIOManager& io)
        : wal_(wal), io_(io)
    {
    }

    void
    RecoveryManager::recover()
    {
        auto wal = wal_.read_all_logs();
        auto commit_lsns = get_commit_lsns(wal);
        auto rollback_lsns = get_rollback_lsns(wal);
        auto last_lsn_per_txn = get_last_lsns(wal);

        LSN last_checkpoint = io_.read_control_file().last_checkpoint_lsn;

        for (const auto& record : wal)
            redo(record, commit_lsns, last_checkpoint);

        auto active_txns = get_active_txns(last_lsn_per_txn, commit_lsns, rollback_lsns);
        undo(active_txns);
    }

    // ### REDO ###

    void
    RecoveryManager::redo(
        const WALRecord& record,
        const std::unordered_map<TxnId, LSN>& commit_lsns,
        LSN last_checkpoint
    )
    {
        std::visit(
            [&]<typename TRecord>(const TRecord& r)
            {
                using R = std::decay_t<TRecord>;

                if constexpr (misc::is_in_variant_v<R, WALCLRRecord>)
                {
                    if (r.lsn <= last_checkpoint)
                        return;

                    if constexpr (wal_log::has_page_id_v<R>)
                        redo_data(r);
                    else
                        redo_meta(r);

                    return;
                }

                // REDO only committed txns
                if (!commit_lsns.contains(r.txn_id))
                    return;

                // Skip records not needing redo by checkpoint boundary
                if (r.lsn <= last_checkpoint)
                    return;

                // Safety: ignore records after commit marker (if malformed WAL)
                if (r.lsn > commit_lsns.at(r.txn_id))
                    return;

                if constexpr (misc::is_in_variant_v<R, WALDataRecord>)
                    redo_data(r);
                else if constexpr (misc::is_in_variant_v<R, WALMetaRecord>)
                    redo_meta(r);
                else if constexpr (misc::is_in_variant_v<R, WALIndexRecord>)
                    redo_index(r);
            },
            record
        );
    }

    void
    RecoveryManager::redo_data(const WALDataRecord& record)
    {
        std::visit(
            [&](const auto& r)
            {
                auto page = io_.read_data_page(r.page_id);
                auto mt = io_.read_table_meta(r.table_id);
                if (!page)
                    page = std::make_unique<DataPage>(io_.create_page(mt, r.page_id));

                if (page->last_lsn < r.lsn)
                {
                    redo(r, *page);
                    page->last_lsn = r.lsn;
                    io_.write(*page);
                }
            },
            record
        );
    }

    static std::pair<MetaTable, MetaIndex>
    find_index_owner(storage::IIOManager& io, const IndexId& index_id)
    {
        for (auto& table : io.read_tables_meta())
            for (auto& mi : table.indexes)
                if (mi.id == index_id)
                    return {table, mi};

        throw std::runtime_error("Recovery: index not found for id");
    }

    void
    RecoveryManager::redo_index(const WALIndexRecord& record)
    {
        std::visit(
            [&](const auto& r)
            {
                auto file = io_.read_index_file(r.index_id);
                if (!file)
                {
                    auto owner = find_index_owner(io_, r.index_id);
                    file = std::make_unique<IndexFile>(
                        io_.create_index_file(owner.first.schema_id, owner.first.id, owner.second));
                }

                if (file->last_lsn < r.lsn)
                {
                    redo(r, *file);
                    file->last_lsn = r.lsn;
                    io_.write(*file);
                }

            },
            record);
    }

    void
    RecoveryManager::redo_meta(const WALRecord& record)
    {
        std::visit(
            [this]<typename TRecord>(const TRecord& r)
            {
                using R = std::decay_t<TRecord>;
                if constexpr (misc::is_in_variant_v<R, WALMetaRecord> ||
                              misc::is_in_variant_v<R, WALMetaCLRRecord>)
                {
                    redo(r);
                }
            },
            record
        );
    }

    void
    RecoveryManager::redo(const CreateSchemaRecord& record)
    {
        io_.write_ms(record.schema, true);
    }

    void
    RecoveryManager::redo(const UpdateSchemaRecord& record)
    {
        io_.write_ms(record.after, true);
    }

    void
    RecoveryManager::redo(const DeleteSchemaRecord& record)
    {
        io_.delete_ms(record.before);
    }

    void
    RecoveryManager::redo(const CLRCreateSchemaRecord& record)
    {
        io_.delete_ms(record.schema);
    }

    void
    RecoveryManager::redo(const CLRUpdateSchemaRecord& record)
    {
        io_.write_ms(record.before, true);
    }

    void
    RecoveryManager::redo(const CLRDeleteSchemaRecord& record)
    {
        io_.write_ms(record.before, true);
    }

    void
    RecoveryManager::redo(const CreateTableRecord& record)
    {
        io_.write_mt(record.after);
    }

    void
    RecoveryManager::redo(const UpdateTableRecord& record)
    {
        io_.write_mt(record.after);
    }

    void
    RecoveryManager::redo(const DeleteTableRecord& record)
    {
        io_.delete_mt(record.before);
    }

    void
    RecoveryManager::redo(const CLRCreateTableRecord& record)
    {
        io_.delete_mt(record.after);
    }

    void
    RecoveryManager::redo(const CLRUpdateTableRecord& record)
    {
        io_.write_mt(record.before);
    }

    void
    RecoveryManager::redo(const CLRDeleteTableRecord& record)
    {
        io_.write_mt(record.before);
    }

    void
    RecoveryManager::redo(const CreateIndexRecord& record)
    {
        auto table = io_.read_table_meta(record.after.table_id);
        table.indexes.push_back(record.after);
        io_.write_mt(table);
    }

    void
    RecoveryManager::redo(const CLRCreateIndexRecord& record)
    {
        auto table = io_.read_table_meta(record.after.table_id);
        std::erase_if(table.indexes,
                      [&](const MetaIndex& value)
                      {
                          return value.id == record.after.id;
                      });
        io_.write_mt(table);
    }

    void
    RecoveryManager::redo(const DropIndexRecord& record)
    {
        auto table = io_.read_table_meta(record.before.table_id);
        std::erase_if(table.indexes,
                      [&](const MetaIndex& value)
                      {
                          return value.id == record.before.id;
                      });
        io_.write_mt(table);
    }

    void
    RecoveryManager::redo(const CLRDropIndexRecord& record)
    {
        auto table = io_.read_table_meta(record.before.table_id);
        table.indexes.push_back(record.before);
        io_.write_mt(table);
    }

    static MetaSequence
    with_schema_name(MetaSequence seq, storage::IIOManager& io)
    {
        if (seq.schema_name.empty())
            seq.schema_name = io.read_schema_meta(seq.schema_id).name;
        return seq;
    }

    void
    RecoveryManager::redo(const CreateSequenceRecord& record)
    {
        io_.write_seq(with_schema_name(record.after, io_), true);
    }

    void
    RecoveryManager::redo(const CLRCreateSequenceRecord& record)
    {
        io_.delete_seq(with_schema_name(record.after, io_));
    }

    void
    RecoveryManager::redo(const UpdateSequenceRecord& record)
    {
        io_.write_seq(with_schema_name(record.after, io_), true);
    }

    void
    RecoveryManager::redo(const CLRUpdateSequenceRecord& record)
    {
        io_.write_seq(with_schema_name(record.before, io_), true);
    }

    void
    RecoveryManager::redo(const DropSequenceRecord& record)
    {
        io_.delete_seq(with_schema_name(record.before, io_));
    }

    void
    RecoveryManager::redo(const CLRDropSequenceRecord& record)
    {
        io_.write_seq(with_schema_name(record.before, io_), true);
    }

    void
    RecoveryManager::redo(const BeginTxnRecord&)
    {
    }

    void
    RecoveryManager::redo(const CommitTxnRecord&)
    {
    }

    void
    RecoveryManager::redo(const RollbackTxnRecord&)
    {
    }

    void
    RecoveryManager::redo(const InsertRecord& record, DataPage& page)
    {
        page.rows.push_back(record.after);
    }

    void
    RecoveryManager::redo(const UpdateRecord& record, DataPage& page)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.before.id)
                continue;

            row.flags |= DataRowFlags::OBSOLETE;
            break;
        }

        page.rows.push_back(record.after);
    }

    void
    RecoveryManager::redo(const DeleteRecord& record, DataPage& page)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.before.id)
                continue;

            row.flags |= DataRowFlags::OBSOLETE;
            break;
        }
    }

    void
    RecoveryManager::redo(const LinkDataPageRecord& record, DataPage& page)
    {
        page.next = record.after;
    }

    void
    RecoveryManager::redo(const WriteIndexPageRecord& record, IndexFile& file)
    {
        for (auto& page : file.pages)
        {
            if (page.id == record.index_page_id)
            {
                page.data = record.after;
                page.parent = record.parent;
                return;
            }
        }

        IndexPage page;
        page.id = record.index_page_id;
        page.index_id = record.index_id;
        page.parent = record.parent;
        page.data = record.after;
        page.is_leaf = record.is_leaf;

        file.pages.push_back(page);
        file.last_page = std::max(file.last_page, page.id);
    }

    void
    RecoveryManager::redo(const SetIndexRootRecord& record, IndexFile& file)
    {
        file.root_page = record.after;
    }

    void
    RecoveryManager::redo(const DeleteIndexEntryRecord& record, IndexFile& file)
    {
        remove_from_leaf(file, record.index_page_id, record.key, record.row_ptr);
    }

    void
    RecoveryManager::redo(const CLRDeleteIndexEntryRecord& record, IndexFile& file)
    {
        insert_into_leaf(file, record.index_page_id, record.key, record.row_ptr);
    }

    void
    RecoveryManager::redo(const CLRInsertRecord& record, DataPage& page)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.after.id)
                continue;

            row.flags |= DataRowFlags::OBSOLETE;
            break;
        }
    }

    void
    RecoveryManager::redo(const CLRUpdateRecord& record, DataPage& page)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.after.id)
                continue;

            row.tokens = record.before.tokens;
            row.flags &= ~DataRowFlags::OBSOLETE;
            break;
        }
    }

    void
    RecoveryManager::redo(const CLRDeleteRecord& record, DataPage& page)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.before.id)
                continue;

            row.flags &= ~DataRowFlags::OBSOLETE;
            break;
        }
    }

    void
    RecoveryManager::undo(const std::unordered_map<TxnId, LSN>& active_lsns)
    {
        for (const auto& [txn_id, last_lsn] : active_lsns)
        {
            LSN current = last_lsn;
            LSN txn_prev_lsn = last_lsn;
            bool rollback_marker_seen = false;

            while (current != 0)
            {
                auto record = wal_.read_log(current);

                std::visit(
                    [&]<typename TRecord>(const TRecord& r)
                    {
                        using R = std::decay_t<TRecord>;

                        if constexpr (std::is_same_v<R, RollbackTxnRecord>)
                        {
                            txn_prev_lsn = r.lsn;
                            rollback_marker_seen = true;
                            current = 0;
                            return;
                        }

                        if constexpr (misc::is_in_variant_v<R, WALCLRRecord>)
                        {
                            txn_prev_lsn = r.lsn;
                            current = r.undo_next_lsn;
                            return;
                        }
                        else if constexpr (std::is_same_v<R, DeleteIndexEntryRecord>)
                        {
                            auto file = io_.read_index_file(r.index_id);
                            if (!file)
                            {
                                current = r.prev_lsn;
                                return;
                            }

                            auto clr = make_clr(r);
                            clr = std::visit(
                                [&](auto rec) -> WALRecord
                                {
                                    rec.lsn = txn_prev_lsn;
                                    return rec;
                                },
                                clr
                            );

                            LSN clr_lsn = wal_.get_next_lsn();
                            wal_.append_log(clr);
                            wal_.flush();

                            undo_record(r, *file, clr_lsn);
                            io_.write(*file);

                            txn_prev_lsn = clr_lsn;
                            current = r.prev_lsn;
                            return;
                        }
                        else if constexpr (
                            std::is_same_v<R, LinkDataPageRecord> ||
                            misc::is_in_variant_v<R, WALIndexRecord>)
                        {
                            // redo-only: physical page linking is never undone
                            current = r.prev_lsn;
                            return;
                        }
                        else if constexpr (misc::is_in_variant_v<R, WALDataRecord>)
                        {
                            auto page = io_.read_data_page(r.page_id);
                            if (!page)
                            {
                                current = r.prev_lsn;
                                return;
                            }

                            auto clr = make_clr(r);
                            clr = std::visit(
                                [&](auto rec) -> WALRecord
                                {
                                    rec.lsn = txn_prev_lsn;
                                    return rec;
                                },
                                clr
                            );

                            LSN clr_lsn = wal_.get_next_lsn();
                            wal_.append_log(clr);
                            wal_.flush();

                            undo_record(r, *page, clr_lsn);
                            io_.write(*page);

                            txn_prev_lsn = clr_lsn;
                        }
                        else if constexpr (misc::is_in_variant_v<R, WALMetaRecord>)
                        {
                            auto clr = make_clr(r);
                            clr = std::visit(
                                [&](auto rec) -> WALRecord
                                {
                                    rec.lsn = txn_prev_lsn;
                                    return rec;
                                },
                                clr
                            );

                            LSN clr_lsn = wal_.get_next_lsn();
                            wal_.append_log(clr);
                            wal_.flush();

                            undo_record(r);
                            txn_prev_lsn = clr_lsn;
                        }

                        current = r.prev_lsn;
                    },
                    record
                );
            }

            if (!rollback_marker_seen)
            {
                RollbackTxnRecord rollback_marker(txn_prev_lsn, 0, txn_id);
                wal_.append_log(rollback_marker);
                wal_.flush();
            }
        }
    }

    void
    RecoveryManager::undo_record(const InsertRecord& record, DataPage& page, LSN last_lsn)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.after.id)
                continue;

            row.flags |= DataRowFlags::OBSOLETE;
            break;
        }

        page.last_lsn = last_lsn;
    }

    void
    RecoveryManager::undo_record(const UpdateRecord& record, DataPage& page, LSN last_lsn)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.after.id)
                continue;

            row.tokens = record.before.tokens;
            row.flags &= ~DataRowFlags::OBSOLETE;
            break;
        }

        page.last_lsn = last_lsn;
    }

    void
    RecoveryManager::undo_record(const DeleteRecord& record, DataPage& page, LSN last_lsn)
    {
        for (auto& row : page.rows)
        {
            if (row.id != record.before.id)
                continue;

            row.flags &= ~DataRowFlags::OBSOLETE;
            break;
        }

        page.last_lsn = last_lsn;
    }

    void
    RecoveryManager::undo_record(const CreateSchemaRecord& record)
    {
        io_.delete_ms(record.schema);
    }

    void
    RecoveryManager::undo_record(const UpdateSchemaRecord& record)
    {
        io_.write_ms(record.before, true);
    }

    void
    RecoveryManager::undo_record(const DeleteSchemaRecord& record)
    {
        io_.write_ms(record.before, true);
    }

    void
    RecoveryManager::undo_record(const CreateTableRecord& record)
    {
        io_.delete_mt(record.after);
    }

    void
    RecoveryManager::undo_record(const UpdateTableRecord& record)
    {
        io_.write_mt(record.before);
    }

    void
    RecoveryManager::undo_record(const DeleteTableRecord& record)
    {
        io_.write_mt(record.before);
    }

    void
    RecoveryManager::undo_record(const CreateIndexRecord& record)
    {
        MetaTable table = io_.read_table_meta(record.after.table_id);
        std::erase_if(table.indexes,
                      [&](MetaIndex& value)
                      {
                          return value.id == record.after.id;
                      });
        io_.write_mt(table);
    }

    void
    RecoveryManager::undo_record(const DropIndexRecord& record)
    {
        MetaTable table = io_.read_table_meta(record.before.table_id);
        table.indexes.push_back(record.before);
        io_.write_mt(table);
    }

    void
    RecoveryManager::undo_record(const CreateSequenceRecord& record)
    {
        io_.delete_seq(with_schema_name(record.after, io_));
    }

    void
    RecoveryManager::undo_record(const UpdateSequenceRecord& record)
    {
        io_.write_seq(with_schema_name(record.before, io_), true);
    }

    void
    RecoveryManager::undo_record(const DropSequenceRecord& record)
    {
        io_.write_seq(with_schema_name(record.before, io_), true);
    }

    void
    RecoveryManager::undo_record(const CreateSchemaRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        // undo a CREATE = the schema must disappear again, mirrors io_.delete_ms(record.schema)
        // deletion needs no last_lsn: an erased entry is never flushed again
        catalog.delete_schema(record.schema.id);
    }

    void
    RecoveryManager::undo_record(const UpdateSchemaRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        catalog.save_schema(record.before, last_lsn);
    }

    void
    RecoveryManager::undo_record(const DeleteSchemaRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        // undo a DELETE = bring the before-image back
        catalog.save_schema(record.before, last_lsn);
    }

    void
    RecoveryManager::undo_record(const CreateTableRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        catalog.delete_table(record.after.id);
    }

    void
    RecoveryManager::undo_record(const UpdateTableRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        catalog.save_table(MetaTable(record.before), last_lsn);
    }

    void
    RecoveryManager::undo_record(const DeleteTableRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        catalog.save_table(MetaTable(record.before), last_lsn);
    }

    void
    RecoveryManager::undo_record(const CreateIndexRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        if (auto* table = catalog.get_table(record.after.table_id))
        {
            std::erase_if(table->indexes,
                          [&](const MetaIndex& value)
                          {
                              return value.id == record.after.id;
                          });
            catalog.mark_dirty(table, last_lsn);
        }
    }

    void
    RecoveryManager::undo_record(const DropIndexRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        if (auto* table = catalog.get_table(record.before.table_id))
        {
            table->indexes.push_back(record.before);
            catalog.mark_dirty(table, last_lsn);
        }
    }

    void
    RecoveryManager::undo_record(const CreateSequenceRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        catalog.delete_sequence(record.after.id);
    }

    void
    RecoveryManager::undo_record(const UpdateSequenceRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        catalog.put(record.before, last_lsn);
    }

    void
    RecoveryManager::undo_record(const DropSequenceRecord& record,
                                 storage::CatalogCache& catalog,
                                 LSN last_lsn)
    {
        catalog.put(record.before, last_lsn);
    }

    void
    RecoveryManager::undo_record(const DeleteIndexEntryRecord& record, IndexFile& file, LSN last_lsn)
    {
        insert_into_leaf(file, record.index_page_id, record.key, record.row_ptr);
        file.last_lsn = last_lsn;
    }

    WALRecord
    RecoveryManager::make_clr(const InsertRecord& record) const
    {
        return CLRInsertRecord(
            record.lsn,
            0,
            record.txn_id,
            record.table_id,
            record.page_id,
            record.prev_lsn,
            record.after
        );
    }

    WALRecord
    RecoveryManager::make_clr(const UpdateRecord& record) const
    {
        return CLRUpdateRecord(
            record.lsn,
            0,
            record.txn_id,
            record.table_id,
            record.page_id,
            record.prev_lsn,
            record.before,
            record.after
        );
    }

    WALRecord
    RecoveryManager::make_clr(const DeleteRecord& record) const
    {
        return CLRDeleteRecord(
            record.lsn,
            0,
            record.txn_id,
            record.table_id,
            record.page_id,
            record.prev_lsn,
            record.before
        );
    }

    WALRecord
    RecoveryManager::make_clr(const CreateSchemaRecord& record) const
    {
        return CLRCreateSchemaRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.schema);
    }

    WALRecord
    RecoveryManager::make_clr(const UpdateSchemaRecord& record) const
    {
        return CLRUpdateSchemaRecord(
            record.lsn,
            0,
            record.txn_id,
            record.prev_lsn,
            record.before,
            record.after
        );
    }

    WALRecord
    RecoveryManager::make_clr(const DeleteSchemaRecord& record) const
    {
        return CLRDeleteSchemaRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.before);
    }

    WALRecord
    RecoveryManager::make_clr(const CreateTableRecord& record) const
    {
        return CLRCreateTableRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.after);
    }

    WALRecord
    RecoveryManager::make_clr(const UpdateTableRecord& record) const
    {
        return CLRUpdateTableRecord(
            record.lsn,
            0,
            record.txn_id,
            record.prev_lsn,
            record.before,
            record.after
        );
    }

    WALRecord
    RecoveryManager::make_clr(const DeleteTableRecord& record) const
    {
        return CLRDeleteTableRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.before);
    }

    WALRecord
    RecoveryManager::make_clr(const CreateIndexRecord& record) const
    {
        return CLRCreateIndexRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.after);
    }

    WALRecord
    RecoveryManager::make_clr(const DropIndexRecord& record) const
    {
        return CLRDropIndexRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.before);
    }

    WALRecord
    RecoveryManager::make_clr(const DeleteIndexEntryRecord& record) const
    {
        return CLRDeleteIndexEntryRecord(
            record.lsn, 0, record.txn_id, record.prev_lsn,
            record.index_id, record.index_page_id, record.key, record.row_ptr);
    }

    WALRecord
    RecoveryManager::make_clr(const CreateSequenceRecord& record) const
    {
        return CLRCreateSequenceRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.after);
    }

    WALRecord
    RecoveryManager::make_clr(const UpdateSequenceRecord& record) const
    {
        return CLRUpdateSequenceRecord(
            record.lsn,
            0,
            record.txn_id,
            record.prev_lsn,
            record.before,
            record.after
        );
    }

    WALRecord
    RecoveryManager::make_clr(const DropSequenceRecord& record) const
    {
        return CLRDropSequenceRecord(record.lsn, 0, record.txn_id, record.prev_lsn, record.before);
    }

    std::unordered_map<TxnId, LSN>
    RecoveryManager::get_commit_lsns(const std::vector<WALRecord>& wal) const
    {
        std::unordered_map<TxnId, LSN> commit_lsns;

        for (const auto& record : wal)
        {
            std::visit(
                [&](const auto& rec)
                {
                    using R = std::decay_t<decltype(rec)>;

                    if constexpr (std::is_same_v<R, CommitTxnRecord>)
                    {
                        commit_lsns[rec.txn_id] = rec.lsn;
                    }
                },
                record
            );
        }
        return commit_lsns;
    }

    std::unordered_map<TxnId, LSN>
    RecoveryManager::get_rollback_lsns(const std::vector<WALRecord>& wal) const
    {
        std::unordered_map<TxnId, LSN> rollback_lsns;

        for (const auto& record : wal)
        {
            std::visit(
                [&](const auto& rec)
                {
                    using R = std::decay_t<decltype(rec)>;

                    if constexpr (std::is_same_v<R, RollbackTxnRecord>)
                    {
                        rollback_lsns[rec.txn_id] = rec.lsn;
                    }
                },
                record
            );
        }

        return rollback_lsns;
    }

    std::unordered_map<TxnId, LSN>
    RecoveryManager::get_last_lsns(const std::vector<WALRecord>& wal) const
    {
        std::unordered_map<TxnId, LSN> last;

        for (const auto& record : wal)
        {
            std::visit([&](const auto& r)
                       {
                           last[r.txn_id] = r.lsn;
                       },
                       record);
        }

        return last;
    }

    std::unordered_map<TxnId, LSN>
    RecoveryManager::get_active_txns(
        const std::unordered_map<TxnId, LSN>& last,
        const std::unordered_map<TxnId, LSN>& commit,
        const std::unordered_map<TxnId, LSN>& rollback
    )
    {
        std::unordered_map<TxnId, LSN> active;

        for (const auto& [txn_id, lsn] : last)
        {
            if (!commit.contains(txn_id) && !rollback.contains(txn_id))
                active[txn_id] = lsn;
        }

        return active;
    }
} // namespace recovery