#pragma once

// std
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>


namespace test {
    class TempDir {
    public:
        // Member functions

        TempDir() {
            static std::atomic<size_t> counter = 0;

            _root = std::filesystem::temp_directory_path() / std::format("fluxmt_test_{}_{}",
                std::chrono::steady_clock::now().time_since_epoch().count(), counter++);

            std::filesystem::create_directories(_root);
        }

        ~TempDir() {
            std::error_code ec;
            std::filesystem::remove_all(_root, ec);
        }

        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;


        // Accessors

        const std::filesystem::path& root() const noexcept { return _root; }


        // Executors

        void write(std::string_view relative, std::string_view text) const {
            const auto file = _root / relative;
            std::filesystem::create_directories(file.parent_path());

            std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
        }

        // Every regular file under 'relative', in the order of their names.
        std::string read_all(std::string_view relative = {}) const {
            std::vector<std::filesystem::path> files;

            std::error_code ec;
            for (std::filesystem::recursive_directory_iterator it(_root / relative, ec), end; !ec && it != end; it.increment(ec)) {
                if (it->is_regular_file())
                    files.push_back(it->path());
            }

            std::ranges::sort(files);

            std::string out;

            for (const auto& file : files) {
                std::ifstream in(file, std::ios::binary);
                out.append(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }

            return out;
        }


    private:
        std::filesystem::path _root;
    };
}
