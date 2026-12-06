#pragma once

// std
#include <string_view>
#include <type_traits>

// ers
#include <erslib/core/type/fixed_string.hpp>

// fluxmt
#include <fluxmt/reflect/entries/type.hpp>


namespace flux::impl {
    template<ers::fixed_string Name>
    struct Schema {
        using type = EType::Schema;
        static constexpr std::string_view name = Name.to_sv();

        static_assert(!Name.to_sv().empty(), "Schema<> needs a name.");
        static_assert(!Name.to_sv().contains('.'), "Schema<> name must not be qualified.");
    };


    struct NoSchema {
        using type = EType::Schema;
        static constexpr std::string_view name = "";
    };

    template<typename T>
    concept IsSchemaType = IsEntryOf<T, EType::Schema>;


    template<ers::fixed_string Name, IsSchemaType S = NoSchema>
    struct Table {
        using type = EType::Table;
        using schema = S;

        static constexpr std::string_view name = Name.to_sv();

        static_assert(std::is_same_v<S, NoSchema> || !Name.to_sv().contains('.'),
            "Table<> name must not be qualified when a schema is given, the schema type qualifies it.");
    };

    template<ers::fixed_string Name>
    struct Extension {
        using type = EType::Extension;
        static constexpr std::string_view name = Name.to_sv();
    };
}
