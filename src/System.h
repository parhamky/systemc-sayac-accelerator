#ifndef SAYAC_SYSTEM_H
#define SAYAC_SYSTEM_H

#include <cstddef>
#include <systemc.h>

#include "DummyProcessor.h"
#include "FIR.h"
#include "FIRDMA.h"
#include "LegacyInitiatorChannel.h"
#include "LegacyTargetChannel.h"
#include "SharedBusChannel.h"
#include "address_map.hpp"
#include "bus_types.hpp"
#include "internal/channel_memory_target.hpp"

// Existing SAYAC peripherals remain behind hierarchical channels with
// RTL-style interfaces.
#include "DMA.cpp"
#include "MatMulAcc.cpp"
#include "PICWrapper.h"

namespace sayac {

/*
 * System (Assignment Part 5)
 *
 * The one final Phase 3 top level. It composes the bracketed processor,
 * SharedBusChannel, native RAM/FIR/FIR-DMA targets, original SAYAC devices,
 * SystemC FIFOs, interrupts, and hierarchical legacy adapters. Selecting a
 * C workload changes processor software only; the SoC topology stays fixed.
 */
SC_MODULE(System) {
    sc_core::sc_in<bool> clk;
    sc_core::sc_in<bool> reset;

    SharedBusChannel bus;
    TransactionMonitor bus_monitor;
    ChannelMemoryTarget memory;
    MatMulAcc<16> mma;
    DMA legacy_dma;
    PICWrapper pic;
    FIRDMAInitiator fir_dma_initiator;
    FIRDMA fir_dma;
    FIR fir;
    DummyProcessor processor;

    LegacyTargetChannel<16> mma_channel;
    LegacyTargetChannel<16> legacy_dma_target_channel;
    LegacyTargetChannel<16> pic_channel;
    LegacyInitiatorChannel<16> legacy_dma_initiator_channel;

    sc_core::sc_fifo<final_project::sample_t> fir_dma_to_fir;
    sc_core::sc_fifo<final_project::sample_t> fir_to_fir_dma;

    SC_HAS_PROCESS(System);

    System(sc_core::sc_module_name name,
           ProcessorWorkload workload,
           std::size_t input_samples,
           bool run_legacy_before_filter = false)
        : sc_core::sc_module(name),
          bus("shared_bus",
              final_project::kChannelInitiatorCount,
              final_project::kChannelTargetCount,
              kPhase3AddressRegions),
          bus_monitor("bus_monitor"),
          memory("memory", final_project::kMemoryWords),
          mma("mma"),
          legacy_dma("legacy_dma"),
          pic("pic"),
          fir_dma_initiator("fir_dma_initiator",
                            final_project::kChannelFirDmaInitiator),
          fir_dma("fir_dma"),
          fir("fir"),
          processor("processor",
                    workload,
                    input_samples,
                    final_project::kChannelProcessorInitiator,
                    run_legacy_before_filter),
          mma_channel("mma_channel"),
          legacy_dma_target_channel("legacy_dma_target_channel"),
          pic_channel("pic_channel"),
          legacy_dma_initiator_channel(
              "legacy_dma_initiator_channel",
              final_project::kChannelLegacyDmaInitiator),
          fir_dma_to_fir("fir_dma_to_fir",
                         static_cast<int>(final_project::kFifoDepth)),
          fir_to_fir_dma("fir_to_fir_dma",
                         static_cast<int>(final_project::kFifoDepth)) {
        SC_METHOD(bridge_clock);
        sensitive << clk;

        bind_abstract_bus();
        bind_legacy_peripherals();
        bind_fir_path();
        bind_processor();
    }

    bool legacy_workload_completed() const {
        return processor.legacy_workload_completed();
    }

    std::size_t pic_acknowledgements() const {
        return processor.pic_acknowledgements();
    }

private:
    sc_core::sc_signal<sc_dt::sc_logic> legacy_clk_;
    sc_core::sc_signal<sc_dt::sc_lv<16>> dma_mma_address_;
    sc_core::sc_signal<sc_dt::sc_lv<16>> dma_mma_input_;
    sc_core::sc_signal<sc_dt::sc_lv<16>> dma_mma_output_;
    sc_core::sc_signal<sc_dt::sc_logic> dma_mma_write_;
    sc_core::sc_signal<sc_dt::sc_logic> dma_mma_read_;
    sc_core::sc_signal<sc_dt::sc_logic> dma_interrupt_;
    sc_core::sc_signal<sc_dt::sc_logic> mma_interrupt_;
    sc_core::sc_signal<sc_dt::sc_logic> pic_interrupt_;
    sc_core::sc_signal<sc_dt::sc_logic> inta_bar_;
    sc_core::sc_signal<bool> fir_dma_interrupt_;
    sc_core::sc_signal<bool> fir_interrupt_;
    sc_core::sc_signal<bool> processor_done_;

    void bridge_clock() {
        legacy_clk_.write(clk.read() ? sc_dt::SC_LOGIC_1
                                     : sc_dt::SC_LOGIC_0);
    }

    void bind_abstract_bus() {
        bus.reset(reset);
        bus.monitor(bus_monitor.monitor_export);
        bus.target_ports[final_project::kChannelMemoryTarget](
            memory.target_export);
        bus.target_ports[final_project::kChannelMmaTarget](
            mma_channel.target_export);
        bus.target_ports[final_project::kChannelLegacyDmaTarget](
            legacy_dma_target_channel.target_export);
        bus.target_ports[final_project::kChannelPicTarget](
            pic_channel.target_export);
        bus.target_ports[final_project::kChannelFirDmaTarget](
            fir_dma.target_export);
        bus.target_ports[final_project::kChannelFirTarget](
            fir.target_export);

        fir_dma_initiator.bus(bus.transport_export);
        legacy_dma_initiator_channel.bus(bus.transport_export);
        processor.bus(bus.transport_export);
    }

    void bind_legacy_peripherals() {
        mma.clk(legacy_clk_);
        mma.dmaAddr(dma_mma_address_);
        mma.dmaIn(dma_mma_input_);
        mma.dmaOut(dma_mma_output_);
        mma.dmaWR(dma_mma_write_);
        mma.dmaRD(dma_mma_read_);
        mma.interrupt(mma_interrupt_);
        mma_channel.clk(legacy_clk_);
        mma_channel.reset(reset);
        mma_channel.bind_legacy_target(
            mma.t_cs, mma.t_addr, mma.t_in, mma.t_out,
            mma.t_wr, mma.t_rd, mma.t_ready);

        legacy_dma.clk(legacy_clk_);
        legacy_dma.mmaAddr(dma_mma_address_);
        legacy_dma.mmaIn(dma_mma_input_);
        legacy_dma.mmaOut(dma_mma_output_);
        legacy_dma.mmaWR(dma_mma_write_);
        legacy_dma.mmaRD(dma_mma_read_);
        legacy_dma.interrupt(dma_interrupt_);
        legacy_dma_target_channel.clk(legacy_clk_);
        legacy_dma_target_channel.reset(reset);
        legacy_dma_target_channel.bind_legacy_target(
            legacy_dma.t_cs, legacy_dma.t_addr, legacy_dma.t_in,
            legacy_dma.t_out, legacy_dma.t_wr, legacy_dma.t_rd,
            legacy_dma.t_ready);
        legacy_dma_initiator_channel.clk(legacy_clk_);
        legacy_dma_initiator_channel.reset(reset);
        legacy_dma_initiator_channel.bind_legacy_initiator(
            legacy_dma.i_addr, legacy_dma.i_in, legacy_dma.i_out,
            legacy_dma.i_wr, legacy_dma.i_rd, legacy_dma.i_ready);

        pic.clk(legacy_clk_);
        pic.dmaInterrupt(dma_interrupt_);
        pic.mmaInterrupt(mma_interrupt_);
        pic.INTA_bar(inta_bar_);
        pic.INT(pic_interrupt_);
        pic_channel.clk(legacy_clk_);
        pic_channel.reset(reset);
        pic_channel.bind_legacy_target(
            pic.t_cs, pic.t_addr, pic.t_in, pic.t_out,
            pic.t_wr, pic.t_rd, pic.t_ready);
    }

    void bind_fir_path() {
        fir_dma.clk(clk);
        fir_dma.reset(reset);
        fir_dma.memory(fir_dma_initiator.memory_export);
        fir_dma.samples_to_fir(fir_dma_to_fir);
        fir_dma.samples_from_fir(fir_to_fir_dma);
        fir_dma.interrupt(fir_dma_interrupt_);

        fir.clk(clk);
        fir.reset(reset);
        fir.samples_in(fir_dma_to_fir);
        fir.samples_out(fir_to_fir_dma);
        fir.interrupt(fir_interrupt_);
    }

    void bind_processor() {
        processor.clk(clk);
        processor.reset(reset);
        processor.intr_dma(dma_interrupt_);
        processor.intr_mma(mma_interrupt_);
        processor.intr_pic(pic_interrupt_);
        processor.inta_bar(inta_bar_);
        processor.intr_fir_dma(fir_dma_interrupt_);
        processor.intr_fir(fir_interrupt_);
        processor.done(processor_done_);
    }
};

}  // namespace sayac

#endif
