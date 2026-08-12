#ifndef FINAL_HALF_SPEED_PROCESSOR_HPP
#define FINAL_HALF_SPEED_PROCESSOR_HPP

#include <cstddef>
#include <cstdint>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "platform.h"
#include "internal/processor_hal.hpp"

namespace final_project {

/*
 * HalfSpeedProcessor (Assignment Part 4, Phase 2)
 * Bracketed wired-bus master that executes half_speed_program.c.
 * The processor computes and inserts midpoint samples for the 0.5x output.
 */
struct HalfSpeedProcessor : sc_module, sayac::ProcessorHal {
    sc_in<bool> clk;
    sc_out<address_signal_t> i_addr;
    sc_in<data_signal_t> i_rdata;
    sc_out<data_signal_t> i_wdata;
    sc_out<bool> i_read;
    sc_out<bool> i_write;
    sc_in<bool> i_ready;
    sc_out<bool> done;

    SC_HAS_PROCESS(HalfSpeedProcessor);

    HalfSpeedProcessor(sc_module_name name, std::size_t input_samples)
        : sc_module(name), input_samples_(input_samples) {
        SC_THREAD(program);
    }

    std::size_t output_samples() const {
        return output_samples_;
    }

private:
    std::size_t input_samples_;
    std::size_t output_samples_ = 0;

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

    void wait_for_fir_dma_interrupt() override {
        SC_REPORT_ERROR(name(),
                        "0.5x C program requested a FIR-DMA interrupt");
    }

    void wait_for_fir_interrupt() override {
        SC_REPORT_ERROR(name(), "0.5x C program requested a FIR interrupt");
    }

    void program() {
        i_addr.write(0);
        i_wdata.write(0);
        i_read.write(false);
        i_write.write(false);
        done.write(false);
        wait(clk.posedge_event());

        output_samples_ = input_samples_ * 2U;

        sayac::install_processor_hal(*this);
        half_speed_program(static_cast<std::uint16_t>(input_samples_));
        sayac::uninstall_processor_hal(*this);

        done.write(true);
        wait(clk.posedge_event());
        sc_stop();
    }
};

}  // namespace final_project

#endif
