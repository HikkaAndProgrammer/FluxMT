#pragma once

// std
#include <memory>
#include <string_view>

// fluxmt
#include <fluxmt/core/backend.hpp>
#include <fluxmt/drivers/valkey/connection.hpp>
#include <fluxmt/drivers/valkey/dialect.hpp>
#include <fluxmt/drivers/valkey/error.hpp>
#include <fluxmt/drivers/valkey/options.hpp>
#include <fluxmt/drivers/valkey/transaction.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl::valkey {
    struct backend {};
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::backend_traits<flux::impl::valkey::backend> {
    using connection = impl::valkey::connection;
    using options = impl::valkey::options_t;
    using default_tx = impl::valkey::session;


    static constexpr std::string_view name = "valkey";
    static constexpr feature_set features = {
        EFeature::Transactions,
    };


    static std::unique_ptr<connection> open(const options& opts) { return std::make_unique<connection>(opts); }
    static bool alive(const connection& conn) noexcept { return conn.is_open(); }
    static ers::Diagnostic diagnose(std::string_view label) { return impl::valkey::diagnose(label); }
    static bool retryable() noexcept { return impl::valkey::retryable(); }

    static const impl::Dialect& dialect() noexcept { return impl::valkey::dialect(); }
};
