#pragma once

// std
#include <cstddef>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<HasRowReader T>
    struct try_read_one_fn {
        template<HasResultTraits R>
        ers::Result<T> operator()(const R& result) const {
            auto rows = static_cast<size_t>(ext::result_traits<R>::row_count(result));

            if (rows == 0 && !columns_are_known(result))
                return ers::make_error(EReadError::NoRows, "wanted one row, got none");


            auto state = ERS_TRY(try_prepare_row<T>(result));

            if (rows == 0)
                return ers::make_error(EReadError::NoRows, "wanted one row, got none");

            if (rows > 1) {
                return ers::make_error(EReadError::TooManyRows, "wanted one row, got {}",
                    rows);
            }

            return try_read_row<T>(result, 0, state);
        }
    };

    template<HasRowReader T>
    struct read_one_fn {
        template<HasResultTraits R>
        T operator()(const R& result) const {
            return try_read_one_fn<T> {}(result).or_throw();
        }
    };

    template<HasRowReader T>
    inline constexpr try_read_one_fn<T> try_read_one {};

    template<HasRowReader T>
    inline constexpr read_one_fn<T> read_one {};
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_read_one;
    using impl::read_one;
}
