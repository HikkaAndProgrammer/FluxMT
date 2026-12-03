#pragma once

// std
#include <concepts>
#include <cstddef>
#include <ranges>
#include <utility>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    concept IsRowContainer = std::ranges::range<T>
        && std::default_initializable<T>
        && HasRowReader<std::ranges::range_value_t<T>>;
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<IsRowContainer T>
    struct try_read_all_fn {
        using element = std::ranges::range_value_t<T>;


        template<HasResultTraits R>
        ers::Result<T> operator()(const R& result) const {
            auto rows = static_cast<size_t>(ext::result_traits<R>::row_count(result));

            if (rows == 0 && !columns_are_known(result))
                return T {};


            auto state = ERS_TRY(try_prepare_row<element>(result));
            T out;

            if constexpr (requires { out.reserve(rows); })
                out.reserve(rows);

            for (size_t row = 0; row < rows; ++row) {
                auto item = ERS_TRY(try_read_row<element>(result, row, state));

                if constexpr (requires { out.push_back(std::move(item)); })
                    out.push_back(std::move(item));
                else
                    out.insert(std::move(item));
            }

            return out;
        }
    };

    template<IsRowContainer T>
    struct read_all_fn {
        template<HasResultTraits R>
        T operator()(const R& result) const {
            return try_read_all_fn<T> {}(result).or_throw();
        }
    };

    template<IsRowContainer Container>
    inline constexpr try_read_all_fn<Container> try_read_all {};

    template<IsRowContainer Container>
    inline constexpr read_all_fn<Container> read_all {};
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_read_all;
    using impl::read_all;
}
