#pragma once

// std
#include <string>
#include <string_view>

// ers
#include <erslib/core/type/general.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl {
    enum class ELike {
        Contains,
        Prefix,
        Suffix,
        Exact,
    };


    FLUXMT_EXPORT std::string like_pattern(std::string_view text, ELike kind = ELike::Contains);
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::ELike;
    using impl::like_pattern;
}
