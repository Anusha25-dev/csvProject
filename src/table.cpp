#include "engine/table.hpp"
#include <stdexcept>

namespace engine {

size_t Column::size() const {
    return std::visit([](const auto& v) { return v.size(); }, data);
}

void Table::add_column(Column col) {
    if (!columns_.empty() && col.size() != num_rows())
        throw std::invalid_argument("column length mismatch: " + col.name);
    columns_.push_back(std::move(col));
}

size_t Table::num_rows() const {
    return columns_.empty() ? 0 : columns_.front().size();
}

const Column& Table::column(const std::string& name) const {
    for (const auto& c : columns_)
        if (c.name == name) return c;
    throw std::out_of_range("no such column: " + name);
}

}  // namespace engine