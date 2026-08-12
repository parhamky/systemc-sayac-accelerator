#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <systemc.h>

#include "address_map.hpp"
#include "internal/fir_core.hpp"

int sc_main(int, char**) {
    sayac::FirCore core;
    core.set_coefficient(0U, 32767);
    if (core.process(32767) != 32766) {
        throw std::runtime_error("Q1.15 identity coefficient is incorrect");
    }

    core.clear_history();
    for (std::size_t tap = 0; tap < final_project::kFirTapCount; ++tap) {
        core.set_coefficient(tap, 32767);
    }
    final_project::sample_t saturated = 0;
    for (std::size_t index = 0; index < final_project::kFirTapCount; ++index) {
        saturated = core.process(32767);
    }
    if (saturated != 32767) {
        throw std::runtime_error("positive FIR saturation failed");
    }

    core.clear_history();
    for (std::size_t tap = 0; tap < final_project::kFirTapCount; ++tap) {
        core.set_coefficient(tap, 0);
    }
    core.set_coefficient(1U, 16384);
    if (core.process(1000) != 0 || core.process(0) != 500) {
        throw std::runtime_error("FIR history was not preserved");
    }
    core.clear_history();
    if (core.process(0) != 0) {
        throw std::runtime_error("FIR history clear failed");
    }
    return 0;
}
