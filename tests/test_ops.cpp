#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "engine/ops.hpp"
using namespace engine;

static const double NaN = std::numeric_limits<double>::quiet_NaN();

static Table make() {
    Table t;
    t.add_column({"city", DType::String, std::vector<std::string>{"A", "B", "A", "C", "B", "A"}});
    t.add_column({"qty", DType::Int64, std::vector<int64_t>{1, 2, 3, 4, 5, 6}});
    t.add_column({"price", DType::Double, std::vector<double>{10, 20, NaN, 40, 50, 60}});
    return t;
}

template <typename T>
static const std::vector<T>& vec(const Table& t, const std::string& name) {
    return std::get<std::vector<T>>(t.column(name).data);
}

// ---- filter ----
TEST(Filter, IntColumnIntValue) {
    Table r = filter(make(), "qty", CmpOp::Ge, int64_t{4});
    EXPECT_EQ(vec<int64_t>(r, "qty"), (std::vector<int64_t>{4, 5, 6}));
}

TEST(Filter, IntColumnDoubleValue) {
    EXPECT_EQ(filter(make(), "qty", CmpOp::Gt, 2.5).num_rows(), 4u);
}

TEST(Filter, StringEquals) {
    EXPECT_EQ(filter(make(), "city", CmpOp::Eq, std::string("A")).num_rows(), 3u);
}

TEST(Filter, SkipsNaN) {
    EXPECT_EQ(filter(make(), "price", CmpOp::Gt, 0.0).num_rows(), 5u);
}

TEST(Filter, TypeMismatchThrows) {
    EXPECT_THROW(filter(make(), "city", CmpOp::Gt, 5.0), std::invalid_argument);
    EXPECT_THROW(filter(make(), "qty", CmpOp::Eq, std::string("x")), std::invalid_argument);
}

// ---- select ----
TEST(Select, KeepsRequestedColumns) {
    Table r = select(make(), {"qty", "city"});
    EXPECT_EQ(r.num_cols(), 2u);
    EXPECT_EQ(r.num_rows(), 6u);
}

TEST(Select, UnknownColumnThrows) {
    EXPECT_THROW(select(make(), {"nope"}), std::out_of_range);
}

// ---- group_by ----
TEST(GroupBy, CountSumAvgByCity) {
    Table out = group_by(make(), {"city"},
                         {{AggFn::Count, "", "n"},
                          {AggFn::Sum, "qty", "total_qty"},
                          {AggFn::Avg, "price", "avg_price"}});
    ASSERT_EQ(out.num_rows(), 3u);
    EXPECT_EQ(vec<std::string>(out, "city"), (std::vector<std::string>{"A", "B", "C"}));
    EXPECT_EQ(vec<int64_t>(out, "n"), (std::vector<int64_t>{3, 2, 1}));
    EXPECT_EQ(vec<double>(out, "total_qty"), (std::vector<double>{10, 7, 4}));
    const auto& avg = vec<double>(out, "avg_price");
    EXPECT_DOUBLE_EQ(avg[0], 35.0);  // A: (10 + 60) / 2, the NaN is ignored
    EXPECT_DOUBLE_EQ(avg[1], 35.0);  // B: (20 + 50) / 2
    EXPECT_DOUBLE_EQ(avg[2], 40.0);  // C
}

TEST(GroupBy, MinMax) {
    Table out = group_by(make(), {"city"},
                         {{AggFn::Min, "qty", "lo"}, {AggFn::Max, "qty", "hi"}});
    EXPECT_EQ(vec<double>(out, "lo"), (std::vector<double>{1, 2, 4}));
    EXPECT_EQ(vec<double>(out, "hi"), (std::vector<double>{6, 5, 4}));
}

TEST(GroupBy, MultipleKeys) {
    Table out = group_by(make(), {"city", "qty"}, {{AggFn::Count, "", "n"}});
    EXPECT_EQ(out.num_rows(), 6u);
}

TEST(GroupBy, TextAggregateThrows) {
    EXPECT_THROW(group_by(make(), {"city"}, {{AggFn::Sum, "city", "x"}}), std::invalid_argument);
}

// ---- sort_by ----
TEST(Sort, DescendingInt) {
    Table s = sort_by(make(), "qty", false);
    EXPECT_EQ(vec<int64_t>(s, "qty"), (std::vector<int64_t>{6, 5, 4, 3, 2, 1}));
}

TEST(Sort, NaNGoesLastBothDirections) {
    Table asc = sort_by(make(), "price", true);
    EXPECT_DOUBLE_EQ(vec<double>(asc, "price")[0], 10.0);
    EXPECT_TRUE(std::isnan(vec<double>(asc, "price")[5]));
    Table desc = sort_by(make(), "price", false);
    EXPECT_DOUBLE_EQ(vec<double>(desc, "price")[0], 60.0);
    EXPECT_TRUE(std::isnan(vec<double>(desc, "price")[5]));
}

TEST(Sort, StringsAreStable) {
    Table s = sort_by(make(), "city", true);
    EXPECT_EQ(vec<std::string>(s, "city"),
              (std::vector<std::string>{"A", "A", "A", "B", "B", "C"}));
    // equal keys keep their original relative order
    EXPECT_EQ(vec<int64_t>(s, "qty"), (std::vector<int64_t>{1, 3, 6, 2, 5, 4}));
}

// ---- limit ----
TEST(Limit, CapsRows) {
    EXPECT_EQ(limit(make(), 2).num_rows(), 2u);
    EXPECT_EQ(limit(make(), 100).num_rows(), 6u);
}

// ---- chaining ----
TEST(Chain, FilterGroupSortLimit) {
    Table r = limit(sort_by(group_by(filter(make(), "qty", CmpOp::Ge, int64_t{2}), {"city"},
                                     {{AggFn::Sum, "qty", "total"}}),
                            "total", false),
                    1);
    EXPECT_EQ(vec<std::string>(r, "city")[0], "A");  // A: 3+6 = 9 beats B: 2+5 = 7 and C: 4
    EXPECT_DOUBLE_EQ(vec<double>(r, "total")[0], 9.0);
}