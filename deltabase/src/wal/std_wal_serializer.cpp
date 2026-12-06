//
// Created by poproshaikin on 04.03.26.
//

#include "include/std_wal_serializer.hpp"
namespace wal
{
    using namespace types;
    using namespace misc;

    MemoryStream
    StdWalSerializer::serialize(const BeginTxnRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const InsertRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.table_id, sizeof(uuid_t));
        stream.write(&record.page_id, sizeof(uuid_t));

        auto serialized_row = binary_serializer_.serialize_dr(record.after);
        stream.append(serialized_row, serialized_row.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const UpdateRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.table_id, sizeof(uuid_t));
        stream.write(&record.page_id, sizeof(uuid_t));

        // Сериализуем old_row
        auto serialized_old_row = binary_serializer_.serialize_dr(record.before);
        stream.append(serialized_old_row, serialized_old_row.size());

        // Сериализуем new_row
        auto serialized_new_row = binary_serializer_.serialize_dr(record.after);
        stream.append(serialized_new_row, serialized_new_row.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const DeleteRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.table_id, sizeof(uuid_t));
        stream.write(&record.page_id, sizeof(uuid_t));

        auto serialized_row = binary_serializer_.serialize_dr(record.before);
        stream.append(serialized_row, serialized_row.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRInsertRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.table_id, sizeof(uuid_t));
        stream.write(&record.page_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_row = binary_serializer_.serialize_dr(record.after);
        stream.append(serialized_row, serialized_row.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRUpdateRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.table_id, sizeof(uuid_t));
        stream.write(&record.page_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_before = binary_serializer_.serialize_dr(record.before);
        stream.append(serialized_before, serialized_before.size());

        auto serialized_after = binary_serializer_.serialize_dr(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRDeleteRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.table_id, sizeof(uuid_t));
        stream.write(&record.page_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_before = binary_serializer_.serialize_dr(record.before);
        stream.append(serialized_before, serialized_before.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const LinkDataPageRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.table_id, sizeof(uuid_t));
        stream.write(&record.page_id, sizeof(uuid_t));
        stream.write(&record.before, sizeof(uuid_t));
        stream.write(&record.after, sizeof(uuid_t));

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const WriteIndexPageRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        IndexPage page;
        page.id = record.index_page_id;
        page.parent = record.parent;
        page.index_id = record.index_id;
        page.is_leaf = record.is_leaf;
        page.data = record.after;

        auto serialized_page = binary_serializer_.serialize_ip(page);
        stream.append(serialized_page, serialized_page.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const SetIndexRootRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.index_id, sizeof(uuid_t));
        stream.write(&record.before, sizeof(record.before));
        stream.write(&record.after, sizeof(record.after));

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const DeleteIndexEntryRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(record.index_id.raw(), sizeof(uuid_t));
        stream.write(&record.index_page_id, sizeof(record.index_page_id));

        auto serialized_key = binary_serializer_.serialize_dt(record.key);
        stream.append(serialized_key, serialized_key.size());

        stream.write(record.row_ptr.first.raw(), sizeof(uuid_t));
        stream.write(&record.row_ptr.second, sizeof(record.row_ptr.second));

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRDeleteIndexEntryRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));
        stream.write(record.index_id.raw(), sizeof(uuid_t));
        stream.write(&record.index_page_id, sizeof(record.index_page_id));

        auto serialized_key = binary_serializer_.serialize_dt(record.key);
        stream.append(serialized_key, serialized_key.size());

        stream.write(record.row_ptr.first.raw(), sizeof(uuid_t));
        stream.write(&record.row_ptr.second, sizeof(record.row_ptr.second));

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRCreateSchemaRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_schema = binary_serializer_.serialize_ms(record.schema);
        stream.append(serialized_schema, serialized_schema.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRUpdateSchemaRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_before = binary_serializer_.serialize_ms(record.before);
        stream.append(serialized_before, serialized_before.size());

        auto serialized_after = binary_serializer_.serialize_ms(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRDeleteSchemaRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_before = binary_serializer_.serialize_ms(record.before);
        stream.append(serialized_before, serialized_before.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRCreateTableRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_after = binary_serializer_.serialize_mt(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRUpdateTableRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_before = binary_serializer_.serialize_mt(record.before);
        stream.append(serialized_before, serialized_before.size());

        auto serialized_after = binary_serializer_.serialize_mt(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRDeleteTableRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_before = binary_serializer_.serialize_mt(record.before);
        stream.append(serialized_before, serialized_before.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CreateSchemaRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_schema = binary_serializer_.serialize_ms(record.schema);
        stream.append(serialized_schema, serialized_schema.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const UpdateSchemaRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_before = binary_serializer_.serialize_ms(record.before);
        stream.append(serialized_before, serialized_before.size());

        auto serialized_after = binary_serializer_.serialize_ms(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const DeleteSchemaRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_before = binary_serializer_.serialize_ms(record.before);
        stream.append(serialized_before, serialized_before.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CreateTableRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_table = binary_serializer_.serialize_mt(record.after);
        stream.append(serialized_table, serialized_table.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const UpdateTableRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_before = binary_serializer_.serialize_mt(record.before);
        stream.append(serialized_before, serialized_before.size());

        auto serialized_after = binary_serializer_.serialize_mt(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const DeleteTableRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_before = binary_serializer_.serialize_mt(record.before);
        stream.append(serialized_before, serialized_before.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CreateIndexRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_index = binary_serializer_.serialize_mi(record.after);
        stream.append(serialized_index, serialized_index.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRCreateIndexRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_index = binary_serializer_.serialize_mi(record.after);
        stream.append(serialized_index, serialized_index.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const DropIndexRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_index = binary_serializer_.serialize_mi(record.before);
        stream.append(serialized_index, serialized_index.size());
        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRDropIndexRecord& record) const
    {
        MemoryStream stream;

        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_index = binary_serializer_.serialize_mi(record.before);
        stream.append(serialized_index, serialized_index.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CreateSequenceRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_seq = binary_serializer_.serialize_seq(record.after);
        stream.append(serialized_seq, serialized_seq.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRCreateSequenceRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_seq = binary_serializer_.serialize_seq(record.after);
        stream.append(serialized_seq, serialized_seq.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const UpdateSequenceRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_before = binary_serializer_.serialize_seq(record.before);
        stream.append(serialized_before, serialized_before.size());

        auto serialized_after = binary_serializer_.serialize_seq(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRUpdateSequenceRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_before = binary_serializer_.serialize_seq(record.before);
        stream.append(serialized_before, serialized_before.size());

        auto serialized_after = binary_serializer_.serialize_seq(record.after);
        stream.append(serialized_after, serialized_after.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const DropSequenceRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));

        auto serialized_seq = binary_serializer_.serialize_seq(record.before);
        stream.append(serialized_seq, serialized_seq.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CLRDropSequenceRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.undo_next_lsn, sizeof(record.undo_next_lsn));

        auto serialized_seq = binary_serializer_.serialize_seq(record.before);
        stream.append(serialized_seq, serialized_seq.size());

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const CommitTxnRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const RollbackTxnRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const BeginCkptRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        return stream;
    }

    static void
    write_lsn_pairs(MemoryStream& stream, const std::vector<std::pair<UUID, LSN>>& pairs)
    {
        uint64_t count = pairs.size();
        stream.write(&count, sizeof(count));
        for (const auto& [id, lsn] : pairs)
        {
            stream.write(&id, sizeof(uuid_t));
            stream.write(&lsn, sizeof(lsn));
        }
    }

    static bool
    read_lsn_pairs(ReadOnlyMemoryStream& stream, std::vector<std::pair<UUID, LSN>>& out)
    {
        uint64_t count = 0;
        if (stream.read(&count, sizeof(count)) != sizeof(count))
            return false;

        out.clear();
        out.reserve(count);
        for (uint64_t i = 0; i < count; ++i)
        {
            UUID id;
            LSN lsn;
            if (stream.read(id.raw(), sizeof(uuid_t)) != sizeof(uuid_t))
                return false;
            if (stream.read(&lsn, sizeof(lsn)) != sizeof(lsn))
                return false;
            out.emplace_back(id, lsn);
        }
        return true;
    }

    MemoryStream
    StdWalSerializer::serialize(const EndCkptRecord& record) const
    {
        MemoryStream stream;
        stream.write(&record.type, sizeof(record.type));
        stream.write(&record.lsn, sizeof(record.lsn));
        stream.write(&record.prev_lsn, sizeof(record.prev_lsn));
        stream.write(&record.txn_id, sizeof(uuid_t));
        stream.write(&record.begin_ckpt_lsn, sizeof(record.begin_ckpt_lsn));
        stream.write(&record.redo_lsn, sizeof(record.redo_lsn));

        write_lsn_pairs(stream, record.att);
        write_lsn_pairs(stream, record.dpt);

        return stream;
    }

    MemoryStream
    StdWalSerializer::serialize(const WALRecord& record) const
    {
        return std::visit([this](const auto& rec)
        {
            return serialize(rec);
        }, record);
    }

    bool
    StdWalSerializer::deserialize(ReadOnlyMemoryStream& stream, WALRecord& out)
    {
        WALRecordType type;
        if (!stream.read(&type, sizeof(type)))
            return false;

        switch (type)
        {
        case WALRecordType::BEGIN_TXN:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            out = BeginTxnRecord(lsn, prev_lsn, txn_id);
            return true;
        }

        case WALRecordType::COMMIT_TXN:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            out = CommitTxnRecord(lsn, prev_lsn, txn_id);
            return true;
        }

        case WALRecordType::ROLLBACK_TXN:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            out = RollbackTxnRecord(lsn, prev_lsn, txn_id);
            return true;
        }

        case WALRecordType::INSERT:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            UUID table_id;
            UUID page_id;
            DataRow after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(table_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(page_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_dr(stream, after))
                return false;

            out = InsertRecord(lsn, prev_lsn, txn_id, table_id, page_id, std::move(after));
            return true;
        }

        case WALRecordType::UPDATE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            UUID table_id;
            UUID page_id;
            DataRow before;
            DataRow after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(table_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(page_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_dr(stream, before))
                return false;

            if (!binary_serializer_.deserialize_dr(stream, after))
                return false;

            out = UpdateRecord(
                lsn, prev_lsn, txn_id, table_id, page_id, std::move(before), std::move(after)
            );
            return true;
        }

        case WALRecordType::DELETE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            UUID table_id;
            UUID page_id;
            DataRow before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(table_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(page_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_dr(stream, before))
                return false;

            out = DeleteRecord(lsn, prev_lsn, txn_id, table_id, page_id, std::move(before));
            return true;
        }

        case WALRecordType::CREATE_SCHEMA:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaSchema schema;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_ms(stream, schema))
                return false;

            out = CreateSchemaRecord(lsn, prev_lsn, txn_id, std::move(schema));
            return true;
        }

        case WALRecordType::UPDATE_SCHEMA:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaSchema before;
            MetaSchema after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_ms(stream, before))
                return false;
            if (!binary_serializer_.deserialize_ms(stream, after))
                return false;

            out = UpdateSchemaRecord(lsn, prev_lsn, txn_id, std::move(before), std::move(after));
            return true;
        }

        case WALRecordType::DELETE_SCHEMA:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaSchema before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_ms(stream, before))
                return false;

            out = DeleteSchemaRecord(lsn, prev_lsn, txn_id, std::move(before));
            return true;
        }

        case WALRecordType::CREATE_TABLE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaTable table;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_mt(stream, table))
                return false;

            out = CreateTableRecord(lsn, prev_lsn, txn_id, std::move(table));
            return true;
        }

        case WALRecordType::UPDATE_TABLE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaTable before;
            MetaTable after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_mt(stream, before))
                return false;
            if (!binary_serializer_.deserialize_mt(stream, after))
                return false;

            out = UpdateTableRecord(lsn, prev_lsn, txn_id, std::move(before), std::move(after));
            return true;
        }

        case WALRecordType::DELETE_TABLE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaTable before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            if (!binary_serializer_.deserialize_mt(stream, before))
                return false;

            out = DeleteTableRecord(lsn, prev_lsn, txn_id, std::move(before));
            return true;
        }

        case WALRecordType::CREATE_INDEX:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaIndex after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!binary_serializer_.deserialize_mi(stream, after))
                return false;

            out = CreateIndexRecord(lsn, prev_lsn, txn_id, after);
            return true;
        }

        case WALRecordType::CLR_INSERT:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            UUID table_id;
            UUID page_id;
            LSN undo_next_lsn;
            DataRow after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(table_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(page_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_dr(stream, after))
                return false;

            out = CLRInsertRecord(
                lsn, prev_lsn, txn_id, table_id, page_id, undo_next_lsn, std::move(after)
            );
            return true;
        }

        case WALRecordType::CLR_UPDATE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            UUID table_id;
            UUID page_id;
            LSN undo_next_lsn;
            DataRow before;
            DataRow after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(table_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(page_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_dr(stream, before))
                return false;
            if (!binary_serializer_.deserialize_dr(stream, after))
                return false;

            out = CLRUpdateRecord(
                lsn,
                prev_lsn,
                txn_id,
                table_id,
                page_id,
                undo_next_lsn,
                std::move(before),
                std::move(after)
            );
            return true;
        }

        case WALRecordType::CLR_DELETE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            UUID table_id;
            UUID page_id;
            LSN undo_next_lsn;
            DataRow before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(table_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(page_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_dr(stream, before))
                return false;

            out = CLRDeleteRecord(
                lsn, prev_lsn, txn_id, table_id, page_id, undo_next_lsn, std::move(before)
            );
            return true;
        }

        case WALRecordType::LINK_DATA_PAGE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            UUID table_id;
            DataPageId page_id;
            DataPageId before;
            DataPageId after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(table_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(page_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(before.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(after.raw(), sizeof(uuid_t)))
                return false;

            out = LinkDataPageRecord(lsn, prev_lsn, txn_id, table_id, page_id, before, after);
            return true;
        }

        case WALRecordType::WRITE_INDEX_PAGE:
        {
            WriteIndexPageRecord rec;

            if (!stream.read(&rec.lsn, sizeof(rec.lsn)))
                return false;
            if (!stream.read(&rec.prev_lsn, sizeof(rec.prev_lsn)))
                return false;
            if (!stream.read(rec.txn_id.raw(), sizeof(uuid_t)))
                return false;

            IndexPage page;
            if (!binary_serializer_.deserialize_ip(stream, page))
                return false;

            rec.index_id = page.index_id;
            rec.index_page_id = page.id;
            rec.parent = page.parent;
            rec.is_leaf = page.is_leaf;
            rec.after = page.data;

            out = rec;
            return true;
        }

        case WALRecordType::SET_INDEX_ROOT:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            IndexId index_id;
            IndexPageId before;
            IndexPageId after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(index_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&before, sizeof(before)))
                return false;
            if (!stream.read(&after, sizeof(after)))
                return false;

            SetIndexRootRecord rec(index_id, before, after);
            rec.lsn = lsn;
            rec.prev_lsn = prev_lsn;
            rec.txn_id = txn_id;

            out = rec;
            return true;
        }

        case WALRecordType::DELETE_INDEX_ENTRY:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            IndexId index_id;
            IndexPageId index_page_id;
            DataToken key;
            RowPtr row_ptr;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(index_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&index_page_id, sizeof(index_page_id)))
                return false;
            if (!binary_serializer_.deserialize_dt(stream, key))
                return false;
            if (!stream.read(row_ptr.first.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&row_ptr.second, sizeof(row_ptr.second)))
                return false;

            out = DeleteIndexEntryRecord(lsn, prev_lsn, txn_id, index_id, index_page_id, key, row_ptr);
            return true;
        }

        case WALRecordType::CLR_DELETE_INDEX_ENTRY:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            IndexId index_id;
            IndexPageId index_page_id;
            DataToken key;
            RowPtr row_ptr;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!stream.read(index_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&index_page_id, sizeof(index_page_id)))
                return false;
            if (!binary_serializer_.deserialize_dt(stream, key))
                return false;
            if (!stream.read(row_ptr.first.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&row_ptr.second, sizeof(row_ptr.second)))
                return false;

            out = CLRDeleteIndexEntryRecord(
                lsn, prev_lsn, txn_id, undo_next_lsn, index_id, index_page_id, key, row_ptr);
            return true;
        }

        case WALRecordType::CLR_CREATE_SCHEMA:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaSchema schema;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_ms(stream, schema))
                return false;

            out = CLRCreateSchemaRecord(lsn, prev_lsn, txn_id, undo_next_lsn, std::move(schema));
            return true;
        }

        case WALRecordType::CLR_UPDATE_SCHEMA:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaSchema before;
            MetaSchema after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_ms(stream, before))
                return false;
            if (!binary_serializer_.deserialize_ms(stream, after))
                return false;

            out = CLRUpdateSchemaRecord(
                lsn, prev_lsn, txn_id, undo_next_lsn, std::move(before), std::move(after)
            );
            return true;
        }

        case WALRecordType::CLR_DELETE_SCHEMA:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaSchema before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_ms(stream, before))
                return false;

            out = CLRDeleteSchemaRecord(lsn, prev_lsn, txn_id, undo_next_lsn, std::move(before));
            return true;
        }

        case WALRecordType::CLR_CREATE_TABLE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaTable after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_mt(stream, after))
                return false;

            out = CLRCreateTableRecord(lsn, prev_lsn, txn_id, undo_next_lsn, std::move(after));
            return true;
        }

        case WALRecordType::CLR_UPDATE_TABLE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaTable before;
            MetaTable after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_mt(stream, before))
                return false;
            if (!binary_serializer_.deserialize_mt(stream, after))
                return false;

            out = CLRUpdateTableRecord(
                lsn, prev_lsn, txn_id, undo_next_lsn, std::move(before), std::move(after)
            );
            return true;
        }

        case WALRecordType::CLR_DELETE_TABLE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaTable before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_mt(stream, before))
                return false;

            out = CLRDeleteTableRecord(lsn, prev_lsn, txn_id, undo_next_lsn, std::move(before));
            return true;
        }

        case WALRecordType::CLR_CREATE_INDEX:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaIndex after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_mi(stream, after))
                return false;

            out = CLRCreateIndexRecord(lsn, prev_lsn, txn_id, undo_next_lsn, after);
            return true;
        }

        case WALRecordType::DROP_INDEX:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaIndex before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!binary_serializer_.deserialize_mi(stream, before))
                return false;

            out = DropIndexRecord(lsn, prev_lsn, txn_id, std::move(before));
            return true;
        }

        case WALRecordType::CLR_DROP_INDEX:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaIndex before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_mi(stream, before))
                return false;

            out = CLRDropIndexRecord(lsn, prev_lsn, txn_id, undo_next_lsn, std::move(before));
            return true;
        }

        case WALRecordType::CREATE_SEQUENCE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaSequence seq;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, seq))
                return false;

            out = CreateSequenceRecord(lsn, prev_lsn, txn_id, seq);
            return true;
        }

        case WALRecordType::CLR_CREATE_SEQUENCE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaSequence seq;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, seq))
                return false;

            out = CLRCreateSequenceRecord(lsn, prev_lsn, txn_id, undo_next_lsn, seq);
            return true;
        }

        case WALRecordType::UPDATE_SEQUENCE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaSequence before;
            MetaSequence after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, before))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, after))
                return false;

            out = UpdateSequenceRecord(lsn, prev_lsn, txn_id, before, after);
            return true;
        }

        case WALRecordType::CLR_UPDATE_SEQUENCE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaSequence before;
            MetaSequence after;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, before))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, after))
                return false;

            out = CLRUpdateSequenceRecord(lsn, prev_lsn, txn_id, undo_next_lsn, before, after);
            return true;
        }

        case WALRecordType::DROP_SEQUENCE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            MetaSequence before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, before))
                return false;

            out = DropSequenceRecord(lsn, prev_lsn, txn_id, before);
            return true;
        }

        case WALRecordType::CLR_DROP_SEQUENCE:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;
            LSN undo_next_lsn;
            MetaSequence before;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&undo_next_lsn, sizeof(undo_next_lsn)))
                return false;
            if (!binary_serializer_.deserialize_seq(stream, before))
                return false;

            out = CLRDropSequenceRecord(lsn, prev_lsn, txn_id, undo_next_lsn, before);
            return true;
        }

        case WALRecordType::BEGIN_CKPT:
        {
            LSN lsn;
            LSN prev_lsn;
            UUID txn_id;

            if (!stream.read(&lsn, sizeof(lsn)))
                return false;
            if (!stream.read(&prev_lsn, sizeof(prev_lsn)))
                return false;
            if (!stream.read(txn_id.raw(), sizeof(uuid_t)))
                return false;

            out = BeginCkptRecord(lsn, prev_lsn, txn_id);
            return true;
        }

        case WALRecordType::END_CKPT:
        {
            EndCkptRecord rec;

            if (!stream.read(&rec.lsn, sizeof(rec.lsn)))
                return false;
            if (!stream.read(&rec.prev_lsn, sizeof(rec.prev_lsn)))
                return false;
            if (!stream.read(rec.txn_id.raw(), sizeof(uuid_t)))
                return false;
            if (!stream.read(&rec.begin_ckpt_lsn, sizeof(rec.begin_ckpt_lsn)))
                return false;
            if (!stream.read(&rec.redo_lsn, sizeof(rec.redo_lsn)))
                return false;

            if (!read_lsn_pairs(stream, rec.att))
                return false;
            if (!read_lsn_pairs(stream, rec.dpt))
                return false;

            out = rec;
            return true;
        }

        default:
            return false;
        }
    }
} // namespace wal
