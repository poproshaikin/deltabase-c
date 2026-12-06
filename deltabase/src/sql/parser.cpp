//
// Created by poproshaikin on 09.11.25.
//

#include "parser.hpp"

#include "../misc/include/exceptions.hpp"
#include "../misc/include/logger.hpp"

using namespace types;

namespace sql
{
    static bool
    is_trailing_sequence_valid(const std::vector<SqlToken>& tokens, size_t start_index)
    {
        if (start_index >= tokens.size())
            return true;

        const SqlToken& token = tokens[start_index];
        const auto* symbol = std::get_if<SqlSymbol>(&token.detail);

        if (token.type != SqlTokenType::SYMBOL || symbol == nullptr || *symbol !=
            SqlSymbol::SEMICOLON)
            return false;

        return start_index + 1 >= tokens.size();
    }

    SqlParser::SqlParser(std::vector<SqlToken> tokens) : tokens_(std::move(tokens)), current_(0)
    {
    }

    void
    SqlParser::set_tokens(const std::vector<SqlToken>& tokens)
    {
        tokens_ = tokens;
    }

    bool
    SqlParser::advance() noexcept
    {
        if (current_ + 1 < tokens_.size())
        {
            current_++;
            return true;
        }

        return false;
    }

    bool
    SqlParser::advance_or_throw(const std::string& error_msg)
    {
        if (!advance())
            throw EngineException(error_msg, EngineException::Code::UNEXPECTED_TOKEN);

        return true;
    }

    SqlToken*
    SqlParser::current()
    {
        if (current_ >= tokens_.size())
            return nullptr;

        return &tokens_[current_];
    }

    const SqlToken&
    SqlParser::previous() const noexcept
    {
        return tokens_[current_ - 1];
    }

    static std::optional<AstOperator>
    to_ast_operator(SqlOperator type);

    static void
    assignment_to_equality(BinaryExpr& expr);

    AstNode
    SqlParser::parse()
    {
        AstNode parsed;

        if (match(SqlKeyword::SELECT))
        {
            parsed = AstNode(AstNodeType::SELECT, parse_select());
        }
        else if (match(SqlKeyword::INSERT))
        {
            parsed = AstNode(AstNodeType::INSERT, parse_insert());
        }
        else if (match(SqlKeyword::UPDATE))
        {
            parsed = AstNode(AstNodeType::UPDATE, parse_update());
        }
        else if (match(SqlKeyword::DELETE))
        {
            parsed = AstNode(AstNodeType::DELETE, parse_delete());
        }
        else if (match(SqlKeyword::CREATE))
        {
            if (!advance())
                throw EngineException("Invalid syntax", EngineException::Code::SYNTAX_ERROR);

            if (match(SqlKeyword::TABLE))
                parsed = AstNode(AstNodeType::CREATE_TABLE, parse_create_table());

            else if (match(SqlKeyword::DATABASE))
                parsed = AstNode(AstNodeType::CREATE_DATABASE, parse_create_db());

            else if (match(SqlKeyword::SCHEMA))
                parsed = AstNode(AstNodeType::CREATE_SCHEMA, parse_create_schema());

            else if (match(SqlKeyword::SEQUENCE))
                parsed = AstNode(AstNodeType::CREATE_SEQUENCE, parse_create_sequence());

            else if (match(SqlKeyword::INDEX) || match(SqlKeyword::UNIQUE))
                parsed = AstNode(AstNodeType::CREATE_INDEX, parse_create_index());

            else
                throw EngineException("Unsupported statement",
                                      EngineException::Code::UNSUPPORTED_STATEMENT);
        }
        else if (match(SqlKeyword::DROP))
        {
            if (!advance())
                throw EngineException("Invalid syntax", EngineException::Code::SYNTAX_ERROR);

            if (match(SqlKeyword::INDEX))
                parsed = AstNode(AstNodeType::DROP_INDEX, parse_drop_index());

            else if (match(SqlKeyword::TABLE))
                parsed = AstNode(AstNodeType::DROP_TABLE, parse_drop_table());

            else if (match(SqlKeyword::SCHEMA))
                parsed = AstNode(AstNodeType::DROP_SCHEMA, parse_drop_schema());

            else if (match(SqlKeyword::SEQUENCE))
                parsed = AstNode(AstNodeType::DROP_SEQUENCE, parse_drop_sequence());

            else
                throw EngineException("Unsupported statement",
                                      EngineException::Code::UNSUPPORTED_STATEMENT);
        }
        else if (match(SqlKeyword::ALTER))
        {
            if (!advance())
                throw EngineException("Invalid syntax", EngineException::Code::SYNTAX_ERROR);

            if (match(SqlKeyword::TABLE))
                parsed = AstNode(AstNodeType::ALTER_TABLE, parse_alter_table());

            else
                throw EngineException("Unsupported statement",
                                      EngineException::Code::UNSUPPORTED_STATEMENT);
        }
        else if (match(SqlKeyword::BEGIN))
        {
            parsed = AstNode(AstNodeType::BEGIN, BeginTxnStmt());
        }
        else if (match(SqlKeyword::COMMIT))
        {
            parsed = AstNode(AstNodeType::COMMIT, CommitTxnStmt());
        }
        else if (match(SqlKeyword::ROLLBACK))
        {
            parsed = AstNode(AstNodeType::ROLLBACK, RollbackTxnStmt());
        }
        else
        {
            throw EngineException("Unsupported statement",
                                  EngineException::Code::UNSUPPORTED_STATEMENT);
        }

        const bool valid_from_current = is_trailing_sequence_valid(tokens_, current_);
        const bool valid_from_next = is_trailing_sequence_valid(tokens_, current_ + 1);

        if (!valid_from_current && !valid_from_next)
            throw EngineException("Unexpected tokens after statement",
                                  EngineException::Code::SYNTAX_ERROR);

        return parsed;
    }

    void
    SqlParser::reset()
    {
        tokens_.clear();
        current_ = 0;
    }

    SelectStmt
    SqlParser::parse_select()
    {
        SelectStmt stmt;

        if (!match(SqlOperator::MUL))
        {
            while (true)
            {
                advance_or_throw("Invalid statement syntax");
                if (!match(SqlTokenType::IDENTIFIER))
                {
                    // anything but '*' here used to silently drop the rest of the list
                    if (!match(SqlOperator::MUL))
                        throw EngineException("Expected column identifier or '*'",
                                              EngineException::Code::SYNTAX_ERROR);
                    break;
                }

                stmt.columns.push_back(parse_select_item());

                if (!advance() || !match(SqlSymbol::COMMA))
                {
                    current_--;
                    break;
                }
            }
        }
        else
            advance();

        advance_or_throw();
        match_or_throw(SqlKeyword::FROM, "Expected 'FROM'");

        advance_or_throw();
        stmt.table = parse_table_identifier();

        if (match(SqlKeyword::WHERE))
        {
            advance_or_throw();
            stmt.where = parse_binary_expr(0);
            assignment_to_equality(*stmt.where);
        }

        if (match(SqlKeyword::GROUP))
            stmt.group_by = parse_group_by();

        if (match(SqlKeyword::HAVING))
            stmt.having = parse_having();

        if (match(SqlKeyword::ORDER))
            stmt.order_by = parse_order_by();

        if (match(SqlKeyword::LIMIT))
        {
            advance_or_throw("Expected integer literal after 'LIMIT'");
            stmt.limit = parse_unsigned_literal("LIMIT");
        }

        if (match(SqlKeyword::OFFSET))
        {
            advance_or_throw("Expected integer literal after 'OFFSET'");
            stmt.offset = parse_unsigned_literal("OFFSET");
        }

        return stmt;
    }

    namespace
    {
        std::optional<AggregateKind>
        to_aggregate_kind(const std::string& name, bool star)
        {
            if (name == "count")
                return star ? AggregateKind::COUNT_STAR : AggregateKind::COUNT;

            if (star)
                return std::nullopt;

            if (name == "sum") return AggregateKind::SUM;
            if (name == "avg") return AggregateKind::AVG;
            if (name == "min") return AggregateKind::MIN;
            if (name == "max") return AggregateKind::MAX;

            return std::nullopt;
        }
    }

    // Expects the cursor on the identifier and leaves it on the item's last token -- the
    // identifier itself, or the closing parenthesis of an aggregate call.
    SelectItem
    SqlParser::parse_select_item()
    {
        match_or_throw(SqlTokenType::IDENTIFIER, "Expected column identifier");
        const SqlToken name = *current();

        // an identifier followed by '(' is a call; anything else is a plain column
        if (current_ + 1 >= tokens_.size())
            return SelectItem{name};

        const auto* next_symbol = std::get_if<SqlSymbol>(&tokens_[current_ + 1].detail);
        if (next_symbol == nullptr || *next_symbol != SqlSymbol::LPAREN)
            return SelectItem{name};

        advance();
        advance_or_throw("Expected aggregate argument");

        const bool star = match(SqlOperator::MUL);

        const auto kind = to_aggregate_kind(name.value, star);
        if (!kind)
            throw EngineException("Unknown aggregate function '" + name.value + "'",
                                  EngineException::Code::UNSUPPORTED_STATEMENT);

        AggregateCall call;
        call.kind = *kind;

        if (!star)
        {
            match_or_throw(SqlTokenType::IDENTIFIER, "Expected column identifier as argument");
            call.column = *current();
        }

        advance_or_throw("Expected ')' after aggregate argument");
        match_or_throw(SqlSymbol::RPAREN, "Expected ')' after aggregate argument");

        return SelectItem{call};
    }

    // Same cursor convention as parse_order_by.
    std::vector<SqlToken>
    SqlParser::parse_group_by()
    {
        match_or_throw(SqlKeyword::GROUP);
        advance_or_throw("Expected 'BY' after 'GROUP'");
        match_or_throw(SqlKeyword::BY, "Expected 'BY' after 'GROUP'");

        std::vector<SqlToken> columns;

        while (true)
        {
            advance_or_throw("Expected column identifier in GROUP BY");
            match_or_throw(SqlTokenType::IDENTIFIER, "Expected column identifier in GROUP BY");

            columns.push_back(*current());

            if (!advance() || !match(SqlSymbol::COMMA))
                break;
        }

        return columns;
    }

    HavingClause
    SqlParser::parse_having()
    {
        match_or_throw(SqlKeyword::HAVING);
        advance_or_throw("Expected an aggregate after 'HAVING'");

        const SelectItem subject = parse_select_item();
        if (!subject.is_aggregate())
            throw EngineException("HAVING expects an aggregate on the left",
                                  EngineException::Code::UNSUPPORTED_STATEMENT);

        HavingClause clause;
        clause.aggregate = subject.aggregate();

        advance_or_throw("Expected a comparison operator in HAVING");

        const auto* op = std::get_if<SqlOperator>(&current()->detail);
        const auto ast_op = op ? to_ast_operator(*op) : std::nullopt;
        if (!ast_op)
            throw EngineException("Expected a comparison operator in HAVING",
                                  EngineException::Code::SYNTAX_ERROR);

        clause.op = *ast_op;

        advance_or_throw("Expected a literal in HAVING");
        match_or_throw(SqlTokenType::LITERAL, "Expected a literal in HAVING");
        clause.literal = *current();

        advance();

        return clause;
    }

    // Leaves the cursor past the clause, or on its last token at end of input, as the rest
    // of the parser does -- advance() is a no-op on the last token.
    std::vector<OrderByItem>
    SqlParser::parse_order_by()
    {
        match_or_throw(SqlKeyword::ORDER);
        advance_or_throw("Expected 'BY' after 'ORDER'");
        match_or_throw(SqlKeyword::BY, "Expected 'BY' after 'ORDER'");

        std::vector<OrderByItem> items;

        while (true)
        {
            advance_or_throw("Expected column identifier in ORDER BY");
            match_or_throw(SqlTokenType::IDENTIFIER, "Expected column identifier in ORDER BY");

            OrderByItem item;
            item.column = *current();

            bool has_more = advance();

            if (has_more && (match(SqlKeyword::ASC) || match(SqlKeyword::DESC)))
            {
                item.desc = match(SqlKeyword::DESC);
                has_more = advance();
            }

            items.push_back(std::move(item));

            if (!has_more || !match(SqlSymbol::COMMA))
                break;
        }

        return items;
    }

    uint64_t
    SqlParser::parse_unsigned_literal(const std::string& clause)
    {
        const auto err = "Expected non-negative integer literal after '" + clause + "'";

        match_or_throw(SqlTokenType::LITERAL, err);

        const auto* detail = std::get_if<SqlLiteral>(&current()->detail);
        if (detail == nullptr || *detail != SqlLiteral::INTEGER)
            throw EngineException(err, EngineException::Code::SYNTAX_ERROR);

        uint64_t value;
        try
        {
            value = std::stoull(current()->value);
        }
        catch (const std::exception&)
        {
            throw EngineException("Value out of range in '" + clause + "'",
                                  EngineException::Code::SYNTAX_ERROR);
        }

        advance();

        return value;
    }

    InsertStmt
    SqlParser::parse_insert()
    {
        InsertStmt stmt;

        advance_or_throw();
        match_or_throw(SqlKeyword::INTO, "Expected 'INTO' keyword");

        advance_or_throw();
        stmt.table = parse_table_identifier();

        if (match(SqlSymbol::LPAREN))
        {
            while (true)
            {
                advance_or_throw("Invalid statement syntax");
                if (!match(SqlTokenType::IDENTIFIER))
                {
                    throw EngineException("Expected column identifier in INSERT",
                                          EngineException::Code::SYNTAX_ERROR);
                }
                stmt.columns.push_back(*current());

                if (!advance() || !match(SqlSymbol::COMMA))
                {
                    current_--;
                    break;
                }
            }

            advance_or_throw();
            match_or_throw(SqlSymbol::RPAREN, "Expected right parenthesis");

            advance_or_throw();
        }

        match_or_throw(SqlKeyword::VALUES, "Expected 'VALUES' keyword");

        while (true)
        {
            advance_or_throw();
            match_or_throw(SqlSymbol::LPAREN, "Expected left parenthesis");

            ValuesExpr values{};
            while (true)
            {
                advance_or_throw();

                if (match(SqlKeyword::_NULL))
                {
                    current()->type = SqlTokenType::LITERAL;
                    current()->detail = SqlLiteral::_NULL;
                }

                if (match(SqlKeyword::TRUE) || match(SqlKeyword::FALSE))
                {
                    current()->type = SqlTokenType::LITERAL;
                    current()->detail = SqlLiteral::BOOL;
                }

                if (!match(SqlTokenType::LITERAL))
                    throw EngineException("Expected a literal in VALUES expression",
                                          EngineException::Code::SYNTAX_ERROR);

                values.values.push_back(*current());

                if (!advance() || !match(SqlSymbol::COMMA))
                {
                    current_--;
                    break;
                }
            }
            stmt.values.push_back(std::move(values));

            advance_or_throw();
            match_or_throw(SqlSymbol::RPAREN, "Expected right parenthesis");

            if (!advance())
                break;

            if (!match(SqlSymbol::COMMA))
            {
                current_--;
                break;
            }
        }

        return stmt;
    }

    UpdateStmt
    SqlParser::parse_update()
    {
        UpdateStmt stmt;

        advance_or_throw();
        stmt.table = parse_table_identifier();

        match_or_throw(SqlKeyword::SET, "Expected 'SET' keyword");

        while (true)
        {
            advance_or_throw();
            BinaryExpr expr = parse_binary_expr(0);

            if (expr.op != AstOperator::ASSIGN)
            {
                misc::Logger::warn(
                    "[parse_update] ERROR: Expected assignment expression (col = value)");
                throw EngineException("Expected assignment expression (col = value)",
                                      EngineException::Code::SYNTAX_ERROR);
            }

            stmt.assignments.emplace_back(std::move(expr));

            if (!match(SqlSymbol::COMMA))
                break;
        }

        if (match(SqlKeyword::WHERE))
        {
            advance();
            stmt.where = parse_binary_expr(0);
            assignment_to_equality(*stmt.where);
        }

        return stmt;
    }

    DeleteStmt
    SqlParser::parse_delete()
    {
        DeleteStmt stmt;

        advance_or_throw();
        match_or_throw(SqlKeyword::FROM, "Expected 'FROM' keyword after DELETE");

        advance_or_throw();
        stmt.table = parse_table_identifier();

        if (match(SqlKeyword::WHERE))
        {
            advance();
            stmt.where = parse_binary_expr(0);
            assignment_to_equality(*stmt.where);
        }

        return stmt;
    }

    CreateTableStmt
    SqlParser::parse_create_table()
    {
        CreateTableStmt stmt;

        match_or_throw(SqlKeyword::TABLE, "Expected 'TABLE' after 'CREATE'");

        advance_or_throw();
        stmt.table = parse_table_identifier();

        if (match(SqlSymbol::LPAREN))
        {
            advance_or_throw("Expected column expression");
            while (true)
            {
                if (match(SqlSymbol::SEMICOLON) || !current())
                    break;

                stmt.columns.push_back(parse_column_def());
            }
        }

        return stmt;
    }

    AlterTableOperation
    SqlParser::parse_alter_table_add()
    {
        if (match(SqlKeyword::COLUMN))
        {
            advance_or_throw("Missing column definition");

            return AddColumnOperation{.column = parse_column_def()};
        }

        throw EngineException("Expected COLUMN after ADD", EngineException::Code::SYNTAX_ERROR);
    }

    RenameTableOperation
    SqlParser::parse_alter_table_rename()
    {
        match_or_throw(SqlKeyword::TO);
        advance_or_throw("Specify a new name of the table");
        auto new_name = *current();
        advance();

        return RenameTableOperation{.new_name = new_name};
    }

    DropColumnOperation
    SqlParser::parse_alter_table_drop()
    {
        if (match(SqlKeyword::COLUMN))
        {
            advance_or_throw("Missing column name");
            match_or_throw(SqlTokenType::IDENTIFIER, "Expected column identifier");

            auto column_name = *current();
            advance();

            return DropColumnOperation{.column_name = column_name};
        }

        throw EngineException("Expected COLUMN after DROP", EngineException::Code::SYNTAX_ERROR);
    }

    AlterTableStmt
    SqlParser::parse_alter_table()
    {
        AlterTableStmt stmt;

        match_or_throw(SqlKeyword::TABLE, "Expected 'TABLE' after 'ALTER'");
        advance_or_throw();

        stmt.table = parse_table_identifier();

        while (true)
        {
            if (!current() || match(SqlSymbol::SEMICOLON))
                break;

            if (match(SqlKeyword::ADD))
            {
                advance_or_throw("You need to specify what to add in 'ALTER TABLE'");
                stmt.operations.push_back(parse_alter_table_add());
            }
            else if (match(SqlKeyword::RENAME))
            {
                advance_or_throw("You need to specify what to rename");
                stmt.operations.push_back(parse_alter_table_rename());
            }
            else if (match(SqlKeyword::DROP))
            {
                advance_or_throw("You need to specify what to drop in 'ALTER TABLE'");
                stmt.operations.push_back(parse_alter_table_drop());
            }
            else
                throw EngineException(
                    "Unsupported ALTER TABLE operation",
                    EngineException::Code::UNSUPPORTED_STATEMENT);
        }

        return stmt;
    }

    ColumnDefinition
    SqlParser::parse_column_def()
    {
        ColumnDefinition def;

        match_or_throw(SqlTokenType::IDENTIFIER, "Expected column identifier");
        def.name = *current();

        advance_or_throw("Expected data type after column name");

        def.type = *current();
        advance_or_throw("Expected constraint after data type");

        if (match(SqlSymbol::COMMA) ||
            match(SqlSymbol::RPAREN) ||
            match(SqlSymbol::SEMICOLON))
        {
            advance();
            return def;
        }

        while (true)
        {
            auto cur = current();

            if (!cur || match(SqlSymbol::COMMA) || match(SqlSymbol::RPAREN))
                break;

            if (!std::holds_alternative<SqlKeyword>(cur->detail))
                throw EngineException("Invalid syntax", EngineException::Code::SYNTAX_ERROR);

            def.constraints.push_back(parse_constraint());

            if (match(SqlSymbol::RPAREN))
                break;
        }

        advance();

        return def;
    }

    Constraint
    SqlParser::parse_constraint()
    {
        auto cur = current();

        if (!std::holds_alternative<SqlKeyword>(cur->detail))
            throw EngineException("Invalid syntax", EngineException::Code::SYNTAX_ERROR);

        auto kw = cur->get_detail<SqlKeyword>();

        if (kw == SqlKeyword::NOT)
        {
            advance_or_throw("Expected constraint after NOT");
            auto next = current();

            if (!std::holds_alternative<SqlKeyword>(next->detail))
                throw EngineException("Expected keyword after NOT",
                                      EngineException::Code::SYNTAX_ERROR);

            auto next_kw = next->get_detail<SqlKeyword>();

            if (next_kw == SqlKeyword::_NULL)
            {
                advance();
                return NotNullConstraint();
            }

            throw EngineException("Expected NULL after NOT", EngineException::Code::SYNTAX_ERROR);
        }
        if (kw == SqlKeyword::PRIMARY)
        {
            advance_or_throw("Expected KEY after PRIMARY");
            auto key = current();

            if (!std::holds_alternative<SqlKeyword>(key->detail))
                throw EngineException("Expected KEY keyword", EngineException::Code::SYNTAX_ERROR);

            if (key->get_detail<SqlKeyword>() != SqlKeyword::KEY)
                throw EngineException("Expected KEY after PRIMARY",
                                      EngineException::Code::SYNTAX_ERROR);

            advance();

            return PrimaryKeyConstraint();
        }
        if (kw == SqlKeyword::REFERENCES)
        {
            advance_or_throw("Expected table identifier after REFERENCES");
            match_or_throw(SqlTokenType::IDENTIFIER, "Expected table identifier after REFERENCES");

            auto table = parse_table_identifier();
            match_or_throw(SqlSymbol::LPAREN, "Expected ( after table identifier");
            advance_or_throw("Expected foreign key identifier after (");

            match_or_throw(SqlTokenType::IDENTIFIER, "Expected foreign key identifier");
            auto column = *current();
            advance_or_throw();

            match_or_throw(SqlSymbol::RPAREN, "Expected ) after column identifier");
            advance();

            auto action = OnDeleteFkAction::RESTRICT;

            if (match(SqlKeyword::ON))
            {
                advance_or_throw();
                match_or_throw(SqlKeyword::DELETE);
                advance_or_throw();

                if (match(SqlKeyword::SET))
                {
                    advance_or_throw();
                    match_or_throw(SqlKeyword::_NULL);
                    advance();
                    action = OnDeleteFkAction::SET_NULL;
                }
                else if (match(SqlKeyword::CASCADE))
                {
                    advance();
                    action = OnDeleteFkAction::CASCADE;
                }
                else if (match(SqlKeyword::RESTRICT))
                {
                    advance();
                    action = OnDeleteFkAction::RESTRICT;
                }
            }

            return ForeignKeyConstraint{.referenced_table = std::move(table),
                                        .referenced_column = std::move(column), .action = action};
        }
        if (kw == SqlKeyword::DEFAULT)
        {
            const auto err = "Expected default value expression";

            advance_or_throw(err);
            match_or_throw(SqlSymbol::LPAREN, err);
            advance_or_throw(err);

            if (match(SqlKeyword::TRUE) || match(SqlKeyword::FALSE))
            {
                current()->type = SqlTokenType::LITERAL;
                current()->detail = SqlLiteral::BOOL;
            }

            match_or_throw(SqlTokenType::LITERAL, err);
            const auto* default_value = current();
            advance_or_throw(err);
            match_or_throw(SqlSymbol::RPAREN, err);

            advance();

            return DefaultConstraint(*default_value);
        }
        if (kw == SqlKeyword::AUTOINCREMENT)
        {
            advance();
            return AutoIncrementConstraint();
        }
        if (kw == SqlKeyword::UNIQUE)
        {
            advance();
            return UniqueConstraint();
        }

        throw EngineException("Unknown constraint", EngineException::Code::SYNTAX_ERROR);
    }

    std::vector<AstNode>
    SqlParser::parse_tokens_list(SqlTokenType tokenType, AstNodeType nodeType)
    {
        std::vector<AstNode> tokens;

        while (true)
        {
            if (!advance())
                break;
            if (current_ >= tokens_.size())
                break;
            if (!match(tokenType))
                break;

            tokens.emplace_back(nodeType, *current());

            if (!advance())
                break;

            if (!match(SqlSymbol::COMMA))
            {
                current_--;
                break;
            }
        }

        return tokens;
    }

    CreateDatabaseStmt
    SqlParser::parse_create_db()
    {
        CreateDatabaseStmt stmt;

        match_or_throw(SqlKeyword::DATABASE);
        advance_or_throw("Expected database identifier");

        stmt.name = *current();

        return stmt;
    }

    TableIdentifier
    SqlParser::parse_table_identifier()
    {
        match_or_throw(SqlTokenType::IDENTIFIER);
        SqlToken first_token = *current();

        advance();

        if (match(SqlSymbol::PERIOD))
        {
            advance_or_throw("Expected table name after schema");
            match_or_throw(SqlTokenType::IDENTIFIER, "Expected table identifier after schema name");
            SqlToken second_token = *current();
            advance();
            return TableIdentifier(second_token, first_token);
        }

        return TableIdentifier(first_token, std::nullopt);
    }

    CreateSchemaStmt
    SqlParser::parse_create_schema()
    {
        CreateSchemaStmt stmt;

        match_or_throw(SqlKeyword::SCHEMA);
        advance_or_throw("Expected schema identifier");

        stmt.name = *current();
        return stmt;
    }

    CreateIndexStmt
    SqlParser::parse_create_index()
    {
        CreateIndexStmt stmt{};

        if (match(SqlKeyword::UNIQUE))
        {
            stmt.is_unique = true;
            advance_or_throw("Expected 'INDEX' after 'UNIQUE'");
        }

        match_or_throw(SqlKeyword::INDEX);
        advance_or_throw("Expected index identifier");

        match_or_throw(SqlTokenType::IDENTIFIER, "Expected index identifier");
        stmt.index_name = *current();
        advance_or_throw("Incomplete CREATE INDEX syntax");

        match_or_throw(SqlKeyword::ON);
        advance_or_throw("Expected table name after 'ON'");

        stmt.table = parse_table_identifier();

        match_or_throw(SqlSymbol::LPAREN, "Expected '(' after table identifier");
        advance_or_throw("Expected column name after '('");

        match_or_throw(SqlTokenType::IDENTIFIER, "Expected column name after '('");
        stmt.column_name = *current();
        advance_or_throw("Expected ')' after column identifier");

        match_or_throw(SqlSymbol::RPAREN, "Expected ')' after column identifier");

        return stmt;
    }

    DropIndexStmt
    SqlParser::parse_drop_index()
    {
        DropIndexStmt stmt;

        match_or_throw(SqlKeyword::INDEX);
        advance_or_throw("Expected index identifier");

        match_or_throw(SqlTokenType::IDENTIFIER, "Expected index identifier");
        stmt.index_name = *current();
        advance_or_throw("Expected 'ON' after index identifier");

        match_or_throw(SqlKeyword::ON, "Expected 'ON' after index identifier");
        advance_or_throw("Expected table identifier after 'ON'");
        stmt.table = parse_table_identifier();

        return stmt;
    }

    DropTableStmt
    SqlParser::parse_drop_table()
    {
        DropTableStmt stmt;

        match_or_throw(SqlKeyword::TABLE);
        advance_or_throw("Expected table identifier");
        stmt.table = parse_table_identifier();

        return stmt;
    }

    DropSchemaStmt
    SqlParser::parse_drop_schema()
    {
        DropSchemaStmt stmt;

        match_or_throw(SqlKeyword::SCHEMA);
        advance_or_throw("Expected schema identifier");

        stmt.name = *current();
        return stmt;
    }

    CreateSequenceStmt
    SqlParser::parse_create_sequence()
    {
        CreateSequenceStmt stmt;

        match_or_throw(SqlKeyword::SEQUENCE);
        advance_or_throw("Expected sequence identifier");
        stmt.name = parse_table_identifier();

        return stmt;
    }

    DropSequenceStmt
    SqlParser::parse_drop_sequence()
    {
        DropSequenceStmt stmt;

        match_or_throw(SqlKeyword::SEQUENCE);
        advance_or_throw("Expected sequence identifier");
        stmt.name = parse_table_identifier();

        return stmt;
    }

    static std::optional<AstOperator>
    to_ast_operator(SqlOperator type)
    {
        switch (type)
        {
        case SqlOperator::OR:
            return AstOperator::OR;
        case SqlOperator::AND:
            return AstOperator::AND;
        case SqlOperator::EQ:
            return AstOperator::EQ;
        case SqlOperator::NEQ:
            return AstOperator::NEQ;
        case SqlOperator::NOT:
            return AstOperator::NOT;
        case SqlOperator::GR:
            return AstOperator::GR;
        case SqlOperator::GRE:
            return AstOperator::GRE;
        case SqlOperator::LT:
            return AstOperator::LT;
        case SqlOperator::LTE:
            return AstOperator::LTE;
        case SqlOperator::IS:
            return AstOperator::IS;
        case SqlOperator::ASSIGN:
            return AstOperator::ASSIGN;
        default:
            return std::nullopt;
        }
    }

    std::unique_ptr<AstNode>
    SqlParser::parse_binary_tree(int min_priority)
    {
        auto left = parse_primary();

        while (true)
        {
            auto token = current();
            std::optional<AstOperator> op_opt;
            if (token->type == SqlTokenType::OPERATOR)
            {
                op_opt = to_ast_operator(std::get<SqlOperator>(token->detail));
            }
            else if (token->type == SqlTokenType::KEYWORD &&
                     std::get<SqlKeyword>(token->detail) == SqlKeyword::IS)
            {
                op_opt = AstOperator::IS;
            }
            else
            {
                break;
            }

            if (!op_opt)
                break;

            int priority = ast_operators_priorities().at(*op_opt);

            if (priority < min_priority)
                break;

            AstOperator op = *op_opt;
            advance();

            if (op == AstOperator::IS && match(SqlKeyword::NOT))
            {
                op = AstOperator::NEQ;
                advance();
            }

            auto right = parse_binary_tree(priority + 1);

            BinaryExpr expr;
            expr.op = op;
            expr.left = std::move(left);
            expr.right = std::move(right);

            left =
                std::make_unique<AstNode>(AstNodeType::BINARY_EXPR, AstNodeValue(std::move(expr)));

        }

        return left;
    }

    static void
    assignment_to_equality(BinaryExpr& expr)
    {
        if (expr.op == AstOperator::ASSIGN)
            expr.op = AstOperator::EQ;

        for (auto* side : {expr.left.get(), expr.right.get()})
        {
            if (side != nullptr && side->type == AstNodeType::BINARY_EXPR)
                assignment_to_equality(std::get<BinaryExpr>(side->value));
        }
    }

    BinaryExpr
    SqlParser::parse_binary_expr(int min_priority)
    {
        auto node = parse_binary_tree(min_priority);

        if (!node)
            throw EngineException("Expected binary expression, got null node",
                                  EngineException::Code::SYNTAX_ERROR);

        if (node->type != AstNodeType::BINARY_EXPR)
            throw EngineException("Expected binary expression",
                                  EngineException::Code::SYNTAX_ERROR);

        return std::get<BinaryExpr>(std::move(node->value));
    }

    std::unique_ptr<AstNode>
    SqlParser::parse_primary()
    {
        auto token = current();

        if (match(SqlSymbol::LPAREN))
        {
            advance();
            auto node = parse_binary_expr(0);
            if (!match(SqlSymbol::RPAREN))
                throw EngineException("Expected right parenthesis",
                                      EngineException::Code::SYNTAX_ERROR);

            return std::make_unique<AstNode>(AstNodeType::BINARY_EXPR, std::move(node));
        }

        if (match(SqlOperator::NOT))
        {
            advance();
            auto right = parse_primary();

            BinaryExpr expr;
            expr.op = AstOperator::NOT;
            expr.left = nullptr;
            expr.right = std::move(right);

            return std::make_unique<AstNode>(AstNodeType::BINARY_EXPR, std::move(expr));
        }

        if (match(SqlKeyword::_NULL))
        {
            advance();

            SqlToken copy = *token;
            copy.type = SqlTokenType::LITERAL;
            copy.detail = SqlLiteral::_NULL;

            return std::make_unique<AstNode>(AstNodeType::LITERAL, AstNodeValue(std::move(copy)));
        }

        if (match(SqlKeyword::TRUE) || match(SqlKeyword::FALSE))
        {
            advance();

            SqlToken copy = *token;
            copy.type = SqlTokenType::LITERAL;
            copy.detail = SqlLiteral::BOOL;

            return std::make_unique<AstNode>(AstNodeType::LITERAL, AstNodeValue(std::move(copy)));
        }

        if (match(SqlTokenType::LITERAL))
        {
            advance();
            SqlToken copy = *token;
            return std::make_unique<AstNode>(AstNodeType::LITERAL, AstNodeValue(std::move(copy)));
        }

        if (match(SqlTokenType::IDENTIFIER))
        {
            advance();
            SqlToken copy = *token;
            return std::make_unique<AstNode>(
                AstNodeType::IDENTIFIER,
                AstNodeValue(std::move(copy))
            );
        }

        char buffer[256];
        snprintf(buffer, 256, "Unexpected token in expression: %s", token->to_string().data());
        throw EngineException(buffer, EngineException::Code::UNEXPECTED_TOKEN);
    }
} // namespace sql