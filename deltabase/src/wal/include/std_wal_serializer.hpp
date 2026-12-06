//
// Created by poproshaikin on 04.03.26.
//

#ifndef DELTABASE_BINARY_WAL_SERIALIZER_HPP
#define DELTABASE_BINARY_WAL_SERIALIZER_HPP
#include "std_storage_serializer.hpp"
#include "wal_log.hpp"
#include "wal_serializer.hpp"

namespace wal
{
    class StdWalSerializer : public IWalSerializer
    {
        storage::StdStorageSerializer binary_serializer_;

        // ---

        misc::MemoryStream
        serialize(const types::BeginTxnRecord& record) const;

        misc::MemoryStream
        serialize(const types::CommitTxnRecord& record) const;

        misc::MemoryStream
        serialize(const types::RollbackTxnRecord& record) const;

        misc::MemoryStream
        serialize(const types::InsertRecord& record) const;

        misc::MemoryStream
        serialize(const types::UpdateRecord& record) const;

        misc::MemoryStream
        serialize(const types::DeleteRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRInsertRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRUpdateRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRDeleteRecord& record) const;

        misc::MemoryStream
        serialize(const types::LinkDataPageRecord& record) const;

        misc::MemoryStream
        serialize(const types::WriteIndexPageRecord& record) const;

        misc::MemoryStream
        serialize(const types::SetIndexRootRecord& record) const;

        misc::MemoryStream
        serialize(const types::DeleteIndexEntryRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRDeleteIndexEntryRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRCreateSchemaRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRUpdateSchemaRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRDeleteSchemaRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRCreateTableRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRUpdateTableRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRDeleteTableRecord& record) const;

        misc::MemoryStream
        serialize(const types::CreateSchemaRecord& record) const;

        misc::MemoryStream
        serialize(const types::UpdateSchemaRecord& record) const;

        misc::MemoryStream
        serialize(const types::DeleteSchemaRecord& record) const;

        misc::MemoryStream
        serialize(const types::CreateTableRecord& record) const;

        misc::MemoryStream
        serialize(const types::UpdateTableRecord& record) const;

        misc::MemoryStream
        serialize(const types::DeleteTableRecord& record) const;

        misc::MemoryStream
        serialize(const types::CreateIndexRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRCreateIndexRecord& record) const;

        misc::MemoryStream
        serialize(const types::DropIndexRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRDropIndexRecord& record) const;

        misc::MemoryStream
        serialize(const types::CreateSequenceRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRCreateSequenceRecord& record) const;

        misc::MemoryStream
        serialize(const types::UpdateSequenceRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRUpdateSequenceRecord& record) const;

        misc::MemoryStream
        serialize(const types::DropSequenceRecord& record) const;

        misc::MemoryStream
        serialize(const types::CLRDropSequenceRecord& record) const;

        misc::MemoryStream
        serialize(const types::BeginCkptRecord& record) const;

        misc::MemoryStream
        serialize(const types::EndCkptRecord& record) const;

    public:
        misc::MemoryStream
        serialize(const types::WALRecord& record) const override;

        bool
        deserialize(misc::ReadOnlyMemoryStream& stream, types::WALRecord& out) override;
    };
} // namespace wal

#endif // DELTABASE_BINARY_WAL_SERIALIZER_HPP
