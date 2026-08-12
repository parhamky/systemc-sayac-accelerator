#ifndef SAYAC_COMMON_FIR_CORE_HPP
#define SAYAC_COMMON_FIR_CORE_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "address_map.hpp"
#include "bus_types.hpp"

namespace sayac {

/*
 * FirCore (Assignment Part 1)
 * Shared 31-tap Q1.15 FIR calculation used by both communication phases.
 * It owns coefficients and stream history; bus/channel adapters own protocol.
 */
class FirCore {
public:
    FirCore() {
        coefficients_.fill(0);
        history_.fill(0);
    }

    void set_coefficient(std::size_t index, final_project::sample_t value) {
        if (index >= coefficients_.size()) {
            throw std::out_of_range("FIR coefficient index is out of range");
        }
        coefficients_[index] = value;
    }

    final_project::sample_t coefficient(std::size_t index) const {
        if (index >= coefficients_.size()) {
            throw std::out_of_range("FIR coefficient index is out of range");
        }
        return coefficients_[index];
    }

    void clear_history() {
        history_.fill(0);
    }

    final_project::sample_t process(final_project::sample_t sample) {
        for (std::size_t tap = final_project::kFirTapCount - 1U;
             tap > 0U; --tap) {
            history_[tap] = history_[tap - 1U];
        }
        history_[0] = sample;

        std::int64_t accumulator = 0;
        for (std::size_t tap = 0; tap < final_project::kFirTapCount; ++tap) {
            accumulator += static_cast<std::int32_t>(history_[tap]) *
                           static_cast<std::int32_t>(coefficients_[tap]);
        }
        ++processed_samples_;
        return scale_and_saturate(accumulator);
    }

    std::size_t processed_samples() const {
        return processed_samples_;
    }

    static final_project::sample_t scale_and_saturate(
        std::int64_t accumulator) {
        accumulator >>= 15;
        accumulator = std::clamp<std::int64_t>(accumulator, -32768, 32767);
        return static_cast<final_project::sample_t>(accumulator);
    }

private:
    std::array<final_project::sample_t, final_project::kFirTapCount>
        coefficients_{};
    std::array<final_project::sample_t, final_project::kFirTapCount> history_{};
    std::size_t processed_samples_ = 0;
};

}  // namespace sayac

#endif
