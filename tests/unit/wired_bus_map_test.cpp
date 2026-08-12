#include <stdexcept>
#include <systemc.h>

#include "Bus.h"
#include "address_map.hpp"
#include "bus_types.hpp"

int sc_main(int, char**) {
    static_assert(final_project::kMemoryBase == 0x0000U);
    static_assert(final_project::kMemoryWords == 0xB000U);
    static_assert(final_project::kMmaBase == 0xB000U);
    static_assert(final_project::kLegacyDmaBase == 0xB008U);
    static_assert(final_project::kPicBase == 0xB010U);
    static_assert(final_project::kFirDmaBase == 0xB018U);
    static_assert(final_project::kFirBase == 0xB01CU);
    static_assert(final_project::kFirEnd == 0xB040U);

    // This compile-time type is the supplied SAYAC wired bus, not the removed
    // custom Phase 2 replacement.
    using WiredSayacBus =
        ::Bus<16, final_project::kInitiatorCount,
              final_project::kTargetCount>;
    if (sizeof(WiredSayacBus) == 0U) {
        throw std::runtime_error("supplied SAYAC Bus type is unavailable");
    }
    return 0;
}
