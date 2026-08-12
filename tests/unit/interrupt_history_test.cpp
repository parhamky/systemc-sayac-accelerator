#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "FIRDMA.h"
#include "FIR.h"

namespace {

class MemoryBus : public sc_core::sc_channel,
                  public sayac::BusTransportIf {
public:
    explicit MemoryBus(sc_core::sc_module_name name)
        : sc_core::sc_channel(name), words_(0x10000U, 0) {}
    void transport(sayac::BusTransaction& transaction) override {
        if (transaction.command == sayac::BusCommand::Read) {
            transaction.data = words_.at(transaction.address);
        } else {
            words_.at(transaction.address) = transaction.data;
        }
        transaction.response = sayac::BusResponse::Ok;
    }
private:
    std::vector<std::uint16_t> words_;
};

SC_MODULE(InterruptHistoryDriver) {
    sc_core::sc_in<bool> clk;
    sc_core::sc_out<bool> reset;
    sc_core::sc_port<sayac::BusTargetIf> fir_registers;
    sc_core::sc_port<sayac::BusTargetIf> dma_registers;
    sc_core::sc_fifo_out<final_project::sample_t> fir_input;
    sc_core::sc_fifo_in<final_project::sample_t> fir_output;
    sc_core::sc_in<bool> fir_interrupt;
    sc_core::sc_in<bool> dma_interrupt;
    sc_core::sc_out<bool> done;
    sayac::FIR& fir;

    SC_HAS_PROCESS(InterruptHistoryDriver);
    InterruptHistoryDriver(sc_core::sc_module_name name,
                           sayac::FIR& fir_target)
        : sc_core::sc_module(name), fir(fir_target) {
        SC_THREAD(run);
    }

private:
    void write(sc_core::sc_port<sayac::BusTargetIf>& target,
               std::uint32_t address,
               std::uint16_t value) {
        sayac::BusTransaction transaction;
        transaction.local_address = address;
        transaction.command = sayac::BusCommand::Write;
        transaction.data = value;
        target->transport_local(transaction);
        if (transaction.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "register write failed");
        }
    }

    std::uint16_t read(sc_core::sc_port<sayac::BusTargetIf>& target,
                       std::uint32_t address) {
        sayac::BusTransaction transaction;
        transaction.local_address = address;
        transaction.command = sayac::BusCommand::Read;
        target->transport_local(transaction);
        if (transaction.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "register read failed");
        }
        return transaction.data;
    }

    void clear_fir_irq() {
        write(fir_registers, final_project::fir_register::kStatus,
              final_project::fir_register::kStatusIrqPending);
        if (fir_interrupt.read()) {
            wait(fir_interrupt.negedge_event());
        }
    }

    void run() {
        done.write(false);
        reset.write(false);
        wait(sc_core::SC_ZERO_TIME);

        // 0.5*x[n] + 0.5*x[n-1] makes history behavior observable.
        write(fir_registers,
              final_project::fir_register::kCoefficientBase, 16384U);
        write(fir_registers,
              final_project::fir_register::kCoefficientBase + 1U, 16384U);
        write(fir_registers, final_project::fir_register::kSampleCount, 1U);
        fir_input.write(1000);
        write(fir_registers, final_project::fir_register::kControl,
              final_project::fir_register::kStart);
        wait(fir_interrupt.posedge_event());
        if (fir_output.read() != 500 || !fir_interrupt.read() ||
            read(fir_registers, final_project::fir_register::kStatus) !=
                (final_project::fir_register::kStatusDone |
                 final_project::fir_register::kStatusIrqPending)) {
            SC_REPORT_ERROR(name(), "FIR completion interrupt is incorrect");
        }

        // A new job is legal while the old level interrupt is uncleared.  The
        // pending bit remains set, and history carries across the chunk edge.
        fir_input.write(1000);
        write(fir_registers, final_project::fir_register::kControl,
              final_project::fir_register::kStart);
        while (fir.processed_chunks() < 2U) {
            wait(clk.posedge_event());
        }
        if (fir_output.read() != 1000 || !fir_interrupt.read()) {
            SC_REPORT_ERROR(name(), "repeated FIR job/history semantics failed");
        }
        clear_fir_irq();

        // CLEAR_HISTORY is self-clearing and may be combined with START.
        fir_input.write(1000);
        write(fir_registers, final_project::fir_register::kControl,
              final_project::fir_register::kStart |
                  final_project::fir_register::kClearHistory);
        wait(fir_interrupt.posedge_event());
        if (fir_output.read() != 500) {
            SC_REPORT_ERROR(name(), "CLEAR_HISTORY did not isolate FIR jobs");
        }
        clear_fir_irq();

        // Reset aborts a FIR operation blocked waiting for more input.
        write(fir_registers, final_project::fir_register::kSampleCount, 4U);
        fir_input.write(200);
        write(fir_registers, final_project::fir_register::kControl,
              final_project::fir_register::kStart);
        wait(15, sc_core::SC_NS);
        reset.write(true);
        wait(sc_core::SC_ZERO_TIME);
        wait(sc_core::SC_ZERO_TIME);
        if (fir_interrupt.read() ||
            read(fir_registers, final_project::fir_register::kStatus) != 0U) {
            SC_REPORT_ERROR(name(), "reset did not abort/clear FIR state");
        }
        reset.write(false);
        wait(sc_core::SC_ZERO_TIME);
        final_project::sample_t discarded = 0;
        while (fir_output.nb_read(discarded)) {
        }

        // FIR DMA reset is tested while it is blocked waiting for FIR output.
        write(dma_registers,
              final_project::fir_dma_register::kBaseAddress, 0x0100U);
        write(dma_registers, final_project::fir_dma_register::kConfig,
              final_project::fir_dma_register::kEnable |
                  final_project::fir_dma_register::kFirToMemory |
                  (1U << 6U) |
                  final_project::fir_dma_register::kInterruptEnable);
        wait(15, sc_core::SC_NS);
        reset.write(true);
        wait(sc_core::SC_ZERO_TIME);
        wait(sc_core::SC_ZERO_TIME);
        if (dma_interrupt.read() ||
            read(dma_registers,
                 final_project::fir_dma_register::kStatus) != 0U ||
            read(dma_registers,
                 final_project::fir_dma_register::kTransferred) != 0U) {
            SC_REPORT_ERROR(name(), "reset did not abort/clear FIR DMA state");
        }
        reset.write(false);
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
    sc_core::sc_fifo<final_project::sample_t> fir_input_fifo(
        "fir_input_fifo", 8);
    sc_core::sc_fifo<final_project::sample_t> fir_output_fifo(
        "fir_output_fifo", 8);
    sc_core::sc_fifo<final_project::sample_t> dma_to_fir(
        "dma_to_fir", 8);
    sc_core::sc_fifo<final_project::sample_t> dma_from_fir(
        "dma_from_fir", 8);

    MemoryBus memory_bus("memory_bus");
    sayac::FIRDMAInitiator initiator(
        "initiator", final_project::kChannelFirDmaInitiator);
    initiator.bus(memory_bus);

    sayac::FIR fir("fir");
    fir.clk(clk);
    fir.reset(reset);
    fir.samples_in(fir_input_fifo);
    fir.samples_out(fir_output_fifo);
    fir.interrupt(fir_interrupt);

    sayac::FIRDMA dma("dma");
    dma.clk(clk);
    dma.reset(reset);
    dma.memory(initiator.memory_export);
    dma.samples_to_fir(dma_to_fir);
    dma.samples_from_fir(dma_from_fir);
    dma.interrupt(dma_interrupt);

    InterruptHistoryDriver driver("driver", fir);
    driver.clk(clk);
    driver.reset(reset);
    driver.fir_registers(fir.target_export);
    driver.dma_registers(dma.target_export);
    driver.fir_input(fir_input_fifo);
    driver.fir_output(fir_output_fifo);
    driver.fir_interrupt(fir_interrupt);
    driver.dma_interrupt(dma_interrupt);
    driver.done(done);

    sc_core::sc_start(1, sc_core::SC_US);
    if (!done.read()) {
        throw std::runtime_error("interrupt/history semantics test timed out");
    }
    return 0;
}
