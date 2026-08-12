#ifndef SAYAC_COMMON_FIR_DMA_REGISTER_MODEL_HPP
#define SAYAC_COMMON_FIR_DMA_REGISTER_MODEL_HPP

#include <cstdint>

#include "address_map.hpp"
#include "internal/bus_transaction.hpp"
#include "internal/fir_dma_engine.hpp"

namespace sayac {

struct FirDmaRegisterWriteResult {
    BusResponse response = BusResponse::InvalidAccess;
    bool start_requested = false;
};

struct FirDmaOperation {
    FirDmaJob job;
    bool interrupt_enabled = false;
};

/*
 * FirDmaRegisterModel (Assignment Part 2)
 * Programmer-visible FIR-DMA target state shared by both phases.
 * Config exposes Enable, Direction, Burst Size, and Burst Count exactly once;
 * the bus/channel adapters provide the communication mechanism.
 */
class FirDmaRegisterModel {
public:
    FirDmaRegisterWriteResult write(std::uint32_t address,
                                    std::uint16_t value) {
        if (address == final_project::fir_dma_register::kBaseAddress) {
            base_address_ = value;
            return {BusResponse::Ok, false};
        }
        if (address == final_project::fir_dma_register::kConfig) {
            config_ = value;
            return {
                BusResponse::Ok,
                (config_ & final_project::fir_dma_register::kEnable) != 0U &&
                    (status_ &
                     final_project::fir_dma_register::kStatusBusy) == 0U};
        }
        if (address == final_project::fir_dma_register::kStatus) {
            if ((value &
                 final_project::fir_dma_register::kStatusIrqPending) != 0U) {
                irq_pending_ = false;
                status_ &= static_cast<std::uint16_t>(
                    ~final_project::fir_dma_register::kStatusIrqPending);
            }
            return {BusResponse::Ok, false};
        }
        return {};
    }

    BusResponse read(std::uint32_t address, std::uint16_t& value) const {
        if (address == final_project::fir_dma_register::kBaseAddress) {
            value = base_address_;
        } else if (address == final_project::fir_dma_register::kConfig) {
            value = config_;
        } else if (address == final_project::fir_dma_register::kStatus) {
            value = status_;
        } else if (address == final_project::fir_dma_register::kTransferred) {
            value = transferred_;
        } else {
            value = 0;
            return BusResponse::InvalidAccess;
        }
        return BusResponse::Ok;
    }

    FirDmaOperation begin_operation() {
        const std::uint16_t job_config = config_;
        const std::uint32_t burst_size =
            ((job_config & final_project::fir_dma_register::kBurstSizeMask) >>
             final_project::fir_dma_register::kBurstSizeShift) +
            1U;
        const std::uint32_t burst_count =
            ((job_config & final_project::fir_dma_register::kBurstCountMask) >>
             final_project::fir_dma_register::kBurstCountShift) +
            1U;
        config_ &= static_cast<std::uint16_t>(
            ~final_project::fir_dma_register::kEnable);
        status_ = final_project::fir_dma_register::kStatusBusy |
                  (irq_pending_
                       ? final_project::fir_dma_register::kStatusIrqPending
                       : 0U);
        transferred_ = 0;

        return {{
                    base_address_, burst_size * burst_count,
                    (job_config &
                     final_project::fir_dma_register::kFirToMemory) != 0U
                        ? FirDmaDirection::FirToMemory
                        : FirDmaDirection::MemoryToFir},
                (job_config &
                 final_project::fir_dma_register::kInterruptEnable) != 0U};
    }

    void complete_operation(const FirDmaOperation& operation,
                            const FirDmaResult& result) {
        transferred_ = static_cast<std::uint16_t>(result.transferred);
        std::uint16_t completed_status =
            result.response == BusResponse::Ok
                ? final_project::fir_dma_register::kStatusDone
                : final_project::fir_dma_register::kStatusError;
        if (operation.job.direction == FirDmaDirection::FirToMemory) {
            completed_status |=
                final_project::fir_dma_register::kStatusFirToMemory;
        }
        if (operation.interrupt_enabled) {
            irq_pending_ = true;
        }
        if (irq_pending_) {
            completed_status |=
                final_project::fir_dma_register::kStatusIrqPending;
        }
        status_ = completed_status;
    }

    void reset() {
        base_address_ = 0;
        config_ = 0;
        status_ = 0;
        transferred_ = 0;
        irq_pending_ = false;
    }

    bool interrupt_pending() const { return irq_pending_; }

private:
    std::uint16_t base_address_ = 0;
    std::uint16_t config_ = 0;
    std::uint16_t status_ = 0;
    std::uint16_t transferred_ = 0;
    bool irq_pending_ = false;
};

}  // namespace sayac

#endif
