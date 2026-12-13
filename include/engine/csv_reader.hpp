#pragma once
#include <string>
#include "engine/table.hpp"

namespace engine {

struct CsvOptions {
    char delimiter = ',';
    size_t infer_rows = 10000;  // rows sampled for type inference
};

Table read_csv(const std::string& path, const CsvOptions& opts = {});

}  // namespace engine