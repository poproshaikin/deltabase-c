//
// Created by poproshaikin on 3/23/26.
//

#ifndef DELTABASE_RECOVERY_MANAGER_HPP
#define DELTABASE_RECOVERY_MANAGER_HPP
#include "../../storage/include/catalog.hpp"
#include "../../storage/include/io_manager.hpp"
#include "../../wal/include/wal_manager.hpp"
#include "../../types/include/UUID.hpp"

namespace recovery
{
    class RecoveryManager
    {
        wal::IWALManager& wal_;
        storage::IIOManager& io_;

        void
        redo(
            const types::WALRecord& record,
            const std::unordered_map<types::TxnId, types::LSN>& commit_lsns,
            types::LSN last_checkpoint
        );
        void
        redo_data(const types::WALDataRecord& record);
        void
        redo_index(const types::WALIndexRecord& record);
        void
        redo_meta(const types::WALRecord& record);

        void
        redo(const types::InsertRecord& record, types::DataPage& page);
        void
        redo(const types::UpdateRecord& record, types::DataPage& page);
        void
        redo(const types::DeleteRecord& record, types::DataPage& page);
        void
        redo(const types::CLRInsertRecord& record, types::DataPage& page);
        void
        redo(const types::CLRUpdateRecord& record, types::DataPage& page);
        void
        redo(const types::CLRDeleteRecord& record, types::DataPage& page);
        void
        redo(const types::LinkDataPageRecord& record, types::DataPage& page);
        void
        redo(const types::WriteIndexPageRecord& record, types::IndexFile& file);
        void
        redo(const types::SetIndexRootRecord& record, types::IndexFile& file);
        void
        redo(const types::DeleteIndexEntryRecord& record, types::IndexFile& file);
        void
        redo(const types::CLRDeleteIndexEntryRecord& record, types::IndexFile& file);

        void
        redo(const types::CreateSchemaRecord& record);
        void
        redo(const types::UpdateSchemaRecord& record);
        void
        redo(const types::DeleteSchemaRecord& record);
        void
        redo(const types::CLRCreateSchemaRecord& record);
        void
        redo(const types::CLRUpdateSchemaRecord& record);
        void
        redo(const types::CLRDeleteSchemaRecord& record);

        void
        redo(const types::CreateTableRecord& record);
        void
        redo(const types::UpdateTableRecord& record);
        void
        redo(const types::DeleteTableRecord& record);
        void
        redo(const types::CLRCreateTableRecord& record);
        void
        redo(const types::CLRUpdateTableRecord& record);
        void
        redo(const types::CLRDeleteTableRecord& record);

        void
        redo(const types::CreateIndexRecord& record);
        void
        redo(const types::CLRCreateIndexRecord& record);
        void
        redo(const types::DropIndexRecord& record);
        void
        redo(const types::CLRDropIndexRecord& record);

        void
        redo(const types::CreateSequenceRecord& record);
        void
        redo(const types::CLRCreateSequenceRecord& record);
        void
        redo(const types::UpdateSequenceRecord& record);
        void
        redo(const types::CLRUpdateSequenceRecord& record);
        void
        redo(const types::DropSequenceRecord& record);
        void
        redo(const types::CLRDropSequenceRecord& record);

        void
        redo(const types::BeginTxnRecord& record);
        void
        redo(const types::CommitTxnRecord& record);
        void
        redo(const types::RollbackTxnRecord& record);

        types::WALRecord
        make_clr(const types::InsertRecord& record) const;
        types::WALRecord
        make_clr(const types::UpdateRecord& record) const;
        types::WALRecord
        make_clr(const types::DeleteRecord& record) const;
        types::WALRecord
        make_clr(const types::CreateSchemaRecord& record) const;
        types::WALRecord
        make_clr(const types::UpdateSchemaRecord& record) const;
        types::WALRecord
        make_clr(const types::DeleteSchemaRecord& record) const;
        types::WALRecord
        make_clr(const types::CreateTableRecord& record) const;
        types::WALRecord
        make_clr(const types::UpdateTableRecord& record) const;
        types::WALRecord
        make_clr(const types::DeleteTableRecord& record) const;
        types::WALRecord
        make_clr(const types::CreateIndexRecord& record) const;
        types::WALRecord
        make_clr(const types::DropIndexRecord& record) const;
        types::WALRecord
        make_clr(const types::DeleteIndexEntryRecord& record) const;
        types::WALRecord
        make_clr(const types::CreateSequenceRecord& record) const;
        types::WALRecord
        make_clr(const types::UpdateSequenceRecord& record) const;
        types::WALRecord
        make_clr(const types::DropSequenceRecord& record) const;
        types::WALRecord
        make_clr(const types::RollbackTxnRecord& record) const;

        std::unordered_map<types::TxnId, types::LSN>
        get_commit_lsns(const std::vector<types::WALRecord>& wal) const;
        std::unordered_map<types::TxnId, types::LSN>
        get_rollback_lsns(const std::vector<types::WALRecord>& wal) const;
        std::unordered_map<types::TxnId, types::LSN>
        get_last_lsns(const std::vector<types::WALRecord>& wal) const;
        std::unordered_map<types::TxnId, types::LSN>
        get_active_txns(
            const std::unordered_map<types::TxnId, types::LSN>& last,
            const std::unordered_map<types::TxnId, types::LSN>& commit,
            const std::unordered_map<types::TxnId, types::LSN>& rollback);

        void
        undo(const std::unordered_map<types::TxnId, types::LSN>& active_lsns);

        void
        undo_record(const types::CreateSchemaRecord& record);
        void
        undo_record(const types::UpdateSchemaRecord& record);
        void
        undo_record(const types::DeleteSchemaRecord& record);
        void
        undo_record(const types::CreateTableRecord& record);
        void
        undo_record(const types::UpdateTableRecord& record);
        void
        undo_record(const types::DeleteTableRecord& record);
        void
        undo_record(const types::CreateIndexRecord& record);
        void
        undo_record(const types::DropIndexRecord& record);
        void
        undo_record(const types::CreateSequenceRecord& record);
        void
        undo_record(const types::UpdateSequenceRecord& record);
        void
        undo_record(const types::DropSequenceRecord& record);
        void
        undo_record(const types::RollbackTxnRecord& record);

    public:
        explicit
        RecoveryManager(wal::IWALManager& wal, storage::IIOManager& io);

        void
        recover();

        void
        undo_record(const types::InsertRecord& record, types::DataPage& page, types::LSN last_lsn);
        void
        undo_record(const types::UpdateRecord& record, types::DataPage& page, types::LSN last_lsn);
        void
        undo_record(const types::DeleteRecord& record, types::DataPage& page, types::LSN last_lsn);

        void
        undo_record(const types::CreateSchemaRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::UpdateSchemaRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::DeleteSchemaRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::CreateTableRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::UpdateTableRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::DeleteTableRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::CreateIndexRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::DropIndexRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::CreateSequenceRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::UpdateSequenceRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);
        void
        undo_record(const types::DropSequenceRecord& record, storage::CatalogCache& catalog, types::LSN last_lsn);

        void
        undo_record(const types::DeleteIndexEntryRecord& record, types::IndexFile& file, types::LSN last_lsn);
    };
} // namespace recovery

#endif // DELTABASE_RECOVERY_MANAGER_HPP
