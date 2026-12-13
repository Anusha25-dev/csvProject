#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "engine/table.hpp"

namespace engine {

enum class CmpOp { Eq, Ne, Lt, Le, Gt, Ge };
enum class AggFn { Count, Sum, Avg, Min, Max };

// A literal to compare against: int64_t, double, or std::string
using Value = std::variant<int64_t, double, std::string>;

struct Aggregate {
    AggFn fn;
    std::string column;  // ignored for Count
    std::string alias;   // output column name (auto-generated if empty)
};

// New table made of the given rows (in the given order).
Table take(const Table& t, const std::vector<size_t>& row_indices);

Table filter(const Table& t, const std::string& col, CmpOp op, const Value& v);
Table select(const Table& t, const std::vector<std::string>& cols);
Table group_by(const Table& t, const std::vector<std::string>& keys,
               const std::vector<Aggregate>& aggs);
Table sort_by(const Table& t, const std::string& col, bool ascending = true);
Table limit(const Table& t, size_t n);

// Pretty ASCII table for the terminal.
std::string format_table(const Table& t, size_t max_rows = 20);

}  // namespace engine