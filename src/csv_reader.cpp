#include "engine/csv_reader.hpp"

#include <charconv>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace engine {
namespace {

// Splits one CSV line into fields. Handles quotes and "" escapes.
void split_line(const std::string& line, char delim, std::vector<std::string>& out) {
    out.clear();
    std::string field;
    bool in_quotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (in_quotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    field.push_back('"');
                    ++i;
                } else {
                    in_quotes = false;
                }
            } else {
                field.push_back(c);
            }
        } else if (c == '"') {
            in_quotes = true;
        } else if (c == delim) {
            out.push_back(std::move(field));
            field.clear();
        } else if (c != '\r') {
            field.push_back(c);
        }
    }
    out.push_back(std::move(field));
}

bool parse_int(const std::string& s, int64_t& v) {
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    return ec == std::errc() && p == s.data() + s.size();
}

bool parse_double(const std::string& s, double& v) {
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    return ec == std::errc() && p == s.data() + s.size();
}

std::string bad_cell(size_t row, const std::string& col, const std::string& value) {
    return "row " + std::to_string(row) + ", column '" + col + "': unexpected value '" + value +
           "' (type was inferred from the first rows)";
}

}  // namespace

Table read_csv(const std::string& path, const CsvOptions& opts) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open file: " + path);

    std::string line;
    std::vector<std::string> fields;

    // ---- header ----
    if (!std::getline(in, line)) throw std::runtime_error("empty file: " + path);
    split_line(line, opts.delimiter, fields);
    const std::vector<std::string> names = fields;
    const size_t ncol = names.size();

    // ---- sample rows for type inference ----
    std::vector<std::vector<std::string>> sample;
    while (sample.size() < opts.infer_rows && std::getline(in, line)) {
        if (line.empty() || line == "\r") continue;
        split_line(line, opts.delimiter, fields);
        sample.push_back(fields);
    }

    std::vector<DType> types(ncol, DType::Int64);
    std::vector<bool> has_empty(ncol, false);
    for (size_t r = 0; r < sample.size(); ++r) {
        if (sample[r].size() != ncol)
            throw std::runtime_error("row " + std::to_string(r + 1) + ": expected " +
                                     std::to_string(ncol) + " fields, got " +
                                     std::to_string(sample[r].size()));
        for (size_t c = 0; c < ncol; ++c) {
            const std::string& s = sample[r][c];
            if (s.empty()) {
                has_empty[c] = true;
                continue;
            }
            int64_t iv;
            double dv;
            if (types[c] == DType::Int64 && !parse_int(s, iv))
                types[c] = parse_double(s, dv) ? DType::Double : DType::String;
            else if (types[c] == DType::Double && !parse_double(s, dv))
                types[c] = DType::String;
        }
    }
    for (size_t c = 0; c < ncol; ++c)
        if (types[c] == DType::Int64 && has_empty[c]) types[c] = DType::Double;

    // ---- typed storage ----
    std::vector<ColumnData> cols;
    for (DType t : types) {
        if (t == DType::Int64) cols.emplace_back(std::vector<int64_t>{});
        else if (t == DType::Double) cols.emplace_back(std::vector<double>{});
        else cols.emplace_back(std::vector<std::string>{});
    }

    size_t row_no = 0;
    auto append_row = [&](const std::vector<std::string>& f) {
        ++row_no;
        if (f.size() != ncol)
            throw std::runtime_error("row " + std::to_string(row_no) + ": expected " +
                                     std::to_string(ncol) + " fields, got " +
                                     std::to_string(f.size()));
        for (size_t c = 0; c < ncol; ++c) {
            const std::string& s = f[c];
            switch (types[c]) {
                case DType::Int64: {
                    int64_t v;
                    if (!parse_int(s, v)) throw std::runtime_error(bad_cell(row_no, names[c], s));
                    std::get<std::vector<int64_t>>(cols[c]).push_back(v);
                    break;
                }
                case DType::Double: {
                    double v = std::numeric_limits<double>::quiet_NaN();
                    if (!s.empty() && !parse_double(s, v))
                        throw std::runtime_error(bad_cell(row_no, names[c], s));
                    std::get<std::vector<double>>(cols[c]).push_back(v);
                    break;
                }
                case DType::String:
                    std::get<std::vector<std::string>>(cols[c]).push_back(s);
                    break;
            }
        }
    };

    for (const auto& row : sample) append_row(row);
    while (std::getline(in, line)) {
        if (line.empty() || line == "\r") continue;
        split_line(line, opts.delimiter, fields);
        append_row(fields);
    }

    Table table;
    for (size_t c = 0; c < ncol; ++c)
        table.add_column(Column{names[c], types[c], std::move(cols[c])});
    return table;
}

}  // namespace engine