#ifndef SAYAC_PHASE3_ADDRESS_REGIONS_HPP
#define SAYAC_PHASE3_ADDRESS_REGIONS_HPP

#include <array>
#include <cstdint>

#include "address_map.hpp"
#include "bus_types.hpp"

namespace sayac {

struct AddressRegion {
    std::uint32_t base = 0;
    std::uint32_t size = 0;
    unsigned target_index = 0;
    const char* name = "unnamed";
};

inline constexpr std::array<AddressRegion, 6> kPhase3AddressRegions{{
    {final_project::kMemoryBase, final_project::kMemoryWords,
     final_project::kChannelMemoryTarget, "ram"},
    {final_project::kMmaBase, final_project::kMmaRange,
     final_project::kChannelMmaTarget, "mma"},
    {final_project::kLegacyDmaBase, final_project::kLegacyDmaRange,
     final_project::kChannelLegacyDmaTarget, "legacy_dma"},
    {final_project::kPicBase, final_project::kPicRange,
     final_project::kChannelPicTarget, "pic"},
    {final_project::kFirDmaBase, final_project::kFirDmaRange,
     final_project::kChannelFirDmaTarget, "fir_dma"},
    {final_project::kFirBase, final_project::kFirRange,
     final_project::kChannelFirTarget, "fir"},
}};

}  // namespace sayac

#endif
