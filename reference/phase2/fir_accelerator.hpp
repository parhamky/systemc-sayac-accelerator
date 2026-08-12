#ifndef FINAL_FIR_ACCELERATOR_HPP
#define FINAL_FIR_ACCELERATOR_HPP

#include <cstdint>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "internal/fir_register_model.hpp"

namespace final_project {

/*
 * FirAccelerator (Assignment Part 1, Phase 2)
 * Signal-level bus target around the shared FIR register/behavior model.
 * It consumes and produces samples through predefined SystemC FIFOs.
 */
SC_MODULE(FirAccelerator) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_in<bool> select;
    sc_in<address_signal_t> addr;
    sc_in<data_signal_t> wdata;
    sc_out<data_signal_t> rdata;
    sc_in<bool> read;
    sc_in<bool> write;
    sc_out<bool> ready;

    sc_fifo_in<sample_t> samples_in;
    sc_fifo_out<sample_t> samples_out;
    sc_out<bool> interrupt;

    SC_CTOR(FirAccelerator) {
        SC_THREAD(register_interface);
        sensitive << clk.pos();
        SC_THREAD(process);
        SC_METHOD(update_interrupt);
        sensitive << irq_update_event_ << reset;
    }

    std::size_t processed_chunks() const {
        return registers_.processed_chunks();
    }

    std::size_t processed_samples() const {
        return registers_.processed_samples();
    }

private:
    sayac::FirRegisterModel registers_;
    sc_event start_event_;
    sc_event irq_update_event_;

    void update_interrupt() {
        interrupt.write(!reset.read() && registers_.interrupt_pending());
    }

    void clear_reset_state() {
        registers_.reset();
        irq_update_event_.notify(SC_ZERO_TIME);
    }

    void register_interface() {
        ready.write(false);
        rdata.write(0);
        bool servicing = false;

        while (true) {
            wait();
            if (reset.read()) {
                ready.write(false);
                rdata.write(0);
                servicing = false;
                continue;
            }
            if (!servicing && select.read() && (read.read() || write.read())) {
                const std::uint32_t local_address = addr.read().to_uint();
                if (write.read()) {
                    const sayac::FirRegisterWriteResult result =
                        registers_.write(
                            local_address,
                            static_cast<std::uint16_t>(wdata.read().to_int()));
                    if (result.start_requested) {
                        start_event_.notify(SC_ZERO_TIME);
                    }
                    irq_update_event_.notify(SC_ZERO_TIME);
                } else {
                    std::uint16_t value = 0;
                    registers_.read(local_address, value);
                    rdata.write(static_cast<std::int16_t>(value));
                }
                // The original wired bus has no error response signal.  Even
                // an invalid local offset is acknowledged and reads as zero.
                ready.write(true);
                servicing = true;
            } else if (servicing && !select.read()) {
                ready.write(false);
                servicing = false;
            }
        }
    }

    bool wait_for_input(sample_t& sample) {
        while (!samples_in.nb_read(sample)) {
            wait(clk.posedge_event() | reset.posedge_event());
            if (reset.read()) {
                return false;
            }
        }
        return true;
    }

    bool write_output(sample_t sample) {
        while (!samples_out.nb_write(sample)) {
            wait(clk.posedge_event() | reset.posedge_event());
            if (reset.read()) {
                return false;
            }
        }
        return true;
    }

    void process() {
        while (true) {
            wait(start_event_ | reset.posedge_event());
            if (reset.read()) {
                clear_reset_state();
                wait(reset.negedge_event());
                continue;
            }

            const std::uint16_t count = registers_.begin_job();
            if (count == 0U) {
                registers_.fail_job();
                irq_update_event_.notify(SC_ZERO_TIME);
                continue;
            }

            bool aborted = false;
            for (std::uint16_t index = 0; index < count; ++index) {
                sample_t input = 0;
                if (!wait_for_input(input) ||
                    !write_output(registers_.process(input))) {
                    aborted = true;
                    break;
                }
                wait(clk.posedge_event() | reset.posedge_event());
                if (reset.read()) {
                    aborted = true;
                    break;
                }
            }
            if (aborted) {
                clear_reset_state();
                if (reset.read()) {
                    wait(reset.negedge_event());
                }
                continue;
            }

            registers_.complete_job();
            irq_update_event_.notify(SC_ZERO_TIME);
        }
    }
};

}  // namespace final_project

#endif
