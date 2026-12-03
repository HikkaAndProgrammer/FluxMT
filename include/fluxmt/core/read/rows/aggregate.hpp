#pragma once

// std
#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <limits>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// ers
#include <erslib/core/meta.hpp>
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/reflect/members.hpp>
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value_traits.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    inline constexpr size_t no_column = std::numeric_limits<size_t>::max();

    template<typename T>
    struct column_map_t {
        std::array<size_t, column_count<T>> at {};
    };
}


// Specializations -------------------------------------------------------------

template<typename T>
    requires (std::is_aggregate_v<T> && !std::ranges::range<T> && !flux::impl::HasDecoder<T>)
struct flux::ext::row_reader<T> {
    using state = impl::column_map_t<T>;


    template<impl::HasResultTraits R>
    static ers::Result<state> prepare(const R& result) {
        using traits = result_traits<R>;

        const size_t columns = traits::column_count(result);

        std::vector<std::string_view> have;
        have.reserve(columns);

        for (size_t i = 0; i < columns; ++i)
            have.push_back(traits::column_name(result, i));


        for (size_t i = 0; i < columns; ++i) {
            if (std::ranges::find(have.begin() + static_cast<std::ptrdiff_t>(i) + 1, have.end(), have[i]) != have.end()) {
                return ers::make_error(EReadError::ShapeMismatch, "column '{}' appears twice",
                    have[i]);
            }
        }


        state out;
        std::vector<bool> mapped(columns, false);
        std::vector<std::string_view> missing;
        size_t slot = 0;

        template for (constexpr auto m : impl::column_list<T>) {
            const auto found = std::ranges::find(have, impl::column_name<m>);

            if (found != have.end()) {
                out.at[slot] = static_cast<size_t>(found - have.begin());
                mapped[out.at[slot]] = true;
            } else if constexpr (impl::allows_missing<m>) {
                out.at[slot] = impl::no_column;
            } else {
                missing.push_back(impl::column_name<m>);
            }

            ++slot;
        }

        if (!missing.empty()) {
            return ers::make_error(EReadError::ColumnMissing, "{} needs columns {}, result has {}",
                ers::meta::type_label_v<T>, missing, have);
        }

        if constexpr (!impl::allows_extra<T>) {
            for (size_t i = 0; i < columns; ++i) {
                if (!mapped[i]) {
                    return ers::make_error(EReadError::ShapeMismatch, "column '{}' has no member in {}",
                        have[i], ers::meta::type_label_v<T>);
                }
            }
        }

        return out;
    }

    template<impl::HasResultTraits R>
    static ers::Result<T> read(const R& result, size_t row, const state& index) {
        T out {};
        size_t slot = 0;

        template for (constexpr auto m : impl::column_list<T>) {
            if (index.at[slot] != impl::no_column) {
                auto value = impl::try_read_cell<ers::meta::member_type_t<m>>(result, row, index.at[slot]);

                if (!value)
                    return std::move(value).extract_error();

                out.[:m:] = std::move(*value);
            }

            ++slot;
        }

        return out;
    }
};
