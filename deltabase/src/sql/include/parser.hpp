//
// Created by poproshaikin on 09.11.25.
//

#ifndef DELTABASE_PARSER_HPP
#define DELTABASE_PARSER_HPP

#include "../../misc/include/exceptions.hpp"
#include "../../types/include/ast_tree.hpp"
#include "../../types/include/sql_token.hpp"

#include <vector>


namespace sql
{
    class SqlParser
    {
        std::vector<types::SqlToken> tokens_;
        size_t current_;

        types::SelectStmt
        parse_select();

        types::SelectItem
        parse_select_item();

        std::vector<types::SqlToken>
        parse_group_by();

        types::HavingClause
        parse_having();

        std::vector<types::OrderByItem>
        parse_order_by();

        uint64_t
        parse_unsigned_literal(const std::string& clause);

        types::InsertStmt
        parse_insert();

        types::UpdateStmt
        parse_update();

        types::DeleteStmt
        parse_delete();

        types::CreateTableStmt
        parse_create_table();

        types::AlterTableOperation
        parse_alter_table_add();
        types::RenameTableOperation
        parse_alter_table_rename();
        types::DropColumnOperation
        parse_alter_table_drop();

        types::AlterTableStmt
        parse_alter_table();

        types::CreateDatabaseStmt
        parse_create_db();

        types::CreateSchemaStmt
        parse_create_schema();

        types::CreateIndexStmt
        parse_create_index();

        types::DropIndexStmt
        parse_drop_index();

        types::DropTableStmt
        parse_drop_table();

        types::DropSchemaStmt
        parse_drop_schema();

        types::CreateSequenceStmt
        parse_create_sequence();

        types::DropSequenceStmt
        parse_drop_sequence();

        std::unique_ptr<types::AstNode>
        parse_binary_tree(int min_priority);

        types::BinaryExpr
        parse_binary_expr(int min_priority);

        template <typename TEnum>
        bool
        match(const TEnum& expected) const
        {
            if (current_ >= tokens_.size())
                return false;

            if constexpr (std::is_same_v<TEnum, types::SqlTokenType>)
                return tokens_[current_].type == expected;

            else if constexpr (std::is_same_v<TEnum, std::monostate> ||
                               std::is_same_v<TEnum, types::SqlOperator> ||
                               std::is_same_v<TEnum, types::SqlSymbol> ||
                               std::is_same_v<TEnum, types::SqlKeyword> ||
                               std::is_same_v<TEnum, types::SqlLiteral>)
            {
                const auto* value = std::get_if<TEnum>(&tokens_[current_].detail);
                return value && *value == expected;
            }
            else
                throw std::runtime_error("Unsupported type passed for match()");
        }

        template <typename TEnum>
        void
        match_or_throw(TEnum expected, std::string error_msg = "Invalid syntax") const
        {
            if (!match<TEnum>(expected))
                throw EngineException(error_msg, EngineException::Code::SYNTAX_ERROR);
        }

        bool
        advance() noexcept;

        bool
        advance_or_throw(const std::string& error_msg = "Invalid statement syntax");

        const types::SqlToken&
        previous() const noexcept;

        types::SqlToken*
        current();

        std::unique_ptr<types::AstNode>
        parse_primary();

        std::vector<types::AstNode>
        parse_tokens_list(types::SqlTokenType tokenType, types::AstNodeType nodeType);

        types::ColumnDefinition
        parse_column_def();

        types::Constraint
        parse_constraint();

        types::TableIdentifier
        parse_table_identifier();

    public:
        SqlParser() = default;

        explicit
        SqlParser(std::vector<types::SqlToken> tokens);

        void
        set_tokens(const std::vector<types::SqlToken>& tokens);

        types::AstNode
        parse();

        void
        reset();
    };
}

#endif //DELTABASE_PARSER_HPP