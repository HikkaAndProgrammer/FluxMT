#pragma once

// fluxmt
#include <fluxmt/reflect/entries.hpp>
#include <fluxmt/reflect/members.hpp>
#include <fluxmt/reflect/schema/entity.hpp>


namespace flux::impl {
    template<typename T>
    consteval bool validate_declaration() {
        template for (constexpr auto it : declaration_list<T>) {
            for (const auto column : entry_columns<entry_type<it>>) {
                if (!has_column<T>(column))
                    return false;
            }
        }

        return true;
    }

    template<typename T>
    constexpr bool is_declaration_valid = validate_declaration<T>();
}
