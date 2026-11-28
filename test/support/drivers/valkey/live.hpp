#pragma once

// std
#include <initializer_list>
#include <string>
#include <string_view>

// fluxmt
#include <fluxmt/drivers/valkey.hpp>


namespace test::live {
    flux::valkey::options_t require_options();


    class Sandbox {
    public:
        // Member functions

        explicit Sandbox(flux::pool_options_t pool_opts = {});
        ~Sandbox();

        Sandbox(const Sandbox&) = delete;
        Sandbox& operator=(const Sandbox&) = delete;


        // Accessors

        flux::valkey::Database& db() noexcept { return _db; }
        const std::string& prefix() const noexcept { return _prefix; }

        [[nodiscard]] std::string key(std::string_view name) const;

        flux::Value run(std::initializer_list<flux::Value> args);


    private:
        flux::valkey::Database _db;
        std::string _prefix;
    };
}
