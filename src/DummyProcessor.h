#ifndef SAYAC_DUMMY_PROCESSOR_H
#define SAYAC_DUMMY_PROCESSOR_H

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "BusInterface.h"
#include "internal/processor_hal.hpp"
#include "platform.h"

namespace sayac {

using ProcessorProgram = void (*)(std::uint16_t input_sample_count);

struct ProcessorWorkload {
    ProcessorProgram program = nullptr;
    std::size_t output_samples = 0;
    unsigned startup_cycles = 1;
};

/*
 * DummyProcessor (Assignment Parts 4 and 5)
 *
 * The single bracketed processor used by the final Phase 3 System. It looks
 * like a hardware initiator through sc_port<BusTransportIf>, but delegates
 * application behavior to one of the three real C programs through the HAL.
 * FIR/FIR-DMA and legacy SAYAC interrupts remain hardware-facing signals.
 */
struct DummyProcessor : sc_core::sc_module, ProcessorHal {
    sc_core::sc_in<bool> clk;
    sc_core::sc_in<bool> reset;
    sc_core::sc_port<BusTransportIf> bus;

    sc_core::sc_in<sc_dt::sc_logic> intr_dma;
    sc_core::sc_in<sc_dt::sc_logic> intr_mma;
    sc_core::sc_in<sc_dt::sc_logic> intr_pic;
    sc_core::sc_out<sc_dt::sc_logic> inta_bar;
    sc_core::sc_in<bool> intr_fir_dma;
    sc_core::sc_in<bool> intr_fir;
    sc_core::sc_out<bool> done;

    SC_HAS_PROCESS(DummyProcessor);

    DummyProcessor(sc_core::sc_module_name name,
                   ProcessorWorkload workload,
                   std::size_t input_samples,
                   unsigned initiator_id,
                   bool run_legacy_before_filter = false)
        : sc_core::sc_module(name),
          workload_(workload),
          input_samples_(input_samples),
          initiator_id_(initiator_id),
          run_legacy_before_filter_(run_legacy_before_filter) {
        SC_THREAD(run);

        SC_METHOD(capture_legacy_dma_interrupt);
        sensitive << intr_dma.pos();
        dont_initialize();

        SC_METHOD(capture_mma_interrupt);
        sensitive << intr_mma.pos();
        dont_initialize();

        SC_METHOD(capture_pic_interrupt);
        sensitive << intr_pic.pos();
        dont_initialize();

        SC_METHOD(capture_fir_dma_interrupt);
        sensitive << intr_fir_dma.pos();
        dont_initialize();

        SC_METHOD(capture_fir_interrupt);
        sensitive << intr_fir.pos();
        dont_initialize();
    }

    bool legacy_workload_completed() const {
        return legacy_workload_completed_;
    }

    std::size_t pic_acknowledgements() const {
        return pic_acknowledgements_;
    }

    std::size_t output_samples() const { return output_samples_; }

private:
    static constexpr std::uint16_t kLegacyMemToMma = 0x0003U;
    static constexpr std::uint16_t kLegacyMmaToMem = 0x0005U;
    static constexpr std::uint16_t kMmaStart = 0x0003U;

    ProcessorWorkload workload_;
    std::size_t input_samples_;
    std::size_t output_samples_ = 0;
    unsigned initiator_id_;
    bool run_legacy_before_filter_;
    bool legacy_dma_irq_seen_ = false;
    bool mma_irq_seen_ = false;
    bool pic_irq_seen_ = false;
    bool fir_dma_irq_seen_ = false;
    bool fir_irq_seen_ = false;
    bool legacy_workload_completed_ = false;
    std::size_t pic_acknowledgements_ = 0;

    sc_core::sc_event legacy_dma_irq_event_;
    sc_core::sc_event mma_irq_event_;
    sc_core::sc_event pic_irq_event_;
    sc_core::sc_event fir_dma_irq_event_;
    sc_core::sc_event fir_irq_event_;

    void capture_legacy_dma_interrupt() {
        legacy_dma_irq_seen_ = true;
        legacy_dma_irq_event_.notify(sc_core::SC_ZERO_TIME);
    }

    void capture_mma_interrupt() {
        mma_irq_seen_ = true;
        mma_irq_event_.notify(sc_core::SC_ZERO_TIME);
    }

    void capture_pic_interrupt() {
        pic_irq_seen_ = true;
        pic_irq_event_.notify(sc_core::SC_ZERO_TIME);
    }

    void capture_fir_dma_interrupt() {
        fir_dma_irq_seen_ = true;
        fir_dma_irq_event_.notify(sc_core::SC_ZERO_TIME);
    }

    void capture_fir_interrupt() {
        fir_irq_seen_ = true;
        fir_irq_event_.notify(sc_core::SC_ZERO_TIME);
    }

    void wait_for_flag(bool& flag, sc_core::sc_event& event) {
        while (!flag && !reset.read()) {
            wait(event | reset.posedge_event());
        }
        if (reset.read()) {
            SC_REPORT_ERROR(name(), "processor interrupted by reset");
            return;
        }
        flag = false;
    }

    void wait_for_fir_dma_interrupt() override {
        wait_for_flag(fir_dma_irq_seen_, fir_dma_irq_event_);
    }

    void wait_for_fir_interrupt() override {
        wait_for_flag(fir_irq_seen_, fir_irq_event_);
    }

    std::uint16_t read_bus(std::uint16_t address) {
        BusTransaction transaction;
        transaction.address = address;
        transaction.command = BusCommand::Read;
        transaction.initiator_id = initiator_id_;
        bus->transport(transaction);
        if (transaction.response != BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "processor bus read failed");
        }
        return transaction.data;
    }

    void write_bus(std::uint16_t address, std::uint16_t value) {
        BusTransaction transaction;
        transaction.address = address;
        transaction.data = value;
        transaction.command = BusCommand::Write;
        transaction.initiator_id = initiator_id_;
        bus->transport(transaction);
        if (transaction.response != BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "processor bus write failed");
        }
    }

    std::int16_t read_word(std::uint16_t address) override {
        return static_cast<std::int16_t>(read_bus(address));
    }

    void write_word(std::uint16_t address, std::int16_t value) override {
        write_bus(address, static_cast<std::uint16_t>(value));
    }

    void acknowledge_pic() {
        while (!pic_irq_seen_ && intr_pic.read() != sc_dt::SC_LOGIC_1 &&
               !reset.read()) {
            wait(pic_irq_event_ | reset.posedge_event() |
                 intr_pic.value_changed_event() | clk.posedge_event());
            wait(sc_core::SC_ZERO_TIME);
        }
        pic_irq_seen_ = false;
        inta_bar.write(sc_dt::SC_LOGIC_0);
        wait(clk.posedge_event());
        // The existing PIC samples INTA on the bridged four-state clock,
        // one delta after this Boolean clock.  Hold acknowledge across a
        // complete sampling edge so it cannot be lost at the clock bridge.
        wait(clk.posedge_event());
        inta_bar.write(sc_dt::SC_LOGIC_1);
        ++pic_acknowledgements_;
    }

    void wait_for_legacy_dma() {
        wait_for_flag(legacy_dma_irq_seen_, legacy_dma_irq_event_);
        acknowledge_pic();
    }

    void wait_for_mma() {
        wait_for_flag(mma_irq_seen_, mma_irq_event_);
        acknowledge_pic();
    }

    void configure_mma(std::uint16_t n,
                       std::uint16_t k,
                       std::uint16_t m) {
        write_bus(static_cast<std::uint16_t>(final_project::kMmaBase + 1U), n);
        write_bus(static_cast<std::uint16_t>(final_project::kMmaBase + 2U), k);
        write_bus(static_cast<std::uint16_t>(final_project::kMmaBase + 3U), m);
    }

    void start_legacy_dma(std::uint16_t from,
                          std::uint16_t to,
                          std::uint16_t count,
                          std::uint16_t control) {
        legacy_dma_irq_seen_ = false;
        pic_irq_seen_ = false;
        write_bus(static_cast<std::uint16_t>(
                      final_project::kLegacyDmaBase + 1U), from);
        write_bus(static_cast<std::uint16_t>(
                      final_project::kLegacyDmaBase + 2U), to);
        write_bus(static_cast<std::uint16_t>(
                      final_project::kLegacyDmaBase + 3U), count);
        write_bus(static_cast<std::uint16_t>(final_project::kLegacyDmaBase),
                  control);
    }

    void start_mma() {
        mma_irq_seen_ = false;
        pic_irq_seen_ = false;
        write_bus(static_cast<std::uint16_t>(final_project::kMmaBase),
                  kMmaStart);
    }

    void run_legacy_workload() {
        configure_mma(2U, 2U, 2U);
        start_legacy_dma(
            static_cast<std::uint16_t>(final_project::kLegacyMmaInputBase),
            0U,
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaStage1InputWords),
            kLegacyMemToMma);
        wait_for_legacy_dma();

        start_mma();
        wait_for_mma();

        start_legacy_dma(
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaStage1InputWords),
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaIntermediateBase),
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaStage1OutputWords),
            kLegacyMmaToMem);
        wait_for_legacy_dma();

        configure_mma(2U, 2U, 1U);
        start_legacy_dma(
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaIntermediateBase),
            0U,
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaStage2InputWords),
            kLegacyMemToMma);
        wait_for_legacy_dma();

        start_mma();
        wait_for_mma();

        start_legacy_dma(
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaStage2InputWords),
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaFinalOutputBase),
            static_cast<std::uint16_t>(
                final_project::kLegacyMmaFinalOutputWords),
            kLegacyMmaToMem);
        wait_for_legacy_dma();

        const std::uint16_t mma_status = read_bus(
            static_cast<std::uint16_t>(final_project::kMmaBase + 4U));
        const std::uint16_t dma_status = read_bus(
            static_cast<std::uint16_t>(final_project::kLegacyDmaBase + 4U));
        static_cast<void>(read_bus(
            static_cast<std::uint16_t>(final_project::kPicBase)));
        if (mma_status != 1U || dma_status != 2U ||
            pic_acknowledgements_ != 6U) {
            SC_REPORT_ERROR(name(), "legacy SAYAC workload did not complete");
        }
        legacy_workload_completed_ = true;
        std::cout << "[processor bracket] legacy DMA/MMA/PIC workload "
                     "completed through SharedBusChannel\n";
    }

    void run() {
        inta_bar.write(sc_dt::SC_LOGIC_1);
        done.write(false);
        while (reset.read()) {
            wait(reset.negedge_event());
        }
        for (unsigned cycle = 0; cycle < workload_.startup_cycles; ++cycle) {
            wait(clk.posedge_event());
        }

        if (run_legacy_before_filter_) {
            run_legacy_workload();
        }

        install_processor_hal(*this);
        output_samples_ = workload_.output_samples;
        workload_.program(static_cast<std::uint16_t>(input_samples_));
        uninstall_processor_hal(*this);

        done.write(true);
        wait(clk.posedge_event());
        sc_core::sc_stop();
    }
};

}  // namespace sayac

#endif
