#pragma once

// std
#include <cstddef>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/result_traits.hpp>


// Extension points ------------------------------------------------------------

namespace flux::ext {
    template<typename T>
    struct row_reader {};
}


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    concept HasRowReader = requires { typename ext::row_reader<T>::state; };

    template<typename T>
    using row_state_t = typename ext::row_reader<T>::state;
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<HasRowReader T, HasResultTraits R>
    ers::Result<row_state_t<T>> try_prepare_row(const R& result) {
        return ext::row_reader<T>::prepare(result);
    }

    template<HasRowReader T, HasResultTraits R>
    ers::Result<T> try_read_row(const R& result, size_t row, const row_state_t<T>& state) {
        if (auto rows = static_cast<size_t>(ext::result_traits<R>::row_count(result)); row >= rows) {
            return ers::make_error(EReadError::NoRows, "row {} is out of {} rows",
                row, rows);
        }

        return ext::row_reader<T>::read(result, row, state).context("row {}", row);
    }
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_prepare_row;
    using impl::try_read_row;
}
