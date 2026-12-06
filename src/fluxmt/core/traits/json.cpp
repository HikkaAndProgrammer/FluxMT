#include "fluxmt/core/traits/json.hpp"


// Details ---------------------------------------------------------------------

namespace {
    constexpr std::string_view jsonb_type = "jsonb";
}


// Implementation --------------------------------------------------------------

const std::string* flux::impl::json_text_of(const Value& value) noexcept {
    if (const auto* text = value.get_if<std::string>())
        return text;

    if (const auto* custom = value.get_if<custom_value_t>(); custom && (custom->type == json_type || custom->type == jsonb_type))
        return &custom->text;

    return nullptr;
}
