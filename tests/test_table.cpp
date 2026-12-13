#include <gtest/gtest.h>
#include "engine/table.hpp"
using namespace engine;

TEST(Table, AddsColumnsAndCountsRows) {
    Table t;
    t.add_column({"id", DType::Int64, std::vector<int64_t>{1, 2, 3}});
    EXPECT_EQ(t.num_rows(), 3u);
    EXPECT_EQ(t.num_cols(), 1u);
}

TEST(Table, RejectsMismatchedLengths) {
    Table t;
    t.add_column({"a", DType::Int64, std::vector<int64_t>{1, 2}});
    EXPECT_THROW(
        t.add_column({"b", DType::Double, std::vector<double>{1.0}}),
        std::invalid_argument);
}