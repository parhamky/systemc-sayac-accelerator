#include <cstdint>
#include <stdexcept>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "reference/phase2/fir_accelerator.hpp"
#include "reference/phase2/fir_dma.hpp"

namespace {

struct TargetSignals {
    sc_core::sc_signal<bool> select;
    sc_core::sc_signal<final_project::address_signal_t> address;
    sc_core::sc_signal<final_project::data_signal_t> write_data;
    sc_core::sc_signal<final_project::data_signal_t> read_data;
    sc_core::sc_signal<bool> read;
    sc_core::sc_signal<bool> write;
    sc_core::sc_signal<bool> ready;
};

SC_MODULE(WiredContractDriver) {
    sc_core::sc_in<bool> clk;
    sc_core::sc_out<bool> reset;
    sc_core::sc_in<bool> fir_interrupt;
    sc_core::sc_in<bool> dma_interrupt;
    sc_core::sc_fifo_out<final_project::sample_t> fir_input;
    sc_core::sc_fifo_in<final_project::sample_t> fir_output;
    sc_core::sc_out<bool> done;
    TargetSignals& fir_bus;
    TargetSignals& dma_bus;

    SC_HAS_PROCESS(WiredContractDriver);
    WiredContractDriver(sc_core::sc_module_name name,
                        TargetSignals& fir_signals,
                        TargetSignals& dma_signals)
        : sc_core::sc_module(name),
          fir_bus(fir_signals),
          dma_bus(dma_signals) {
        SC_THREAD(run);
    }

private:
    void write_target(TargetSignals& target, std::uint16_t address,
                      std::uint16_t value) {
        target.address.write(address);
        target.write_data.write(static_cast<std::int16_t>(value));
        target.read.write(false);
        target.write.write(true);
        target.select.write(true);
        while (!target.ready.read()) {
            wait(clk.posedge_event());
        }
        target.select.write(false);
        target.write.write(false);
        target.address.write(0);
        target.write_data.write(0);
        do {
            wait(clk.posedge_event());
        } while (target.ready.read());
    }

    std::uint16_t read_target(TargetSignals& target,
                              std::uint16_t address) {
        target.address.write(address);
        target.write.write(false);
        target.read.write(true);
        target.select.write(true);
        while (!target.ready.read()) {
            wait(clk.posedge_event());
        }
        const auto value = static_cast<std::uint16_t>(
            target.read_data.read().to_int());
        target.select.write(false);
        target.read.write(false);
        target.address.write(0);
        do {
            wait(clk.posedge_event());
        } while (target.ready.read());
        return value;
    }

    void clear_bus(TargetSignals& target) {
        target.select.write(false);
        target.address.write(0);
        target.write_data.write(0);
        target.read.write(false);
        target.write.write(false);
    }

    void run() {
        done.write(false);
        clear_bus(fir_bus);
        clear_bus(dma_bus);
        reset.write(true);
        wait(2, sc_core::SC_NS);
        reset.write(false);
        wait(clk.posedge_event());

        write_target(fir_bus,
                     final_project::fir_register::kCoefficientBase, 32767U);
        write_target(fir_bus, final_project::fir_register::kSampleCount, 1U);
        fir_input.write(32767);
        write_target(fir_bus, final_project::fir_register::kControl,
                     final_project::fir_register::kStart);
        while (!fir_interrupt.read()) {
            wait(fir_interrupt.posedge_event());
        }
        if (fir_output.read() != 32766 ||
            read_target(fir_bus, final_project::fir_register::kStatus) !=
                (final_project::fir_register::kStatusDone |
                 final_project::fir_register::kStatusIrqPending)) {
            SC_REPORT_ERROR(name(), "wired FIR contract differs from channel");
        }
        write_target(fir_bus, final_project::fir_register::kStatus,
                     final_project::fir_register::kStatusIrqPending);
        if (fir_interrupt.read()) {
            wait(fir_interrupt.negedge_event());
        }


        // Two words beginning at the final RAM word must fail before any
        // backdoor or initiator-side memory operation can occur.
        write_target(dma_bus,
                     final_project::fir_dma_register::kBaseAddress,
                     static_cast<std::uint16_t>(
                         final_project::kMemoryEnd - 1U));
        write_target(
            dma_bus, final_project::fir_dma_register::kConfig,
            static_cast<std::uint16_t>(
                final_project::fir_dma_register::kEnable |
                (1U << final_project::fir_dma_register::kBurstCountShift) |
                final_project::fir_dma_register::kInterruptEnable));
        while (!dma_interrupt.read()) {
            wait(dma_interrupt.posedge_event());
        }
        if (read_target(dma_bus,
                        final_project::fir_dma_register::kTransferred) != 0U ||
            read_target(dma_bus, final_project::fir_dma_register::kStatus) !=
                (final_project::fir_dma_register::kStatusError |
                 final_project::fir_dma_register::kStatusIrqPending)) {
            SC_REPORT_ERROR(name(),
                            "wired FIR-DMA contract differs from channel");
        }
        write_target(dma_bus, final_project::fir_dma_register::kStatus,
                     final_project::fir_dma_register::kStatusIrqPending);
        if (dma_interrupt.read()) {
            wait(dma_interrupt.negedge_event());
        }
        done.write(true);
    }
};

}  // namespace

int sc_main(int, char**) {
    sc_core::sc_clock clk("clk", 10, sc_core::SC_NS);
    sc_core::sc_signal<bool> reset;
    sc_core::sc_signal<bool> fir_interrupt;
    sc_core::sc_signal<bool> dma_interrupt;
    sc_core::sc_signal<bool> done;
    TargetSignals fir_bus;
    TargetSignals dma_bus;

    sc_core::sc_fifo<final_project::sample_t> fir_input("fir_input", 4);
    sc_core::sc_fifo<final_project::sample_t> fir_output("fir_output", 4);
    sc_core::sc_fifo<final_project::sample_t> dma_to_fir("dma_to_fir", 4);
    sc_core::sc_fifo<final_project::sample_t> dma_from_fir("dma_from_fir", 4);

    final_project::FirAccelerator fir("fir");
    fir.clk(clk);
    fir.reset(reset);
    fir.select(fir_bus.select);
    fir.addr(fir_bus.address);
    fir.wdata(fir_bus.write_data);
    fir.rdata(fir_bus.read_data);
    fir.read(fir_bus.read);
    fir.write(fir_bus.write);
    fir.ready(fir_bus.ready);
    fir.samples_in(fir_input);
    fir.samples_out(fir_output);
    fir.interrupt(fir_interrupt);

    sc_core::sc_signal<final_project::address_signal_t> dma_i_address;
    sc_core::sc_signal<final_project::data_signal_t> dma_i_read_data;
    sc_core::sc_signal<final_project::data_signal_t> dma_i_write_data;
    sc_core::sc_signal<bool> dma_i_read;
    sc_core::sc_signal<bool> dma_i_write;
    sc_core::sc_signal<bool> dma_i_ready;

    final_project::FirDmaController dma("dma");
    dma.clk(clk);
    dma.reset(reset);
    dma.i_addr(dma_i_address);
    dma.i_rdata(dma_i_read_data);
    dma.i_wdata(dma_i_write_data);
    dma.i_read(dma_i_read);
    dma.i_write(dma_i_write);
    dma.i_ready(dma_i_ready);
    dma.select(dma_bus.select);
    dma.addr(dma_bus.address);
    dma.wdata(dma_bus.write_data);
    dma.rdata(dma_bus.read_data);
    dma.read(dma_bus.read);
    dma.write(dma_bus.write);
    dma.ready(dma_bus.ready);
    dma.samples_to_fir(dma_to_fir);
    dma.samples_from_fir(dma_from_fir);
    dma.interrupt(dma_interrupt);

    WiredContractDriver driver("driver", fir_bus, dma_bus);
    driver.clk(clk);
    driver.reset(reset);
    driver.fir_interrupt(fir_interrupt);
    driver.dma_interrupt(dma_interrupt);
    driver.fir_input(fir_input);
    driver.fir_output(fir_output);
    driver.done(done);

    dma_i_read_data.write(0);
    dma_i_ready.write(false);
    sc_core::sc_start(1, sc_core::SC_US);
    if (!done.read()) {
        throw std::runtime_error("wired device contract test timed out");
    }
    return 0;
}
