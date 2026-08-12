#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "FIRDMA.h"

namespace {

class RecordingMemoryBus : public sc_core::sc_channel,
                           public sayac::BusTransportIf {
public:
    explicit RecordingMemoryBus(sc_core::sc_module_name name)
        : sc_core::sc_channel(name), words_(0x10000U, 0) {}

    void transport(sayac::BusTransaction& transaction) override {
        last_initiator = transaction.initiator_id;
        if (transaction.address >= words_.size()) {
            transaction.response = sayac::BusResponse::InvalidAccess;
            return;
        }
        if (transaction.command == sayac::BusCommand::Write) {
            words_[transaction.address] = transaction.data;
        } else {
            transaction.data = words_[transaction.address];
        }
        transaction.response = sayac::BusResponse::Ok;
    }

    std::uint16_t& word(std::size_t address) { return words_.at(address); }
    unsigned last_initiator = 0;

private:
    std::vector<std::uint16_t> words_;
};

SC_MODULE(DmaDriver) {
    sc_core::sc_port<sayac::BusTargetIf> registers;
    sc_core::sc_fifo_in<final_project::sample_t> samples_to_fir;
    sc_core::sc_fifo_out<final_project::sample_t> samples_from_fir;
    sc_core::sc_in<bool> interrupt;
    sc_core::sc_out<bool> done;
    RecordingMemoryBus& memory_bus;

    SC_HAS_PROCESS(DmaDriver);

    DmaDriver(sc_core::sc_module_name name, RecordingMemoryBus& memory)
        : sc_core::sc_module(name), memory_bus(memory) {
        SC_THREAD(run);
    }

private:
    static constexpr std::uint16_t kEnable = 1U;
    static constexpr std::uint16_t kFirToMemory = 1U << 1U;
    static constexpr std::uint16_t kInterruptEnable = 1U << 15U;

    void write(std::uint32_t address, std::uint16_t value) {
        sayac::BusTransaction transaction;
        transaction.local_address = address;
        transaction.command = sayac::BusCommand::Write;
        transaction.data = value;
        registers->transport_local(transaction);
        if (transaction.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "DMA register write failed");
        }
    }

    std::uint16_t read(std::uint32_t address) {
        sayac::BusTransaction transaction;
        transaction.local_address = address;
        transaction.command = sayac::BusCommand::Read;
        registers->transport_local(transaction);
        if (transaction.response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "DMA register read failed");
        }
        return transaction.data;
    }

    void wait_for_interrupt() {
        wait(interrupt.posedge_event());
    }

    void acknowledge_interrupt() {
        write(final_project::fir_dma_register::kStatus,
              final_project::fir_dma_register::kStatusIrqPending);
        wait(interrupt.negedge_event());
    }

    void run() {
        done.write(false);
        wait(sc_core::SC_ZERO_TIME);
        memory_bus.word(0x0100U) = 11U;
        memory_bus.word(0x0101U) = 22U;

        write(final_project::fir_dma_register::kBaseAddress, 0x0100U);
        write(final_project::fir_dma_register::kConfig,
              static_cast<std::uint16_t>(
                  kEnable | (1U << 6U) | kInterruptEnable));
        wait_for_interrupt();
        if (samples_to_fir.read() != 11 || samples_to_fir.read() != 22 ||
            read(final_project::fir_dma_register::kTransferred) != 2U ||
            read(final_project::fir_dma_register::kStatus) !=
                (final_project::fir_dma_register::kStatusDone |
                 final_project::fir_dma_register::kStatusIrqPending) ||
            !interrupt.read()) {
            SC_REPORT_ERROR(name(), "RAM-to-FIR DMA transfer failed");
        }
        acknowledge_interrupt();

        samples_from_fir.write(-31);
        samples_from_fir.write(44);
        write(final_project::fir_dma_register::kBaseAddress, 0x0120U);
        write(final_project::fir_dma_register::kConfig,
              static_cast<std::uint16_t>(
                  kEnable | kFirToMemory | (1U << 6U) | kInterruptEnable));
        wait_for_interrupt();
        if (static_cast<std::int16_t>(memory_bus.word(0x0120U)) != -31 ||
            memory_bus.word(0x0121U) != 44U ||
            read(final_project::fir_dma_register::kStatus) !=
                (final_project::fir_dma_register::kStatusDone |
                 final_project::fir_dma_register::kStatusFirToMemory |
                 final_project::fir_dma_register::kStatusIrqPending) ||
            memory_bus.last_initiator !=
                final_project::kChannelFirDmaInitiator) {
            SC_REPORT_ERROR(name(), "FIR-to-RAM DMA transfer failed");
        }
        acknowledge_interrupt();

        write(final_project::fir_dma_register::kBaseAddress,
              static_cast<std::uint16_t>(final_project::kMemoryEnd - 1U));
        write(final_project::fir_dma_register::kConfig,
              static_cast<std::uint16_t>(
                  kEnable | (1U << 6U) | kInterruptEnable));
        wait_for_interrupt();
        if (read(final_project::fir_dma_register::kTransferred) != 0U ||
            read(final_project::fir_dma_register::kStatus) !=
                (final_project::fir_dma_register::kStatusError |
                 final_project::fir_dma_register::kStatusIrqPending)) {
            SC_REPORT_ERROR(name(),
                            "FIR DMA accepted a range outside SAYAC RAM");
        }
        acknowledge_interrupt();
        done.write(true);
    }
};

}  // namespace

int sc_main(int, char**) {
    sc_core::sc_clock clk("clk", 10, sc_core::SC_NS);
    sc_core::sc_signal<bool> reset;
    sc_core::sc_signal<bool> interrupt;
    sc_core::sc_signal<bool> done;
    sc_core::sc_fifo<final_project::sample_t> to_fir("to_fir", 4);
    sc_core::sc_fifo<final_project::sample_t> from_fir("from_fir", 4);

    RecordingMemoryBus memory_bus("memory_bus");
    sayac::FIRDMAInitiator initiator(
        "initiator", final_project::kChannelFirDmaInitiator);
    initiator.bus(memory_bus);

    sayac::FIRDMA target("target");
    target.clk(clk);
    target.reset(reset);
    target.memory(initiator.memory_export);
    target.samples_to_fir(to_fir);
    target.samples_from_fir(from_fir);
    target.interrupt(interrupt);

    DmaDriver driver("driver", memory_bus);
    driver.registers(target.target_export);
    driver.samples_to_fir(to_fir);
    driver.samples_from_fir(from_fir);
    driver.interrupt(interrupt);
    driver.done(done);

    reset.write(false);
    sc_core::sc_start(200, sc_core::SC_NS);
    if (!done.read()) {
        throw std::runtime_error("FIR DMA component test timed out");
    }
    return 0;
}
