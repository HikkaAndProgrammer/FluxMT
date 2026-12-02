#pragma once

// std
#include <concepts>
#include <cstddef>
#include <vector>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>


// Specializations -------------------------------------------------------------

template<typename T>
    requires (flux::impl::HasDecoder<T> && !std::same_as<T, std::vector<flux::Value>>)
struct flux::ext::row_reader<T> {
    struct state {};


    template<impl::HasResultTraits R>
    static ers::Result<state> prepare(const R& result) {
        if (auto columns = static_cast<size_t>(result_traits<R>::column_count(result)); columns != 1) {
            return ers::make_error(EReadError::ShapeMismatch, "a scalar row needs 1 column, result has {}",
                columns);
        }

        return state {};
    }

    template<impl::HasResultTraits R>
    static ers::Result<T> read(const R& result, size_t row, const state&) {
        return impl::try_read_cell<T>(result, row, 0);
    }
};
