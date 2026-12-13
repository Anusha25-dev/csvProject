#include <iostream>
#include "engine/table.hpp"

int main() {
    engine::Table t;
    t.add_column({"id", engine::DType::Int64, std::vector<int64_t>{1, 2, 3}});
    std::cout << "rows=" << t.num_rows() << " cols=" << t.num_cols() << "\n";
}