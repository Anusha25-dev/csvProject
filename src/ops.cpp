#include "engine/ops.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>

namespace engine {
namespace {

template <typename T>
bool cmp(const T& a, const T& b, CmpOp op) {
    switch (op) {
        case CmpOp::Eq: return a == b;
        case CmpOp::Ne: return a != b;
        case CmpOp::Lt: return a < b;
        case CmpOp::Le: return a <= b;
        case CmpOp::Gt: return a > b;
        case CmpOp::Ge: return a >= b;
    }
    return false;
}

// Collects indices of rows where (column value OP rhs) is true. NaN rows never match.
template <typename T, typename R>
void scan(const std::vector<T>& d, const R& rhs, CmpOp op, std::vector<size_t>& idx) {
    for (size_t i = 0; i < d.size(); ++i) {
        if constexpr (std::is_floating_point_v<T>) {
            if (std::isnan(d[i])) continue;
        }
        if constexpr (std::is_same_v<T, R>) {
            if (cmp<R>(d[i], rhs, op)) idx.push_back(i);
        } else {
            if (cmp<R>(static_cast<R>(d[i]), rhs, op)) idx.push_back(i);
        }
    }
}

// precision < 0 means "exact" (used for group keys); otherwise fixed decimals (display).
std::string cell_to_string(const Column& c, size_t i, int precision) {
    switch (c.type) {
        case DType::Int64:
            return std::to_string(std::get<std::vector<int64_t>>(c.data)[i]);
        case DType::Double: {
            double x = std::get<std::vector<double>>(c.data)[i];
            if (std::isnan(x)) return "NaN";
            char buf[64];
            if (precision < 0) std::snprintf(buf, sizeof buf, "%.17g", x);
            else std::snprintf(buf, sizeof buf, "%.*f", precision, x);
            return buf;
        }
        default:
            return std::get<std::vector<std::string>>(c.data)[i];
    }
}

double numeric_at(const Column& c, size_t i) {
    if (c.type == DType::Int64)
        return static_cast<double>(std::get<std::vector<int64_t>>(c.data)[i]);
    return std::get<std::vector<double>>(c.data)[i];
}

std::string agg_name(const Aggregate& a) {
    static const char* names[] = {"count", "sum", "avg", "min", "max"};
    std::string base = names[static_cast<int>(a.fn)];
    if (!a.alias.empty()) return a.alias;
    return a.fn == AggFn::Count ? base : base + "(" + a.column + ")";
}

}  // namespace

// ---------------------------------------------------------------- take
Table take(const Table& t, const std::vector<size_t>& idx) {
    Table out;
    for (const auto& c : t.columns()) {
        ColumnData nd = std::visit(
            [&](const auto& v) -> ColumnData {
                std::decay_t<decltype(v)> r;
                r.reserve(idx.size());
                for (size_t i : idx) r.push_back(v[i]);
                return r;
            },
            c.data);
        out.add_column(Column{c.name, c.type, std::move(nd)});
    }
    return out;
}

// -------------------------------------------------------------- filter
Table filter(const Table& t, const std::string& col, CmpOp op, const Value& v) {
    const Column& c = t.column(col);
    std::vector<size_t> idx;

    if (c.type == DType::String) {
        const auto* s = std::get_if<std::string>(&v);
        if (!s) throw std::invalid_argument("column '" + col + "' is text; compare it with a string");
        scan(std::get<std::vector<std::string>>(c.data), *s, op, idx);
    } else {
        if (std::holds_alternative<std::string>(v))
            throw std::invalid_argument("column '" + col + "' is numeric; compare it with a number");
        if (c.type == DType::Int64) {
            const auto& d = std::get<std::vector<int64_t>>(c.data);
            if (const auto* iv = std::get_if<int64_t>(&v)) scan(d, *iv, op, idx);
            else scan(d, std::get<double>(v), op, idx);
        } else {
            const auto& d = std::get<std::vector<double>>(c.data);
            double rhs = std::holds_alternative<int64_t>(v)
                             ? static_cast<double>(std::get<int64_t>(v))
                             : std::get<double>(v);
            scan(d, rhs, op, idx);
        }
    }
    return take(t, idx);
}

// -------------------------------------------------------------- select
Table select(const Table& t, const std::vector<std::string>& cols) {
    Table out;
    for (const auto& name : cols) out.add_column(t.column(name));  // throws if unknown
    return out;
}

// ------------------------------------------------------------ group_by
Table group_by(const Table& t, const std::vector<std::string>& keys,
               const std::vector<Aggregate>& aggs) {
    if (keys.empty()) throw std::invalid_argument("group_by needs at least one key column");

    std::vector<const Column*> kcols;
    for (const auto& k : keys) kcols.push_back(&t.column(k));

    std::vector<const Column*> acols(aggs.size(), nullptr);
    for (size_t a = 0; a < aggs.size(); ++a) {
        if (aggs[a].fn == AggFn::Count) continue;
        acols[a] = &t.column(aggs[a].column);
        if (acols[a]->type == DType::String)
            throw std::invalid_argument("cannot aggregate text column '" + aggs[a].column + "'");
    }

    struct Acc {
        int64_t n = 0;
        double sum = 0;
        double mn = std::numeric_limits<double>::infinity();
        double mx = -std::numeric_limits<double>::infinity();
    };

    std::unordered_map<std::string, size_t> ids;  // key string -> group number
    std::vector<size_t> first_row;                // first row of each group (for key output)
    std::vector<std::vector<Acc>> accs(aggs.size());
    std::string key;

    const size_t n = t.num_rows();
    for (size_t r = 0; r < n; ++r) {
        key.clear();
        for (const Column* kc : kcols) {
            key += cell_to_string(*kc, r, -1);
            key.push_back('\x1f');
        }
        auto [it, inserted] = ids.try_emplace(key, first_row.size());
        if (inserted) {
            first_row.push_back(r);
            for (auto& v : accs) v.emplace_back();
        }
        const size_t g = it->second;

        for (size_t a = 0; a < aggs.size(); ++a) {
            Acc& acc = accs[a][g];
            if (aggs[a].fn == AggFn::Count) {
                ++acc.n;
                continue;
            }
            double x = numeric_at(*acols[a], r);
            if (std::isnan(x)) continue;  // missing values are ignored
            ++acc.n;
            acc.sum += x;
            acc.mn = std::min(acc.mn, x);
            acc.mx = std::max(acc.mx, x);
        }
    }

    const size_t G = first_row.size();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    Table out = take(select(t, keys), first_row);

    for (size_t a = 0; a < aggs.size(); ++a) {
        const std::string name = agg_name(aggs[a]);
        if (aggs[a].fn == AggFn::Count) {
            std::vector<int64_t> v(G);
            for (size_t g = 0; g < G; ++g) v[g] = accs[a][g].n;
            out.add_column(Column{name, DType::Int64, std::move(v)});
        } else {
            std::vector<double> v(G);
            for (size_t g = 0; g < G; ++g) {
                const Acc& x = accs[a][g];
                switch (aggs[a].fn) {
                    case AggFn::Sum: v[g] = x.sum; break;
                    case AggFn::Avg: v[g] = x.n ? x.sum / static_cast<double>(x.n) : nan; break;
                    case AggFn::Min: v[g] = x.n ? x.mn : nan; break;
                    case AggFn::Max: v[g] = x.n ? x.mx : nan; break;
                    default: break;
                }
            }
            out.add_column(Column{name, DType::Double, std::move(v)});
        }
    }
    return out;
}

// -------------------------------------------------------------- sort_by
Table sort_by(const Table& t, const std::string& col, bool ascending) {
    const Column& c = t.column(col);
    std::vector<size_t> idx(t.num_rows());
    std::iota(idx.begin(), idx.end(), size_t{0});

    std::visit(
        [&](const auto& d) {
            using T = typename std::decay_t<decltype(d)>::value_type;
            std::stable_sort(idx.begin(), idx.end(), [&](size_t a, size_t b) {
                if constexpr (std::is_floating_point_v<T>) {
                    bool na = std::isnan(d[a]), nb = std::isnan(d[b]);
                    if (na || nb) return !na && nb;  // NaN always goes last
                }
                return ascending ? d[a] < d[b] : d[a] > d[b];
            });
        },
        c.data);
    return take(t, idx);
}

// --------------------------------------------------------------- limit
Table limit(const Table& t, size_t n) {
    n = std::min(n, t.num_rows());
    std::vector<size_t> idx(n);
    std::iota(idx.begin(), idx.end(), size_t{0});
    return take(t, idx);
}

// -------------------------------------------------------- format_table
std::string format_table(const Table& t, size_t max_rows) {
    const auto& cols = t.columns();
    if (cols.empty()) return "(empty table)\n";

    const size_t total = t.num_rows();
    const size_t shown = std::min(total, max_rows);

    std::vector<std::string> header;
    std::vector<size_t> width;
    for (const auto& c : cols) {
        header.push_back(c.name);
        width.push_back(c.name.size());
    }
    std::vector<std::vector<std::string>> cells(shown, std::vector<std::string>(cols.size()));
    for (size_t r = 0; r < shown; ++r)
        for (size_t c = 0; c < cols.size(); ++c) {
            cells[r][c] = cell_to_string(cols[c], r, 2);
            width[c] = std::max(width[c], cells[r][c].size());
        }

    std::ostringstream os;
    auto rule = [&] {
        os << '+';
        for (size_t w : width) os << std::string(w + 2, '-') << '+';
        os << '\n';
    };
    auto print_row = [&](const std::vector<std::string>& row) {
        os << '|';
        for (size_t c = 0; c < row.size(); ++c) {
            bool left = cols[c].type == DType::String;
            os << ' ' << (left ? std::left : std::right) << std::setw(static_cast<int>(width[c]))
               << row[c] << " |";
        }
        os << '\n';
    };

    rule();
    print_row(header);
    rule();
    for (const auto& row : cells) print_row(row);
    rule();
    os << "(" << total << " rows" << (shown < total ? ", showing first " + std::to_string(shown) : "")
       << ")\n";
    return os.str();
}

}  // namespace engine