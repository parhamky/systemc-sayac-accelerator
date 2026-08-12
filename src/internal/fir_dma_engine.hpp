#ifndef SAYAC_COMMON_FIR_DMA_ENGINE_HPP
#define SAYAC_COMMON_FIR_DMA_ENGINE_HPP

#include <cstdint>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "internal/bus_transaction.hpp"

namespace sayac {

enum class FirDmaDirection {
    MemoryToFir,
    FirToMemory
};

struct FirDmaJob {
    std::uint16_t base_address = 0;
    std::uint32_t sample_count = 0;
    FirDmaDirection direction = FirDmaDirection::MemoryToFir;
};

struct FirDmaResult {
    BusResponse response = BusResponse::Incomplete;
    std::uint32_t transferred = 0;
};

struct FirDmaMemoryIf : virtual sc_core::sc_interface {
    virtual BusResponse read(std::uint16_t address,
                             final_project::sample_t& value) = 0;
    virtual BusResponse write(std::uint16_t address,
                              final_project::sample_t value) = 0;
};

/*
 * FirDmaEngine (Assignment Part 2)
 * Dedicated FIR data mover: RAM-to-input-FIFO or output-FIFO-to-RAM.
 * It is a memory-side initiator and can reach RAM only through FirDmaMemoryIf.
 */
class FirDmaEngine {
public:
    template <typename ToFirChannel, typename FromFirChannel>
    FirDmaResult execute(const FirDmaJob& job,
                         FirDmaMemoryIf& memory,
                         ToFirChannel& samples_to_fir,
                         FromFirChannel& samples_from_fir) {
        FirDmaResult result;
        if (job.sample_count == 0U ||
            static_cast<std::uint32_t>(job.base_address) +
                    job.sample_count > final_project::kMemoryEnd) {
            result.response = BusResponse::InvalidAccess;
            return result;
        }

        for (std::uint32_t index = 0; index < job.sample_count; ++index) {
            const auto address = static_cast<std::uint16_t>(
                static_cast<std::uint32_t>(job.base_address) + index);
            BusResponse response = BusResponse::Incomplete;
            if (job.direction == FirDmaDirection::MemoryToFir) {
                final_project::sample_t value = 0;
                response = memory.read(address, value);
                if (response == BusResponse::Ok) {
                    samples_to_fir.write(value);
                }
            } else {
                const final_project::sample_t value = samples_from_fir.read();
                response = memory.write(address, value);
            }
            if (response != BusResponse::Ok) {
                result.response = response;
                return result;
            }
            ++result.transferred;
        }
        result.response = BusResponse::Ok;
        return result;
    }

    template <typename ToFirChannel, typename FromFirChannel,
              typename CancelFn, typename WaitFn>
    FirDmaResult execute_cancellable(
        const FirDmaJob& job,
        FirDmaMemoryIf& memory,
        ToFirChannel& samples_to_fir,
        FromFirChannel& samples_from_fir,
        CancelFn cancelled,
        WaitFn wait_for_progress) {
        FirDmaResult result;
        if (job.sample_count == 0U ||
            static_cast<std::uint32_t>(job.base_address) +
                    job.sample_count > final_project::kMemoryEnd) {
            result.response = BusResponse::InvalidAccess;
            return result;
        }

        for (std::uint32_t index = 0; index < job.sample_count; ++index) {
            if (cancelled()) {
                result.response = BusResponse::Reset;
                return result;
            }
            const auto address = static_cast<std::uint16_t>(
                static_cast<std::uint32_t>(job.base_address) + index);
            BusResponse response = BusResponse::Incomplete;
            if (job.direction == FirDmaDirection::MemoryToFir) {
                final_project::sample_t value = 0;
                response = memory.read(address, value);
                while (response == BusResponse::Ok &&
                       !samples_to_fir.nb_write(value)) {
                    wait_for_progress();
                    if (cancelled()) {
                        result.response = BusResponse::Reset;
                        return result;
                    }
                }
            } else {
                final_project::sample_t value = 0;
                while (!samples_from_fir.nb_read(value)) {
                    wait_for_progress();
                    if (cancelled()) {
                        result.response = BusResponse::Reset;
                        return result;
                    }
                }
                response = memory.write(address, value);
            }
            if (response != BusResponse::Ok) {
                result.response = response;
                return result;
            }
            ++result.transferred;
        }
        result.response = BusResponse::Ok;
        return result;
    }
};

}  // namespace sayac

#endif
