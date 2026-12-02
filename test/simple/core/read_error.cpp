// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <array>
#include <system_error>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    constexpr std::array all_codes{
        flux::EReadError::NoRows,
        flux::EReadError::TooManyRows,
        flux::EReadError::ColumnMissing,
        flux::EReadError::NullValue,
        flux::EReadError::TypeMismatch,
        flux::EReadError::OutOfRange,
        flux::EReadError::ShapeMismatch,
        flux::EReadError::MalformedCell,
    };

    ers::Result<int> missing_column() {
        return ers::make_error(flux::EReadError::ColumnMissing, "'{}'", "price");
    }
}


// Codes -----------------------------------------------------------------------

FLUXMT_TEST_CASE("read error codes compare as error codes", "[core]") {
    const std::error_code code = flux::EReadError::NoRows;

    CHECK(code == flux::EReadError::NoRows);
    CHECK(code != flux::EReadError::TooManyRows);
    CHECK(code != flux::EDbError::Other);
}

FLUXMT_TEST_CASE("read error codes are distinct", "[core]") {
    for (size_t i = 0; i < all_codes.size(); ++i)
        for (size_t j = i + 1; j < all_codes.size(); ++j)
            CHECK(std::error_code(all_codes[i]) != std::error_code(all_codes[j]));
}

FLUXMT_TEST_CASE("read errors are not retried", "[core]") {
    for (const auto code : all_codes)
        CHECK_FALSE(flux::is_retryable(code));
}

FLUXMT_TEST_CASE("read error keeps its code and its details", "[core]") {
    const auto result = missing_column();

    REQUIRE(!result);
    CHECK(result.error().code() == flux::EReadError::ColumnMissing);
    CHECK(result.error().message().contains("price"));
}
