// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <concepts>

// fluxmt
#include <fluxmt/drivers/valkey.hpp>

// test
#include "support/test_case.hpp"


using backend = flux::valkey::backend;

static_assert(flux::IsBackend<backend>);
static_assert(flux::IsConnectable<backend>);
static_assert(flux::SupportsFeature<backend, flux::EFeature::Transactions>);
static_assert(!flux::SupportsFeature<backend, flux::EFeature::Sql>);
static_assert(!flux::SupportsFeature<backend, flux::EFeature::Returning>);

static_assert(flux::impl::IsExecutor<flux::valkey::session>);
static_assert(flux::impl::IsExecutor<flux::valkey::transaction>);
static_assert(std::same_as<flux::impl::default_result_t<backend>, flux::QueryResult<flux::valkey::reply_t>>);


FLUXMT_TEST_CASE("valkey backend traits", "[valkey]") {
    using traits = flux::ext::backend_traits<backend>;

    REQUIRE(traits::name == "valkey");
    REQUIRE(traits::dialect().name() == "valkey");
    REQUIRE(flux::valkey::dialect().placeholder(3) == "$3");
}
