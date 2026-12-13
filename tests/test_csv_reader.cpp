#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>

#include "engine/csv_reader.hpp"
using namespace engine;

static std::string write_tmp(const std::string& name, const std::string& content) {
    auto p = std::filesystem::temp_directory_path() / name;
    std::ofstream(p) << content;
    return p.string();
}

TEST(CsvReader, InfersTypes) {
    Table t = read_csv(write_tmp("infer.csv", "id,price,name\n1,2.5,a\n2,3.5,b\n"));
    EXPECT_EQ(t.num_rows(), 2u);
    EXPECT_EQ(t.column("id").type, DType::Int64);
    EXPECT_EQ(t.column("price").type, DType::Double);
    EXPECT_EQ(t.column("name").type, DType::String);
    EXPECT_EQ(std::get<std::vector<int64_t>>(t.column("id").data)[1], 2);
}

TEST(CsvReader, EmptyIntCellBecomesDoubleNaN) {
    Table t = read_csv(write_tmp("empty.csv", "a,b\n1,x\n,y\n"));
    EXPECT_EQ(t.column("a").type, DType::Double);
    const auto& a = std::get<std::vector<double>>(t.column("a").data);
    EXPECT_DOUBLE_EQ(a[0], 1.0);
    EXPECT_TRUE(std::isnan(a[1]));
}

TEST(CsvReader, HandlesQuotedFields) {
    Table t = read_csv(write_tmp("quoted.csv", "name,note\n\"Smith, J\",\"say \"\"hi\"\"\"\n"));
    EXPECT_EQ(std::get<std::vector<std::string>>(t.column("name").data)[0], "Smith, J");
    EXPECT_EQ(std::get<std::vector<std::string>>(t.column("note").data)[0], "say \"hi\"");
}

TEST(CsvReader, ThrowsOnRaggedRow) {
    EXPECT_THROW(read_csv(write_tmp("ragged.csv", "a,b\n1,2\n3\n")), std::runtime_error);
}

TEST(CsvReader, ThrowsOnMissingFile) {
    EXPECT_THROW(read_csv("/no/such/file.csv"), std::runtime_error);
}