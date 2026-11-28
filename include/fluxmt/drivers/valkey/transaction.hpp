#pragma once

// std
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

// fluxmt
#include <fluxmt/core/value.hpp>
#include <fluxmt/drivers/valkey/connection.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl::valkey {
    class FLUXMT_EXPORT transaction_base {
    public:
        // Member functions

        transaction_base(const transaction_base&) = delete;
        transaction_base& operator=(const transaction_base&) = delete;


        // Execution, before the first queued command

        void watch(std::string_view key);

        Value exec(std::span<const Value> args);
        Value exec(std::initializer_list<Value> args);


    protected:
        explicit transaction_base(connection& conn) noexcept;
        ~transaction_base() = default;

        void unwatch();


        connection& _conn;
        bool _watching = false;
        bool _queued = false;
    };
}


namespace flux::impl::valkey {
    class FLUXMT_EXPORT session final : public transaction_base {
    public:
        session(connection& conn, std::string_view);
        ~session();

        void commit();
        void abort();
    };


    class FLUXMT_EXPORT transaction final : public transaction_base {
    public:
        transaction(connection& conn, std::string_view);
        ~transaction();


        // Queued commands: their answers arrive with commit()

        void queue(std::span<const Value> args);
        void queue(std::initializer_list<Value> args);

        const std::vector<Value>& results() const noexcept;


        // Modifiers

        void commit();
        void abort();


    private:
        bool _done = false;
        std::vector<Value> _results;
    };
}
