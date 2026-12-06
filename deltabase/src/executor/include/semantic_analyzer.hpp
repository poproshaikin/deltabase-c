//
// Created by poproshaikin on 03.12.25.
//

#ifndef DELTABASE_SEMANTIC_ANALYZER_HPP
#define DELTABASE_SEMANTIC_ANALYZER_HPP
#include "generic_query_validator.hpp"
#include "information_schema_provider.hpp"
#include "../../types/include/analysis_result.hpp"
#include "../../storage/include/storage_service_provider.hpp"

namespace exq
{
    class SemanticAnalyzer
    {
        storage::StorageServiceProvider& ssp_;
        GenericQueryValidator generic_validator_;
        InformationSchemaProvider info_schema_provider_;
        types::Config config_;

        types::AnalysisResult
        analyze_select(const types::SelectStmt& stmt);

        types::AnalysisResult
        analyze_insert(const types::InsertStmt& stmt) const;

        types::AnalysisResult
        analyze_update(const types::UpdateStmt& stmt);

        types::AnalysisResult
        analyze_delete(const types::DeleteStmt& stmt);

        types::AnalysisResult
        analyze_create_table(const types::CreateTableStmt& stmt) const;

        types::AnalysisResult
        analyze_alter_table(const types::AlterTableStmt& get) const;

        types::AnalysisResult
        analyze_create_index(const types::CreateIndexStmt& stmt) const;

        types::AnalysisResult
        analyze_drop_index(const types::DropIndexStmt& stmt) const;

        types::AnalysisResult
        analyze_drop_table(const types::DropTableStmt& stmt) const;

        types::AnalysisResult
        analyze_create_schema(const types::CreateSchemaStmt& stmt) const;

        types::AnalysisResult
        analyze_drop_schema(const types::DropSchemaStmt& stmt) const;

        types::AnalysisResult
        analyze_create_sequence(const types::CreateSequenceStmt& stmt) const;

        types::AnalysisResult
        analyze_drop_sequence(const types::DropSequenceStmt& stmt) const;

        types::AnalysisResult
        analyze_create_db(const types::CreateDatabaseStmt& stmt) const;

        types::AnalysisResult
        analyze_where(const types::BinaryExpr& where, const types::MetaTable& table);

        types::AnalysisResult
        analyze_order_by(const types::OrderByItem& order_by, const types::MetaTable& table);

        types::AnalysisResult
        analyze_aggregate(const types::AggregateCall& call, const types::MetaTable& table) const;

        types::AnalysisResult
        analyze_column_assignment(
            const types::BinaryExpr &expr,
            const types::MetaTable& table
        ) const;

        types::AnalysisResult
        analyze_column_comparison(
            types::AstOperator op,
            const std::unique_ptr<types::AstNode>& left,
            const std::unique_ptr<types::AstNode>& right,
            const types::MetaTable& table
        ) const;

        static const std::unordered_map<types::DataType, std::vector<types::DataType> >&
        compat_table()
        {
            static const std::unordered_map<types::DataType, std::vector<types::DataType> >
                table =
                {
                    { types::DataType::INTEGER, { types::DataType::INTEGER } },
                    { types::DataType::REAL, { types::DataType::REAL, types::DataType::INTEGER } },
                    { types::DataType::TEXT, { types::DataType::TEXT } },
                    { types::DataType::BOOL, { types::DataType::BOOL } },
                    { types::DataType::_NULL, { types::DataType::_NULL, types::DataType::INTEGER, types::DataType::REAL, types::DataType::TEXT, types::DataType::BOOL } }
                };

            return table;
        }

        static const std::unordered_map<types::SqlLiteral, types::DataType>&
        literal_to_data_type_table()
        {
            static const std::unordered_map<types::SqlLiteral, types::DataType> data_type_table =
            {
                { types::SqlLiteral::INTEGER, types::DataType::INTEGER },
                { types::SqlLiteral::STRING, types::DataType::TEXT },
                { types::SqlLiteral::BOOL, types::DataType::BOOL },
                { types::SqlLiteral::REAL, types::DataType::REAL },
                { types::SqlLiteral::_NULL, types::DataType::_NULL },
            };
            return data_type_table;
        }


        bool
        is_compatible(types::SqlLiteral lit, types::DataType col) const;

        bool
        has_not_null_constraint(const types::MetaColumn& column) const;

        bool
        has_default_constraint(const types::MetaColumn& column) const;

        bool
        has_autoincrement_constraint(const types::MetaColumn& column) const;

    public:
        explicit
        SemanticAnalyzer(const types::Config& config, storage::StorageServiceProvider& ssp);

        types::AnalysisResult
        analyze(const types::AstNode& node);
    };
}

#endif //DELTABASE_SEMANTIC_ANALYZER_HPP