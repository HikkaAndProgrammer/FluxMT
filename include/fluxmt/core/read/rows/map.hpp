#pragma once

// std
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value_traits.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    concept IsStringMap = std::ranges::range<T>
        && std::default_initializable<T>
        && std::same_as<typename T::key_type, std::string>
        && HasDecoder<typename T::mapped_type>
        && requires(T& map, std::string key, typename T::mapped_type value) {
            map.insert_or_assign(std::move(key), std::move(value));
        };
}


// Specializations -------------------------------------------------------------

template<typename T>
    requires flux::impl::IsStringMap<T>
struct flux::ext::row_reader<T> {
    using state = std::vector<std::string>;


    template<impl::HasResultTraits R>
    static ers::Result<state> prepare(const R& result) {
        using traits = result_traits<R>;

        const size_t columns = traits::column_count(result);

        state names;
        names.reserve(columns);

        for (size_t i = 0; i < columns; ++i) {
            names.emplace_back(traits::column_name(result, i));

            if (std::ranges::find(names.begin(), names.end() - 1, names.back()) != names.end() - 1) {
                return ers::make_error(EReadError::ShapeMismatch, "column '{}' appears twice",
                    names.back());
            }
        }

        return names;
    }

    template<impl::HasResultTraits R>
    static ers::Result<T> read(const R& result, size_t row, const state& names) {
        T out;

        for (size_t i = 0; i < names.size(); ++i) {
            auto value = ERS_TRY(impl::try_read_cell<typename T::mapped_type>(result, row, i));
            out.insert_or_assign(names[i], std::move(value));
        }

        return out;
    }
};
