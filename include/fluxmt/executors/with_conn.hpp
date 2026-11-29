#pragma once

// std
#include <concepts>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/trait/result.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/connectable.hpp>
#include <fluxmt/core/pool.hpp>
#include <fluxmt/core/try_invoke.hpp>


namespace flux::impl {
    struct with_conn_fn {
        template<IsConnectable Backend, typename Fn>
            requires std::invocable<Fn, connection_t<Backend>&>
        auto operator()(Lease<ext::backend_traits<Backend>>& lease, Fn&& fn) const {
            return std::forward<Fn>(fn)(*lease);
        }

        template<IsConnectable Backend, typename Fn>
            requires std::invocable<Fn, connection_t<Backend>&>
        auto operator()(Lease<ext::backend_traits<Backend>>&& lease, Fn&& fn) const {
            return (*this)(lease, std::forward<Fn>(fn));
        }

        template<IsConnectable Backend, typename Fn>
            requires std::invocable<Fn, connection_t<Backend>&>
        auto operator()(Pool<Backend>& pool, Fn&& fn) const {
            auto lease = pool.acquire_or_throw();
            return (*this)(lease, std::forward<Fn>(fn));
        }
    };

    inline constexpr with_conn_fn with_conn {};
}


namespace flux::impl {
    struct try_with_conn_fn {
        template<IsConnectable Backend, typename Fn>
            requires std::invocable<Fn, connection_t<Backend>&>
        auto operator()(Lease<ext::backend_traits<Backend>>& lease, Fn&& fn) const {
            return try_invoke<Backend>([&] {
                return std::forward<Fn>(fn)(*lease);
            });
        }

        template<IsConnectable Backend, typename Fn>
            requires std::invocable<Fn, connection_t<Backend>&>
        auto operator()(Lease<ext::backend_traits<Backend>>&& lease, Fn&& fn) const {
            return (*this)(lease, std::forward<Fn>(fn));
        }

        template<IsConnectable Backend, typename Fn>
            requires std::invocable<Fn, connection_t<Backend>&>
        auto operator()(Pool<Backend>& pool, Fn&& fn) const {
            using R = ers::as_result_t<std::invoke_result_t<Fn, connection_t<Backend>&>>;

            auto lease = pool.acquire();
            if (!lease)
                return R(std::move(lease).extract_error());

            return (*this)(*lease, std::forward<Fn>(fn));
        }
    };

    inline constexpr try_with_conn_fn try_with_conn {};
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_with_conn;
    using impl::with_conn;
}
