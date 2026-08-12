#include <array>
#include <cstdint>
#include <stdexcept>
#include <systemc.h>

#include "LegacyTargetChannel.h"

namespace {

SC_MODULE(LogicClock) {
    sc_core::sc_out<sc_dt::sc_logic> clk;
    SC_CTOR(LogicClock) { SC_THREAD(run); }
    void run() {
        while (true) {
            clk.write(sc_dt::SC_LOGIC_0);
            wait(5, sc_core::SC_NS);
            clk.write(sc_dt::SC_LOGIC_1);
            wait(5, sc_core::SC_NS);
        }
    }
};

SC_MODULE(FakeLegacyTarget) {
    sc_core::sc_in<sc_dt::sc_logic> clk;
    sc_core::sc_in<sc_dt::sc_logic> chip_select;
    sc_core::sc_in<sc_dt::sc_lv<16>> address;
    sc_core::sc_in<sc_dt::sc_lv<16>> write_data;
    sc_core::sc_out<sc_dt::sc_lv<16>> read_data;
    sc_core::sc_in<sc_dt::sc_logic> write_enable;
    sc_core::sc_in<sc_dt::sc_logic> read_enable;
    sc_core::sc_out<sc_dt::sc_logic> ready;

    SC_CTOR(FakeLegacyTarget) { SC_THREAD(run); }

    bool request_is_idle() const {
        return chip_select.read() == sc_dt::SC_LOGIC_0 &&
               write_enable.read() == sc_dt::SC_LOGIC_0 &&
               read_enable.read() == sc_dt::SC_LOGIC_0;
    }

private:
    std::array<std::uint16_t, 16> words_{};

    void run() {
        ready.write(sc_dt::SC_LOGIC_1);
        read_data.write(0);
        while (true) {
            do {
                wait(clk.posedge_event());
            } while (chip_select.read() != sc_dt::SC_LOGIC_1);

            ready.write(sc_dt::SC_LOGIC_0);
            const unsigned local_address = address.read().to_uint();
            if (local_address == 7U) {
                do {
                    wait(clk.posedge_event());
                } while (chip_select.read() == sc_dt::SC_LOGIC_1);
                ready.write(sc_dt::SC_LOGIC_1);
                continue;
            }

            const unsigned delay_cycles = local_address == 6U ? 10U : 2U;
            for (unsigned cycle = 0; cycle < delay_cycles; ++cycle) {
                wait(clk.posedge_event());
                if (chip_select.read() != sc_dt::SC_LOGIC_1) {
                    break;
                }
            }
            if (chip_select.read() == sc_dt::SC_LOGIC_1) {
                if (write_enable.read() == sc_dt::SC_LOGIC_1) {
                    words_.at(local_address) = static_cast<std::uint16_t>(
                        write_data.read().to_uint());
                } else if (read_enable.read() == sc_dt::SC_LOGIC_1) {
                    read_data.write(words_.at(local_address));
                }
                ready.write(sc_dt::SC_LOGIC_1);
            }
        }
    }
};

SC_MODULE(ResetController) {
    sc_core::sc_out<bool> reset;
    sc_core::sc_event request;
    SC_CTOR(ResetController) { SC_THREAD(run); }
    void pulse_during_request() { request.notify(sc_core::SC_ZERO_TIME); }
    void run() {
        reset.write(false);
        while (true) {
            wait(request);
            wait(15, sc_core::SC_NS);
            reset.write(true);
            wait(10, sc_core::SC_NS);
            reset.write(false);
        }
    }
};

SC_MODULE(AdapterDriver) {
    sc_core::sc_port<sayac::BusTargetIf> target;
    sc_core::sc_out<bool> done;
    sc_core::sc_in<bool> reset;
    FakeLegacyTarget& legacy;
    ResetController& reset_controller;

    SC_HAS_PROCESS(AdapterDriver);
    AdapterDriver(sc_core::sc_module_name name,
                  FakeLegacyTarget& legacy_target,
                  ResetController& controller)
        : sc_core::sc_module(name),
          legacy(legacy_target),
          reset_controller(controller) {
        SC_THREAD(run);
    }

private:
    sayac::BusTransaction access(sayac::BusCommand command,
                                 std::uint32_t address,
                                 std::uint16_t data = 0) {
        sayac::BusTransaction transaction;
        transaction.local_address = address;
        transaction.command = command;
        transaction.data = data;
        target->transport_local(transaction);
        wait(sc_core::SC_ZERO_TIME);
        if (!legacy.request_is_idle()) {
            SC_REPORT_ERROR(name(), "adapter did not restore idle signals");
        }
        return transaction;
    }

    void require_ok(const sayac::BusTransaction& transaction,
                    const char* operation) {
        if (transaction.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), operation);
        }
    }

    void run() {
        done.write(false);
        wait(1, sc_core::SC_NS);

        require_ok(access(sayac::BusCommand::Write, 2U, 0x55AAU),
                   "delayed legacy write failed");
        const auto read = access(sayac::BusCommand::Read, 2U);
        require_ok(read, "legacy read failed");
        if (read.data != 0x55AAU) {
            SC_REPORT_ERROR(name(), "legacy read returned wrong value");
        }

        const auto timeout = access(sayac::BusCommand::Read, 7U);
        if (timeout.response != sayac::BusResponse::Timeout) {
            SC_REPORT_ERROR(name(), "legacy timeout was not propagated");
        }

        reset_controller.pulse_during_request();
        const auto reset_result = access(sayac::BusCommand::Read, 6U);
        if (reset_result.response != sayac::BusResponse::Reset) {
            SC_REPORT_ERROR(name(), "reset during request was not propagated");
        }
        if (reset.read()) {
            wait(reset.negedge_event());
        }

        require_ok(access(sayac::BusCommand::Write, 3U, 0x1111U),
                   "first back-to-back transaction failed");
        require_ok(access(sayac::BusCommand::Write, 4U, 0x2222U),
                   "second back-to-back transaction failed");
        if (access(sayac::BusCommand::Read, 3U).data != 0x1111U ||
            access(sayac::BusCommand::Read, 4U).data != 0x2222U) {
            SC_REPORT_ERROR(name(), "back-to-back data mismatch");
        }
        done.write(true);
    }
};

}  // namespace

int sc_main(int, char**) {
    sc_core::sc_signal<sc_dt::sc_logic> clk;
    sc_core::sc_signal<bool> reset;
    sc_core::sc_signal<bool> done;

    LogicClock clock("clock");
    clock.clk(clk);
    ResetController reset_controller("reset_controller");
    reset_controller.reset(reset);

    sayac::LegacyTargetChannel<16> adapter("adapter", 4U);
    adapter.clk(clk);
    adapter.reset(reset);
    FakeLegacyTarget legacy("legacy");
    legacy.clk(clk);
    adapter.bind_legacy_target(
        legacy.chip_select, legacy.address, legacy.write_data,
        legacy.read_data, legacy.write_enable, legacy.read_enable,
        legacy.ready);

    AdapterDriver driver("driver", legacy, reset_controller);
    driver.target(adapter.target_export);
    driver.done(done);
    driver.reset(reset);

    sc_core::sc_start(1, sc_core::SC_US);
    if (!done.read()) {
        throw std::runtime_error("legacy hierarchical-channel test timed out");
    }
    return 0;
}
