#pragma once

// fluxmt
#include <fluxmt/sql/expr/named.hpp>


namespace flux::impl::psql {
    inline constexpr named_fn<"jsonb_exists"> json_has {};
    inline constexpr named_fn<"jsonb_exists_any"> json_has_any {};
    inline constexpr named_fn<"jsonb_exists_all"> json_has_all {};

    inline constexpr named_fn<"jsonb_extract_path"> json_at_path {};
    inline constexpr named_fn<"jsonb_extract_path_text"> json_text_at_path {};
}
