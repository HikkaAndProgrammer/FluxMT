#pragma once

// std
#include <cstddef>
#include <ranges>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T, typename R, bool Try>
    struct row_at_fn {
        const R* result;
        row_state_t<T> state;


        auto operator()(size_t row) const {
            auto item = try_read_row<T>(*result, row, state);

            if constexpr (Try)
                return item;
            else
                return std::move(item).or_throw();
        }
    };

    template<typename T, typename R, bool Try>
    using row_view_t = std::ranges::transform_view<
        std::ranges::iota_view<size_t, size_t>,
        row_at_fn<T, R, Try>
    >;
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<HasRowReader T>
    struct try_read_view_fn {
        template<HasResultTraits R>
        ers::Result<row_view_t<T, R, true>> operator()(const R& result) const {
            auto state = ERS_TRY(try_prepare_row<T>(result));
            auto rows = static_cast<size_t>(ext::result_traits<R>::row_count(result));

            return row_view_t<T, R, true>(std::views::iota(size_t { 0 }, rows),
                row_at_fn<T, R, true> { &result, std::move(state) });
        }

        template<typename R>
            requires (!std::is_lvalue_reference_v<R>)
        void operator()(R&&) const = delete;
    };

    template<HasRowReader T>
    struct read_view_fn {
        template<HasResultTraits R>
        row_view_t<T, R, false> operator()(const R& result) const {
            auto state = try_prepare_row<T>(result).or_throw();
            auto rows = static_cast<size_t>(ext::result_traits<R>::row_count(result));

            return row_view_t<T, R, false>(std::views::iota(size_t { 0 }, rows),
                row_at_fn<T, R, false> { &result, std::move(state) });
        }

        template<typename R>
            requires (!std::is_lvalue_reference_v<R>)
        void operator()(R&&) const = delete;
    };

    template<HasRowReader T>
    inline constexpr try_read_view_fn<T> try_read_view {};

    template<HasRowReader T>
    inline constexpr read_view_fn<T> read_view {};
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_read_view;
    using impl::read_view;
}
