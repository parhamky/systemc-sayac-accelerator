#ifndef SAYAC_PHASE3_BUS_TIMING_HPP
#define SAYAC_PHASE3_BUS_TIMING_HPP

#include <systemc.h>

namespace sayac {

struct BusTimingConfig {
    sc_core::sc_time arbitration_latency = sc_core::SC_ZERO_TIME;
    sc_core::sc_time address_phase_latency = sc_core::SC_ZERO_TIME;
    sc_core::sc_time read_response_latency = sc_core::SC_ZERO_TIME;
    sc_core::sc_time write_response_latency = sc_core::SC_ZERO_TIME;
    bool functional_mode = true;
};

}  // namespace sayac

#endif
