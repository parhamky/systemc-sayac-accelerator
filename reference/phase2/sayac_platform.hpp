#ifndef FINAL_SAYAC_PLATFORM_HPP
#define FINAL_SAYAC_PLATFORM_HPP

#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"

#include "Bus.h"
#include "DMA.cpp"
#include "MatMulAcc.cpp"
#include "Memory.h"
#include "PICWrapper.h"

namespace final_project {

/*
 * SayacPlatform (Assignment Part 3, Phase 2)
 *
 * The supplied signal-level SAYAC Bus is instantiated directly with three
 * initiators and six targets. Its arbiter and one-word transaction protocol
 * are unchanged.
 */
SC_MODULE(SayacPlatform) {
    sc_in<bool> clk;

    ::Bus<16, kInitiatorCount, kTargetCount>* bus = nullptr;
    ::Memory<16>* memory = nullptr;
    ::MatMulAcc<16>* mma = nullptr;
    ::DMA* legacy_dma = nullptr;
    ::PICWrapper* pic = nullptr;

    sc_signal<sc_logic> sayac_clk;
    sc_signal<sc_lv<16>> i_addr[kInitiatorCount];
    sc_signal<sc_lv<16>> i_in[kInitiatorCount];
    sc_signal<sc_lv<16>> i_out[kInitiatorCount];
    sc_signal<sc_logic> i_wr[kInitiatorCount];
    sc_signal<sc_logic> i_rd[kInitiatorCount];
    sc_signal<sc_logic> i_ready[kInitiatorCount];

    sc_signal<sc_logic> t_cs[kTargetCount];
    sc_signal<sc_lv<16>> t_addr[kTargetCount];
    sc_signal<sc_lv<16>> t_in[kTargetCount];
    sc_signal<sc_lv<16>> t_out[kTargetCount];
    sc_signal<sc_logic> t_wr[kTargetCount];
    sc_signal<sc_logic> t_rd[kTargetCount];
    sc_signal<sc_logic> t_ready[kTargetCount];

    sc_signal<sc_lv<16>> dma_mma_address;
    sc_signal<sc_lv<16>> dma_mma_input;
    sc_signal<sc_lv<16>> dma_mma_output;
    sc_signal<sc_logic> dma_mma_write;
    sc_signal<sc_logic> dma_mma_read;
    sc_signal<sc_logic> dma_interrupt;
    sc_signal<sc_logic> mma_interrupt;
    sc_signal<sc_logic> pic_interrupt;
    sc_signal<sc_logic> inta_bar;

    SC_CTOR(SayacPlatform) {
        SC_METHOD(mirror_clock);
        sensitive << clk;

        bus = new ::Bus<16, kInitiatorCount, kTargetCount>("sayac_bus");
        bus->clk(sayac_clk);
        for (int initiator = 0; initiator < kInitiatorCount; ++initiator) {
            bus->i_addr[initiator](i_addr[initiator]);
            bus->i_in[initiator](i_in[initiator]);
            bus->i_out[initiator](i_out[initiator]);
            bus->i_wr[initiator](i_wr[initiator]);
            bus->i_rd[initiator](i_rd[initiator]);
            bus->i_ready[initiator](i_ready[initiator]);
        }
        for (int target = 0; target < kTargetCount; ++target) {
            bus->t_cs[target](t_cs[target]);
            bus->t_addr[target](t_addr[target]);
            bus->t_in[target](t_in[target]);
            bus->t_out[target](t_out[target]);
            bus->t_wr[target](t_wr[target]);
            bus->t_rd[target](t_rd[target]);
            bus->t_ready[target](t_ready[target]);
        }

        set_range(kMemoryTarget, kMemoryBase, kMemoryWords);
        set_range(kMmaTarget, kMmaBase, kMmaRange);
        set_range(kLegacyDmaTarget, kLegacyDmaBase, kLegacyDmaRange);
        set_range(kPicTarget, kPicBase, kPicRange);
        set_range(kFirDmaTarget, kFirDmaBase, kFirDmaRange);
        set_range(kFirTarget, kFirBase, kFirRange);

        memory = new ::Memory<16>("memory", kMemoryWords);
        memory->clk(sayac_clk);
        bind_target(memory, kMemoryTarget);

        mma = new ::MatMulAcc<16>("mma");
        mma->clk(sayac_clk);
        mma->dmaAddr(dma_mma_address);
        mma->dmaIn(dma_mma_input);
        mma->dmaOut(dma_mma_output);
        mma->dmaWR(dma_mma_write);
        mma->dmaRD(dma_mma_read);
        mma->interrupt(mma_interrupt);
        bind_target(mma, kMmaTarget);

        legacy_dma = new ::DMA("legacy_dma");
        legacy_dma->clk(sayac_clk);
        legacy_dma->mmaAddr(dma_mma_address);
        legacy_dma->mmaIn(dma_mma_input);
        legacy_dma->mmaOut(dma_mma_output);
        legacy_dma->mmaWR(dma_mma_write);
        legacy_dma->mmaRD(dma_mma_read);
        legacy_dma->interrupt(dma_interrupt);
        legacy_dma->i_addr(i_addr[kLegacyDmaInitiator]);
        legacy_dma->i_in(i_in[kLegacyDmaInitiator]);
        legacy_dma->i_out(i_out[kLegacyDmaInitiator]);
        legacy_dma->i_wr(i_wr[kLegacyDmaInitiator]);
        legacy_dma->i_rd(i_rd[kLegacyDmaInitiator]);
        legacy_dma->i_ready(i_ready[kLegacyDmaInitiator]);
        bind_target(legacy_dma, kLegacyDmaTarget);

        pic = new ::PICWrapper("pic");
        pic->clk(sayac_clk);
        pic->dmaInterrupt(dma_interrupt);
        pic->mmaInterrupt(mma_interrupt);
        pic->INTA_bar(inta_bar);
        pic->INT(pic_interrupt);
        bind_target(pic, kPicTarget);
        inta_bar.write(SC_LOGIC_1);
    }

private:
    void mirror_clock() {
        sayac_clk.write(clk.read() ? SC_LOGIC_1 : SC_LOGIC_0);
    }

    void set_range(int target, std::uint32_t base, std::uint32_t words) {
        bus->startAddress[target] = sc_lv<16>(base);
        bus->sizeAddress[target] = sc_lv<16>(words);
    }

    template <typename Target>
    void bind_target(Target* target, int slot) {
        target->t_cs(t_cs[slot]);
        target->t_addr(t_addr[slot]);
        target->t_in(t_in[slot]);
        target->t_out(t_out[slot]);
        target->t_wr(t_wr[slot]);
        target->t_rd(t_rd[slot]);
        target->t_ready(t_ready[slot]);
    }
};

}  // namespace final_project

#endif
