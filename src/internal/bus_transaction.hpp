#ifndef SAYAC_COMMON_BUS_TRANSACTION_HPP
#define SAYAC_COMMON_BUS_TRANSACTION_HPP

#include <cstdint>
#include <systemc.h>

namespace sayac {

enum class BusCommand {
    Read,
    Write
};

enum class BusResponse {
    Incomplete,
    Ok,
    UnmappedAddress,
    InvalidAccess,
    Timeout,
    TargetError,
    Reset
};

inline const char* to_string(BusCommand command) {
    return command == BusCommand::Read ? "READ" : "WRITE";
}

inline const char* to_string(BusResponse response) {
    switch (response) {
    case BusResponse::Incomplete:
        return "INCOMPLETE";
    case BusResponse::Ok:
        return "OK";
    case BusResponse::UnmappedAddress:
        return "UNMAPPED_ADDRESS";
    case BusResponse::InvalidAccess:
        return "INVALID_ACCESS";
    case BusResponse::Timeout:
        return "TIMEOUT";
    case BusResponse::TargetError:
        return "TARGET_ERROR";
    case BusResponse::Reset:
        return "RESET";
    }
    return "UNKNOWN";
}

struct BusTransaction {
    std::uint32_t address = 0;
    std::uint32_t local_address = 0;
    std::uint16_t data = 0;
    BusCommand command = BusCommand::Read;
    unsigned initiator_id = 0;
    sc_core::sc_time delay = sc_core::SC_ZERO_TIME;
    BusResponse response = BusResponse::Incomplete;
};

}  // namespace sayac

#endif
