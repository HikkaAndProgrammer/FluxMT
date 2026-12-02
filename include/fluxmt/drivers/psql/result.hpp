#pragma once

// std
#include <cstddef>
#include <string_view>

// pqxx
#include <pqxx/result>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl::psql {
    FLUXMT_EXPORT ers::Result<Value> fetch_cell(const pqxx::result& result, size_t row, size_t column);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::result_traits<pqxx::result> {
    static size_t row_count(const pqxx::result& result) noexcept {
        return static_cast<size_t>(result.size());
    }

    static size_t column_count(const pqxx::result& result) noexcept {
        return static_cast<size_t>(result.columns());
    }

    static std::string_view column_name(const pqxx::result& result, size_t column) {
        return result.column_name(static_cast<pqxx::row_size_type>(column));
    }

    static ers::Result<Value> cell(const pqxx::result& result, size_t row, size_t column) {
        return impl::psql::fetch_cell(result, row, column);
    }
};
