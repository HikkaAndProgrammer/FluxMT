#include "fluxmt/drivers/valkey/error.hpp"

// std
#include <exception>

// valkey
#include <valkey/valkey.h>


// Implementation --------------------------------------------------------------

flux::impl::valkey::error::error(EDbError kind, const std::string& message) :
    std::runtime_error(message),
    _kind(kind) {
}

flux::EDbError flux::impl::valkey::error::kind() const noexcept {
    return _kind;
}


flux::EDbError flux::impl::valkey::classify_reply(std::string_view text) noexcept {
    const auto prefix = text.substr(0, text.find(' '));

    if (prefix == "BUSY" || prefix == "LOADING" || prefix == "TRYAGAIN")
        return EDbError::Busy;

    return EDbError::Other;
}

flux::EDbError flux::impl::valkey::classify_transport(int code) noexcept {
    switch (code) {
        case VALKEY_ERR_TIMEOUT:
            return EDbError::Timeout;

        case VALKEY_ERR_IO:
        case VALKEY_ERR_EOF:
        case VALKEY_ERR_PROTOCOL:
        case VALKEY_ERR_OTHER:
            return EDbError::ConnectionLost;

        default:
            return EDbError::Other;
    }
}

ers::Diagnostic flux::impl::valkey::diagnose(std::string_view label) try {
    throw;
} catch (const error& e) {
    if (e.kind() == EDbError::ConnectionLost)
        return ers::make_crit(e.kind(), "'{}' failed: {}", label, e.what());

    return ers::make_error(e.kind(), "'{}' failed: {}", label, e.what());
} catch (const std::exception& e) {
    return ers::make_error(EDbError::Other, "'{}' failed: {}", label, e.what());
} catch (...) {
    return ers::make_error(EDbError::Other, "'{}' failed: unknown exception", label);
}

bool flux::impl::valkey::retryable() noexcept try {
    throw;
} catch (const error& e) {
    return is_retryable(e.kind());
} catch (...) {
    return false;
}
