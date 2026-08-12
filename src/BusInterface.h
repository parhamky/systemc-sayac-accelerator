#ifndef SAYAC_BUS_INTERFACE_H
#define SAYAC_BUS_INTERFACE_H

#include <systemc.h>

#include "internal/bus_transaction.hpp"

namespace sayac {

/* Part 5 initiator interface: one blocking abstract bus transaction. */
struct BusTransportIf : virtual sc_core::sc_interface {
    virtual void transport(BusTransaction& transaction) = 0;
};

/* Part 5 target interface: receives a decoded target-local transaction. */
struct BusTargetIf : virtual sc_core::sc_interface {
    virtual void transport_local(BusTransaction& transaction) = 0;
};

}  // namespace sayac

#endif
