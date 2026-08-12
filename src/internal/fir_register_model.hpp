#ifndef SAYAC_COMMON_FIR_REGISTER_MODEL_HPP
#define SAYAC_COMMON_FIR_REGISTER_MODEL_HPP

#include <cstddef>
#include <cstdint>

#include "address_map.hpp"
#include "internal/bus_transaction.hpp"
#include "internal/fir_core.hpp"

namespace sayac {

struct FirRegisterWriteResult {
    BusResponse response = BusResponse::InvalidAccess;
    bool start_requested = false;
};

/*
 * FirRegisterModel (Assignment Part 1)
 * Programmer-visible FIR target state shared by Phase 2 and Phase 3.
 * It owns MMIO, interrupt, start, and history-clear semantics; adapters own
 * signal-level or transaction-level communication.
 */
class FirRegisterModel {
public:
    FirRegisterWriteResult write(std::uint32_t address,
                                 std::uint16_t value) {
        if (address == final_project::fir_register::kControl) {
            if ((value & final_project::fir_register::kClearHistory) != 0U) {
                core_.clear_history();
            }
            control_ = static_cast<std::uint16_t>(
                value & ~(final_project::fir_register::kStart |
                          final_project::fir_register::kClearHistory));
            return {
                BusResponse::Ok,
                (value & final_project::fir_register::kStart) != 0U &&
                    (status_ & final_project::fir_register::kStatusBusy) ==
                        0U};
        }
        if (address == final_project::fir_register::kStatus) {
            if ((value & final_project::fir_register::kStatusIrqPending) !=
                0U) {
                irq_pending_ = false;
                status_ &= static_cast<std::uint16_t>(
                    ~final_project::fir_register::kStatusIrqPending);
            }
            return {BusResponse::Ok, false};
        }
        if (address == final_project::fir_register::kSampleCount) {
            sample_count_ = value;
            return {BusResponse::Ok, false};
        }
        if (address >= final_project::fir_register::kCoefficientBase &&
            address < final_project::fir_register::kCoefficientBase +
                          final_project::kFirTapCount) {
            core_.set_coefficient(
                address - final_project::fir_register::kCoefficientBase,
                static_cast<final_project::sample_t>(value));
            return {BusResponse::Ok, false};
        }
        return {};
    }

    BusResponse read(std::uint32_t address, std::uint16_t& value) const {
        if (address == final_project::fir_register::kControl) {
            value = control_;
        } else if (address == final_project::fir_register::kStatus) {
            value = status_;
        } else if (address == final_project::fir_register::kSampleCount) {
            value = sample_count_;
        } else if (address >=
                       final_project::fir_register::kCoefficientBase &&
                   address < final_project::fir_register::kCoefficientBase +
                                 final_project::kFirTapCount) {
            value = static_cast<std::uint16_t>(core_.coefficient(
                address - final_project::fir_register::kCoefficientBase));
        } else {
            value = 0;
            return BusResponse::InvalidAccess;
        }
        return BusResponse::Ok;
    }

    std::uint16_t begin_job() {
        status_ = final_project::fir_register::kStatusBusy |
                  (irq_pending_
                       ? final_project::fir_register::kStatusIrqPending
                       : 0U);
        return sample_count_;
    }

    void complete_job() {
        ++processed_chunks_;
        irq_pending_ = true;
        status_ = final_project::fir_register::kStatusDone |
                  final_project::fir_register::kStatusIrqPending;
    }

    void fail_job() {
        irq_pending_ = true;
        status_ = final_project::fir_register::kStatusError |
                  final_project::fir_register::kStatusIrqPending;
    }

    void reset() {
        control_ = 0;
        status_ = 0;
        sample_count_ = 0;
        irq_pending_ = false;
        core_.clear_history();
    }

    final_project::sample_t process(final_project::sample_t sample) {
        return core_.process(sample);
    }

    void clear_history() { core_.clear_history(); }
    bool interrupt_pending() const { return irq_pending_; }
    std::size_t processed_chunks() const { return processed_chunks_; }
    std::size_t processed_samples() const { return core_.processed_samples(); }

private:
    FirCore core_;
    std::uint16_t control_ = 0;
    std::uint16_t status_ = 0;
    std::uint16_t sample_count_ = 0;
    std::size_t processed_chunks_ = 0;
    bool irq_pending_ = false;
};

}  // namespace sayac

#endif
