//
// Created by poproshaikin on 02.12.25.
//

#ifndef DELTABASE_DICTIONARY_HPP
#define DELTABASE_DICTIONARY_HPP
#include "../../cli/include/cli_command.hpp"

#include <string>
#include <unordered_map>
#include "../../types/include/sql_token.hpp"
#include "../../types/include/data_type.hpp"

namespace sql
{
    using namespace types;

    inline const std::unordered_map<std::string, SqlKeyword>&
    keywords_map()
    {
        static const std::unordered_map<std::string, SqlKeyword> dictionary = {
            {"add", SqlKeyword::ADD},
            {"alter", SqlKeyword::ALTER},
            {"autoincrement", SqlKeyword::AUTOINCREMENT},
            {"bool", SqlKeyword::BOOL},
            {"true", SqlKeyword::TRUE},
            {"false", SqlKeyword::FALSE},
            {"column", SqlKeyword::COLUMN},
            {"create", SqlKeyword::CREATE},
            {"database", SqlKeyword::DATABASE},
            {"default", SqlKeyword::DEFAULT},
            {"delete", SqlKeyword::DELETE},
            {"drop", SqlKeyword::DROP},
            {"from", SqlKeyword::FROM},
            {"index", SqlKeyword::INDEX},
            {"insert", SqlKeyword::INSERT},
            {"integer", SqlKeyword::INTEGER},
            {"into", SqlKeyword::INTO},
            {"is", SqlKeyword::IS},
            {"key", SqlKeyword::KEY},
            {"not", SqlKeyword::NOT},
            {"null", SqlKeyword::_NULL},
            {"on", SqlKeyword::ON},
            {"primary", SqlKeyword::PRIMARY},
            {"real", SqlKeyword::REAL},
            {"schema", SqlKeyword::SCHEMA},
            {"sequence", SqlKeyword::SEQUENCE},
            {"select", SqlKeyword::SELECT},
            {"set", SqlKeyword::SET},
            {"text", SqlKeyword::TEXT},
            {"table", SqlKeyword::TABLE},
            {"unique", SqlKeyword::UNIQUE},
            {"update", SqlKeyword::UPDATE},
            {"values", SqlKeyword::VALUES},
            {"where", SqlKeyword::WHERE},
            {"begin", SqlKeyword::BEGIN},
            {"commit", SqlKeyword::COMMIT},
            {"rollback", SqlKeyword::ROLLBACK},
            {"foreign", SqlKeyword::FOREIGN},
            {"references", SqlKeyword::REFERENCES},
            {"cascade", SqlKeyword::CASCADE},
            {"restrict", SqlKeyword::RESTRICT},
            {"rename", SqlKeyword::RENAME},
            {"to", SqlKeyword::TO},
            {"order", SqlKeyword::ORDER},
            {"by", SqlKeyword::BY},
            {"asc", SqlKeyword::ASC},
            {"desc", SqlKeyword::DESC},
            {"limit", SqlKeyword::LIMIT},
            {"offset", SqlKeyword::OFFSET},
            {"group", SqlKeyword::GROUP},
            {"having", SqlKeyword::HAVING},
        };

        return dictionary;
    }

    inline const std::unordered_map<std::string, SqlKeyword>&
    data_types_map()
    {
        static const std::unordered_map<std::string, SqlKeyword> types_map = {
            {"text", SqlKeyword::TEXT},
            {"integer", SqlKeyword::INTEGER},
            {"real", SqlKeyword::REAL},
            {"bool", SqlKeyword::BOOL},
            {"null", SqlKeyword::_NULL}};

        return types_map;
    }

    inline const std::unordered_map<SqlKeyword, DataType>&
    kw_to_data_type_map()
    {
        static const std::unordered_map<SqlKeyword, DataType> types_map = {
            {SqlKeyword::INTEGER, DataType::INTEGER},
            {SqlKeyword::TEXT, DataType::TEXT},
            {SqlKeyword::REAL, DataType::REAL},
            {SqlKeyword::BOOL, DataType::BOOL},
            {SqlKeyword::_NULL, DataType::_NULL},
        };

        return types_map;
    }

    inline bool
    is_data_type_kw(const SqlKeyword& kw)
    {
        const auto& types_map = data_types_map();
        for (const auto& [key, value] : types_map)
        {
            if (value == kw)
            {
                return true;
            }
        }
        return false;
    }

    inline DataType
    to_data_type(SqlKeyword kw)
    {
        const auto& types_map = kw_to_data_type_map();

        auto it = types_map.find(kw);
        if (it == types_map.end())
            return DataType::UNDEFINED;

        return it->second;
    }

    inline const std::unordered_map<std::string, SqlKeyword>&
    constraints_map()
    {
        static const std::unordered_map<std::string, SqlKeyword> constraints_map = {
            {"not", SqlKeyword::NOT},
            {"null", SqlKeyword::_NULL},
            {"primary", SqlKeyword::PRIMARY},
            {"foreign", SqlKeyword::FOREIGN},
            {"key", SqlKeyword::KEY},
            {"autoincrement", SqlKeyword::AUTOINCREMENT},
            {"unique", SqlKeyword::UNIQUE},
        };

        return constraints_map;
    }

    inline bool
    is_constraint_kw(const SqlKeyword& kw)
    {
        const auto& constraints = constraints_map();
        for (const auto& [key, value] : constraints)
        {
            if (value == kw)
            {
                return true;
            }
        }
        return false;
    }

    inline const std::unordered_map<std::string, SqlSymbol>&
    symbols_map()
    {
        static const std::unordered_map<std::string, SqlSymbol> DICTIONARY = {
            {"(", SqlSymbol::LPAREN},
            {")", SqlSymbol::RPAREN},
            {",", SqlSymbol::COMMA},
            {".", SqlSymbol::PERIOD},
            {";", SqlSymbol::SEMICOLON}};
        return DICTIONARY;
    }

    inline const std::unordered_map<std::string, SqlOperator>&
    operators_map()
    {
        static const std::unordered_map<std::string, SqlOperator> DICTIONARY = {
            {"==", SqlOperator::EQ},
            {"!=", SqlOperator::NEQ},

            {">", SqlOperator::GR},
            {">=", SqlOperator::GRE},
            {"<", SqlOperator::LT},
            {"<=", SqlOperator::LTE},
            {"is", SqlOperator::IS},

            {"and", SqlOperator::AND},
            {"or", SqlOperator::OR},
            {"not", SqlOperator::NOT},

            {"+", SqlOperator::PLUS},
            {"-", SqlOperator::MINUS},
            {"*", SqlOperator::MUL},
            {"/", SqlOperator::DIV},

            {"=", SqlOperator::ASSIGN},
        };
        return DICTIONARY;
    }
}

#endif //DELTABASE_DICTIONARY_HPP