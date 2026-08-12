#ifndef SAYAC_PHASE3_TRANSACTION_MONITOR_HPP
#define SAYAC_PHASE3_TRANSACTION_MONITOR_HPP

#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <systemc.h>
#include <vector>

#include "internal/bus_transaction.hpp"

namespace sayac {

struct BusTraceEntry {
    sc_core::sc_time timestamp = sc_core::SC_ZERO_TIME;
    sc_core::sc_time request_time = sc_core::SC_ZERO_TIME;
    sc_core::sc_time grant_time = sc_core::SC_ZERO_TIME;
    sc_core::sc_time completion_time = sc_core::SC_ZERO_TIME;
    sc_core::sc_time wait_duration = sc_core::SC_ZERO_TIME;
    unsigned initiator_id = 0;
    int target_id = -1;
    std::string region = "unmapped";
    BusCommand command = BusCommand::Read;
    std::uint32_t global_address = 0;
    std::uint32_t local_address = 0;
    std::uint16_t write_data = 0;
    std::uint16_t read_data = 0;
    BusResponse response = BusResponse::Incomplete;
};

struct BusMonitorIf : virtual sc_core::sc_interface {
    virtual void record(const BusTraceEntry& entry) = 0;
};

/*
 * TransactionMonitor (Assignment Part 5)
 * Passive channel observer recording initiator, command, addresses, data,
 * request/grant/completion times, target, and response without exposing wires.
 */
SC_MODULE(TransactionMonitor), BusMonitorIf {
    sc_core::sc_export<BusMonitorIf> monitor_export;

    SC_CTOR(TransactionMonitor) : monitor_export("monitor_export") {
        monitor_export.bind(*this);
    }

    void record(const BusTraceEntry& entry) override {
        entries_.push_back(entry);
    }

    const std::vector<BusTraceEntry>& entries() const { return entries_; }

    void clear() { entries_.clear(); }

    void write_csv(const std::string& path) const {
        std::ofstream output(path);
        if (!output) {
            throw std::runtime_error("cannot open transaction trace " + path);
        }
        output << "timestamp_ns,initiator_id,target_id,region,command,"
                  "global_address,local_address,write_data,read_data,"
                  "request_ns,grant_ns,completion_ns,wait_ns,response\n";
        for (const BusTraceEntry& entry : entries_) {
            output << entry.timestamp.to_seconds() * 1.0e9 << ','
                   << entry.initiator_id << ',' << entry.target_id << ','
                   << entry.region << ',' << to_string(entry.command) << ','
                   << entry.global_address << ',' << entry.local_address << ','
                   << entry.write_data << ',' << entry.read_data << ','
                   << entry.request_time.to_seconds() * 1.0e9 << ','
                   << entry.grant_time.to_seconds() * 1.0e9 << ','
                   << entry.completion_time.to_seconds() * 1.0e9 << ','
                   << entry.wait_duration.to_seconds() * 1.0e9 << ','
                   << to_string(entry.response) << '\n';
        }
    }

private:
    std::vector<BusTraceEntry> entries_;
};

}  // namespace sayac

#endif
