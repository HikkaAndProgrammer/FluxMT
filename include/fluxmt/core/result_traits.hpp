#pragma once

// std
#include <concepts>
#include <cstddef>
#include <string_view>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>


// Extension points ------------------------------------------------------------

namespace flux::ext {
    template<typename R>
    struct result_traits {};
}


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename R>
    concept HasResultTraits = requires(const R& result, size_t row, size_t column) {
        { ext::result_traits<R>::row_count(result) } -> std::convertible_to<size_t>;
        { ext::result_traits<R>::column_count(result) } -> std::convertible_to<size_t>;
        { ext::result_traits<R>::column_name(result, column) } -> std::convertible_to<std::string_view>;
        { ext::result_traits<R>::cell(result, row, column) } -> std::same_as<ers::Result<Value>>;
    };
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<HasResultTraits R>
    ers::Result<Value> try_cell(const R& result, size_t row, size_t column) {
        using traits = ext::result_traits<R>;

        if (auto rows = static_cast<size_t>(traits::row_count(result)); row >= rows) {
            return ers::make_error(EReadError::NoRows, "row {} is out of {} rows",
                row, rows);
        }

        if (auto columns = static_cast<size_t>(traits::column_count(result)); column >= columns) {
            return ers::make_error(EReadError::ColumnMissing, "column {} is out of {} columns",
                column, columns);
        }

        return traits::cell(result, row, column);
    }

    template<HasDecoder T, HasResultTraits R>
    ers::Result<T> try_read_cell(const R& result, size_t row, size_t column) {
        auto cell = ERS_TRY(try_cell(result, row, column));

        return try_decode<T>(cell).context("column '{}'",
            std::string_view(ext::result_traits<R>::column_name(result, column)));
    }

    template<HasDecoder T, HasResultTraits R>
    T read_cell(const R& result, size_t row, size_t column) {
        return try_read_cell<T>(result, row, column).or_throw();
    }
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_cell;
    using impl::try_read_cell;
    using impl::read_cell;
}
