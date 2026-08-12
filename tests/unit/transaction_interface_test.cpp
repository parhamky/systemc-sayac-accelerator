#include <array>
#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "internal/bus_transaction.hpp"
#include "BusInterface.h"

namespace {

class InterfaceTestBus : public sc_core::sc_channel,
                         public sayac::BusTransportIf {
public:
    explicit InterfaceTestBus(sc_core::sc_module_name name)
        : sc_core::sc_channel(name) {
        memory_.fill(0);
    }

    void transport(sayac::BusTransaction& transaction) override {
        seen_initiators_.push_back(transaction.initiator_id);
        if (transaction.address >= memory_.size()) {
            transaction.response = sayac::BusResponse::UnmappedAddress;
            return;
        }

        if (transaction.command == sayac::BusCommand::Write) {
            memory_[transaction.address] = transaction.data;
        } else {
            transaction.data = memory_[transaction.address];
        }
        const sc_core::sc_time latency(1, sc_core::SC_NS);
        transaction.delay += latency;
        wait(latency);
        transaction.response = sayac::BusResponse::Ok;
    }

    const std::vector<unsigned>& seen_initiators() const {
        return seen_initiators_;
    }

private:
    std::array<std::uint16_t, 16> memory_{};
    std::vector<unsigned> seen_initiators_;
};

SC_MODULE(TestInitiator) {
    sc_core::sc_port<sayac::BusTransportIf> bus;
    sc_core::sc_out<bool> done;

    SC_HAS_PROCESS(TestInitiator);

    TestInitiator(sc_core::sc_module_name name,
                  unsigned initiator_id,
                  std::uint32_t address,
                  std::uint16_t value)
        : sc_core::sc_module(name),
          initiator_id_(initiator_id),
          address_(address),
          value_(value) {
        SC_THREAD(run);
    }

private:
    unsigned initiator_id_;
    std::uint32_t address_;
    std::uint16_t value_;

    void run() {
        done.write(false);
        wait(sc_core::SC_ZERO_TIME);

        sayac::BusTransaction write_transaction;
        write_transaction.address = address_;
        write_transaction.data = value_;
        write_transaction.command = sayac::BusCommand::Write;
        write_transaction.initiator_id = initiator_id_;
        bus->transport(write_transaction);
        if (write_transaction.response != sayac::BusResponse::Ok ||
            write_transaction.delay != sc_core::sc_time(1, sc_core::SC_NS)) {
            SC_REPORT_ERROR(name(), "write transaction did not complete");
        }

        sayac::BusTransaction read_transaction;
        read_transaction.address = address_;
        read_transaction.command = sayac::BusCommand::Read;
        read_transaction.initiator_id = initiator_id_;
        bus->transport(read_transaction);
        if (read_transaction.response != sayac::BusResponse::Ok ||
            read_transaction.data != value_) {
            SC_REPORT_ERROR(name(), "read transaction returned wrong data");
        }

        sayac::BusTransaction invalid_transaction;
        invalid_transaction.address = 0x10000U + initiator_id_;
        invalid_transaction.command = sayac::BusCommand::Read;
        invalid_transaction.initiator_id = initiator_id_;
        bus->transport(invalid_transaction);
        if (invalid_transaction.response !=
            sayac::BusResponse::UnmappedAddress) {
            SC_REPORT_ERROR(name(), "invalid address did not return an error");
        }
        done.write(true);
    }
};

}  // namespace

int sc_main(int, char**) {
    InterfaceTestBus bus("interface_test_bus");
    sc_core::sc_signal<bool> first_done;
    sc_core::sc_signal<bool> second_done;

    TestInitiator first("first", 0U, 2U, 0x1234U);
    TestInitiator second("second", 1U, 7U, 0xABCDU);
    first.bus(bus);
    second.bus(bus);
    first.done(first_done);
    second.done(second_done);

    sc_core::sc_start(20, sc_core::SC_NS);
    if (!first_done.read() || !second_done.read()) {
        throw std::runtime_error("multiple transaction initiators did not finish");
    }
    const auto& initiators = bus.seen_initiators();
    bool saw_first = false;
    bool saw_second = false;
    for (const unsigned id : initiators) {
        saw_first = saw_first || id == 0U;
        saw_second = saw_second || id == 1U;
    }
    if (!saw_first || !saw_second) {
        throw std::runtime_error("initiator identity was not preserved");
    }
    return 0;
}
