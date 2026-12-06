//
// Created by poproshaikin on 09.11.25.
//

#ifndef DELTABASE_QUERY_PLAN_HPP
#define DELTABASE_QUERY_PLAN_HPP
#include "ast_tree.hpp"
#include "data_row.hpp"
#include "meta_schema.hpp"
#include "meta_table.hpp"

#include <string>
#include <variant>

namespace types
{
    struct IPlanNode
    {
        virtual ~IPlanNode() = default;

        enum class Type
        {
            UNDEFINED = 0,
            FILTER,
            PROJECT,
            ORDER_BY,
            LIMIT,
            INSERT,
            VALUES,
            SEQ_SCAN,
            INDEX_SCAN,
            UPDATE,
            DELETE,
            CREATE_DB,
            CREATE_TABLE,
            CREATE_INDEX,
            DROP_INDEX,
            DROP_TABLE,
            ALTER_TABLE,
            VIRTUAL_TABLE,
            AGGREGATE,
            CREATE_SCHEMA,
            DROP_SCHEMA,
            CREATE_SEQUENCE,
            DROP_SEQUENCE
        };

        virtual constexpr Type
        type() const = 0;
    };

    struct QueryPlan
    {
        bool needs_stream;
        bool db_specific;
        bool needs_txn;

        enum class Type
        {
            UNDEFINED = 0,
            SELECT,
            INSERT,
            UPDATE,
            DELETE,
            CREATE_DB,
            CREATE_TABLE,
            ALTER_TABLE,
            CREATE_INDEX,
            DROP_INDEX,
            DROP_TABLE,
            CREATE_SCHEMA,
            DROP_SCHEMA,
            CREATE_SEQUENCE,
            DROP_SEQUENCE,
        };

        Type type = Type::UNDEFINED;
        std::unique_ptr<IPlanNode> root;
    };

    struct UnaryPlanNode : IPlanNode
    {
        std::unique_ptr<IPlanNode> child;

        explicit
        UnaryPlanNode(std::unique_ptr<IPlanNode> child) : child(std::move(child))
        {
        };
    };

    struct LeafPlanNode : IPlanNode
    {
    };

    struct SeqScanPlanNode final : LeafPlanNode
    {
        std::string table_name;
        std::string schema_name;

        explicit
        SeqScanPlanNode(std::string table, std::string schema)
            : table_name(std::move(table)), schema_name(std::move(schema))
        {
        }

        constexpr Type
        type() const override
        {
            return Type::SEQ_SCAN;
        }
    };

    struct VirtualTablePlanNode final : LeafPlanNode
    {
        std::string table_name;
        std::string schema_name;

        explicit
        VirtualTablePlanNode(std::string table, std::string schema)
            : table_name(std::move(table)), schema_name(std::move(schema))
        {
        }

        constexpr Type
        type() const override
        {
            return Type::VIRTUAL_TABLE;
        }
    };

    struct IndexScanPlanNode final : LeafPlanNode
    {
        std::string table_name;
        std::string schema_name;
        IndexId index_id;
        BinaryExpr condition;

        explicit
        IndexScanPlanNode(
            const std::string& table_name,
            const std::string& schema_name,
            const IndexId& index_id,
            BinaryExpr condition
        )
            : table_name(table_name), schema_name(schema_name), index_id(index_id),
              condition(std::move(condition))
        {
        }

        constexpr Type
        type() const override
        {
            return Type::INDEX_SCAN;
        }
    };

    struct ValuesPlanNode final : LeafPlanNode
    {
        std::vector<DataRow> values;

        explicit
        ValuesPlanNode(std::vector<DataRow>&& values) : values(std::move(values))
        {
        }

        constexpr Type
        type() const override
        {
            return Type::VALUES;
        }
    };

    struct FilterPlanNode final : UnaryPlanNode
    {
        BinaryExpr where;
        MetaTable table;

        explicit
        FilterPlanNode(
            const MetaTable& table,
            BinaryExpr expr,
            std::unique_ptr<IPlanNode> child
        )
            : UnaryPlanNode(std::move(child)), where(std::move(expr)), table(table)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::FILTER;
        }
    };

    struct OrderByPlanNode final : UnaryPlanNode
    {
        MetaTable table;
        std::vector<OrderByItem> items;
        // LIMIT + OFFSET pushed down from above
        std::optional<uint64_t> fetch;

        explicit
        OrderByPlanNode(
            const MetaTable& table,
            std::vector<OrderByItem> items,
            std::optional<uint64_t> fetch,
            std::unique_ptr<IPlanNode> child
        )
            : UnaryPlanNode(std::move(child)), table(table), items(std::move(items)),
              fetch(fetch)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::ORDER_BY;
        }
    };

    struct ProjectPlanNode final : UnaryPlanNode
    {
        const MetaTable table;
        std::vector<std::string> columns;

        explicit
        ProjectPlanNode(
            const MetaTable& table,
            std::vector<std::string> cols,
            std::unique_ptr<IPlanNode> child
        )
            : UnaryPlanNode(std::move(child)), table(table), columns(std::move(cols))
        {
        }

        constexpr Type
        type() const override
        {
            return Type::PROJECT;
        }
    };

    struct AggregatePlanNode final : UnaryPlanNode
    {
        MetaTable table;
        std::vector<SelectItem> items;
        std::vector<std::string> group_by;
        std::optional<HavingClause> having;

        explicit
        AggregatePlanNode(
            const MetaTable& table,
            const std::vector<SelectItem>& items,
            const std::vector<std::string>& group_by,
            const std::optional<HavingClause>& having,
            std::unique_ptr<IPlanNode> child)
            : UnaryPlanNode(std::move(child)), table(table), items(items), group_by(group_by),
              having(having)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::AGGREGATE;
        }
    };

    struct LimitPlanNode final : UnaryPlanNode
    {
        // nullopt means OFFSET without LIMIT
        std::optional<uint64_t> limit;
        uint64_t offset;

        explicit
        LimitPlanNode(
            std::optional<uint64_t> limit,
            uint64_t offset,
            std::unique_ptr<IPlanNode> child
        )
            : UnaryPlanNode(std::move(child)), limit(limit), offset(offset)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::LIMIT;
        }
    };

    struct InsertPlanNode final : UnaryPlanNode
    {
        std::string table_name;
        std::string schema_name;
        std::optional<std::vector<std::string>> column_names;

        explicit
        InsertPlanNode(
            std::string table,
            std::string schema,
            std::optional<std::vector<std::string>> cols,
            std::unique_ptr<IPlanNode> child
        )
            : UnaryPlanNode(std::move(child)), table_name(std::move(table)),
              schema_name(std::move(schema)), column_names(std::move(cols))
        {
        }

        constexpr Type
        type() const override
        {
            return Type::INSERT;
        }
    };

    struct UpdatePlanNode final : UnaryPlanNode
    {
        std::string table_name;
        std::string schema_name;
        std::vector<Assignment> assignments;

        explicit
        UpdatePlanNode(
            const std::string& table_name,
            const std::string& schema_name,
            const std::vector<Assignment>& asg,
            std::unique_ptr<IPlanNode> child
        )
            : UnaryPlanNode(std::move(child)), table_name(table_name), schema_name(schema_name),
              assignments(asg)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::UPDATE;
        }
    };

    struct DeletePlanNode final : UnaryPlanNode
    {
        std::string table_name;
        std::string schema_name;

        explicit
        DeletePlanNode(
            const std::string& table_name,
            const std::string& schema_name,
            std::unique_ptr<IPlanNode> child
        )
            : UnaryPlanNode(std::move(child)), table_name(table_name), schema_name(schema_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::DELETE;
        }
    };

    struct CreateDbPlanNode final : LeafPlanNode
    {
        std::string db_name;

        explicit
        CreateDbPlanNode(const std::string& db_name) : db_name(db_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::CREATE_DB;
        }
    };

    struct CreateTablePlanNode final : LeafPlanNode
    {
        std::string table_name;
        MetaSchema schema;
        std::vector<ColumnDefinition> columns;

        explicit
        CreateTablePlanNode(
            const std::string& table_name,
            const MetaSchema& schema,
            const std::vector<ColumnDefinition>& columns
        )
            : table_name(table_name), schema(schema), columns(columns)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::CREATE_TABLE;
        }
    };

    struct AlterTablePlanNode final : LeafPlanNode
    {
        std::string table_name;
        MetaSchema schema;
        std::vector<AlterTableOperation> operations;

        explicit
        AlterTablePlanNode(
            const std::string& table_name,
            const MetaSchema& schema,
            const std::vector<AlterTableOperation>& operations)
            : table_name(table_name), schema(schema), operations(operations)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::ALTER_TABLE;
        }
    };

    struct CreateIndexPlanNode final : LeafPlanNode
    {
        std::string index_name;
        std::string table_name;
        std::string schema_name;
        std::string column_name;
        bool is_unique;

        explicit
        CreateIndexPlanNode(
            const std::string& index_name,
            const std::string& table_name,
            const std::string& schema_name,
            const std::string& column_name,
            bool is_unique
        )
            : index_name(index_name), table_name(table_name), schema_name(schema_name),
              column_name(column_name), is_unique(is_unique)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::CREATE_INDEX;
        }
    };

    struct DropIndexPlanNode final : LeafPlanNode
    {
        std::string index_name;
        std::string table_name;
        std::string schema_name;

        explicit
        DropIndexPlanNode(
            const std::string& index_name,
            const std::string& table_name,
            const std::string& schema_name
        )
            : index_name(index_name), table_name(table_name), schema_name(schema_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::DROP_INDEX;
        }
    };

    struct DropTablePlanNode final : LeafPlanNode
    {
        std::string table_name;
        std::string schema_name;

        explicit
        DropTablePlanNode(
            const std::string& table_name,
            const std::string& schema_name
        )
            : table_name(table_name), schema_name(schema_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::DROP_TABLE;
        }
    };

    struct CreateSchemaPlanNode final : LeafPlanNode
    {
        std::string schema_name;

        explicit
        CreateSchemaPlanNode(const std::string& schema_name) : schema_name(schema_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::CREATE_SCHEMA;
        }
    };

    struct DropSchemaPlanNode final : LeafPlanNode
    {
        std::string schema_name;

        explicit
        DropSchemaPlanNode(const std::string& schema_name) : schema_name(schema_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::DROP_SCHEMA;
        }
    };

    struct CreateSequencePlanNode final : LeafPlanNode
    {
        std::string sequence_name;
        std::string schema_name;

        explicit
        CreateSequencePlanNode(const std::string& sequence_name, const std::string& schema_name)
            : sequence_name(sequence_name), schema_name(schema_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::CREATE_SEQUENCE;
        }
    };

    struct DropSequencePlanNode final : LeafPlanNode
    {
        std::string sequence_name;
        std::string schema_name;

        explicit
        DropSequencePlanNode(const std::string& sequence_name, const std::string& schema_name)
            : sequence_name(sequence_name), schema_name(schema_name)
        {
        }

        constexpr Type
        type() const override
        {
            return Type::DROP_SEQUENCE;
        }
    };
} // namespace types

#endif // DELTABASE_QUERY_PLAN_HPP