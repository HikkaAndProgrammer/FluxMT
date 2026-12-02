#pragma once

// std
#include <cstddef>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value.hpp>


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::row_reader<std::vector<flux::Value>> {
    struct state {
        size_t columns = 0;
    };


    template<impl::HasResultTraits R>
    static ers::Result<state> prepare(const R& result) {
        return state { static_cast<size_t>(result_traits<R>::column_count(result)) };
    }

    template<impl::HasResultTraits R>
    static ers::Result<std::vector<Value>> read(const R& result, size_t row, const state& index) {
        std::vector<Value> out;
        out.reserve(index.columns);

        for (size_t column = 0; column < index.columns; ++column) {
            auto cell = impl::try_cell(result, row, column);

            if (!cell)
                return std::move(cell).extract_error();

            out.push_back(std::move(*cell));
        }

        return out;
    }
};
