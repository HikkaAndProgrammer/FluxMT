#pragma once

// std
#include <string>
#include <string_view>

// export
#include <fluxmt/export.hpp>


namespace flux::impl {
    FLUXMT_EXPORT std::string canonical_sql(std::string_view sql);
}
