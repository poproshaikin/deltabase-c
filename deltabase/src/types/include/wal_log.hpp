//
// Created by poproshaikin on 27.11.25.
//

#ifndef DELTABASE_WAL_LOG_HPP
#define DELTABASE_WAL_LOG_HPP
#include "data_page.hpp"
#include "data_row.hpp"
#include "index_page.hpp"
#include "meta_schema.hpp"
#include "meta_sequence.hpp"
#include "meta_table.hpp"

#include <cstdint>
#include <utility>
#include <variant>

namespace types
{
    using LSN = uint64_t;

    enum class WALRecordType : uint64_t
    {
        INSERT = 1,
        UPDATE,
        DELETE,
        CREATE_TABLE,
        UPDATE_TABLE,
        DELETE_TABLE,
        CREATE_SCHEMA,
        UPDATE_SCHEMA,
        DELETE_SCHEMA,
        BEGIN_TXN,
        COMMIT_TXN,
        ROLLBACK_TXN,
        CLR_INSERT,
        CLR_UPDATE,
        CLR_DELETE,
        CLR_CREATE_SCHEMA,
        CLR_UPDATE_SCHEMA,
        CLR_DELETE_SCHEMA,
        CLR_CREATE_TABLE,
        CLR_UPDATE_TABLE,
        CLR_DELETE_TABLE,
        CREATE_INDEX,
        CLR_CREATE_INDEX,
        DROP_INDEX,
        CLR_DROP_INDEX,
        CREATE_SEQUENCE,
        CLR_CREATE_SEQUENCE,
        UPDATE_SEQUENCE,
        CLR_UPDATE_SEQUENCE,
        DROP_SEQUENCE,
        CLR_DROP_SEQUENCE,
        LINK_DATA_PAGE,
        WRITE_INDEX_PAGE,
        BEGIN_CKPT,
        END_CKPT,
        SET_INDEX_ROOT,
        DELETE_INDEX_ENTRY,
        CLR_DELETE_INDEX_ENTRY,
    };

    namespace detail
    {
        template <typename T>
        concept WAL_c = requires(const T x)
        {
            T::type;
            x.lsn;
            x.prev_lsn;
            x.txn_id;

            requires std::same_as<decltype(T::type), const WALRecordType>;
            requires std::same_as<decltype(x.lsn), LSN>;
            requires std::same_as<decltype(x.prev_lsn), LSN>;
            requires std::same_as<decltype(x.txn_id), UUID>;
        };

        template <WAL_c... Ts> using WALRecordVariant = std::variant<Ts...>;

        template <typename T>
        concept HasPageId_c = requires(const T& x)
        {
            x.page_id;

            requires std::same_as<decltype(x.page_id), DataPageId>;
        };
    }; // namespace detail

    struct InsertRecord
    {
        static constexpr auto type = WALRecordType::INSERT;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        UUID table_id;
        DataPageId page_id;
        DataRow after;

        InsertRecord() = default;

        InsertRecord(const UUID& table_id, const DataPageId& page_id, DataRow after)
            : table_id(table_id), page_id(page_id), after(std::move(after))
        {
        }

        InsertRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const UUID& table_id,
            const DataPageId& page_id,
            DataRow after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), table_id(table_id), page_id(page_id),
              after(std::move(after))
        {
        }
    };

    struct UpdateRecord
    {
        static constexpr auto type = WALRecordType::UPDATE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        UUID table_id;
        DataPageId page_id;
        DataRow before;
        DataRow after;

        UpdateRecord() = default;

        UpdateRecord(const UUID& table_id, const DataPageId& page_id, DataRow before, DataRow after)
            : table_id(table_id), page_id(page_id), before(std::move(before)),
              after(std::move(after))
        {
        }

        UpdateRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const UUID& table_id,
            const DataPageId& page_id,
            DataRow before,
            DataRow after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), table_id(table_id), page_id(page_id),
              before(std::move(before)), after(std::move(after))
        {
        }
    };

    struct DeleteRecord
    {
        static constexpr auto type = WALRecordType::DELETE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        UUID table_id;
        DataPageId page_id;
        DataRow before;

        DeleteRecord() = default;

        DeleteRecord(const UUID& table_id, const DataPageId& page_id, DataRow before)
            : table_id(table_id), page_id(page_id), before(std::move(before))
        {
        }

        DeleteRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const UUID& table_id,
            const DataPageId& page_id,
            DataRow before
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), table_id(table_id), page_id(page_id),
              before(std::move(before))
        {
        }
    };

    struct CLRInsertRecord
    {
        static constexpr auto type = WALRecordType::CLR_INSERT;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        UUID table_id;
        DataPageId page_id;
        LSN undo_next_lsn;
        DataRow after;

        CLRInsertRecord() = default;

        CLRInsertRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const UUID& table_id,
            const DataPageId& page_id,
            LSN undo_next_lsn,
            DataRow after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), table_id(table_id), page_id(page_id),
              undo_next_lsn(undo_next_lsn), after(std::move(after))
        {
        }
    };

    struct CLRUpdateRecord
    {
        static constexpr auto type = WALRecordType::CLR_UPDATE;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        UUID table_id;
        DataPageId page_id;
        LSN undo_next_lsn;
        DataRow before;
        DataRow after;

        CLRUpdateRecord() = default;

        CLRUpdateRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const UUID& table_id,
            const DataPageId& page_id,
            LSN undo_next_lsn,
            DataRow before,
            DataRow after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), table_id(table_id), page_id(page_id),
              undo_next_lsn(undo_next_lsn), before(std::move(before)), after(std::move(after))
        {
        }
    };

    struct CLRDeleteRecord
    {
        static constexpr auto type = WALRecordType::CLR_DELETE;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        UUID table_id;
        DataPageId page_id;
        LSN undo_next_lsn;
        DataRow before;

        CLRDeleteRecord() = default;

        CLRDeleteRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const UUID& table_id,
            const DataPageId& page_id,
            LSN undo_next_lsn,
            DataRow before
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), table_id(table_id), page_id(page_id),
              undo_next_lsn(undo_next_lsn), before(std::move(before))
        {
        }
    };

    struct CLRCreateSchemaRecord
    {
        static constexpr auto type = WALRecordType::CLR_CREATE_SCHEMA;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        LSN undo_next_lsn;
        MetaSchema schema;

        CLRCreateSchemaRecord() = default;

        CLRCreateSchemaRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            LSN undo_next_lsn,
            MetaSchema schema
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              schema(std::move(schema))
        {
        }
    };

    struct CLRUpdateSchemaRecord
    {
        static constexpr auto type = WALRecordType::CLR_UPDATE_SCHEMA;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        LSN undo_next_lsn;
        MetaSchema before;
        MetaSchema after;

        CLRUpdateSchemaRecord() = default;

        CLRUpdateSchemaRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            LSN undo_next_lsn,
            MetaSchema before,
            MetaSchema after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              before(std::move(before)), after(std::move(after))
        {
        }
    };

    struct CLRDeleteSchemaRecord
    {
        static constexpr auto type = WALRecordType::CLR_DELETE_SCHEMA;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        LSN undo_next_lsn;
        MetaSchema before;

        CLRDeleteSchemaRecord() = default;

        CLRDeleteSchemaRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            LSN undo_next_lsn,
            MetaSchema before
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              before(std::move(before))
        {
        }
    };

    struct CLRCreateTableRecord
    {
        static constexpr auto type = WALRecordType::CLR_CREATE_TABLE;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        LSN undo_next_lsn;
        MetaTable after;

        CLRCreateTableRecord() = default;

        CLRCreateTableRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            LSN undo_next_lsn,
            MetaTable after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              after(std::move(after))
        {
        }
    };

    struct CLRUpdateTableRecord
    {
        static constexpr auto type = WALRecordType::CLR_UPDATE_TABLE;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        LSN undo_next_lsn;
        MetaTable before;
        MetaTable after;

        CLRUpdateTableRecord() = default;

        CLRUpdateTableRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            LSN undo_next_lsn,
            MetaTable before,
            MetaTable after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              before(std::move(before)), after(std::move(after))
        {
        }
    };

    struct CLRDeleteTableRecord
    {
        static constexpr auto type = WALRecordType::CLR_DELETE_TABLE;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;
        LSN undo_next_lsn;
        MetaTable before;

        CLRDeleteTableRecord() = default;

        CLRDeleteTableRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            LSN undo_next_lsn,
            MetaTable before
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              before(std::move(before))
        {
        }
    };

    struct CreateSchemaRecord
    {
        static constexpr auto type = WALRecordType::CREATE_SCHEMA;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaSchema schema;

        CreateSchemaRecord() = default;

        CreateSchemaRecord(MetaSchema schema) : schema(std::move(schema))
        {
        }

        CreateSchemaRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, MetaSchema schema)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), schema(std::move(schema))
        {
        }
    };

    struct UpdateSchemaRecord
    {
        static constexpr auto type = WALRecordType::UPDATE_SCHEMA;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaSchema before;
        MetaSchema after;

        UpdateSchemaRecord() = default;

        UpdateSchemaRecord(MetaSchema before, MetaSchema after)
            : before(std::move(before)), after(std::move(after))
        {
        }

        UpdateSchemaRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            MetaSchema before,
            MetaSchema after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), before(std::move(before)),
              after(std::move(after))
        {
        }
    };

    struct DeleteSchemaRecord
    {
        static constexpr auto type = WALRecordType::DELETE_SCHEMA;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaSchema before;

        DeleteSchemaRecord() = default;

        DeleteSchemaRecord(MetaSchema before) : before(std::move(before))
        {
        }

        DeleteSchemaRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, MetaSchema before)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), before(std::move(before))
        {
        }
    };

    struct CreateTableRecord
    {
        static constexpr auto type = WALRecordType::CREATE_TABLE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaTable after;

        CreateTableRecord() = default;

        CreateTableRecord(MetaTable table) : after(std::move(table))
        {
        }

        CreateTableRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, MetaTable table)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), after(std::move(table))
        {
        }
    };

    struct UpdateTableRecord
    {
        static constexpr auto type = WALRecordType::UPDATE_TABLE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaTable before;
        MetaTable after;

        UpdateTableRecord() = default;

        UpdateTableRecord(MetaTable before, MetaTable after)
            : before(std::move(before)), after(std::move(after))
        {
        }

        UpdateTableRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            MetaTable before,
            MetaTable after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), before(std::move(before)),
              after(std::move(after))
        {
        }
    };

    struct DeleteTableRecord
    {
        static constexpr auto type = WALRecordType::DELETE_TABLE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaTable before;

        DeleteTableRecord() = default;

        DeleteTableRecord(MetaTable before) : before(std::move(before))
        {
        }

        DeleteTableRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, MetaTable before)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), before(std::move(before))
        {
        }
    };

    struct CreateIndexRecord
    {
        static constexpr auto type = WALRecordType::CREATE_INDEX;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaIndex after;

        CreateIndexRecord() = default;

        CreateIndexRecord(const MetaIndex& after) : after(after)
        {
        }

        CreateIndexRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, const MetaIndex& after)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), after(after)
        {
        }
    };

    struct CLRCreateIndexRecord
    {
        static constexpr auto type = WALRecordType::CLR_CREATE_INDEX;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;

        LSN undo_next_lsn;
        MetaIndex after;

        CLRCreateIndexRecord() = default;

        CLRCreateIndexRecord(LSN lsn,
                             LSN prev_lsn,
                             const UUID& txn_id,
                             LSN undo_next_lsn,
                             const MetaIndex& after)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              after(after)
        {
        }
    };

    struct DropIndexRecord
    {
        static constexpr auto type = WALRecordType::DROP_INDEX;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaIndex before;

        DropIndexRecord() = default;

        DropIndexRecord(const MetaIndex& before) : before(before)
        {
        }

        DropIndexRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, const MetaIndex& before)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), before(before)
        {
        }
    };

    struct CLRDropIndexRecord
    {
        static constexpr auto type = WALRecordType::CLR_DROP_INDEX;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;

        LSN undo_next_lsn;
        MetaIndex before;

        CLRDropIndexRecord() = default;

        CLRDropIndexRecord(LSN lsn,
                           LSN prev_lsn,
                           const UUID& txn_id,
                           LSN undo_next_lsn,
                           const MetaIndex& before)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              before(before)
        {
        }
    };

    struct CreateSequenceRecord
    {
        static constexpr auto type = WALRecordType::CREATE_SEQUENCE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        MetaSequence after;

        CreateSequenceRecord() = default;

        CreateSequenceRecord(const MetaSequence& after) : after(after)
        {
        }

        CreateSequenceRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, const MetaSequence& after) :
            lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), after(after)
        {
        }
    };

    struct CLRCreateSequenceRecord
    {
        static constexpr auto type = WALRecordType::CLR_CREATE_SEQUENCE;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;;

        LSN undo_next_lsn;

        MetaSequence after;

        CLRCreateSequenceRecord() = default;

        CLRCreateSequenceRecord(LSN lsn,
                                LSN prev_lsn,
                                const UUID& txn_id,
                                LSN undo_next_lsn,
                                const MetaSequence& after) :
            lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn), after(after)
        {

        }
    };

    struct UpdateSequenceRecord
    {
        static constexpr auto type = WALRecordType::UPDATE_SEQUENCE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        MetaSequence before;
        MetaSequence after;

        UpdateSequenceRecord() = default;

        UpdateSequenceRecord(const MetaSequence& before, const MetaSequence& after)
            : before(before), after(after)
        {
        }

        UpdateSequenceRecord(LSN lsn,
                             LSN prev_lsn,
                             const UUID& txn_id,
                             const MetaSequence& before,
                             const MetaSequence& after)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), before(before), after(after)
        {
        }
    };

    struct CLRUpdateSequenceRecord
    {
        static constexpr auto type = WALRecordType::CLR_UPDATE_SEQUENCE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        LSN undo_next_lsn = 0;

        MetaSequence before;
        MetaSequence after;

        CLRUpdateSequenceRecord() = default;

        CLRUpdateSequenceRecord(LSN lsn,
                                LSN prev_lsn,
                                const UUID& txn_id,
                                LSN undo_next_lsn,
                                const MetaSequence& before,
                                const MetaSequence& after)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id),
              undo_next_lsn(undo_next_lsn), before(before), after(after)
        {
        }
    };

    struct DropSequenceRecord
    {
        static constexpr auto type = WALRecordType::DROP_SEQUENCE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();
        MetaSequence before;

        DropSequenceRecord() = default;

        DropSequenceRecord(const MetaSequence& before) : before(before)
        {
        }

        DropSequenceRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id, const MetaSequence& before)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), before(before)
        {
        }
    };

    struct CLRDropSequenceRecord
    {
        static constexpr auto type = WALRecordType::CLR_DROP_SEQUENCE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        LSN undo_next_lsn = 0;
        MetaSequence before;

        CLRDropSequenceRecord() = default;

        CLRDropSequenceRecord(LSN lsn,
                              LSN prev_lsn,
                              const UUID& txn_id,
                              LSN undo_next_lsn,
                              const MetaSequence& before)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              before(before)
        {
        }
    };

    struct BeginTxnRecord
    {
        static constexpr auto type = WALRecordType::BEGIN_TXN;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;

        BeginTxnRecord() = default;

        BeginTxnRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id)
        {
        }
    };

    struct CommitTxnRecord
    {
        static constexpr auto type = WALRecordType::COMMIT_TXN;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;

        CommitTxnRecord() = default;

        CommitTxnRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id)
        {
        }
    };

    struct RollbackTxnRecord
    {
        static constexpr auto type = WALRecordType::ROLLBACK_TXN;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;

        RollbackTxnRecord() = default;

        RollbackTxnRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id)
        {
        }
    };

    struct LinkDataPageRecord
    {
        static constexpr auto type = WALRecordType::LINK_DATA_PAGE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        UUID table_id;
        DataPageId page_id;
        DataPageId before;
        DataPageId after;

        LinkDataPageRecord() = default;

        LinkDataPageRecord(
            const UUID& table_id,
            const DataPageId& page_id,
            const DataPageId& before,
            const DataPageId& after
        )
            : table_id(table_id), page_id(page_id), before(before), after(after)
        {
        }

        LinkDataPageRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const UUID& table_id,
            const DataPageId& page_id,
            const DataPageId& before,
            const DataPageId& after
        )
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), table_id(table_id), page_id(page_id),
              before(before), after(after)
        {
        }
    };

    struct WriteIndexPageRecord
    {
        static constexpr auto type = WALRecordType::WRITE_INDEX_PAGE;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id;

        IndexId index_id;
        IndexPageId index_page_id;
        IndexPageId parent;
        bool is_leaf;
        std::variant<InternalIndexNode, LeafIndexNode> after;

        WriteIndexPageRecord() = default;

        WriteIndexPageRecord(
            IndexId index_id,
            IndexPageId index_page_id,
            IndexPageId parent,
            bool is_leaf,
            std::variant<InternalIndexNode, LeafIndexNode> after)
            : index_id(index_id), index_page_id(index_page_id), parent(parent), is_leaf(is_leaf),
              after(after)
        {
        }
    };

    struct SetIndexRootRecord
    {
        static constexpr auto type = WALRecordType::SET_INDEX_ROOT;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id;

        IndexId index_id;
        IndexPageId before;
        IndexPageId after;

        SetIndexRootRecord() = default;

        SetIndexRootRecord(IndexId index_id, IndexPageId before, IndexPageId after)
            : index_id(index_id), before(before), after(after)
        {
        }
    };

    struct DeleteIndexEntryRecord
    {
        static constexpr auto type = WALRecordType::DELETE_INDEX_ENTRY;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        IndexId index_id;
        IndexPageId index_page_id;
        DataToken key;
        RowPtr row_ptr;

        DeleteIndexEntryRecord() = default;

        DeleteIndexEntryRecord(
            const IndexId& index_id,
            IndexPageId index_page_id,
            const DataToken& key,
            const RowPtr& row_ptr)
            : index_id(index_id), index_page_id(index_page_id), key(key), row_ptr(row_ptr)
        {
        }

        DeleteIndexEntryRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            const IndexId& index_id,
            IndexPageId index_page_id,
            const DataToken& key,
            const RowPtr& row_ptr)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), index_id(index_id),
              index_page_id(index_page_id), key(key), row_ptr(row_ptr)
        {
        }
    };

    struct CLRDeleteIndexEntryRecord
    {
        static constexpr auto type = WALRecordType::CLR_DELETE_INDEX_ENTRY;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        LSN undo_next_lsn = 0;
        IndexId index_id;
        IndexPageId index_page_id;
        DataToken key;
        RowPtr row_ptr;

        CLRDeleteIndexEntryRecord() = default;

        CLRDeleteIndexEntryRecord(
            LSN lsn,
            LSN prev_lsn,
            const UUID& txn_id,
            LSN undo_next_lsn,
            const IndexId& index_id,
            IndexPageId index_page_id,
            const DataToken& key,
            const RowPtr& row_ptr)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id), undo_next_lsn(undo_next_lsn),
              index_id(index_id), index_page_id(index_page_id), key(key), row_ptr(row_ptr)
        {
        }
    };

    struct BeginCkptRecord
    {
        static constexpr auto type = WALRecordType::BEGIN_CKPT;

        LSN lsn;
        LSN prev_lsn;
        UUID txn_id;

        BeginCkptRecord() = default;

        BeginCkptRecord(LSN lsn, LSN prev_lsn, const UUID& txn_id)
            : lsn(lsn), prev_lsn(prev_lsn), txn_id(txn_id)
        {
        }
    };

    struct EndCkptRecord
    {
        static constexpr auto type = WALRecordType::END_CKPT;

        LSN lsn = 0;
        LSN prev_lsn = 0;
        UUID txn_id = UUID::null();

        LSN begin_ckpt_lsn;
        LSN redo_lsn;
        std::vector<std::pair<UUID, LSN>> att;
        std::vector<std::pair<UUID, LSN>> dpt;

        EndCkptRecord() = default;

        EndCkptRecord(
            LSN begin_ckpt_lsn,
            LSN redo_lsn,
            std::vector<std::pair<UUID, LSN>> att,
            std::vector<std::pair<UUID, LSN>> dpt
        )
            : begin_ckpt_lsn(begin_ckpt_lsn), redo_lsn(redo_lsn), att(std::move(att)),
              dpt(std::move(dpt))
        {
        }
    };

    using WALRecord = detail::WALRecordVariant<
        InsertRecord,
        CLRInsertRecord,

        UpdateRecord,
        CLRUpdateRecord,

        DeleteRecord,
        CLRDeleteRecord,

        LinkDataPageRecord,
        WriteIndexPageRecord,
        SetIndexRootRecord,

        CreateSchemaRecord,
        CLRCreateSchemaRecord,

        UpdateSchemaRecord,
        CLRUpdateSchemaRecord,

        DeleteSchemaRecord,
        CLRDeleteSchemaRecord,

        CreateTableRecord,
        CLRCreateTableRecord,

        UpdateTableRecord,
        CLRUpdateTableRecord,

        DeleteTableRecord,
        CLRDeleteTableRecord,

        CreateIndexRecord,
        CLRCreateIndexRecord,

        DropIndexRecord,
        CLRDropIndexRecord,

        CreateSequenceRecord,
        CLRCreateSequenceRecord,

        UpdateSequenceRecord,
        CLRUpdateSequenceRecord,

        DropSequenceRecord,
        CLRDropSequenceRecord,

        BeginTxnRecord,
        CommitTxnRecord,
        RollbackTxnRecord,

        DeleteIndexEntryRecord,
        CLRDeleteIndexEntryRecord,

        BeginCkptRecord,
        EndCkptRecord
    >;

    using WALIndexRecord = detail::WALRecordVariant<
        WriteIndexPageRecord,
        SetIndexRootRecord,
        DeleteIndexEntryRecord,
        CLRDeleteIndexEntryRecord
    >;

    using WALDataRecord = detail::WALRecordVariant<
        InsertRecord,
        UpdateRecord,
        DeleteRecord,
        CLRInsertRecord,
        CLRUpdateRecord,
        CLRDeleteRecord,
        LinkDataPageRecord>;

    using WALMetaRecord = detail::WALRecordVariant<
        CreateSchemaRecord,
        UpdateSchemaRecord,
        DeleteSchemaRecord,
        CreateTableRecord,
        UpdateTableRecord,
        DeleteTableRecord,
        CreateIndexRecord,
        DropIndexRecord,
        CreateSequenceRecord,
        UpdateSequenceRecord,
        DropSequenceRecord>;

    using WALMetaCLRRecord = detail::WALRecordVariant<
        CLRCreateSchemaRecord,
        CLRUpdateSchemaRecord,
        CLRDeleteSchemaRecord,
        CLRCreateTableRecord,
        CLRUpdateTableRecord,
        CLRDeleteTableRecord,
        CLRCreateIndexRecord,
        CLRDropIndexRecord,
        CLRCreateSequenceRecord,
        CLRUpdateSequenceRecord,
        CLRDropSequenceRecord>;

    using WALCLRRecord = detail::WALRecordVariant<
        CLRInsertRecord,
        CLRUpdateRecord,
        CLRDeleteRecord,
        CLRCreateSchemaRecord,
        CLRUpdateSchemaRecord,
        CLRDeleteSchemaRecord,
        CLRCreateTableRecord,
        CLRUpdateTableRecord,
        CLRDeleteTableRecord,
        CLRCreateIndexRecord,
        CLRDropIndexRecord,
        CLRDropSequenceRecord,
        CLRDeleteIndexEntryRecord>;

    using WALTxnRecord =
    detail::WALRecordVariant<BeginTxnRecord, CommitTxnRecord, RollbackTxnRecord>;

    namespace wal_log
    {
        template <typename T> constexpr bool has_page_id_v = detail::HasPageId_c<T>;

        inline bool
        has_page_id(const WALRecord& record)
        {
            return std::visit(
                []<typename TRecord>(const TRecord& rec) -> bool
                {
                    return has_page_id_v<std::decay_t<TRecord>>;
                },
                record
            );
        }

        inline LSN
        extract_lsn(const WALRecord& record)
        {
            return std::visit([](const auto& rec)
                              {
                                  return rec.lsn;
                              },
                              record);
        }

        inline DataPageId
        extract_page_id(const WALRecord& record)
        {
            return std::visit(
                []<typename TRecord>(const TRecord& rec) -> DataPageId
                {
                    if constexpr (std::is_same_v<std::decay_t<TRecord>, InsertRecord> ||
                                  std::is_same_v<std::decay_t<TRecord>, UpdateRecord> ||
                                  std::is_same_v<std::decay_t<TRecord>, DeleteRecord>)
                    {
                        return rec.page_id;
                    }

                    throw std::runtime_error("extract_page_id: record does not have page id");
                },
                record
            );
        }
    } // namespace wal_log
} // namespace types

#endif // DELTABASE_WAL_LOG_HPP