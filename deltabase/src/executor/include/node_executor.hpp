//
// Created by poproshaikin on 20.11.25.
//

#ifndef DELTABASE_NODE_EXECUTOR_HPP
#define DELTABASE_NODE_EXECUTOR_HPP
#include "../../types/include/data_row.hpp"
#include "../../types/include/data_table.hpp"
#include "../../types/include/query_plan.hpp"
#include "../../types/include/execution_context.hpp"
#include "../../types/include/i_node_executor.hpp"
#include "../../types/include/scan_cursor.hpp"
#include "evaluator.hpp"
#include "storage_service_provider.hpp"

namespace exq
{
    class SeqScanNodeExecutor final : public INodeExecutor
    {
        storage::StorageServiceProvider& service_provider_;
        const types::MetaTable& mt_;

        types::ScanCursor cursor_;

    public:
        explicit
        SeqScanNodeExecutor(
            storage::StorageServiceProvider& service_provider,
            const types::MetaTable& mt
        ) : service_provider_(service_provider), mt_(mt)
        {
        }

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class IndexScanNodeExecutor final : public INodeExecutor
    {
        types::IndexId index_id_;
        types::BinaryExpr condition_;
        storage::StorageServiceProvider& service_provider_;

        types::ExecutionContext& ctx_;
        misc::MemoryReservation reservation_;

        types::MetaTable mt_;
        types::DataTable data_;
        uint64_t index_ = 0;

    public:
        explicit
        IndexScanNodeExecutor(
            const types::MetaTable& mt,
            const types::IndexId& index_id,
            const types::BinaryExpr& condition,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class VirtualTableNodeExecutor final : public INodeExecutor
    {
        std::string table_name_;
        std::string schema_name_;
        storage::StorageServiceProvider& service_provider_;

        types::ExecutionContext& ctx_;
        misc::MemoryReservation reservation_;

        types::MetaTable mt_;
        types::DataTable data_;
        uint64_t index_ = 0;

    public:
        explicit
        VirtualTableNodeExecutor(
            const std::string& table_name,
            const std::string& schema_name,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class FilterNodeExecutor final : public INodeExecutor
    {
        types::BinaryExpr condition_;
        Evaluator evaluator_;
        const types::MetaTable table_;
        std::unique_ptr<INodeExecutor> child_;

    public:
        explicit
        FilterNodeExecutor(
            const types::MetaTable& table,
            const types::BinaryExpr& condition,
            std::unique_ptr<INodeExecutor> child
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class ProjectionNodeExecutor final : public INodeExecutor
    {
        const types::MetaTable table_;
        std::vector<std::string> columns_;
        std::vector<int64_t> indices_;
        std::unique_ptr<INodeExecutor> child_;

    public:
        explicit
        ProjectionNodeExecutor(
            const types::MetaTable& table,
            const std::vector<std::string>& columns,
            std::unique_ptr<INodeExecutor> child
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class AggregateNodeExecutor final : public INodeExecutor
    {
        const types::MetaTable table_;
        std::vector<types::SelectItem> items_;
        std::vector<std::string> group_by_;
        std::optional<types::HavingClause> having_;
        types::ExecutionContext& ctx_;
        misc::MemoryReservation reservation_;
        std::unique_ptr<INodeExecutor> child_;

        std::vector<types::DataRow> rows_;
        size_t idx_ = 0;
        bool executed_ = false;

        struct Accumulator
        {
            uint64_t count = 0;
            double sum = 0.0;
            types::DataToken extreme;
            bool seen = false;
        };

        std::vector<int64_t> key_indices_;
        std::vector<int64_t> item_indices_;
        std::vector<Accumulator> item_accs_;
        Accumulator having_acc_;
        int64_t having_index_ = -1;
        std::vector<types::DataToken> last_keys_;

        void
        feed(
            Accumulator& acc,
            const types::AggregateCall& call,
            const types::DataRow& row,
            int64_t index) const;

        types::DataToken
        aggregate_value(
            const types::AggregateCall& call,
            const Accumulator& acc,
            int64_t index) const;

        bool
        having_passes() const;

        types::DataRow
        emit() const;

        // emits the finished group unless HAVING rejects it
        void
        flush();

    public:
        explicit
        AggregateNodeExecutor(
            const types::MetaTable& table,
            std::vector<types::SelectItem> items,
            std::vector<std::string> group_by,
            std::optional<types::HavingClause> having,
            types::ExecutionContext& ctx,
            std::unique_ptr<INodeExecutor> child);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class LimitNodeExecutor final : public INodeExecutor
    {
        const std::optional<uint64_t> limit_;
        const uint64_t offset_ = 0;
        uint64_t current_ = 0;
        bool skipped_ = false;
        std::unique_ptr<INodeExecutor> child_;

    public:
        explicit
        LimitNodeExecutor(
            std::optional<uint64_t> limit,
            uint64_t offset,
            std::unique_ptr<INodeExecutor> child);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class OrderByNodeExecutor final : public INodeExecutor
    {
        const types::MetaTable table_;
        std::vector<types::OrderByItem> items_;
        std::optional<uint64_t> fetch_;

        types::ExecutionContext& ctx_;
        misc::MemoryReservation reservation_;
        std::unique_ptr<INodeExecutor> child_;

        std::vector<int64_t> indices_;
        std::vector<types::DataRow> rows_;
        size_t idx_ = 0;

    public:
        explicit
        OrderByNodeExecutor(
            const types::MetaTable& table,
            std::vector<types::OrderByItem> items,
            std::optional<uint64_t> fetch,
            types::ExecutionContext& ctx,
            std::unique_ptr<INodeExecutor> child);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class InsertNodeExecutor final : public INodeExecutor
    {
        types::MetaTable& mt_;
        storage::StorageServiceProvider& service_provider_;

        std::optional<std::vector<std::string>> col_names_;
        std::unique_ptr<INodeExecutor> child_;
        types::ExecutionContext& ctx_;
        bool executed_ = false;

    public:
        explicit
        InsertNodeExecutor(
            types::MetaTable& mt,
            storage::StorageServiceProvider& service_provider,
            const std::optional<std::vector<std::string>>& col_names,
            types::ExecutionContext& ctx,
            std::unique_ptr<INodeExecutor> child);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class ValuesNodeExecutor final : public INodeExecutor
    {
        std::vector<types::DataRow> rows_;
        size_t idx_ = 0;

    public:
        explicit
        ValuesNodeExecutor(const std::vector<types::DataRow>& rows);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class UpdateNodeExecutor final : public INodeExecutor
    {
        types::MetaTable& mt_;
        storage::StorageServiceProvider& service_provider_;

        std::vector<types::Assignment> assignments_;
        std::unique_ptr<INodeExecutor> child_;
        types::ExecutionContext& ctx_;
        bool executed_;

    public:
        explicit
        UpdateNodeExecutor(
            types::MetaTable& mt,
            storage::StorageServiceProvider& service_provider,
            const std::vector<types::Assignment>& asg,
            types::ExecutionContext& ctx,
            std::unique_ptr<INodeExecutor> child
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class DeleteNodeExecutor final : public INodeExecutor
    {
        types::MetaTable& mt_;
        storage::StorageServiceProvider& service_provider_;

        std::unique_ptr<INodeExecutor> child_;
        types::ExecutionContext& ctx_;
        bool executed_;

    public:
        explicit
        DeleteNodeExecutor(
            types::MetaTable& mt,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx,
            std::unique_ptr<INodeExecutor> child
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class CreateTableNodeExecutor final : public INodeExecutor
    {
        std::string table_name_;
        types::MetaSchema schema_;
        std::vector<types::ColumnDefinition> columns_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        CreateTableNodeExecutor(
            const std::string& table_name,
            const types::MetaSchema& schema,
            const std::vector<types::ColumnDefinition>& columns,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class AlterTableNodeExecutor final : public INodeExecutor
    {
        std::string table_name_;
        types::MetaSchema schema_;
        std::vector<types::AlterTableOperation> operations_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;
        bool executed_ = false;

    public:
        explicit
        AlterTableNodeExecutor(
            const std::string& table_name,
            const types::MetaSchema& schema,
            const std::vector<types::AlterTableOperation>& operations,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class CreateDbNodeExecutor final : public INodeExecutor
    {
        std::string db_name_;

    public:
        explicit
        CreateDbNodeExecutor(const std::string& db_name);

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class CreateIndexNodeExecutor final : public INodeExecutor
    {
        std::string index_name_;
        std::string column_name_;
        std::string table_name_;
        std::string schema_name_;
        bool is_unique_;

        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        CreateIndexNodeExecutor(
            const std::string& index_name,
            const std::string& table_name,
            const std::string& column_name,
            const std::string& schema_name,
            bool is_unique,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class DropIndexNodeExecutor final : public INodeExecutor
    {
        std::string index_name_;
        std::string table_name_;
        std::string schema_name_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        DropIndexNodeExecutor(
            const std::string& index_name,
            const std::string& table_name,
            const std::string& schema_name,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class DropTableNodeExecutor final : public INodeExecutor
    {
        std::string table_name_;
        std::string schema_name_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        DropTableNodeExecutor(
            const std::string& table_name,
            const std::string& schema_name,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class CreateSchemaNodeExecutor final : public INodeExecutor
    {
        std::string schema_name_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        CreateSchemaNodeExecutor(
            const std::string& schema_name,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class DropSchemaNodeExecutor final : public INodeExecutor
    {
        std::string schema_name_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        DropSchemaNodeExecutor(
            const std::string& schema_name,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class CreateSequenceNodeExecutor final : public INodeExecutor
    {
        std::string sequence_name_;
        std::string schema_name_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        CreateSequenceNodeExecutor(
            const std::string& sequence_name,
            const std::string& schema_name,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class DropSequenceNodeExecutor final : public INodeExecutor
    {
        std::string sequence_name_;
        std::string schema_name_;
        storage::StorageServiceProvider& service_provider_;
        types::ExecutionContext& ctx_;

    public:
        explicit
        DropSequenceNodeExecutor(
            const std::string& sequence_name,
            const std::string& schema_name,
            storage::StorageServiceProvider& service_provider,
            types::ExecutionContext& ctx
        );

        void
        open() override;

        bool
        next(types::DataRow& out) override;

        void
        close() override;

        types::OutputSchema
        output_schema() override;
    };

    class NodeExecutorFactory
    {
    public:
        std::unique_ptr<INodeExecutor>
        from_plan(const types::IPlanNode& node, storage::StorageServiceProvider& ssp, types::ExecutionContext& ctx);
    };
} // namespace exq

#endif // DELTABASE_NODE_EXECUTOR_HPP