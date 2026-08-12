#include <systemc.h>
#include <vector>

#include "internal/address_regions.hpp"
#include "SharedBusChannel.h"

namespace {

SC_MODULE(BoundTarget), sayac::BusTargetIf {
    sc_core::sc_export<sayac::BusTargetIf> target_export;

    SC_CTOR(BoundTarget) : target_export("target_export") {
        target_export.bind(*this);
    }

    void transport_local(sayac::BusTransaction& transaction) override {
        transaction.response = sayac::BusResponse::Ok;
    }
};

}  // namespace

int sc_main(int, char**) {
    sc_core::sc_signal<bool> reset;
    const std::vector<sayac::AddressRegion> regions{
        {0x0000U, 4U, 0U, "bound"},
        {0x0010U, 4U, 1U, "deliberately_unbound"},
    };
    sayac::SharedBusChannel bus("bus", 1U, 2U, regions);
    bus.reset(reset);
    BoundTarget target("target");
    bus.target_ports[0](target.target_export);
    reset.write(false);
    sc_core::sc_start(sc_core::SC_ZERO_TIME);
    return 0;
}
