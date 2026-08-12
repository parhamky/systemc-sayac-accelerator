#include <cstdint>
#include <stdexcept>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "FIR.h"

namespace {

SC_MODULE(FirTargetDriver) {
    sc_core::sc_port<sayac::BusTargetIf> target;
    sc_core::sc_fifo_out<final_project::sample_t> samples_in;
    sc_core::sc_fifo_in<final_project::sample_t> samples_out;
    sc_core::sc_in<bool> interrupt;
    sc_core::sc_out<bool> done;

    SC_CTOR(FirTargetDriver) { SC_THREAD(run); }

private:
    void write(std::uint32_t address, std::uint16_t value) {
        sayac::BusTransaction transaction;
        transaction.local_address = address;
        transaction.command = sayac::BusCommand::Write;
        transaction.data = value;
        target->transport_local(transaction);
        if (transaction.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "FIR register write failed");
        }
    }

    std::uint16_t read(std::uint32_t address) {
        sayac::BusTransaction transaction;
        transaction.local_address = address;
        transaction.command = sayac::BusCommand::Read;
        target->transport_local(transaction);
        if (transaction.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "FIR register read failed");
        }
        return transaction.data;
    }

    void run() {
        done.write(false);
        write(final_project::fir_register::kCoefficientBase, 32767U);
        write(final_project::fir_register::kSampleCount, 1U);
        samples_in.write(32767);
        write(final_project::fir_register::kControl, 1U);
        wait(interrupt.posedge_event());
        if (samples_out.read() != 32766 ||
            read(final_project::fir_register::kStatus) !=
                (final_project::fir_register::kStatusDone |
                 final_project::fir_register::kStatusIrqPending) ||
            !interrupt.read()) {
            SC_REPORT_ERROR(name(), "FIR target result/status is incorrect");
        }
        write(final_project::fir_register::kStatus,
              final_project::fir_register::kStatusIrqPending);
        wait(interrupt.negedge_event());

        sayac::BusTransaction invalid;
        invalid.local_address = 3U;
        invalid.command = sayac::BusCommand::Read;
        target->transport_local(invalid);
        if (invalid.response != sayac::BusResponse::InvalidAccess) {
            SC_REPORT_ERROR(name(), "FIR invalid register was accepted");
        }
        done.write(true);
    }
};

}  // namespace

int sc_main(int, char**) {
    sc_core::sc_clock clk("clk", 10, sc_core::SC_NS);
    sc_core::sc_signal<bool> reset;
    sc_core::sc_signal<bool> interrupt;
    sc_core::sc_signal<bool> done;
    sc_core::sc_fifo<final_project::sample_t> input_fifo("input_fifo", 4);
    sc_core::sc_fifo<final_project::sample_t> output_fifo("output_fifo", 4);

    sayac::FIR target("target");
    target.clk(clk);
    target.reset(reset);
    target.samples_in(input_fifo);
    target.samples_out(output_fifo);
    target.interrupt(interrupt);

    FirTargetDriver driver("driver");
    driver.target(target.target_export);
    driver.samples_in(input_fifo);
    driver.samples_out(output_fifo);
    driver.interrupt(interrupt);
    driver.done(done);

    reset.write(false);
    sc_core::sc_start(100, sc_core::SC_NS);
    if (!done.read()) {
        throw std::runtime_error("FIR register target test timed out");
    }
    return 0;
}
