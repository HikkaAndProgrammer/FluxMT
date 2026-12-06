#pragma once

// std
#include <algorithm>
#include <meta>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

// ers
#include <erslib/core/meta.hpp>

// fluxmt
#include <fluxmt/reflect/entries.hpp>
#include <fluxmt/reflect/members.hpp>
#include <fluxmt/reflect/schema/entity.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    consteval std::vector<name_t> collect_primary_key() {
        std::vector<name_t> out;

        template for (constexpr auto it : declaration_list<T>) {
            using entry = entry_type<it>;

            if constexpr (IsEntryOf<entry, EType::Pk>) {
                for (const std::string_view name : entry::columns)
                    out.push_back(make_name(name));
            }
        }

        return out;
    }

    template<typename T>
    consteval std::string_view find_pk_constraint() {
        template for (constexpr auto it : declaration_list<T>) {
            if constexpr (IsEntryOf<entry_type<it>, EType::Pk>)
                return ers::meta::name_v<it>;
        }

        return {};
    }
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    constexpr auto primary_key = std::define_static_array(collect_primary_key<T>());

    template<typename T>
    constexpr std::string_view pk_constraint = find_pk_constraint<T>();


    template<typename T>
    consteval std::vector<std::meta::info> collect_pk_members() {
        std::vector<std::meta::info> out;

        for (const std::string_view name : primary_key<T>) {
            template for (constexpr auto m : column_list<T>) {
                if (column_name<m> == name)
                    out.push_back(m);
            }
        }

        return out;
    }

    template<typename T>
    constexpr auto pk_members = std::define_static_array(collect_pk_members<T>());

    template<typename T>
    consteval bool check_pk_column(std::string_view name) {
        for (const std::string_view it : primary_key<T>) {
            if (it == name)
                return true;
        }

        return false;
    }

    template<typename T, std::meta::info M>
    constexpr bool is_pk_column = check_pk_column<T>(column_name<M>);


    template<typename T, std::meta::info M>
    consteval bool check_identity_column() {
        template for (constexpr auto it : declaration_list<T>) {
            using entry = entry_type<it>;

            if constexpr (IsEntryOf<entry, EType::Identity>) {
                if constexpr (entry::field == column_name<M>)
                    return true;
            }
        }

        if (primary_key<T>.size() != 1 || primary_key<T>.front() != column_name<M>)
            return false;

        return std::is_integral_v<ers::meta::member_type_t<M>>;
    }

    template<typename T, std::meta::info M>
    constexpr bool is_identity_column = check_identity_column<T, M>();


    template<typename T>
    consteval std::string_view find_identity_column() {
        template for (constexpr auto m : column_list<T>) {
            if constexpr (is_identity_column<T, m>)
                return column_name<m>;
        }

        return {};
    }

    template<typename T>
    constexpr std::string_view identity_column = find_identity_column<T>();

    template<typename T>
    constexpr bool has_identity = !identity_column<T>.empty();
}
