#ifndef SAYAC_FIR_DMA_H
#define SAYAC_FIR_DMA_H

#include <cstdint>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "BusInterface.h"
#include "internal/fir_dma_engine.hpp"
#include "internal/fir_dma_register_model.hpp"

namespace sayac {

/*
 * FIRDMAInitiator (Assignment Parts 2 and 5)
 * Converts FIR-DMA memory reads/writes into BusTransportIf transactions.
 * It is the master/initiator side of the otherwise memory-mapped FIR DMA.
 */
SC_MODULE(FIRDMAInitiator), FirDmaMemoryIf {
    sc_core::sc_port<BusTransportIf> bus;
    sc_core::sc_export<FirDmaMemoryIf> memory_export;

    SC_HAS_PROCESS(FIRDMAInitiator);

    FIRDMAInitiator(sc_core::sc_module_name name, unsigned initiator_id)
        : sc_core::sc_module(name),
          memory_export("memory_export"),
          initiator_id_(initiator_id) {
        memory_export.bind(*this);
    }

    BusResponse read(std::uint16_t address,
                     final_project::sample_t& value) override {
        BusTransaction transaction;
        transaction.address = address;
        transaction.command = BusCommand::Read;
        transaction.initiator_id = initiator_id_;
        bus->transport(transaction);
        if (transaction.response == BusResponse::Ok) {
            value = static_cast<final_project::sample_t>(transaction.data);
        }
        return transaction.response;
    }

    BusResponse write(std::uint16_t address,
                      final_project::sample_t value) override {
        BusTransaction transaction;
        transaction.address = address;
        transaction.data = static_cast<std::uint16_t>(value);
        transaction.command = BusCommand::Write;
        transaction.initiator_id = initiator_id_;
        bus->transport(transaction);
        return transaction.response;
    }

private:
    unsigned initiator_id_;
};

/*
 * FIRDMA (Assignment Parts 2 and 5)
 * Channel target for CPU configuration; it starts FirDmaEngine operations.
 * Memory traffic leaves through FirDmaMemoryIf, never through a RAM pointer.
 */
SC_MODULE(FIRDMA), BusTargetIf {
    sc_core::sc_in<bool> clk;
    sc_core::sc_in<bool> reset;
    sc_core::sc_port<FirDmaMemoryIf> memory;
    sc_core::sc_fifo_out<final_project::sample_t> samples_to_fir;
    sc_core::sc_fifo_in<final_project::sample_t> samples_from_fir;
    sc_core::sc_out<bool> interrupt;
    sc_core::sc_export<BusTargetIf> target_export;

    SC_CTOR(FIRDMA) : target_export("target_export") {
        target_export.bind(*this);
        SC_THREAD(run);
        SC_METHOD(update_interrupt);
        sensitive << irq_update_event_ << reset;
    }

    void transport_local(BusTransaction& transaction) override {
        const std::uint32_t address = transaction.local_address;
        if (address >= final_project::kFirDmaRange) {
            transaction.response = BusResponse::InvalidAccess;
            return;
        }

        if (transaction.command == BusCommand::Write) {
            const FirDmaRegisterWriteResult result =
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

private:
    FirDmaEngine engine_;
    FirDmaRegisterModel registers_;
    sc_core::sc_event start_event_;
    sc_core::sc_event irq_update_event_;

    void update_interrupt() {
        interrupt.write(!reset.read() && registers_.interrupt_pending());
    }

    void clear_reset_state() {
        registers_.reset();
        irq_update_event_.notify(sc_core::SC_ZERO_TIME);
    }

    void run() {
        while (true) {
            wait(start_event_ | reset.posedge_event());
            if (reset.read()) {
                clear_reset_state();
                wait(reset.negedge_event());
                continue;
            }

            const FirDmaOperation operation = registers_.begin_operation();
            const FirDmaResult result = engine_.execute_cancellable(
                operation.job, *memory.operator->(), samples_to_fir,
                samples_from_fir,
                [this]() { return reset.read(); },
                [this]() {
                    wait(clk.posedge_event() | reset.posedge_event());
                });
            if (result.response == BusResponse::Reset || reset.read()) {
                clear_reset_state();
                if (reset.read()) {
                    wait(reset.negedge_event());
                }
                continue;
            }

            registers_.complete_operation(operation, result);
            irq_update_event_.notify(sc_core::SC_ZERO_TIME);
        }
    }
};

}  // namespace sayac

#endif
