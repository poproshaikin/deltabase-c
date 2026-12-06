//
// Created by poproshaikin on 20.11.25.
//

#include "node_executor.hpp"

#include "exceptions.hpp"

#include <cassert>
#include <cstring>
#include <limits>

#include "../misc/include/convert.hpp"
#include "../storage/include/storage_service_provider.hpp"
#include "include/information_schema_provider.hpp"

#include <algorithm>
#include <complex>
#include <ranges>

namespace exq
{
    using namespace types;

    void
    SeqScanNodeExecutor::open()
    {
        auto& dql = service_provider_.dql();
        cursor_ = dql.seq_scan_begin(mt_);
    }

    bool
    SeqScanNodeExecutor::next(DataRow& out)
    {
        auto& dql = service_provider_.dql();
        return dql.seq_scan_next(cursor_, out);
    }

    void
    SeqScanNodeExecutor::close()
    {
    }

    OutputSchema
    SeqScanNodeExecutor::output_schema()
    {
        OutputSchema output_schema;
        output_schema.reserve(mt_.columns.size());
        for (const auto& column : mt_.columns)
            output_schema.push_back({.name = column.name, .type = column.type});
        return output_schema;
    }

    FilterNodeExecutor::FilterNodeExecutor(
        const MetaTable& table,
        const BinaryExpr& condition,
        std::unique_ptr<INodeExecutor> child
    )
        : condition_(condition), evaluator_(table), table_(table),
          child_(std::move(child))
    {
    }

    VirtualTableNodeExecutor::VirtualTableNodeExecutor(
        const std::string& table_name,
        const std::string& schema_name,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    ) : table_name_(table_name), schema_name_(schema_name), service_provider_(service_provider),
        ctx_(ctx), reservation_(ctx.budget), index_(0)
    {
    }

    void
    VirtualTableNodeExecutor::open()
    {
        InformationSchemaProvider prov(service_provider_);
        TableIdentifier tid(
            SqlToken(SqlTokenType::IDENTIFIER, table_name_, 0, 0),
            SqlToken(SqlTokenType::IDENTIFIER, schema_name_, 0, 0)
        );
        mt_ = prov.get_virtual_table(tid);

        reservation_.release_all();
        data_ = prov.get_virtual_data(tid);
        index_ = 0;

        uint64_t footprint = 0;
        for (const auto& row : data_.rows)
            footprint += memory_footprint(row);

        reservation_.grow(footprint);
    }

    bool
    VirtualTableNodeExecutor::next(DataRow& out)
    {
        if (index_ >= data_.rows.size())
            return false;

        out = data_.rows[index_++];
        return true;
    }

    void
    VirtualTableNodeExecutor::close()
    {
    }

    OutputSchema
    VirtualTableNodeExecutor::output_schema()
    {
        OutputSchema schema;
        schema.reserve(mt_.columns.size());

        for (const auto& col : mt_.columns)
            schema.push_back({.name = col.name, .type = col.type});

        return schema;
    }

    IndexScanNodeExecutor::IndexScanNodeExecutor(
        const MetaTable& mt,
        const IndexId& index_id,
        const BinaryExpr& condition,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : index_id_(index_id), condition_(condition),
          service_provider_(service_provider), ctx_(ctx), reservation_(ctx.budget), mt_(mt)
    {
    }

    void
    IndexScanNodeExecutor::open()
    {
        auto& dql = service_provider_.dql();

        reservation_.release_all();
        data_ = dql.index_scan(mt_, index_id_, condition_);
        index_ = 0;

        uint64_t footprint = 0;
        for (const auto& row : data_.rows)
            footprint += memory_footprint(row);

        reservation_.grow(footprint);
    }

    bool
    IndexScanNodeExecutor::next(DataRow& out)
    {
        if (index_ >= data_.rows.size())
            return false;

        out = data_.rows[index_++];
        return true;
    }

    void
    IndexScanNodeExecutor::close()
    {
    }

    OutputSchema
    IndexScanNodeExecutor::output_schema()
    {
        OutputSchema output_schema;
        output_schema.reserve(mt_.columns.size());
        for (const auto& column : mt_.columns)
            output_schema.push_back({.name = column.name, .type = column.type});
        return output_schema;
    }

    void
    FilterNodeExecutor::open()
    {
        child_->open();
    }

    bool
    FilterNodeExecutor::next(DataRow& out)
    {
        bool found = false;
        do
        {
            DataRow row;
            if (!child_->next(row))
                break;

            if (!evaluator_.evaluate(table_, row, condition_))
                continue;

            out = std::move(row);
            found = true;
        } while (!found);

        return found;
    }

    void
    FilterNodeExecutor::close()
    {
        child_->close();
    }

    OutputSchema
    FilterNodeExecutor::output_schema()
    {
        return child_->output_schema();
    }

    ProjectionNodeExecutor::ProjectionNodeExecutor(
        const MetaTable& table,
        const std::vector<std::string>& columns,
        std::unique_ptr<INodeExecutor> child
    )
        : table_(table), columns_(std::move(columns)), child_(std::move(child))
    {
    }

    void
    ProjectionNodeExecutor::open()
    {
        child_->open();
        std::vector<int64_t> indices;
        indices.reserve(columns_.size());

        for (const auto& column : columns_)
        {
            int64_t idx = table_.get_column_idx(column);
            if (idx < 0)
                throw EngineException(
                    "Column '" + column + "' doesn't exist",
                    EngineException::Code::COLUMN_NOT_EXISTS
                );

            indices.push_back(idx);
        }

        indices_ = std::move(indices);
    }

    bool
    ProjectionNodeExecutor::next(DataRow& out)
    {
        DataRow src_row;
        if (!child_->next(src_row))
            return false;

        out.tokens.clear();
        for (auto idx : indices_)
            out.tokens.push_back(src_row.tokens[idx]);

        return true;
    }

    void
    ProjectionNodeExecutor::close()
    {
        child_->close();
    }

    OutputSchema
    ProjectionNodeExecutor::output_schema()
    {
        OutputSchema output_schema;
        output_schema.reserve(indices_.size());

        for (const auto& col_idx : indices_)
        {
            const auto& col = table_.columns[col_idx];
            output_schema.push_back({.name = col.name, .type = col.type});
        }

        return output_schema;
    }

    namespace
    {
        DataToken
        make_integer(int value)
        {
            Bytes bytes(sizeof(int));
            std::memcpy(bytes.data(), &value, sizeof(int));
            return DataToken(bytes, DataType::INTEGER);
        }

        DataToken
        make_real(double value)
        {
            Bytes bytes(sizeof(double));
            std::memcpy(bytes.data(), &value, sizeof(double));
            return DataToken(bytes, DataType::REAL);
        }

        DataToken
        make_null()
        {
            return DataToken(Bytes{}, DataType::_NULL);
        }

        std::string
        aggregate_name(AggregateKind kind)
        {
            switch (kind)
            {
            case AggregateKind::COUNT_STAR:
            case AggregateKind::COUNT:      return "count";
            case AggregateKind::SUM:        return "sum";
            case AggregateKind::AVG:        return "avg";
            case AggregateKind::MIN:        return "min";
            default:                        return "max";
            }
        }
    }

    AggregateNodeExecutor::AggregateNodeExecutor(
        const MetaTable& table,
        std::vector<SelectItem> items,
        std::vector<std::string> group_by,
        std::optional<HavingClause> having,
        ExecutionContext& ctx,
        std::unique_ptr<INodeExecutor> child
    )
        : table_(table), items_(std::move(items)), group_by_(std::move(group_by)),
          having_(std::move(having)), ctx_(ctx), reservation_(ctx.budget),
          child_(std::move(child)), executed_(false)
    {
    }

    void
    AggregateNodeExecutor::open()
    {
        child_->open();
        rows_.clear();
        idx_ = 0;
        executed_ = false;
        reservation_.release_all();

        key_indices_.clear();
        for (const auto& key : group_by_)
            key_indices_.push_back(table_.get_column_idx(key));

        item_indices_.clear();
        for (const auto& item : items_)
        {
            if (!item.is_aggregate())
                item_indices_.push_back(table_.get_column_idx(item.column().value));
            else if (item.aggregate().kind != AggregateKind::COUNT_STAR)
                item_indices_.push_back(table_.get_column_idx(item.aggregate().column.value));
            else
                item_indices_.push_back(-1);
        }

        having_index_ = -1;
        if (having_ && having_->aggregate.kind != AggregateKind::COUNT_STAR)
            having_index_ = table_.get_column_idx(having_->aggregate.column.value);

        item_accs_.assign(items_.size(), Accumulator{});
        having_acc_ = Accumulator{};
        last_keys_.clear();

        DataRow row;
        while (child_->next(row))
        {
            if (!last_keys_.empty())
            {
                bool same = true;
                for (size_t k = 0; k < key_indices_.size(); ++k)
                    if (DataToken::compare_ordered(row.tokens[key_indices_[k]], last_keys_[k]) != 0)
                        same = false;

                if (!same)
                {
                    flush();
                    item_accs_.assign(items_.size(), Accumulator{});
                    having_acc_ = Accumulator{};
                }
            }

            last_keys_.clear();
            for (const auto index : key_indices_)
                last_keys_.push_back(row.tokens[index]);

            for (size_t i = 0; i < items_.size(); i++)
                if (items_[i].is_aggregate())
                    feed(item_accs_[i], items_[i].aggregate(), row, item_indices_[i]);

            if (having_)
                feed(having_acc_, having_->aggregate, row, having_index_);

            executed_ = true;
        }

        // a scalar aggregate emits its single row even over no input
        if (executed_ || group_by_.empty())
            flush();
    }

    void
    AggregateNodeExecutor::feed(
        Accumulator& acc,
        const types::AggregateCall& call,
        const types::DataRow& row,
        int64_t index) const
    {
        if (call.kind == AggregateKind::COUNT_STAR)
        {
            acc.count++;
            return;
        }

        const auto& token = row.tokens[static_cast<size_t>(index)];
        if (token.type == DataType::_NULL)
            return;

        acc.count++;

        switch (call.kind)
        {
        case AggregateKind::SUM:
        case AggregateKind::AVG:
            acc.sum += token.type == DataType::INTEGER ? token.as<int>() : token.as<double>();
            break;

        case AggregateKind::MIN:
            if (!acc.seen || DataToken::compare_ordered(token, acc.extreme) < 0)
                acc.extreme = token;
            break;

        case AggregateKind::MAX:
            if (!acc.seen || DataToken::compare_ordered(token, acc.extreme) > 0)
                acc.extreme = token;
            break;

        default:
            break;
        }

        acc.seen = true;
    }

    DataToken
    AggregateNodeExecutor::aggregate_value(
        const AggregateCall& call,
        const Accumulator& acc,
        int64_t index) const
    {
        switch (call.kind)
        {
        case AggregateKind::COUNT_STAR:
        case AggregateKind::COUNT:
            return make_integer(static_cast<int>(acc.count));

        case AggregateKind::AVG:
            return acc.seen ? make_real(acc.sum / static_cast<double>(acc.count)) : make_null();

        case AggregateKind::SUM:
        {
            if (!acc.seen)
                return make_null();

            if (table_.get_column(index).type != DataType::INTEGER)
                return make_real(acc.sum);

            if (acc.sum < static_cast<double>(std::numeric_limits<int>::min()) ||
                acc.sum > static_cast<double>(std::numeric_limits<int>::max()))
                throw EngineException(
                    "SUM over column '" + table_.get_column(index).name +
                    "' does not fit in INTEGER",
                    EngineException::Code::TYPE_MISMATCH
                );

            return make_integer(static_cast<int>(acc.sum));
        }

        default:
            return acc.seen ? acc.extreme : make_null();
        }
    }

    bool
    AggregateNodeExecutor::having_passes() const
    {
        const auto value = aggregate_value(having_->aggregate, having_acc_, having_index_);
        const DataToken literal(having_->literal);

        // the operators carry SQL three-valued logic, so a NULL aggregate drops the group
        switch (having_->op)
        {
        case AstOperator::EQ:
        case AstOperator::IS:  return value == literal;
        case AstOperator::NEQ: return value != literal;
        case AstOperator::LT:  return value < literal;
        case AstOperator::LTE: return value <= literal;
        case AstOperator::GR:  return value > literal;
        case AstOperator::GRE: return value >= literal;
        default:               return false;
        }
    }

    DataRow
    AggregateNodeExecutor::emit() const
    {
        DataRow out;
        out.tokens.reserve(items_.size());

        for (size_t i = 0; i < items_.size(); ++i)
        {
            const auto& item = items_[i];

            if (item.is_aggregate())
            {
                out.tokens.push_back(
                    aggregate_value(item.aggregate(), item_accs_[i], item_indices_[i]));
                continue;
            }

            // a bare column is one of the keys, so its value is the group's key value
            for (size_t k = 0; k < key_indices_.size(); ++k)
                if (key_indices_[k] == item_indices_[i])
                {
                    out.tokens.push_back(last_keys_[k]);
                    break;
                }
        }

        return out;
    }

    void
    AggregateNodeExecutor::flush()
    {
        if (having_ && !having_passes())
            return;

        auto row = emit();
        reservation_.grow(memory_footprint(row));
        rows_.push_back(std::move(row));
    }

    bool
    AggregateNodeExecutor::next(DataRow& out)
    {
        if (idx_ >= rows_.size())
            return false;

        reservation_.shrink(memory_footprint(rows_[idx_]));
        out = std::move(rows_[idx_++]);
        return true;
    }

    void
    AggregateNodeExecutor::close()
    {
        child_->close();
    }

    OutputSchema
    AggregateNodeExecutor::output_schema()
    {
        OutputSchema schema;
        schema.reserve(items_.size());

        for (const auto& item : items_)
        {
            if (!item.is_aggregate())
            {
                const auto& column = table_.get_column(item.column().value);
                schema.push_back({.name = column.name, .type = column.type});
                continue;
            }

            const auto& call = item.aggregate();
            const auto argument_type = call.kind == AggregateKind::COUNT_STAR
                                           ? DataType::UNDEFINED
                                           : table_.get_column(call.column.value).type;

            schema.push_back({.name = aggregate_name(call.kind),
                              .type = aggregate_result_type(call.kind, argument_type)});
        }

        return schema;
    }

    LimitNodeExecutor::LimitNodeExecutor(
        std::optional<uint64_t> limit,
        uint64_t offset,
        std::unique_ptr<INodeExecutor> child
    )
        : limit_(limit), offset_(offset), child_(std::move(child))
    {
    }

    void
    LimitNodeExecutor::open()
    {
        child_->open();
        current_ = 0;
        skipped_ = false;
    }

    bool
    LimitNodeExecutor::next(DataRow& out)
    {
        // consumed on the first next(), so LIMIT counts what is left after it
        if (!skipped_)
        {
            for (uint64_t i = 0; i < offset_; ++i)
            {
                DataRow row;
                if (!child_->next(row))
                {
                    skipped_ = true;
                    return false;
                }
            }

            skipped_ = true;
        }

        if (limit_ && current_ >= *limit_)
            return false;

        if (!child_->next(out))
            return false;

        ++current_;
        return true;
    }

    void
    LimitNodeExecutor::close()
    {
        child_->close();
    }

    OutputSchema
    LimitNodeExecutor::output_schema()
    {
        return child_->output_schema();
    }

    OrderByNodeExecutor::OrderByNodeExecutor(
        const MetaTable& table,
        std::vector<OrderByItem> items,
        std::optional<uint64_t> fetch,
        ExecutionContext& ctx,
        std::unique_ptr<INodeExecutor> child
    )
        : table_(table), items_(std::move(items)), fetch_(fetch), ctx_(ctx),
          reservation_(ctx.budget), child_(std::move(child))
    {
    }

    void
    OrderByNodeExecutor::open()
    {
        child_->open();
        reservation_.release_all();
        rows_.clear();
        indices_.clear();
        idx_ = 0;

        for (const auto& item : items_)
        {
            const auto idx = table_.get_column_idx(item.column.value);
            if (idx < 0)
                throw std::runtime_error(
                    "OrderByNodeExecutor::open: column '" + item.column.value +
                    "' not found in table schema");

            indices_.push_back(idx);
        }

        if (fetch_ && *fetch_ == 0)
            return;

        rows_.reserve(
            fetch_
                ? std::min<uint64_t>(*fetch_, static_cast<uint64_t>(table_.live_rows))
                : static_cast<uint64_t>(table_.live_rows));

        auto row_less = [this](const DataRow& left, const DataRow& right)
        {
            for (size_t k = 0; k < indices_.size(); ++k)
            {
                const auto idx = static_cast<size_t>(indices_[k]);
                const int c = DataToken::compare_ordered(left.tokens[idx], right.tokens[idx]);

                if (c != 0)
                    return items_[k].desc ? c > 0 : c < 0;
            }

            return left.id < right.id;
        };

        while (true)
        {
            DataRow row;
            if (!child_->next(row))
                break;

            if (!fetch_)
            {
                reservation_.grow(memory_footprint(row));
                rows_.push_back(std::move(row));
                continue;
            }

            if (rows_.size() < *fetch_)
            {
                reservation_.grow(memory_footprint(row));
                rows_.push_back(std::move(row));
                std::ranges::push_heap(rows_, row_less);
                continue;
            }

            if (!row_less(row, rows_.front()))
                continue;

            std::ranges::pop_heap(rows_, row_less);
            reservation_.shrink(memory_footprint(rows_.back()));
            reservation_.grow(memory_footprint(row));
            rows_.back() = std::move(row);
            std::ranges::push_heap(rows_, row_less);
        }

        if (fetch_)
            std::ranges::sort_heap(rows_, row_less);
        else
            std::ranges::sort(rows_, row_less);
    }

    bool
    OrderByNodeExecutor::next(DataRow& out)
    {
        if (idx_ >= rows_.size())
            return false;

        reservation_.shrink(memory_footprint(rows_[idx_]));
        out = std::move(rows_[idx_++]);
        return true;
    }

    void
    OrderByNodeExecutor::close()
    {
        reservation_.release_all();
        child_->close();
    }

    OutputSchema
    OrderByNodeExecutor::output_schema()
    {
        return child_->output_schema();
    }

    InsertNodeExecutor::InsertNodeExecutor(
        MetaTable& mt,
        storage::StorageServiceProvider& service_provider,
        const std::optional<std::vector<std::string>>& col_names,
        ExecutionContext& ctx,
        std::unique_ptr<INodeExecutor> child
    )
        : mt_(mt), service_provider_(service_provider),
          col_names_(col_names), child_(std::move(child)), ctx_(ctx)
    {
    }

    void
    InsertNodeExecutor::open()
    {
        child_->open();
    }

    bool
    InsertNodeExecutor::next(DataRow& out)
    {
        if (executed_)
            return false;

        auto& dml = service_provider_.dml();
        auto& row_preprocessor = service_provider_.preprocessor();
        auto& constraint_enforcer = service_provider_.enforcer();

        int inserted_count = 0;

        while (true)
        {
            DataRow row;
            if (!child_->next(row))
                break;

            auto normalized_row = row.tokens;
            row_preprocessor.prepare_row(mt_, col_names_, normalized_row, *ctx_.txn);
            constraint_enforcer.validate_or_throw(mt_, normalized_row);

            dml.insert_row(mt_, normalized_row, *ctx_.txn);
            inserted_count++;
        }

        executed_ = true;

        DataToken affected_rows_count(misc::convert(inserted_count), DataType::INTEGER);
        out.tokens = {affected_rows_count};
        return false;
    }

    void
    InsertNodeExecutor::close()
    {
        child_->close();
    }

    OutputSchema
    InsertNodeExecutor::output_schema()
    {
        return {(OutputColumn){.name = "affected_rows", .type = DataType::INTEGER}};
    }

    ValuesNodeExecutor::ValuesNodeExecutor(const std::vector<DataRow>& rows) : rows_(rows)
    {
    }

    void
    ValuesNodeExecutor::open()
    {
    }

    bool
    ValuesNodeExecutor::next(DataRow& out)
    {
        if (idx_ >= rows_.size())
            return false;

        out = rows_[idx_++];
        return true;
    }

    void
    ValuesNodeExecutor::close()
    {
    }

    OutputSchema
    ValuesNodeExecutor::output_schema()
    {
        return OutputSchema{};
    }

    UpdateNodeExecutor::UpdateNodeExecutor(
        MetaTable& mt,
        storage::StorageServiceProvider& service_provider,
        const std::vector<Assignment>& asg,
        ExecutionContext& ctx,
        std::unique_ptr<INodeExecutor> child
    )
        : mt_(mt), service_provider_(service_provider), assignments_(asg),
          ctx_(ctx), child_(std::move(child)), executed_(false)
    {
    }

    void
    UpdateNodeExecutor::open()
    {
        child_->open();
    }

    bool
    UpdateNodeExecutor::next(DataRow& out)
    {
        if (executed_)
            return false;

        auto& dml = service_provider_.dml();
        auto& constraint_enforcer = service_provider_.enforcer();

        int updated_count = 0;
        std::vector<DataRow> rows;

        while (true)
        {
            DataRow row;
            if (!child_->next(row))
                break;

            DataRow new_row = dml.apply_row_update(mt_, row, assignments_);
            constraint_enforcer.validate_or_throw(mt_, new_row.tokens, row.id);

            rows.push_back(std::move(row));
            updated_count++;
        }

        dml.update_selected(mt_, assignments_, rows, *ctx_.txn);
        executed_ = true;

        DataToken affected_rows_count(misc::convert(updated_count), DataType::INTEGER);
        out.tokens = {affected_rows_count};
        return false;
    }

    void
    UpdateNodeExecutor::close()
    {
        child_->close();
    }

    OutputSchema
    UpdateNodeExecutor::output_schema()
    {
        return {(OutputColumn){"affected rows", DataType::INTEGER}};
    }

    DeleteNodeExecutor::DeleteNodeExecutor(
        MetaTable& mt,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx,
        std::unique_ptr<INodeExecutor> child
    )
        : mt_(mt), service_provider_(service_provider), ctx_(ctx),
          child_(std::move(child)), executed_(false)
    {
    }

    void
    DeleteNodeExecutor::open()
    {
        child_->open();
    }

    bool
    DeleteNodeExecutor::next(DataRow& out)
    {
        if (executed_)
            return false;

        auto& dml = service_provider_.dml();
        auto& enforcer = service_provider_.enforcer();

        int deleted_count = 0;
        std::vector<DataRow> rows;

        while (true)
        {
            DataRow row;
            if (!child_->next(row))
                break;

            enforcer.on_delete(mt_, row, ctx_.txn);
            rows.push_back(std::move(row));
            deleted_count++;
        }

        dml.delete_selected(mt_, rows, *ctx_.txn);
        executed_ = true;

        DataToken affected_rows_count(misc::convert(deleted_count), DataType::INTEGER);
        out.tokens = {affected_rows_count};
        return false;
    }

    void
    DeleteNodeExecutor::close()
    {
        child_->close();
    }

    OutputSchema
    DeleteNodeExecutor::output_schema()
    {
        return {(OutputColumn){"affected rows", DataType::INTEGER}};
    }

    CreateTableNodeExecutor::CreateTableNodeExecutor(
        const std::string& table_name,
        const MetaSchema& schema,
        const std::vector<ColumnDefinition>& columns,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : table_name_(table_name), schema_(schema), columns_(columns),
          service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    CreateTableNodeExecutor::open()
    {
    }

    bool
    CreateTableNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().create_table(table_name_, schema_.name, columns_, *ctx_.txn);
        return false;
    }

    void
    CreateTableNodeExecutor::close()
    {
    }

    OutputSchema
    CreateTableNodeExecutor::output_schema()
    {
        return OutputSchema{};
    }

    AlterTableNodeExecutor::AlterTableNodeExecutor(
        const std::string& table_name,
        const MetaSchema& schema,
        const std::vector<AlterTableOperation>& operations,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    ) : table_name_(table_name), schema_(schema), operations_(operations),
        service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    AlterTableNodeExecutor::open()
    {
    }

    bool
    AlterTableNodeExecutor::next(DataRow&)
    {
        if (executed_)
            return false;

        for (const auto& operation : operations_)
        {
            if (auto* add_col = std::get_if<AddColumnOperation>(&operation))
            {
                service_provider_.ddl().add_column(table_name_,
                                                   schema_.name,
                                                   add_col->column,
                                                   *ctx_.txn);
                executed_ = true;
            }
            if (auto* rename_to = std::get_if<RenameTableOperation>(&operation))
            {
                service_provider_.ddl().rename_table(table_name_,
                                                     schema_.name,
                                                     rename_to->new_name,
                                                     *ctx_.txn);
                executed_ = true;
            }
            if (auto* drop_col = std::get_if<DropColumnOperation>(&operation))
            {
                service_provider_.ddl().drop_column(table_name_,
                                                    schema_.name,
                                                    drop_col->column_name.value,
                                                    *ctx_.txn);
                executed_ = true;
            }
        }

        return false;
    }

    void
    AlterTableNodeExecutor::close()
    {
    }

    OutputSchema
    AlterTableNodeExecutor::output_schema()
    {
        return OutputSchema{};
    }

    CreateDbNodeExecutor::CreateDbNodeExecutor(const std::string& db_name) : db_name_(db_name)
    {
    }

    void
    CreateDbNodeExecutor::open()
    {
    }

    bool
    CreateDbNodeExecutor::next(DataRow& out)
    {
        auto config = Config::std(db_name_);
        storage::StorageServiceProvider ssp(config);
        return false;
    }

    void
    CreateDbNodeExecutor::close()
    {
    }

    OutputSchema
    CreateDbNodeExecutor::output_schema()
    {
        return OutputSchema{};
    }

    CreateIndexNodeExecutor::CreateIndexNodeExecutor(
        const std::string& index_name,
        const std::string& table_name,
        const std::string& column_name,
        const std::string& schema_name,
        bool is_unique,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : index_name_(index_name), column_name_(column_name), table_name_(table_name),
          schema_name_(schema_name), is_unique_(is_unique),
          service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    CreateIndexNodeExecutor::open()
    {
    }

    bool
    CreateIndexNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().create_index(
            index_name_,
            table_name_,
            column_name_,
            schema_name_,
            is_unique_,
            *ctx_.txn);
        return false;
    }

    void
    CreateIndexNodeExecutor::close()
    {
    }

    OutputSchema
    CreateIndexNodeExecutor::output_schema()
    {
        return OutputSchema{};
    }

    DropIndexNodeExecutor::DropIndexNodeExecutor(
        const std::string& index_name,
        const std::string& table_name,
        const std::string& schema_name,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : index_name_(index_name), table_name_(table_name), schema_name_(schema_name),
          service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    DropIndexNodeExecutor::open()
    {
    }

    bool
    DropIndexNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().drop_index(index_name_, table_name_, schema_name_, *ctx_.txn);
        return false;
    }

    void
    DropIndexNodeExecutor::close()
    {
    }

    OutputSchema
    DropIndexNodeExecutor::output_schema()
    {
        return {};
    }

    DropTableNodeExecutor::DropTableNodeExecutor(
        const std::string& table_name,
        const std::string& schema_name,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : table_name_(table_name), schema_name_(schema_name),
          service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    DropTableNodeExecutor::open()
    {
    }

    bool
    DropTableNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().drop_table(table_name_, schema_name_, *ctx_.txn);
        return false;
    }

    void
    DropTableNodeExecutor::close()
    {
    }

    OutputSchema
    DropTableNodeExecutor::output_schema()
    {
        return {};
    }

    CreateSchemaNodeExecutor::CreateSchemaNodeExecutor(
        const std::string& schema_name,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : schema_name_(schema_name), service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    CreateSchemaNodeExecutor::open()
    {
    }

    bool
    CreateSchemaNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().create_schema(schema_name_, *ctx_.txn);
        return false;
    }

    void
    CreateSchemaNodeExecutor::close()
    {
    }

    OutputSchema
    CreateSchemaNodeExecutor::output_schema()
    {
        return {};
    }

    DropSchemaNodeExecutor::DropSchemaNodeExecutor(
        const std::string& schema_name,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : schema_name_(schema_name), service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    DropSchemaNodeExecutor::open()
    {
    }

    bool
    DropSchemaNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().drop_schema(schema_name_, *ctx_.txn);
        return false;
    }

    void
    DropSchemaNodeExecutor::close()
    {
    }

    OutputSchema
    DropSchemaNodeExecutor::output_schema()
    {
        return {};
    }

    CreateSequenceNodeExecutor::CreateSequenceNodeExecutor(
        const std::string& sequence_name,
        const std::string& schema_name,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : sequence_name_(sequence_name), schema_name_(schema_name),
          service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    CreateSequenceNodeExecutor::open()
    {
    }

    bool
    CreateSequenceNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().create_sequence(sequence_name_, schema_name_, *ctx_.txn);
        return false;
    }

    void
    CreateSequenceNodeExecutor::close()
    {
    }

    OutputSchema
    CreateSequenceNodeExecutor::output_schema()
    {
        return {};
    }

    DropSequenceNodeExecutor::DropSequenceNodeExecutor(
        const std::string& sequence_name,
        const std::string& schema_name,
        storage::StorageServiceProvider& service_provider,
        ExecutionContext& ctx
    )
        : sequence_name_(sequence_name), schema_name_(schema_name),
          service_provider_(service_provider), ctx_(ctx)
    {
    }

    void
    DropSequenceNodeExecutor::open()
    {
    }

    bool
    DropSequenceNodeExecutor::next(DataRow& out)
    {
        service_provider_.ddl().drop_sequence(sequence_name_, schema_name_, *ctx_.txn);
        return false;
    }

    void
    DropSequenceNodeExecutor::close()
    {
    }

    OutputSchema
    DropSequenceNodeExecutor::output_schema()
    {
        return {};
    }

    std::unique_ptr<INodeExecutor>
    NodeExecutorFactory::from_plan(
        const IPlanNode& node,
        storage::StorageServiceProvider& ssp,
        ExecutionContext& ctx)
    {
        switch (node.type())
        {
        case IPlanNode::Type::SEQ_SCAN:
        {
            const auto& n = static_cast<const SeqScanPlanNode&>(node);
            const MetaTable& mt = *ssp.ddl().get_table(n.table_name, n.schema_name);
            return std::make_unique<SeqScanNodeExecutor>(ssp, mt);
        }
        case IPlanNode::Type::INDEX_SCAN:
        {
            const auto& n = static_cast<const IndexScanPlanNode&>(node);
            const MetaTable& mt = *ssp.ddl().get_table(n.table_name, n.schema_name);
            return std::make_unique<IndexScanNodeExecutor>(
                mt,
                n.index_id,
                n.condition,
                ssp,
                ctx);
        }
        case IPlanNode::Type::VIRTUAL_TABLE:
        {
            const auto& n = static_cast<const VirtualTablePlanNode&>(node);
            return std::make_unique<VirtualTableNodeExecutor>(
                n.table_name,
                n.schema_name,
                ssp,
                ctx);
        }
        case IPlanNode::Type::FILTER:
        {
            const auto& n = static_cast<const FilterPlanNode&>(node);
            return std::make_unique<FilterNodeExecutor>(
                n.table,
                n.where,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::PROJECT:
        {
            const auto& n = static_cast<const ProjectPlanNode&>(node);
            return std::make_unique<ProjectionNodeExecutor>(
                n.table,
                n.columns,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::ORDER_BY:
        {
            const auto& n = static_cast<const OrderByPlanNode&>(node);
            return std::make_unique<OrderByNodeExecutor>(
                n.table,
                n.items,
                n.fetch,
                ctx,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::AGGREGATE:
        {
            const auto& n = static_cast<const AggregatePlanNode&>(node);
            return std::make_unique<AggregateNodeExecutor>(
                n.table,
                n.items,
                n.group_by,
                n.having,
                ctx,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::LIMIT:
        {
            const auto& n = static_cast<const LimitPlanNode&>(node);
            return std::make_unique<LimitNodeExecutor>(
                n.limit,
                n.offset,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::INSERT:
        {
            const auto& n = static_cast<const InsertPlanNode&>(node);
            MetaTable& mt = *ssp.ddl().get_table(n.table_name, n.schema_name);
            return std::make_unique<InsertNodeExecutor>(
                mt,
                ssp,
                n.column_names,
                ctx,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::VALUES:
        {
            const auto& n = static_cast<const ValuesPlanNode&>(node);
            return std::make_unique<ValuesNodeExecutor>(n.values);
        }
        case IPlanNode::Type::UPDATE:
        {
            const auto& n = static_cast<const UpdatePlanNode&>(node);
            MetaTable& mt = *ssp.ddl().get_table(n.table_name, n.schema_name);
            return std::make_unique<UpdateNodeExecutor>(
                mt,
                ssp,
                n.assignments,
                ctx,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::DELETE:
        {
            const auto& n = static_cast<const DeletePlanNode&>(node);
            MetaTable& mt = *ssp.ddl().get_table(n.table_name, n.schema_name);
            return std::make_unique<DeleteNodeExecutor>(
                mt,
                ssp,
                ctx,
                from_plan(*n.child, ssp, ctx));
        }
        case IPlanNode::Type::CREATE_TABLE:
        {
            const auto& n = static_cast<const CreateTablePlanNode&>(node);
            return std::make_unique<CreateTableNodeExecutor>(
                n.table_name,
                n.schema,
                n.columns,
                ssp,
                ctx);
        }
        case IPlanNode::Type::ALTER_TABLE:
        {
            const auto& n = static_cast<const AlterTablePlanNode&>(node);
            return std::make_unique<AlterTableNodeExecutor>(
                n.table_name,
                n.schema,
                n.operations,
                ssp,
                ctx);
        }
        case IPlanNode::Type::CREATE_DB:
        {
            const auto& n = static_cast<const CreateDbPlanNode&>(node);
            return std::make_unique<CreateDbNodeExecutor>(n.db_name);
        }
        case IPlanNode::Type::CREATE_INDEX:
        {
            const auto& n = static_cast<const CreateIndexPlanNode&>(node);
            return std::make_unique<CreateIndexNodeExecutor>(
                n.index_name,
                n.table_name,
                n.column_name,
                n.schema_name,
                n.is_unique,
                ssp,
                ctx);
        }
        case IPlanNode::Type::DROP_INDEX:
        {
            const auto& n = static_cast<const DropIndexPlanNode&>(node);
            return std::make_unique<DropIndexNodeExecutor>(n.index_name,
                                                           n.table_name,
                                                           n.schema_name,
                                                           ssp,
                                                           ctx);
        }
        case IPlanNode::Type::DROP_TABLE:
        {
            const auto& n = static_cast<const DropTablePlanNode&>(node);
            return std::make_unique<DropTableNodeExecutor>(n.table_name, n.schema_name, ssp, ctx);
        }
        case IPlanNode::Type::CREATE_SCHEMA:
        {
            const auto& n = static_cast<const CreateSchemaPlanNode&>(node);
            return std::make_unique<CreateSchemaNodeExecutor>(n.schema_name, ssp, ctx);
        }
        case IPlanNode::Type::DROP_SCHEMA:
        {
            const auto& n = static_cast<const DropSchemaPlanNode&>(node);
            return std::make_unique<DropSchemaNodeExecutor>(n.schema_name, ssp, ctx);
        }
        case IPlanNode::Type::CREATE_SEQUENCE:
        {
            const auto& n = static_cast<const CreateSequencePlanNode&>(node);
            return std::make_unique<CreateSequenceNodeExecutor>(n.sequence_name, n.schema_name, ssp, ctx);
        }
        case IPlanNode::Type::DROP_SEQUENCE:
        {
            const auto& n = static_cast<const DropSequencePlanNode&>(node);
            return std::make_unique<DropSequenceNodeExecutor>(n.sequence_name, n.schema_name, ssp, ctx);
        }
        default:
            throw std::runtime_error(
                "NodeExecutorFactory::from_plan: failed to create executor tree for plan node of "
                "type " +
                std::to_string(static_cast<int>(node.type())));
        }
    }

} // namespace exq