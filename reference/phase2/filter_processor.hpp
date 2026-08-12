#ifndef FINAL_FILTER_PROCESSOR_HPP
#define FINAL_FILTER_PROCESSOR_HPP

#include <cstddef>
#include <cstdint>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "platform.h"
#include "internal/processor_hal.hpp"

namespace final_project {

/*
 * FilterProcessor (Assignment Part 4, Phase 2)
 * Bracketed bus master that runs filter_program.c through ProcessorHal.
 * It performs normal wired bus handshakes and waits for FIR/FIR-DMA IRQs.
 */
struct FilterProcessor : sc_module, sayac::ProcessorHal {
    sc_in<bool> clk;

    sc_out<address_signal_t> i_addr;
    sc_in<data_signal_t> i_rdata;
    sc_out<data_signal_t> i_wdata;
    sc_out<bool> i_read;
    sc_out<bool> i_write;
    sc_in<bool> i_ready;

    sc_in<bool> fir_dma_interrupt;
    sc_in<bool> fir_interrupt;
    sc_in<sc_dt::sc_logic> legacy_dma_interrupt;
    sc_in<sc_dt::sc_logic> mma_interrupt;
    sc_in<sc_dt::sc_logic> pic_interrupt;
    sc_out<sc_dt::sc_logic> inta_bar;
    sc_out<bool> done;

    SC_HAS_PROCESS(FilterProcessor);

    FilterProcessor(sc_module_name name, std::size_t input_samples,
                    bool run_legacy_before_fir = false)
        : sc_module(name),
          input_samples_(input_samples),
          run_legacy_before_fir_(run_legacy_before_fir) {
        SC_THREAD(program);

        SC_METHOD(capture_legacy_dma_interrupt);
        sensitive << legacy_dma_interrupt.pos();
        dont_initialize();
        SC_METHOD(capture_mma_interrupt);
        sensitive << mma_interrupt.pos();
        dont_initialize();
        SC_METHOD(capture_pic_interrupt);
        sensitive << pic_interrupt.pos();
        dont_initialize();
    }

    bool legacy_workload_completed() const {
        return legacy_workload_completed_;
    }

    std::size_t pic_acknowledgements() const {
        return pic_acknowledgements_;
    }

private:
    std::size_t input_samples_;
    bool run_legacy_before_fir_;
    bool legacy_dma_irq_seen_ = false;
    bool mma_irq_seen_ = false;
    bool pic_irq_seen_ = false;
    bool legacy_workload_completed_ = false;
    std::size_t pic_acknowledgements_ = 0;
    sc_event legacy_dma_irq_event_;
    sc_event mma_irq_event_;
    sc_event pic_irq_event_;

    static constexpr std::uint16_t kLegacyMemToMma = 0x0003U;
    static constexpr std::uint16_t kLegacyMmaToMem = 0x0005U;
    static constexpr std::uint16_t kMmaStart = 0x0003U;

    void capture_legacy_dma_interrupt() {
        legacy_dma_irq_seen_ = true;
        legacy_dma_irq_event_.notify(SC_ZERO_TIME);
    }

    void capture_mma_interrupt() {
        mma_irq_seen_ = true;
        mma_irq_event_.notify(SC_ZERO_TIME);
    }

    void capture_pic_interrupt() {
        pic_irq_seen_ = true;
        pic_irq_event_.notify(SC_ZERO_TIME);
    }

    void wait_for_flag(bool& flag, sc_event& event) {
        while (!flag) {
            wait(event);
        }
        flag = false;
    }

    void wait_for_fir_dma_interrupt() override {
        while (!fir_dma_interrupt.read()) {
            wait(fir_dma_interrupt.posedge_event());
        }
    }

    void wait_for_fir_interrupt() override {
        while (!fir_interrupt.read()) {
            wait(fir_interrupt.posedge_event());
        }
    }

    sample_t bus_read(std::uint16_t address) {
        i_addr.write(address);
        i_wdata.write(0);
        i_write.write(false);
        i_read.write(true);
        do {
            wait(clk.posedge_event());
        } while (!i_ready.read());
        const sample_t value = static_cast<sample_t>(i_rdata.read().to_int());
        i_read.write(false);
        i_addr.write(0);
        wait(clk.posedge_event());
        return value;
    }

    void bus_write(std::uint16_t address, sample_t value) {
        i_addr.write(address);
        i_wdata.write(value);
        i_read.write(false);
        i_write.write(true);
        do {
            wait(clk.posedge_event());
        } while (!i_ready.read());
        i_write.write(false);
        i_addr.write(0);
        i_wdata.write(0);
        wait(clk.posedge_event());
    }

    std::int16_t read_word(std::uint16_t address) override {
        return bus_read(address);
    }

    void write_word(std::uint16_t address, std::int16_t value) override {
        bus_write(address, value);
    }

    void acknowledge_pic() {
        while (!pic_irq_seen_ &&
               pic_interrupt.read() != sc_dt::SC_LOGIC_1) {
            wait(pic_irq_event_ | pic_interrupt.value_changed_event() |
                 clk.posedge_event());
            wait(SC_ZERO_TIME);
        }
        pic_irq_seen_ = false;
        inta_bar.write(sc_dt::SC_LOGIC_0);
        wait(clk.posedge_event());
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

    void start_legacy_dma(std::uint16_t from, std::uint16_t to,
                          std::uint16_t count, std::uint16_t control) {
        legacy_dma_irq_seen_ = false;
        pic_irq_seen_ = false;
        bus_write(static_cast<std::uint16_t>(kLegacyDmaBase + 1U),
                  static_cast<sample_t>(from));
        bus_write(static_cast<std::uint16_t>(kLegacyDmaBase + 2U),
                  static_cast<sample_t>(to));
        bus_write(static_cast<std::uint16_t>(kLegacyDmaBase + 3U),
                  static_cast<sample_t>(count));
        bus_write(static_cast<std::uint16_t>(kLegacyDmaBase),
                  static_cast<sample_t>(control));
    }

    void configure_mma(std::uint16_t n, std::uint16_t k,
                       std::uint16_t m) {
        bus_write(static_cast<std::uint16_t>(kMmaBase + 1U),
                  static_cast<sample_t>(n));
        bus_write(static_cast<std::uint16_t>(kMmaBase + 2U),
                  static_cast<sample_t>(k));
        bus_write(static_cast<std::uint16_t>(kMmaBase + 3U),
                  static_cast<sample_t>(m));
    }

    void start_mma() {
        mma_irq_seen_ = false;
        pic_irq_seen_ = false;
        bus_write(static_cast<std::uint16_t>(kMmaBase),
                  static_cast<sample_t>(kMmaStart));
    }

    void run_legacy_workload() {
        configure_mma(2U, 2U, 2U);
        start_legacy_dma(
            static_cast<std::uint16_t>(kLegacyMmaInputBase), 0U,
            static_cast<std::uint16_t>(kLegacyMmaStage1InputWords),
            kLegacyMemToMma);
        wait_for_legacy_dma();
        start_mma();
        wait_for_mma();
        start_legacy_dma(
            static_cast<std::uint16_t>(kLegacyMmaStage1InputWords),
            static_cast<std::uint16_t>(kLegacyMmaIntermediateBase),
            static_cast<std::uint16_t>(kLegacyMmaStage1OutputWords),
            kLegacyMmaToMem);
        wait_for_legacy_dma();

        configure_mma(2U, 2U, 1U);
        start_legacy_dma(
            static_cast<std::uint16_t>(kLegacyMmaIntermediateBase), 0U,
            static_cast<std::uint16_t>(kLegacyMmaStage2InputWords),
            kLegacyMemToMma);
        wait_for_legacy_dma();
        start_mma();
        wait_for_mma();
        start_legacy_dma(
            static_cast<std::uint16_t>(kLegacyMmaStage2InputWords),
            static_cast<std::uint16_t>(kLegacyMmaFinalOutputBase),
            static_cast<std::uint16_t>(kLegacyMmaFinalOutputWords),
            kLegacyMmaToMem);
        wait_for_legacy_dma();

        // Exercise the legacy status/PIC addresses. Completion is validated
        // by the supplied interrupt path and the integration-test data.
        static_cast<void>(bus_read(
            static_cast<std::uint16_t>(kMmaBase + 4U)));
        static_cast<void>(bus_read(
            static_cast<std::uint16_t>(kLegacyDmaBase + 4U)));
        static_cast<void>(bus_read(static_cast<std::uint16_t>(kPicBase)));
        if (pic_acknowledgements_ != 6U) {
            SC_REPORT_ERROR(name(), "wired legacy SAYAC workload failed");
        }
        legacy_workload_completed_ = true;
    }

    void program() {
        i_addr.write(0);
        i_wdata.write(0);
        i_read.write(false);
        i_write.write(false);
        inta_bar.write(sc_dt::SC_LOGIC_1);
        done.write(false);

        for (int cycle = 0; cycle < 4; ++cycle) {
            wait(clk.posedge_event());
        }

        if (run_legacy_before_fir_) {
            run_legacy_workload();
        }
        sayac::install_processor_hal(*this);
        filter_program(static_cast<std::uint16_t>(input_samples_));
        sayac::uninstall_processor_hal(*this);

        done.write(true);
        wait(clk.posedge_event());
        sc_stop();
    }
};

}  // namespace final_project

#endif
