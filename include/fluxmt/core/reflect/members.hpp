#pragma once

// std
#include <meta>
#include <string_view>
#include <vector>

// ers
#include <erslib/core/type/fixed_string.hpp>


// Annotations -----------------------------------------------------------------

namespace flux::impl {
    template<ers::fixed_string Name>
    struct column_t {
        static constexpr bool is_column = true;
        static constexpr std::string_view name = Name.to_sv();
    };

    template<ers::fixed_string Name>
    inline constexpr column_t<Name> Column {};

    struct skip_t {};
    inline constexpr skip_t Skip {};

    struct allow_extra_t {};
    inline constexpr allow_extra_t AllowExtra {};

    struct allow_missing_t {};
    inline constexpr allow_missing_t AllowMissing {};
}


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    concept IsColumnAnnotation = requires { T::is_column; };


    consteval bool has_annotation(std::meta::info what, std::meta::info type) {
        for (const auto it : std::meta::annotations_of(what)) {
            if (std::meta::remove_cv(std::meta::type_of(it)) == type)
                return true;
        }

        return false;
    }

    consteval void collect_members(std::vector<std::meta::info>& out, std::meta::info type) {
        for (const auto base : std::meta::bases_of(type, std::meta::access_context::current())) {
            collect_members(out, std::meta::type_of(base));
        }

        for (const auto member : std::meta::nonstatic_data_members_of(type, std::meta::access_context::current())) {
            if (!has_annotation(member, ^^skip_t))
                out.push_back(member);
        }
    }

    template<typename T>
    consteval std::vector<std::meta::info> columns() {
        std::vector<std::meta::info> out;
        collect_members(out, ^^T);
        return out;
    }
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    constexpr auto column_list = std::define_static_array(columns<T>());

    template<typename T>
    constexpr size_t column_count = column_list<T>.size();

    template<typename T>
    constexpr bool allows_extra = has_annotation(^^T, ^^allow_extra_t);

    template<std::meta::info M>
    constexpr bool allows_missing = has_annotation(M, ^^allow_missing_t);

    template<typename T>
    constexpr std::string_view type_label = std::define_static_string(std::meta::display_string_of(^^T));

    template<std::meta::info M>
    using member_type = typename [:std::meta::dealias(std::meta::remove_cv(std::meta::type_of(M))):];

    template<std::meta::info M>
    consteval std::string_view resolve_column_name() {
        template for (constexpr auto it : std::define_static_array(std::meta::annotations_of(M))) {
            using entry = typename [:std::meta::remove_cv(std::meta::type_of(it)):];

            if constexpr (IsColumnAnnotation<entry>)
                return entry::name;
        }

        return std::define_static_string(std::meta::identifier_of(M));
    }

    template<std::meta::info M>
    constexpr std::string_view column_name = resolve_column_name<M>();
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::Column;
    using impl::Skip;
    using impl::AllowExtra;
    using impl::AllowMissing;
}
