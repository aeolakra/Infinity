// Run from the repository root with a C++23 compiler.
// clang++ -std=c++23 -pthread -Isrc test_receive.cpp src/net/infinity_proto.cpp -o test_receive
// On Windows also link Ws2_32.
#include "net/infinity_proto.hpp"

#include <array>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>
#include <thread>

namespace fs = std::filesystem;
using infinity::net::AtomicPartFile;

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

static std::string read_file(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    CHECK(input.good());
    return {std::istreambuf_iterator<char>(input), {}};
}

int main() try {
    const auto dir = fs::temp_directory_path() / ("infinity-test-" + std::to_string(std::random_device{}()));
    CHECK(fs::create_directory(dir));
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{dir};

    // Open all streams before any can publish, then let them finish concurrently.
    const auto dest = dir / "photo.raw";
    std::array<AtomicPartFile, 8> files;
    std::array<std::string, 8> contents;
    std::array<bool, 8> saved{};
    for (size_t i = 0; i < files.size(); ++i) {
        contents[i] = std::string(i * 65537, static_cast<char>(i));
        CHECK(files[i].open(dest));
        CHECK(files[i].write(contents[i].data(), contents[i].size()));
    }
    CHECK(!fs::exists(dest));
    // A file created by the user while receiving must also survive.
    std::ofstream(dest, std::ios::binary) << "original";
    std::vector<std::thread> workers;
    for (size_t i = 0; i < files.size(); ++i)
        workers.emplace_back([&, i] { saved[i] = files[i].commit(); });
    for (auto& worker : workers) worker.join();

    CHECK(read_file(dest) == "original");
    std::set<fs::path> paths{dest};
    for (size_t i = 0; i < files.size(); ++i) {
        CHECK(saved[i]);
        CHECK(paths.insert(files[i].final_path()).second);
        CHECK(read_file(files[i].final_path()) == contents[i]);
    }
    CHECK(paths.contains(dir / "photo (8).raw"));

    AtomicPartFile cancelled, survivor;
    CHECK(cancelled.open(dir / "notes"));
    CHECK(survivor.open(dir / "notes"));
    CHECK(cancelled.write("wrong", 5) && survivor.write("right", 5));
    cancelled.abort();
    CHECK(!cancelled.commit() && survivor.commit());
    CHECK(read_file(dir / "notes") == "right");
    CHECK(!cancelled.open(dest / "unwritable"));
    CHECK(read_file(dest) == "original");
    for (const auto& entry : fs::directory_iterator(dir))
        CHECK(entry.path().extension() != ".part");
    std::cout << "Receive file checks passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Receive file check failed: " << e.what() << '\n';
    return 1;
}
