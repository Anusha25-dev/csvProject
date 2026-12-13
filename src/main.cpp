#include <chrono>
#include <functional>
#include <iostream>
#include <string>

#include "engine/csv_reader.hpp"
#include "engine/ops.hpp"

using namespace engine;

static const char* type_name(DType t) {
    switch (t) {
        case DType::Int64: return "Int64";
        case DType::Double: return "Double";
        default: return "String";
    }
}

static void run(const std::string& title, const std::function<Table()>& query) {
    auto t0 = std::chrono::steady_clock::now();
    Table result = query();
    double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::cout << "\n== " << title << " ==\n" << format_table(result, 15) << "[" << ms << " ms]\n";
}

static void demo_taxi(const Table& t) {
    run("Trips and average fare by payment type", [&] {
        Table g = group_by(t, {"payment_type"},
                           {{AggFn::Count, "", "trips"},
                            {AggFn::Avg, "fare_amount", "avg_fare"},
                            {AggFn::Sum, "tip_amount", "total_tips"}});
        return sort_by(g, "trips", false);
    });

    run("Top 10 pickup zones by trips", [&] {
        Table g = group_by(t, {"PULocationID"},
                           {{AggFn::Count, "", "trips"}, {AggFn::Avg, "trip_distance", "avg_miles"}});
        return limit(sort_by(g, "trips", false), 10);
    });

    run("Long, expensive trips (> 10 miles and fare > 50)", [&] {
        // Select only the needed columns first: far less data to copy afterwards.
        Table slim = select(t, {"PULocationID", "DOLocationID", "trip_distance", "fare_amount",
                                "tip_amount"});
        Table a = filter(slim, "trip_distance", CmpOp::Gt, 10.0);
        Table b = filter(a, "fare_amount", CmpOp::Gt, 50.0);
        return limit(sort_by(b, "fare_amount", false), 10);
    });
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: colengine <file.csv> [--demo]\n";
        return 1;
    }
    try {
        auto t0 = std::chrono::steady_clock::now();
        Table t = read_csv(argv[1]);
        double secs =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        std::cout << "Loaded " << t.num_rows() << " rows x " << t.num_cols() << " cols in " << secs
                  << " s\n";
        for (const auto& c : t.columns()) std::cout << "  " << c.name << " : " << type_name(c.type) << "\n";

        std::cout << "\nFirst 5 rows:\n" << format_table(limit(t, 5), 5);

        if (argc >= 3 && std::string(argv[2]) == "--demo") demo_taxi(t);
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}