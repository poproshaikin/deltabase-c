//
// Aggregates, GROUP BY and HAVING, end to end.
//

#include "harness.hpp"

namespace
{
    // dave has no amount and no tip, which is what separates COUNT(*) from COUNT(x) and
    // makes SUM over an empty group observable.
    tst::TestDb
    make_db()
    {
        tst::TestDb db("aggregates");
        db.exec("create table common.orders(customer text, amount integer, tip real);");

        struct Row { const char* customer; const char* amount; const char* tip; };
        const Row rows[] = {
            {"alice", "10", "1.5"}, {"bob", "5", "0.5"}, {"alice", "7", "2.5"},
            {"carol", "3", "0.0"},  {"bob", "2", "1.0"}, {"alice", "1", "0.5"},
        };

        for (const auto& row : rows)
            db.exec(std::string("insert into common.orders (customer, amount, tip) values ('") +
                    row.customer + "', " + row.amount + ", " + row.tip + ");");

        db.exec("insert into common.orders (customer) values ('dave');");
        return db;
    }
}

TEST(aggregates, scalar)
{
    auto db = make_db();

    tst::check_eq(db.rows("select count(*) from common.orders"), "7 | ", "counts every row");
    tst::check_eq(db.rows("select count(amount) from common.orders"), "6 | ",
                  "skips the NULL amount");
    tst::check_eq(db.rows("select sum(amount) from common.orders"), "28 | ", "sum");
    tst::check_eq(db.rows("select min(amount) from common.orders"), "1 | ", "min");
    tst::check_eq(db.rows("select max(amount) from common.orders"), "10 | ", "max");
    tst::check_eq(db.rows("select min(amount), max(amount) from common.orders"), "1 10 | ",
                  "several aggregates in one row");
    tst::check_eq(db.rows("select count(*) from common.orders where amount >= 5"), "3 | ",
                  "the filter runs below the aggregate");
}

// Every aggregate but COUNT(*) ignores NULL; SUM over nothing is NULL rather than zero.
TEST(aggregates, null_and_empty_input)
{
    tst::TestDb db("aggregates_empty");
    db.exec("create table common.t(id integer, v integer);");

    tst::check_eq(db.rows("select count(*) from common.t"), "0 | ",
                  "count over an empty table is zero");
    tst::check_eq(db.rows("select sum(v) from common.t"), "NULL | ",
                  "sum over an empty table is NULL");
    tst::check_eq(db.rows("select min(v), max(v), avg(v) from common.t"), "NULL NULL NULL | ",
                  "and so are min, max and avg");

    db.exec("insert into common.t (id) values (1);");
    db.exec("insert into common.t (id) values (2);");

    tst::check_eq(db.rows("select count(*), count(v), sum(v) from common.t"), "2 0 NULL | ",
                  "rows exist but every v is NULL");
}

TEST(aggregates, avg_is_always_real)
{
    auto db = make_db();

    // 28 / 6, so an integer column still yields a fractional result
    tst::check_eq(db.count("select avg(amount) from common.orders"), 1, "one row");
    tst::check(db.rows("select avg(amount) from common.orders").find("4.66") != std::string::npos,
               "avg of integers is not truncated: " + db.rows("select avg(amount) from common.orders"));
}

TEST(aggregates, group_by)
{
    auto db = make_db();

    tst::check_eq(db.rows("select customer, count(*) from common.orders group by customer"),
                  "alice 3 | bob 2 | carol 1 | dave 1 | ", "one row per customer");
    tst::check_eq(db.rows("select customer, count(amount), sum(amount) from common.orders "
                          "group by customer"),
                  "alice 3 18 | bob 2 7 | carol 1 3 | dave 0 NULL | ",
                  "dave's group has no amount at all");
    tst::check_eq(db.rows("select customer, min(amount), max(amount) from common.orders "
                          "group by customer"),
                  "alice 1 10 | bob 2 5 | carol 3 3 | dave NULL NULL | ",
                  "min and max per group");
}

// GROUP BY without aggregates is a deduplication.
TEST(aggregates, group_by_without_aggregates)
{
    auto db = make_db();

    tst::check_eq(db.rows("select customer from common.orders group by customer"),
                  "alice | bob | carol | dave | ", "distinct customers");
}

TEST(aggregates, group_by_several_keys)
{
    tst::TestDb db("aggregates_keys");
    db.exec("create table common.t(city text, name text, n integer);");

    const char* rows[][3] = {
        {"praha", "a", "1"}, {"brno", "b", "2"}, {"praha", "a", "3"},
        {"praha", "b", "4"}, {"brno", "b", "5"},
    };
    for (const auto& row : rows)
        db.exec(std::string("insert into common.t (city, name, n) values ('") + row[0] +
                "', '" + row[1] + "', " + row[2] + ");");

    tst::check_eq(db.rows("select city, name, count(*), sum(n) from common.t group by city, name"),
                  "brno b 2 7 | praha a 2 4 | praha b 1 4 | ", "grouped by the pair");
}

TEST(aggregates, having)
{
    auto db = make_db();

    tst::check_eq(db.rows("select customer, count(*) from common.orders group by customer "
                          "having count(*) > 1"),
                  "alice 3 | bob 2 | ", "keeps groups of more than one row");
    tst::check_eq(db.rows("select customer, sum(amount) from common.orders group by customer "
                          "having sum(amount) > 7"),
                  "alice 18 | ", "bob's 7 is not greater than 7");
    tst::check_eq(db.rows("select customer, count(*) from common.orders group by customer "
                          "having count(*) > 99"),
                  "", "every group filtered out");

    // the aggregate in HAVING need not appear in the select list
    tst::check_eq(db.rows("select customer from common.orders group by customer "
                          "having sum(amount) > 7"),
                  "alice | ", "filtered by an aggregate that is not selected");
}

// A NULL aggregate makes the comparison UNKNOWN, so the group drops out.
TEST(aggregates, having_against_a_null_aggregate)
{
    auto db = make_db();

    tst::check_eq(db.rows("select customer from common.orders group by customer "
                          "having sum(amount) > 0"),
                  "alice | bob | carol | ", "dave's NULL sum fails the comparison");
}

TEST(aggregates, combined_with_limit_and_offset)
{
    auto db = make_db();

    tst::check_eq(db.rows("select customer, count(*) from common.orders group by customer limit 2"),
                  "alice 3 | bob 2 | ", "limit over groups");
    tst::check_eq(db.rows("select customer, count(*) from common.orders group by customer "
                          "limit 2 offset 1"),
                  "bob 2 | carol 1 | ", "offset over groups");
}

TEST(aggregates, output_schema)
{
    auto db = make_db();

    auto result = db.engine().execute_query(
        "select customer, count(*), sum(amount), avg(amount) from common.orders group by customer");

    const auto schema = result->output_schema();
    tst::check_eq(schema.size(), 4, "one column per select item");

    if (schema.size() == 4)
    {
        tst::check_eq(schema[0].name, "customer", "the key keeps its name");
        tst::check_eq(schema[1].name, "count", "aggregates get synthetic names");
        tst::check_eq(schema[2].name, "sum", "sum");
        tst::check_eq(schema[3].name, "avg", "avg");

        tst::check(schema[0].type == types::DataType::TEXT, "key type comes from the table");
        tst::check(schema[1].type == types::DataType::INTEGER, "count is INTEGER");
        tst::check(schema[2].type == types::DataType::INTEGER, "sum keeps the argument type");
        tst::check(schema[3].type == types::DataType::REAL, "avg is REAL");
    }
}

TEST(aggregates, rejected_queries)
{
    auto db = make_db();

    auto rejects = [&](const std::string& query, const std::string& fragment)
    {
        const auto message = db.error(query);
        tst::check(message.find(fragment) != std::string::npos,
                   query + " -> " + (message.empty() ? "accepted" : message));
    };

    rejects("select customer, count(*) from common.orders", "GROUP BY");
    rejects("select customer, amount, count(*) from common.orders group by customer", "GROUP BY");
    rejects("select sum(customer) from common.orders", "REAL or INTEGER");
    rejects("select sum(nosuch) from common.orders", "doesn't exist");
    rejects("select count(*) from common.orders group by nosuch", "doesn't exist");
    rejects("select count(*) from common.orders order by customer", "not supported yet");
    rejects("select customer from common.orders having count(*) > 1", "HAVING requires");
    rejects("select count(*) from common.orders having count(*) > 'x'", "incompatible type");
}

// Grouping reads the table through a sort, so it spans pages the pool cannot all hold.
TEST(aggregates, over_more_pages_than_the_pool_holds)
{
    tst::TestDb db("aggregates_pages", 0, 2);
    db.exec("create table common.t(bucket integer, n integer);");

    for (int i = 0; i < 600; ++i)
        db.exec("insert into common.t (bucket, n) values (" + std::to_string(i % 3) + ", 1);");

    tst::check_eq(db.rows("select bucket, count(*), sum(n) from common.t group by bucket"),
                  "0 200 200 | 1 200 200 | 2 200 200 | ", "every row reaches its group");
    tst::check_eq(db.rows("select count(*) from common.t"), "600 | ", "and the scalar count agrees");
}
