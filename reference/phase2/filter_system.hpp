#ifndef FINAL_WIRED_FILTER_SYSTEM_HPP
#define FINAL_WIRED_FILTER_SYSTEM_HPP

#include <cstddef>
#include <memory>
#include <systemc.h>

#include "bus_types.hpp"
#include "filter_processor.hpp"
#include "fir_accelerator.hpp"
#include "fir_dma.hpp"
#include "sayac_bus_adapters.hpp"
#include "sayac_platform.hpp"

namespace final_project {

/*
 * WiredFilterSystem (Assignment Parts 1-4)
 *
 * The supplied SAYAC Bus is the active Phase 2 interconnect. Signal adapters
 * connect the processor bracket and FIR subsystem without changing the bus or
 * its arbiter.
 */
SC_MODULE(WiredFilterSystem) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    std::unique_ptr<SayacPlatform> sayac;
    std::unique_ptr<FirAccelerator> fir;
    std::unique_ptr<FirDmaController> fir_dma;
    std::unique_ptr<FilterProcessor> processor;
    std::unique_ptr<SayacInitiatorAdapter> processor_adapter;
    std::unique_ptr<SayacInitiatorAdapter> fir_dma_initiator_adapter;
    std::unique_ptr<SayacTargetAdapter> fir_target_adapter;
    std::unique_ptr<SayacTargetAdapter> fir_dma_target_adapter;

    ::Bus<16, kInitiatorCount, kTargetCount>* bus = nullptr;
    ::Memory<16>* memory = nullptr;
    ::MatMulAcc<16>* mma = nullptr;
    ::DMA* legacy_dma = nullptr;
    ::PICWrapper* pic = nullptr;

    sc_fifo<sample_t> fir_dma_to_fir;
    sc_fifo<sample_t> fir_to_fir_dma;
    sc_signal<bool> processor_done;

    SC_HAS_PROCESS(WiredFilterSystem);

    WiredFilterSystem(sc_module_name name, std::size_t input_samples,
                      bool run_legacy_before_fir = false)
        : sc_module(name),
          fir_dma_to_fir("fir_dma_to_fir", static_cast<int>(kFifoDepth)),
          fir_to_fir_dma("fir_to_fir_dma", static_cast<int>(kFifoDepth)) {
        sayac = std::make_unique<SayacPlatform>("sayac");
        sayac->clk(clk);
        bus = sayac->bus;
        memory = sayac->memory;
        mma = sayac->mma;
        legacy_dma = sayac->legacy_dma;
        pic = sayac->pic;

        bind_fir_path();

        processor = std::make_unique<FilterProcessor>(
            "processor", input_samples, run_legacy_before_fir);
        processor->clk(clk);
        processor->i_addr(processor_addr_);
        processor->i_rdata(processor_rdata_);
        processor->i_wdata(processor_wdata_);
        processor->i_read(processor_read_);
        processor->i_write(processor_write_);
        processor->i_ready(processor_ready_);
        processor->fir_dma_interrupt(fir_dma_interrupt_);
        processor->fir_interrupt(fir_interrupt_);
        processor->legacy_dma_interrupt(sayac->dma_interrupt);
        processor->mma_interrupt(sayac->mma_interrupt);
        processor->pic_interrupt(sayac->pic_interrupt);
        processor->inta_bar(sayac->inta_bar);
        processor->done(processor_done);

        processor_adapter =
            std::make_unique<SayacInitiatorAdapter>("processor_adapter");
        bind_initiator_adapter(
            *processor_adapter, processor_addr_, processor_rdata_,
            processor_wdata_, processor_read_, processor_write_,
            processor_ready_, kProcessorInitiator);
    }

private:
    sc_signal<address_signal_t> processor_addr_;
    sc_signal<data_signal_t> processor_rdata_;
    sc_signal<data_signal_t> processor_wdata_;
    sc_signal<bool> processor_read_;
    sc_signal<bool> processor_write_;
    sc_signal<bool> processor_ready_;

    sc_signal<address_signal_t> fir_dma_i_addr_;
    sc_signal<data_signal_t> fir_dma_i_rdata_;
    sc_signal<data_signal_t> fir_dma_i_wdata_;
    sc_signal<bool> fir_dma_i_read_;
    sc_signal<bool> fir_dma_i_write_;
    sc_signal<bool> fir_dma_i_ready_;

    sc_signal<bool> fir_select_;
    sc_signal<address_signal_t> fir_addr_;
    sc_signal<data_signal_t> fir_wdata_;
    sc_signal<data_signal_t> fir_rdata_;
    sc_signal<bool> fir_read_;
    sc_signal<bool> fir_write_;
    sc_signal<bool> fir_ready_;

    sc_signal<bool> fir_dma_select_;
    sc_signal<address_signal_t> fir_dma_addr_;
    sc_signal<data_signal_t> fir_dma_wdata_;
    sc_signal<data_signal_t> fir_dma_rdata_;
    sc_signal<bool> fir_dma_read_;
    sc_signal<bool> fir_dma_write_;
    sc_signal<bool> fir_dma_ready_;
    sc_signal<bool> fir_dma_interrupt_;
    sc_signal<bool> fir_interrupt_;

    void bind_fir_path() {
        fir = std::make_unique<FirAccelerator>("fir");
        fir->clk(clk);
        fir->reset(reset);
        fir->select(fir_select_);
        fir->addr(fir_addr_);
        fir->wdata(fir_wdata_);
        fir->rdata(fir_rdata_);
        fir->read(fir_read_);
        fir->write(fir_write_);
        fir->ready(fir_ready_);
        fir->samples_in(fir_dma_to_fir);
        fir->samples_out(fir_to_fir_dma);
        fir->interrupt(fir_interrupt_);

        fir_target_adapter =
            std::make_unique<SayacTargetAdapter>("fir_target_adapter");
        bind_target_adapter(
            *fir_target_adapter, fir_select_, fir_addr_, fir_wdata_,
            fir_rdata_, fir_read_, fir_write_, fir_ready_, kFirTarget);

        fir_dma = std::make_unique<FirDmaController>("fir_dma");
        fir_dma->clk(clk);
        fir_dma->reset(reset);
        fir_dma->i_addr(fir_dma_i_addr_);
        fir_dma->i_rdata(fir_dma_i_rdata_);
        fir_dma->i_wdata(fir_dma_i_wdata_);
        fir_dma->i_read(fir_dma_i_read_);
        fir_dma->i_write(fir_dma_i_write_);
        fir_dma->i_ready(fir_dma_i_ready_);
        fir_dma->select(fir_dma_select_);
        fir_dma->addr(fir_dma_addr_);
        fir_dma->wdata(fir_dma_wdata_);
        fir_dma->rdata(fir_dma_rdata_);
        fir_dma->read(fir_dma_read_);
        fir_dma->write(fir_dma_write_);
        fir_dma->ready(fir_dma_ready_);
        fir_dma->samples_to_fir(fir_dma_to_fir);
        fir_dma->samples_from_fir(fir_to_fir_dma);
        fir_dma->interrupt(fir_dma_interrupt_);

        fir_dma_initiator_adapter = std::make_unique<SayacInitiatorAdapter>(
            "fir_dma_initiator_adapter");
        bind_initiator_adapter(
            *fir_dma_initiator_adapter, fir_dma_i_addr_, fir_dma_i_rdata_,
            fir_dma_i_wdata_, fir_dma_i_read_, fir_dma_i_write_,
            fir_dma_i_ready_, kFirDmaInitiator);

        fir_dma_target_adapter =
            std::make_unique<SayacTargetAdapter>("fir_dma_target_adapter");
        bind_target_adapter(
            *fir_dma_target_adapter, fir_dma_select_, fir_dma_addr_,
            fir_dma_wdata_, fir_dma_rdata_, fir_dma_read_, fir_dma_write_,
            fir_dma_ready_, kFirDmaTarget);
    }

    void bind_initiator_adapter(
        SayacInitiatorAdapter& adapter,
        sc_signal<address_signal_t>& addr,
        sc_signal<data_signal_t>& rdata,
        sc_signal<data_signal_t>& wdata,
        sc_signal<bool>& read,
        sc_signal<bool>& write,
        sc_signal<bool>& ready,
        int slot) {
        adapter.addr(addr);
        adapter.rdata(rdata);
        adapter.wdata(wdata);
        adapter.read(read);
        adapter.write(write);
        adapter.ready(ready);
        adapter.i_addr(sayac->i_addr[slot]);
        adapter.i_in(sayac->i_in[slot]);
        adapter.i_out(sayac->i_out[slot]);
        adapter.i_rd(sayac->i_rd[slot]);
        adapter.i_wr(sayac->i_wr[slot]);
        adapter.i_ready(sayac->i_ready[slot]);
    }

    void bind_target_adapter(
        SayacTargetAdapter& adapter,
        sc_signal<bool>& select,
        sc_signal<address_signal_t>& addr,
        sc_signal<data_signal_t>& wdata,
        sc_signal<data_signal_t>& rdata,
        sc_signal<bool>& read,
        sc_signal<bool>& write,
        sc_signal<bool>& ready,
        int slot) {
        adapter.t_cs(sayac->t_cs[slot]);
        adapter.t_addr(sayac->t_addr[slot]);
        adapter.t_in(sayac->t_in[slot]);
        adapter.t_out(sayac->t_out[slot]);
        adapter.t_wr(sayac->t_wr[slot]);
        adapter.t_rd(sayac->t_rd[slot]);
        adapter.t_ready(sayac->t_ready[slot]);
        adapter.select(select);
        adapter.addr(addr);
        adapter.wdata(wdata);
        adapter.rdata(rdata);
        adapter.read(read);
        adapter.write(write);
        adapter.ready(ready);
    }
};

}  // namespace final_project

#endif
