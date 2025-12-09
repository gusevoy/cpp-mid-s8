#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>

using namespace std::string_literals;
namespace fs = std::filesystem;

class RefactorToolTest : public ::testing::Test {
protected:
    void SetUp() override {
        data_dir = fs::path("./tests/tests_data");
        test_dir = fs::temp_directory_path() / "refactor-tool-test";
        fs::create_directories(test_dir);
    }

    void TearDown() override { fs::remove_all(test_dir); }

    bool runTool(const std::string& test_filename, const std::string& ref_filename) {
        std::string test_file_path = (test_dir / test_filename).string();

        try {
            fs::copy_file((data_dir / test_filename).string(), test_file_path, fs::copy_options::overwrite_existing);
        } catch (const fs::filesystem_error& e) {
            std::cerr << "Failed to copy file: " << e.what() << std::endl;
            return false;
        }

        std::string command = "./build/refactor_tool " + test_file_path;
        int result = std::system(command.c_str());

        return result == 0;
    }

    bool compareFiles(const std::string& test_filename, const std::string& ref_filename) {
        try {
            std::ifstream file1(test_dir / test_filename, std::ios::binary);
            std::ifstream file2(data_dir / ref_filename, std::ios::binary);

            return std::equal(std::istreambuf_iterator<char>(file1.rdbuf()), std::istreambuf_iterator<char>(),
                              std::istreambuf_iterator<char>(file2.rdbuf()));
        } catch (...) {
            std::cerr << "Failed to compare files." << std::endl;
            return false;
        }
    }

    fs::path test_dir;
    fs::path data_dir;
};

TEST_F(RefactorToolTest, NvDtorChanged) {
    std::string test_file = "test1.cpp";
    std::string ref_file = "test1_ref.cpp";
    ASSERT_TRUE(runTool(test_file, ref_file));
    EXPECT_TRUE(compareFiles(test_file, ref_file));
}

TEST_F(RefactorToolTest, NvDtorUnchanged) {
    std::string test_file = "test1_ref.cpp";
    std::string ref_file = "test1_ref.cpp";
    ASSERT_TRUE(runTool(test_file, ref_file));
    EXPECT_TRUE(compareFiles(test_file, ref_file));
}

TEST_F(RefactorToolTest, NoOverrideChanged) {
    std::string test_file = "test1.cpp";
    std::string ref_file = "test1_ref.cpp";
    ASSERT_TRUE(runTool(test_file, ref_file));
    EXPECT_TRUE(compareFiles(test_file, ref_file));
}

TEST_F(RefactorToolTest, NoOverrideUnchanged) {
    std::string test_file = "test2_ref.cpp";
    std::string ref_file = "test2_ref.cpp";
    ASSERT_TRUE(runTool(test_file, ref_file));
    EXPECT_TRUE(compareFiles(test_file, ref_file));
}

TEST_F(RefactorToolTest, NoRefConstVarInRangeLoopChanged) {
    std::string test_file = "test3.cpp";
    std::string ref_file = "test3_ref.cpp";
    ASSERT_TRUE(runTool(test_file, ref_file));
    EXPECT_TRUE(compareFiles(test_file, ref_file));
}

TEST_F(RefactorToolTest, NoRefConstVarInRangeLoopUnchanged) {
    std::string test_file = "test3_ref.cpp";
    std::string ref_file = "test3_ref.cpp";
    ASSERT_TRUE(runTool(test_file, ref_file));
    EXPECT_TRUE(compareFiles(test_file, ref_file));
}