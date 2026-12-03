#pragma once

// std
#include <cstddef>
#include <utility>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<HasRowReader T>
    struct try_read_optional_fn {
        template<HasResultTraits R>
        ers::Result<ers::maybe<T>> operator()(const R& result) const {
            auto rows = static_cast<size_t>(ext::result_traits<R>::row_count(result));

            if (rows == 0 && !columns_are_known(result))
                return ers::maybe<T> {};


            auto state = ERS_TRY(try_prepare_row<T>(result));

            if (rows == 0)
                return ers::maybe<T> {};

            if (rows > 1) {
                return ers::make_error(EReadError::TooManyRows, "wanted at most one row, got {}",
                    rows);
            }

            auto item = ERS_TRY(try_read_row<T>(result, 0, state));

            return ers::maybe<T>(std::move(item));
        }
    };

    template<HasRowReader T>
    struct read_optional_fn {
        template<HasResultTraits R>
        ers::maybe<T> operator()(const R& result) const {
            return try_read_optional_fn<T> {}(result).or_throw();
        }
    };

    template<HasRowReader T>
    inline constexpr try_read_optional_fn<T> try_read_optional {};

    template<HasRowReader T>
    inline constexpr read_optional_fn<T> read_optional {};
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_read_optional;
    using impl::read_optional;
}
