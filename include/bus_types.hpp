#ifndef FINAL_BUS_TYPES_HPP
#define FINAL_BUS_TYPES_HPP

#include <systemc.h>

namespace final_project {

using address_signal_t = sc_dt::sc_uint<16>;
using data_signal_t = sc_dt::sc_int<16>;
using sample_t = std::int16_t;

constexpr int kInitiatorCount = 3;
constexpr int kTargetCount = 6;

constexpr int kProcessorInitiator = 0;
constexpr int kLegacyDmaInitiator = 1;
constexpr int kFirDmaInitiator = 2;

constexpr int kMemoryTarget = 0;
constexpr int kMmaTarget = 1;
constexpr int kLegacyDmaTarget = 2;
constexpr int kPicTarget = 3;
constexpr int kFirDmaTarget = 4;
constexpr int kFirTarget = 5;

// Phase 2 and Phase 3 keep the same initiator and target ordering.
constexpr int kChannelInitiatorCount = kInitiatorCount;
constexpr int kChannelTargetCount = kTargetCount;

constexpr int kChannelProcessorInitiator = kProcessorInitiator;
constexpr int kChannelLegacyDmaInitiator = kLegacyDmaInitiator;
constexpr int kChannelFirDmaInitiator = kFirDmaInitiator;

constexpr int kChannelMemoryTarget = kMemoryTarget;
constexpr int kChannelMmaTarget = kMmaTarget;
constexpr int kChannelLegacyDmaTarget = kLegacyDmaTarget;
constexpr int kChannelPicTarget = kPicTarget;
constexpr int kChannelFirDmaTarget = kFirDmaTarget;
constexpr int kChannelFirTarget = kFirTarget;

}  // namespace final_project

#endif
