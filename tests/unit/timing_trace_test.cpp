#include <fstream>
#include <stdexcept>
#include <string>
#include <systemc.h>
#include <vector>

#include "SharedBusChannel.h"
#include "internal/transaction_monitor.hpp"

namespace {

SC_MODULE(TimedTarget), sayac::BusTargetIf {
    sc_core::sc_export<sayac::BusTargetIf> target_export;
    SC_CTOR(TimedTarget) : target_export("target_export") {
        target_export.bind(*this);
    }
    void transport_local(sayac::BusTransaction& transaction) override {
        wait(4, sc_core::SC_NS);
        if (transaction.command == sayac::BusCommand::Read) {
            transaction.data = 0xCAFEU;
        }
        transaction.response = sayac::BusResponse::Ok;
    }
};

SC_MODULE(FunctionalTarget), sayac::BusTargetIf {
    sc_core::sc_export<sayac::BusTargetIf> target_export;
    SC_CTOR(FunctionalTarget) : target_export("target_export") {
        target_export.bind(*this);
    }
    void transport_local(sayac::BusTransaction& transaction) override {
        transaction.response = sayac::BusResponse::Ok;
    }
};

SC_MODULE(TimedDriver) {
    sc_core::sc_port<sayac::BusTransportIf> bus;
    sc_core::sc_out<bool> done;
    SC_CTOR(TimedDriver) { SC_THREAD(run); }
    void run() {
        done.write(false);
        sayac::BusTransaction read;
        read.address = 0x1002U;
        read.command = sayac::BusCommand::Read;
        read.initiator_id = 0U;
        bus->transport(read);
        if (read.response != sayac::BusResponse::Ok ||
            read.data != 0xCAFEU || read.delay != sc_core::sc_time(14, sc_core::SC_NS)) {
            SC_REPORT_ERROR(name(), "timed read latency/data is incorrect");
        }

        sayac::BusTransaction write;
        write.address = 0x1003U;
        write.command = sayac::BusCommand::Write;
        write.data = 0x1234U;
        write.initiator_id = 0U;
        bus->transport(write);
        if (write.response != sayac::BusResponse::Ok ||
            write.delay != sc_core::sc_time(16, sc_core::SC_NS)) {
            SC_REPORT_ERROR(name(), "timed write latency is incorrect");
        }
        done.write(true);
    }
};

SC_MODULE(FunctionalDriver) {
    sc_core::sc_port<sayac::BusTransportIf> bus;
    sc_core::sc_out<bool> done;
    SC_CTOR(FunctionalDriver) { SC_THREAD(run); }
    void run() {
        done.write(false);
        sayac::BusTransaction transaction;
        transaction.address = 0x2000U;
        transaction.command = sayac::BusCommand::Write;
        transaction.data = 7U;
        transaction.initiator_id = 0U;
        const auto before = sc_core::sc_time_stamp();
        bus->transport(transaction);
        if (transaction.response != sayac::BusResponse::Ok ||
            sc_core::sc_time_stamp() != before ||
            transaction.delay != sc_core::SC_ZERO_TIME) {
            SC_REPORT_ERROR(name(), "functional mode advanced simulation time");
        }

        sayac::BusTransaction invalid;
        invalid.address = 0x10000U;
        invalid.command = sayac::BusCommand::Read;
        invalid.initiator_id = 0U;
        bus->transport(invalid);
        if (invalid.response != sayac::BusResponse::InvalidAccess ||
            sc_core::sc_time_stamp() != before ||
            invalid.delay != sc_core::SC_ZERO_TIME) {
            SC_REPORT_ERROR(name(), "immediate invalid access was mishandled");
        }
        done.write(true);
    }
};

}  // namespace

int sc_main(int, char**) {
    sc_core::sc_signal<bool> reset;
    sc_core::sc_signal<bool> timed_done;
    sc_core::sc_signal<bool> functional_done;
    reset.write(false);

    const std::vector<sayac::AddressRegion> timed_regions{
        {0x1000U, 0x10U, 0U, "timed_target"},
    };
    sayac::BusTimingConfig timing;
    timing.functional_mode = false;
    timing.arbitration_latency = sc_core::sc_time(2, sc_core::SC_NS);
    timing.address_phase_latency = sc_core::sc_time(3, sc_core::SC_NS);
    timing.read_response_latency = sc_core::sc_time(5, sc_core::SC_NS);
    timing.write_response_latency = sc_core::sc_time(7, sc_core::SC_NS);
    sayac::SharedBusChannel timed_bus(
        "timed_bus", 1U, 1U, timed_regions, timing);
    timed_bus.reset(reset);
    TimedTarget timed_target("timed_target");
    timed_bus.target_ports[0](timed_target.target_export);
    sayac::TransactionMonitor timed_monitor("timed_monitor");
    timed_bus.monitor(timed_monitor.monitor_export);
    TimedDriver timed_driver("timed_driver");
    timed_driver.bus(timed_bus.transport_export);
    timed_driver.done(timed_done);

    const std::vector<sayac::AddressRegion> functional_regions{
        {0x2000U, 1U, 0U, "functional_target"},
    };
    sayac::BusTimingConfig functional_timing;
    functional_timing.functional_mode = true;
    functional_timing.arbitration_latency = sc_core::sc_time(100, sc_core::SC_NS);
    functional_timing.address_phase_latency = sc_core::sc_time(100, sc_core::SC_NS);
    functional_timing.write_response_latency = sc_core::sc_time(100, sc_core::SC_NS);
    sayac::SharedBusChannel functional_bus(
        "functional_bus", 1U, 1U, functional_regions, functional_timing);
    functional_bus.reset(reset);
    FunctionalTarget functional_target("functional_target");
    functional_bus.target_ports[0](functional_target.target_export);
    sayac::TransactionMonitor functional_monitor("functional_monitor");
    functional_bus.monitor(functional_monitor.monitor_export);
    FunctionalDriver functional_driver("functional_driver");
    functional_driver.bus(functional_bus.transport_export);
    functional_driver.done(functional_done);

    sc_core::sc_start(100, sc_core::SC_NS);
    if (!timed_done.read() || !functional_done.read()) {
        throw std::runtime_error("timing-mode test did not complete");
    }
    if (timed_monitor.entries().size() != 2U ||
        functional_monitor.entries().size() != 2U) {
        throw std::runtime_error("transaction monitor missed a transaction");
    }
    const auto& read = timed_monitor.entries().at(0);
    const auto& write = timed_monitor.entries().at(1);
    if (read.request_time != sc_core::SC_ZERO_TIME ||
        read.grant_time != sc_core::sc_time(2, sc_core::SC_NS) ||
        read.completion_time != sc_core::sc_time(14, sc_core::SC_NS) ||
        read.target_id != 0 || read.region != "timed_target" ||
        read.read_data != 0xCAFEU ||
        write.request_time != sc_core::sc_time(14, sc_core::SC_NS) ||
        write.grant_time != sc_core::sc_time(16, sc_core::SC_NS) ||
        write.completion_time != sc_core::sc_time(30, sc_core::SC_NS) ||
        write.write_data != 0x1234U) {
        throw std::runtime_error("transaction trace fields are incorrect");
    }
    const auto& invalid = functional_monitor.entries().at(1);
    if (invalid.response != sayac::BusResponse::InvalidAccess ||
        invalid.region != "invalid_access" || invalid.target_id != -1 ||
        invalid.request_time != invalid.completion_time) {
        throw std::runtime_error("invalid-access trace fields are incorrect");
    }

    const std::string trace_path = "/tmp/sayac_phase3_timing_trace.csv";
    timed_monitor.write_csv(trace_path);
    std::ifstream trace(trace_path);
    std::string header;
    std::getline(trace, header);
    if (header.find("request_ns,grant_ns,completion_ns") ==
        std::string::npos) {
        throw std::runtime_error("CSV trace header is incomplete");
    }
    return 0;
}
