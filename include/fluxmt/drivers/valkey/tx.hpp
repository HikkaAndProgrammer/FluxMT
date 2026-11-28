#pragma once

// fluxmt
#include <fluxmt/core.hpp>
#include <fluxmt/drivers/valkey/backend.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl::valkey {
    using Database = Pool<backend>;

    using Session = impl::Tx<backend, session>;
    using Tx = impl::Tx<backend, transaction>;

    template<typename NativeTx>
    using TxOf = impl::Tx<backend, NativeTx>;
}
