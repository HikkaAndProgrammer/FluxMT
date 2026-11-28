#pragma once

// std
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

// fluxmt
#include <fluxmt/query/context.hpp>
#include <fluxmt/query/dialect.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl::valkey {
    class FLUXMT_EXPORT command_dialect final : public Dialect {
    public:
        std::string_view name() const noexcept override;
        std::string placeholder(size_t index) const override;

        std::unique_ptr<Context> make_context() const override;
    };


    FLUXMT_EXPORT const command_dialect& dialect() noexcept;
}
