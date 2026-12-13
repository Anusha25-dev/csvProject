#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace engine {

enum class DType { Int64, Double, String };

using ColumnData = std::variant<std::vector<int64_t>,
                                std::vector<double>,
                                std::vector<std::string>>;

struct Column {
    std::string name;
    DType type;
    ColumnData data;
    size_t size() const;
};

class Table {
public:
    void add_column(Column col);
    size_t num_rows() const;
    size_t num_cols() const { return columns_.size(); }
    const Column& column(const std::string& name) const;
    const std::vector<Column>& columns() const { return columns_; }

private:
    std::vector<Column> columns_;
};

}  // namespace engine