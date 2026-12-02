#pragma once

// std
#include <cstddef>
#include <string_view>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/drivers/sqlite/connection.hpp>


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::result_traits<flux::impl::sqlite::result_t> {
    using result_type = impl::sqlite::result_t;


    static size_t row_count(const result_type& result) noexcept {
        return result.rows.size();
    }

    static size_t column_count(const result_type& result) noexcept {
        return result.columns.size();
    }

    static std::string_view column_name(const result_type& result, size_t column) noexcept {
        return result.columns[column];
    }

    static ers::Result<Value> cell(const result_type& result, size_t row, size_t column) {
        return result.rows[row][column];
    }
};
