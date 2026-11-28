#include "fluxmt/drivers/valkey/connection.hpp"

// std
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// valkey
#include <valkey/valkey.h>

// fluxmt
#include <fluxmt/drivers/valkey/args.hpp>
#include <fluxmt/drivers/valkey/error.hpp>


// Details ---------------------------------------------------------------------

namespace {
    using flux::EDbError;
    using flux::Value;
    using flux::impl::valkey::error;


    struct reply_deleter_fn {
        void operator()(valkeyReply* reply) const noexcept {
            freeReplyObject(reply);
        }
    };

    using reply_ptr = std::unique_ptr<valkeyReply, reply_deleter_fn>;


    timeval to_timeval(ers::ms_t value) {
        timeval out {};

        out.tv_sec = value.count() / 1000;
        out.tv_usec = value.count() % 1000 * 1000;

        return out;
    }

    error transport_error(const valkeyContext* ctx) {
        return { flux::impl::valkey::classify_transport(ctx->err), ctx->errstr };
    }

    Value to_value(const valkeyReply& reply) {
        switch (reply.type) {
            case VALKEY_REPLY_NIL:
                return {};

            case VALKEY_REPLY_INTEGER:
                return static_cast<ers::i64>(reply.integer);

            case VALKEY_REPLY_STATUS:
            case VALKEY_REPLY_STRING:
                return std::string(reply.str, reply.len);

            case VALKEY_REPLY_ARRAY: {
                flux::value_array_t items;
                items.reserve(reply.elements);

                for (size_t i = 0; i < reply.elements; ++i)
                    items.push_back(to_value(*reply.element[i]));

                return Value(std::move(items));
            }

            case VALKEY_REPLY_ERROR: {
                std::string text(reply.str, reply.len);
                throw error(flux::impl::valkey::classify_reply(text), text);
            }

            default:
                throw error(EDbError::Other, std::format("unsupported reply type {}", reply.type));
        }
    }
}


// Implementation --------------------------------------------------------------

// Member functions

flux::impl::valkey::connection::connection(const options_t& options) {
    valkeyOptions raw {};


    if (options.unix_socket.empty())
        VALKEY_OPTIONS_SET_TCP(&raw, options.host.c_str(), options.port);
    else
        VALKEY_OPTIONS_SET_UNIX(&raw, options.unix_socket.c_str());


    auto connect_timeout = to_timeval(options.connect_timeout);
    if (options.connect_timeout.count() > 0)
        raw.connect_timeout = &connect_timeout;

    auto command_timeout = to_timeval(options.command_timeout);
    if (options.command_timeout.count() > 0)
        raw.command_timeout = &command_timeout;


    _ctx = valkeyConnectWithOptions(&raw);
    if (!_ctx)
        throw error(EDbError::Other, "cannot allocate a Valkey context");

    if (_ctx->err) {
        auto failure = transport_error(_ctx);
        valkeyFree(std::exchange(_ctx, nullptr));

        throw failure;
    }


    try {
        if (!options.password.empty()) {
            if (options.username.empty())
                exec({ "AUTH", options.password });
            else
                exec({ "AUTH", options.username, options.password });
        }

        if (options.db != 0)
            exec({ "SELECT", options.db });

        if (!options.client_name.empty())
            exec({ "CLIENT", "SETNAME", options.client_name });
    } catch (...) {
        valkeyFree(std::exchange(_ctx, nullptr));
        throw;
    }
}

flux::impl::valkey::connection::~connection() {
    if (_ctx)
        valkeyFree(_ctx);
}


// Observers

bool flux::impl::valkey::connection::is_open() const noexcept {
    return _ctx && _ctx->err == 0;
}

valkeyContext* flux::impl::valkey::connection::native_handle() noexcept {
    return _ctx;
}


// Execution

flux::Value flux::impl::valkey::connection::exec(std::span<const Value> args) {
    if (args.empty())
        throw error(EDbError::Other, "empty command");

    if (!is_open())
        throw error(EDbError::ConnectionLost, "connection is closed");


    std::vector<std::string> storage;
    storage.reserve(args.size());

    for (const auto& it : args)
        storage.push_back(to_arg(it));


    std::vector<const char*> argv;
    std::vector<size_t> lengths;
    argv.reserve(storage.size());
    lengths.reserve(storage.size());

    for (const auto& it : storage) {
        argv.push_back(it.data());
        lengths.push_back(it.size());
    }


    reply_ptr reply(static_cast<valkeyReply*>(
        valkeyCommandArgv(_ctx, static_cast<int>(argv.size()), argv.data(), lengths.data())
    ));

    if (!reply)
        throw transport_error(_ctx);

    return to_value(*reply);
}

flux::Value flux::impl::valkey::connection::exec(std::initializer_list<Value> args) {
    return exec(std::span(args.begin(), args.end()));
}
