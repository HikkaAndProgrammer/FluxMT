#pragma once

// std
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value.hpp>


namespace test {
    struct fake_result {
        std::vector<std::string> columns;
        std::vector<std::vector<flux::Value>> rows;
    };
}


template<>
struct flux::ext::result_traits<test::fake_result> {
    static size_t row_count(const test::fake_result& result) noexcept {
        return result.rows.size();
    }

    static size_t column_count(const test::fake_result& result) noexcept {
        return result.columns.size();
    }

    static std::string_view column_name(const test::fake_result& result, size_t column) noexcept {
        return result.columns[column];
    }

    static ers::Result<Value> cell(const test::fake_result& result, size_t row, size_t column) {
        return result.rows[row][column];
    }
};
