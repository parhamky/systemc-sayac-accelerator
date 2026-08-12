#ifndef SAYAC_PHASE3_CHANNEL_MEMORY_TARGET_HPP
#define SAYAC_PHASE3_CHANNEL_MEMORY_TARGET_HPP

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "bus_types.hpp"
#include "BusInterface.h"

namespace sayac {

/*
 * ChannelMemoryTarget (Assignment Part 5)
 * Native transaction target for the original SAYAC RAM region.
 * Processor and DMA accesses arrive only through BusTargetIf.
 */
SC_MODULE(ChannelMemoryTarget), BusTargetIf {
    sc_core::sc_export<BusTargetIf> target_export;

    SC_HAS_PROCESS(ChannelMemoryTarget);

    ChannelMemoryTarget(sc_core::sc_module_name name, std::size_t words)
        : sc_core::sc_module(name),
          target_export("target_export"),
          words_(words, 0) {
        target_export.bind(*this);
    }

    void transport_local(BusTransaction& transaction) override {
        if (transaction.local_address >= words_.size()) {
            transaction.response = BusResponse::InvalidAccess;
            return;
        }
        if (transaction.command == BusCommand::Write) {
            words_[transaction.local_address] =
                static_cast<final_project::sample_t>(transaction.data);
        } else {
            transaction.data = static_cast<std::uint16_t>(
                words_[transaction.local_address]);
        }
        transaction.response = BusResponse::Ok;
    }

    void load_vector(
        std::size_t address,
        const std::vector<final_project::sample_t>& values) {
        if (address + values.size() > words_.size()) {
            throw std::out_of_range("initial data does not fit channel RAM");
        }
        for (std::size_t index = 0; index < values.size(); ++index) {
            words_[address + index] = values[index];
        }
    }

    std::vector<final_project::sample_t> read_vector(
        std::size_t address, std::size_t count) const {
        if (address + count > words_.size()) {
            throw std::out_of_range("requested data does not fit channel RAM");
        }
        return std::vector<final_project::sample_t>(
            words_.begin() + static_cast<std::ptrdiff_t>(address),
            words_.begin() + static_cast<std::ptrdiff_t>(address + count));
    }

private:
    std::vector<final_project::sample_t> words_;
};

}  // namespace sayac

#endif
