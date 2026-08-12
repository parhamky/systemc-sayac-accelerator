#ifndef SAYAC_FIR_H
#define SAYAC_FIR_H

#include <cstddef>
#include <cstdint>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "BusInterface.h"
#include "internal/fir_register_model.hpp"

namespace sayac {

/*
 * FIR (Assignment Parts 1 and 5)
 * Native channel target around the shared FIR MMIO model.
 * Its sample path is the pair of predefined SystemC FIFOs connected to DMA.
 */
SC_MODULE(FIR), BusTargetIf {
    sc_core::sc_in<bool> clk;
    sc_core::sc_in<bool> reset;
    sc_core::sc_fifo_in<final_project::sample_t> samples_in;
    sc_core::sc_fifo_out<final_project::sample_t> samples_out;
    sc_core::sc_out<bool> interrupt;
    sc_core::sc_export<BusTargetIf> target_export;

    SC_CTOR(FIR) : target_export("target_export") {
        target_export.bind(*this);
        SC_THREAD(process);
        SC_METHOD(update_interrupt);
        sensitive << irq_update_event_ << reset;
    }

    void transport_local(BusTransaction& transaction) override {
        const std::uint32_t address = transaction.local_address;
        if (address >= final_project::kFirRange) {
            transaction.response = BusResponse::InvalidAccess;
            return;
        }

        if (transaction.command == BusCommand::Write) {
            const FirRegisterWriteResult result =
                registers_.write(address, transaction.data);
            transaction.response = result.response;
            if (result.start_requested) {
                start_event_.notify(sc_core::SC_ZERO_TIME);
            }
            irq_update_event_.notify(sc_core::SC_ZERO_TIME);
            return;
        }
        transaction.response = registers_.read(address, transaction.data);
    }

    std::size_t processed_chunks() const {
        return registers_.processed_chunks();
    }
    std::size_t processed_samples() const {
        return registers_.processed_samples();
    }
    void clear_history() { registers_.clear_history(); }

private:
    FirRegisterModel registers_;
    sc_core::sc_event start_event_;
    sc_core::sc_event irq_update_event_;

    void update_interrupt() {
        interrupt.write(!reset.read() && registers_.interrupt_pending());
    }

    void clear_reset_state() {
        registers_.reset();
        irq_update_event_.notify(sc_core::SC_ZERO_TIME);
    }

    bool wait_for_input(final_project::sample_t& sample) {
        while (!samples_in.nb_read(sample)) {
            wait(clk.posedge_event() | reset.posedge_event());
            if (reset.read()) {
                return false;
            }
        }
        return true;
    }

    bool write_output(final_project::sample_t sample) {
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
                irq_update_event_.notify(sc_core::SC_ZERO_TIME);
                continue;
            }
            bool aborted = false;
            for (std::uint16_t index = 0; index < count; ++index) {
                final_project::sample_t input = 0;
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
            irq_update_event_.notify(sc_core::SC_ZERO_TIME);
        }
    }
};

}  // namespace sayac

#endif
