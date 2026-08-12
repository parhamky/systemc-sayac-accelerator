#include <array>
#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "internal/bus_transaction.hpp"
#include "internal/address_regions.hpp"
#include "BusInterface.h"
#include "SharedBusChannel.h"

namespace {

SC_MODULE(TestTarget), sayac::BusTargetIf {
    sc_core::sc_export<sayac::BusTargetIf> target_export;

    SC_CTOR(TestTarget) : target_export("target_export") {
        target_export.bind(*this);
        words_.fill(0);
    }

    void transport_local(sayac::BusTransaction& transaction) override {
        last_local_address = transaction.local_address;
        if (transaction.local_address >= words_.size()) {
            transaction.response = sayac::BusResponse::InvalidAccess;
            return;
        }
        if (transaction.command == sayac::BusCommand::Write) {
            words_[transaction.local_address] = transaction.data;
        } else {
            transaction.data = words_[transaction.local_address];
        }
        transaction.response = sayac::BusResponse::Ok;
    }

    std::uint32_t last_local_address = 0;

private:
    std::array<std::uint16_t, 16> words_{};
};

SC_MODULE(BindingDriver) {
    sc_core::sc_port<sayac::BusTransportIf> bus;
    sc_core::sc_out<bool> done;

    SC_CTOR(BindingDriver) { SC_THREAD(run); }

    void run() {
        done.write(false);
        wait(sc_core::SC_ZERO_TIME);

        sayac::BusTransaction write_transaction;
        write_transaction.address = 0x1003U;
        write_transaction.command = sayac::BusCommand::Write;
        write_transaction.data = 0x55AAU;
        write_transaction.initiator_id = 0U;
        bus->transport(write_transaction);
        if (write_transaction.response != sayac::BusResponse::Ok ||
            write_transaction.local_address != 3U) {
            SC_REPORT_ERROR(name(), "local write translation failed");
        }

        sayac::BusTransaction read_transaction;
        read_transaction.address = 0x1003U;
        read_transaction.command = sayac::BusCommand::Read;
        read_transaction.initiator_id = 0U;
        bus->transport(read_transaction);
        if (read_transaction.response != sayac::BusResponse::Ok ||
            read_transaction.data != 0x55AAU ||
            read_transaction.local_address != 3U) {
            SC_REPORT_ERROR(name(), "local read translation failed");
        }

        sayac::BusTransaction unmapped_transaction;
        unmapped_transaction.address = 0x1800U;
        unmapped_transaction.command = sayac::BusCommand::Read;
        unmapped_transaction.initiator_id = 0U;
        bus->transport(unmapped_transaction);
        if (unmapped_transaction.response !=
            sayac::BusResponse::UnmappedAddress) {
            SC_REPORT_ERROR(name(), "unmapped request did not complete");
        }

        sayac::BusTransaction after_error;
        after_error.address = 0x2000U;
        after_error.command = sayac::BusCommand::Write;
        after_error.data = 0xA5A5U;
        after_error.initiator_id = 0U;
        bus->transport(after_error);
        if (after_error.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "error path retained bus ownership");
        }
        done.write(true);
    }
};

}  // namespace

int sc_main(int, char**) {
    sc_core::sc_signal<bool> reset;
    const std::vector<sayac::AddressRegion> regions{
        {0x1000U, 4U, 0U, "first"},
        {0x2000U, 2U, 1U, "second"},
    };
    sayac::SharedBusChannel bus("bus", 2U, 2U, regions);
    bus.reset(reset);
    TestTarget first_target("first_target");
    TestTarget second_target("second_target");
    bus.target_ports[0](first_target.target_export);
    bus.target_ports[1](second_target.target_export);

    const auto first = bus.decode(0x1000U);
    const auto last = bus.decode(0x1003U);
    if (!first.has_value() || first->local_address != 0U ||
        !last.has_value() || last->local_address != 3U ||
        bus.decode(0x1004U).has_value()) {
        throw std::runtime_error("address-region boundary decode failed");
    }

    bool overlap_rejected = false;
    try {
        const std::vector<sayac::AddressRegion> overlapping{
            {0x3000U, 8U, 0U, "a"},
            {0x3007U, 2U, 1U, "b"},
        };
        sayac::SharedBusChannel::validate_address_regions(2U, overlapping);
    } catch (const std::invalid_argument&) {
        overlap_rejected = true;
    }
    if (!overlap_rejected) {
        throw std::runtime_error("overlapping regions were accepted");
    }

    sc_core::sc_signal<bool> done;
    BindingDriver driver("driver");
    driver.bus(bus.transport_export);
    driver.done(done);
    reset.write(false);
    sc_core::sc_start(1, sc_core::SC_NS);
    if (!done.read() || first_target.last_local_address != 3U ||
        second_target.last_local_address != 0U) {
        throw std::runtime_error("target binding test did not complete");
    }
    return 0;
}
