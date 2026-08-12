#ifndef FINAL_FIR_DMA_HPP
#define FINAL_FIR_DMA_HPP

#include <cstdint>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "internal/fir_dma_engine.hpp"
#include "internal/fir_dma_register_model.hpp"

namespace final_project {

/*
 * FirDmaController (Assignment Part 2, Phase 2)
 * Bus target for processor configuration and bus master for RAM transfers.
 * The sample side connects only to the FIR input/output SystemC FIFOs.
 */
SC_MODULE(FirDmaController) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_out<address_signal_t> i_addr;
    sc_in<data_signal_t> i_rdata;
    sc_out<data_signal_t> i_wdata;
    sc_out<bool> i_read;
    sc_out<bool> i_write;
    sc_in<bool> i_ready;

    sc_in<bool> select;
    sc_in<address_signal_t> addr;
    sc_in<data_signal_t> wdata;
    sc_out<data_signal_t> rdata;
    sc_in<bool> read;
    sc_in<bool> write;
    sc_out<bool> ready;

    sc_fifo_out<sample_t> samples_to_fir;
    sc_fifo_in<sample_t> samples_from_fir;
    sc_out<bool> interrupt;

    SC_CTOR(FirDmaController) {
        SC_THREAD(register_interface);
        sensitive << clk.pos();
        SC_THREAD(transfer_engine);
        SC_METHOD(update_interrupt);
        sensitive << irq_update_event_ << reset;
    }

private:
    sayac::FirDmaRegisterModel registers_;
    sc_event start_event_;
    sc_event irq_update_event_;
    sayac::FirDmaEngine engine_;

    class WiredMemoryAccess : public sayac::FirDmaMemoryIf {
    public:
        explicit WiredMemoryAccess(FirDmaController& owner) : owner_(owner) {}

        sayac::BusResponse read(std::uint16_t address,
                                sample_t& value) override {
            return owner_.bus_read(address, value);
        }

        sayac::BusResponse write(std::uint16_t address,
                                 sample_t value) override {
            return owner_.bus_write(address, value);
        }

    private:
        FirDmaController& owner_;
    } memory_access_{*this};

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
                    const sayac::FirDmaRegisterWriteResult result =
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
                ready.write(true);
                servicing = true;
            } else if (servicing && !select.read()) {
                ready.write(false);
                servicing = false;
            }
        }
    }

    sayac::BusResponse bus_read(std::uint16_t address, sample_t& value) {
        i_addr.write(address);
        i_wdata.write(0);
        i_write.write(false);
        i_read.write(true);
        do {
            wait(clk.posedge_event() | reset.posedge_event());
            if (reset.read()) {
                i_read.write(false);
                i_addr.write(0);
                return sayac::BusResponse::Reset;
            }
        } while (!i_ready.read());
        value = static_cast<sample_t>(i_rdata.read().to_int());
        i_read.write(false);
        i_addr.write(0);
        wait(clk.posedge_event() | reset.posedge_event());
        return reset.read() ? sayac::BusResponse::Reset
                            : sayac::BusResponse::Ok;
    }

    sayac::BusResponse bus_write(std::uint16_t address, sample_t value) {
        i_addr.write(address);
        i_wdata.write(value);
        i_read.write(false);
        i_write.write(true);
        do {
            wait(clk.posedge_event() | reset.posedge_event());
            if (reset.read()) {
                i_write.write(false);
                i_addr.write(0);
                i_wdata.write(0);
                return sayac::BusResponse::Reset;
            }
        } while (!i_ready.read());
        i_write.write(false);
        i_addr.write(0);
        i_wdata.write(0);
        wait(clk.posedge_event() | reset.posedge_event());
        return reset.read() ? sayac::BusResponse::Reset
                            : sayac::BusResponse::Ok;
    }

    void transfer_engine() {
        i_addr.write(0);
        i_wdata.write(0);
        i_read.write(false);
        i_write.write(false);

        while (true) {
            wait(start_event_ | reset.posedge_event());
            if (reset.read()) {
                clear_reset_state();
                wait(reset.negedge_event());
                continue;
            }

            const sayac::FirDmaOperation operation =
                registers_.begin_operation();
            const sayac::FirDmaResult result = engine_.execute_cancellable(
                operation.job, memory_access_, samples_to_fir,
                samples_from_fir,
                [this]() { return reset.read(); },
                [this]() {
                    wait(clk.posedge_event() | reset.posedge_event());
                });
            if (result.response == sayac::BusResponse::Reset || reset.read()) {
                clear_reset_state();
                if (reset.read()) {
                    wait(reset.negedge_event());
                }
                continue;
            }

            registers_.complete_operation(operation, result);
            irq_update_event_.notify(SC_ZERO_TIME);
        }
    }
};

}  // namespace final_project

#endif
