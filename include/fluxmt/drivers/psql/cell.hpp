#pragma once

// std
#include <string_view>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/value.hpp>

// export
#include <fluxmt/export.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl::psql {
    // The text form of a non-NULL cell and the OID of its column type, as libpq reports them
    FLUXMT_EXPORT ers::Result<Value> decode_cell(ers::u32 type, std::string_view text);
}
