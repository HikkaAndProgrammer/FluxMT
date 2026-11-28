#include "fluxmt/drivers/valkey/dialect.hpp"


// Implementation --------------------------------------------------------------

std::string_view flux::impl::valkey::command_dialect::name() const noexcept {
    return "valkey";
}

std::string flux::impl::valkey::command_dialect::placeholder(size_t index) const {
    return "$" + std::to_string(index);
}

std::unique_ptr<flux::impl::Context> flux::impl::valkey::command_dialect::make_context() const {
    return std::make_unique<Context>(*this);
}

const flux::impl::valkey::command_dialect& flux::impl::valkey::dialect() noexcept {
    static const command_dialect instance;
    return instance;
}
