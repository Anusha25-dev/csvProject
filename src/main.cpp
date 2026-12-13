#include <chrono>
#include <iostream>

#include "engine/csv_reader.hpp"

static const char* type_name(engine::DType t) {
    switch (t) {
        case engine::DType::Int64: return "Int64";
        case engine::DType::Double: return "Double";
        default: return "String";
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: colengine <file.csv>\n";
        return 1;
    }
    try {
        auto t0 = std::chrono::steady_clock::now();
        engine::Table t = engine::read_csv(argv[1]);
        double secs =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        std::cout << "Loaded " << t.num_rows() << " rows x " << t.num_cols() << " cols in "
                  << secs << " s\n";
        for (const auto& c : t.columns()) std::cout << "  " << c.name << " : " << type_name(c.type) << "\n";
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}