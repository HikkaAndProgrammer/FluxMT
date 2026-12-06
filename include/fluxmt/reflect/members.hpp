#pragma once

// std
#include <meta>
#include <string_view>
#include <vector>

// ers
#include <erslib/core/meta.hpp>
#include <erslib/core/type/fixed_string.hpp>


// Annotations -----------------------------------------------------------------

namespace flux::impl {
    template<ers::fixed_string Name = "", ers::fixed_string Type = "">
    struct column_t {
        static constexpr bool is_column = true;
        static constexpr std::string_view name = Name.to_sv();
        static constexpr std::string_view type = Type.to_sv();
    };

    template<ers::fixed_string Name = "", ers::fixed_string Type = "">
    inline constexpr column_t<Name, Type> Column {};
}


namespace flux::impl {
    struct skip_t {};
    inline constexpr skip_t Skip {};

    struct allow_extra_t {};
    inline constexpr allow_extra_t AllowExtra {};

    struct allow_missing_t {};
    inline constexpr allow_missing_t AllowMissing {};
}


// Details ---------------------------------------------------------------------

namespace flux::impl {
    struct column_annotation_t {
        std::string_view name;
        std::string_view type;
    };


    consteval bool is_skipped(std::meta::info member) {
        return ers::meta::has_attribute(member, ^^skip_t);
    }


    template<typename T>
    concept IsColumnAnnotation = requires { T::is_column; };


    template<typename T>
    consteval std::vector<std::meta::info> columns() {
        std::vector<std::meta::info> out;

        for (const auto member : ers::meta::members_v<T>) {
            if (!is_skipped(member))
                out.push_back(member);
        }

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
    constexpr bool allows_extra = ers::meta::has_attribute(^^T, ^^allow_extra_t);

    template<std::meta::info M>
    constexpr bool allows_missing = ers::meta::has_attribute(M, ^^allow_missing_t);

    template<std::meta::info M>
    consteval column_annotation_t resolve_column() {
        column_annotation_t out { .name = ers::meta::name_v<M>, .type = {} };
        bool named = false;

        template for (constexpr auto it : std::define_static_array(std::meta::annotations_of(M))) {
            using entry = typename [:std::meta::remove_cv(std::meta::type_of(it)):];

            if constexpr (IsColumnAnnotation<entry>) {
                if (!named && !entry::name.empty()) {
                    out.name = entry::name;
                    named = true;
                }

                if (out.type.empty())
                    out.type = entry::type;
            }
        }

        return out;
    }
}


namespace flux::impl {
    template<std::meta::info M>
    constexpr column_annotation_t column_info = resolve_column<M>();

    template<std::meta::info M>
    constexpr std::string_view column_name = column_info<M>.name;

    template<std::meta::info M>
    constexpr std::string_view column_type_name = column_info<M>.type;


    template<typename T>
    consteval bool has_column(std::string_view what) {
        template for (constexpr auto m : column_list<T>) {
            if (column_name<m> == what)
                return true;
        }

        return false;
    }
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::Column;
    using impl::Skip;
    using impl::AllowExtra;
    using impl::AllowMissing;
}
