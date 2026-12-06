#pragma once

// std
#include <cstddef>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// fluxmt
#include <fluxmt/reflect/declaration.hpp>
#include <fluxmt/reflect/entries.hpp>


// Details ---------------------------------------------------------------------


namespace flux::impl {
    struct name_t {
        const char* data;
        size_t size;

        constexpr operator std::string_view() const noexcept {
            return { data, size };
        }

        constexpr bool operator==(std::string_view other) const noexcept {
            return std::string_view(*this) == other;
        }
    };

    consteval name_t make_name(std::string_view text) {
        return { std::define_static_string(text), text.size() };
    }


    consteval std::string qualify(std::string_view schema, std::string_view table) {
        if (schema.empty() || table.contains('.'))
            return std::string(table);

        return std::string(schema) + '.' + std::string(table);
    }


    template<typename T>
    consteval std::vector<std::meta::info> declaration_members() {
        return std::meta::nonstatic_data_members_of(^^Declaration<T>, std::meta::access_context::current());
    }

    template<typename T>
    constexpr auto declaration_list = std::define_static_array(declaration_members<T>());

    template<std::meta::info M>
    using entry_type = typename [:std::meta::dealias(std::meta::remove_cv(std::meta::type_of(M))):];


    template<typename T>
    consteval std::string_view find_table_name() {
        template for (constexpr auto it : std::define_static_array(std::meta::bases_of(^^Declaration<T>, std::meta::access_context::current()))) {
            using base = typename [:std::meta::type_of(it):];

            if constexpr (IsEntryOf<base, EType::Table>)
                return base::name;
        }

        return {};
    }

    template<typename T>
    consteval std::meta::info find_table_schema() {
        template for (constexpr auto it : std::define_static_array(std::meta::bases_of(^^Declaration<T>, std::meta::access_context::current()))) {
            using base = typename [:std::meta::type_of(it):];

            if constexpr (IsEntryOf<base, EType::Table>)
                return std::meta::dealias(^^typename base::schema);
        }

        return ^^NoSchema;
    }
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    constexpr std::string_view table_name = find_table_name<T>();

    template<typename T>
    using schema_of = typename [:find_table_schema<T>():];

    template<typename T>
    constexpr std::string_view schema_name = schema_of<T>::name;

    template<typename T>
    constexpr std::string_view qualified_name = std::define_static_string(qualify(schema_name<T>, table_name<T>));


    template<typename T>
    concept IsDeclared = std::is_class_v<T> && requires { sizeof(Declaration<T>); };

    template<typename T>
    concept IsEntity = IsDeclared<T> && !table_name<T>.empty();
}
