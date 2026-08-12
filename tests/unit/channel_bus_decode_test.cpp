#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <systemc.h>

#include "address_map.hpp"
#include "bus_types.hpp"
#include "busChannel.h"

namespace {

void require_decode(const busChannel& bus,
                    std::uint16_t address,
                    std::size_t expected_slave,
                    std::uint16_t expected_local_address) {
    const auto decoded = bus.decodeAddress(address);
    if (decoded.slave != static_cast<int>(expected_slave) ||
        decoded.localAddress != expected_local_address) {
        throw std::runtime_error("channel-bus decoder returned a wrong mapping");
    }
}

}  // namespace

int sc_main(int, char**) {
    using namespace final_project;

    busChannel bus("bus");
    bus.mapSlave(kChannelMemoryTarget,
                 static_cast<std::uint16_t>(kMemoryBase),
                 kMemoryWords);
    bus.mapSlave(kChannelMmaTarget,
                 static_cast<std::uint16_t>(kMmaBase),
                 kMmaRange);
    bus.mapSlave(kChannelLegacyDmaTarget,
                 static_cast<std::uint16_t>(kLegacyDmaBase),
                 kLegacyDmaRange);
    bus.mapSlave(kChannelPicTarget,
                 static_cast<std::uint16_t>(kPicBase),
                 kPicRange);
    bus.mapSlave(kChannelFirDmaTarget,
                 static_cast<std::uint16_t>(kFirDmaBase),
                 kFirDmaRange);
    bus.mapSlave(kChannelFirTarget,
                 static_cast<std::uint16_t>(kFirBase),
                 kFirRange);

    require_decode(bus, 0x0000U, kChannelMemoryTarget, 0x0000U);
    require_decode(bus, 0xAFFFU, kChannelMemoryTarget, 0xAFFFU);
    require_decode(bus, 0xB000U, kChannelMmaTarget, 0x0000U);
    require_decode(bus, 0xB007U, kChannelMmaTarget, 0x0007U);
    require_decode(bus, 0xB008U, kChannelLegacyDmaTarget, 0x0000U);
    require_decode(bus, 0xB00FU, kChannelLegacyDmaTarget, 0x0007U);
    require_decode(bus, 0xB010U, kChannelPicTarget, 0x0000U);
    require_decode(bus, 0xB017U, kChannelPicTarget, 0x0007U);
    require_decode(bus, 0xB018U, kChannelFirDmaTarget, 0x0000U);
    require_decode(bus, 0xB01BU, kChannelFirDmaTarget, 0x0003U);
    require_decode(bus, 0xB01CU, kChannelFirTarget, 0x0000U);
    require_decode(bus, 0xB03FU, kChannelFirTarget, 0x0023U);

    bool unmapped_rejected = false;
    try {
        static_cast<void>(bus.decodeAddress(0xB040U));
    } catch (const std::out_of_range&) {
        unmapped_rejected = true;
    }
    if (!unmapped_rejected) {
        throw std::runtime_error("channel-bus decoder accepted an unmapped address");
    }

    std::cout << "[channel decode] PASS: complete SAYAC + FIR memory map "
                 "produces target-local addresses\n";
    return 0;
}
