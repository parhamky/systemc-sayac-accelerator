#ifndef SAYAC_SHARED_BUS_CHANNEL_H
#define SAYAC_SHARED_BUS_CHANNEL_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <stdexcept>
#include <systemc.h>
#include <utility>
#include <vector>

#include "BusInterface.h"
#include "internal/address_regions.hpp"
#include "internal/bus_timing.hpp"
#include "internal/bus_transaction.hpp"
#include "internal/transaction_monitor.hpp"

namespace sayac {

/*
 * SharedBusChannel (Assignment Part 5)
 * Multi-initiator communication/synchronization channel implementing
 * BusTransportIf. It owns round-robin arbitration, decode, timing, response
 * routing, error completion, and transaction-level observability.
 */
class SharedBusChannel : public sc_core::sc_module,
                         public BusTransportIf {
public:
    using TargetPort = sc_core::sc_port<
        BusTargetIf, 1, sc_core::SC_ONE_OR_MORE_BOUND>;

    struct DecodedAddress {
        unsigned target_index = 0;
        std::uint32_t local_address = 0;
        const char* region_name = "unnamed";
    };

    sc_core::sc_in<bool> reset;
    sc_core::sc_export<BusTransportIf> transport_export;
    sc_core::sc_vector<TargetPort> target_ports;
    sc_core::sc_port<BusMonitorIf, 1, sc_core::SC_ZERO_OR_MORE_BOUND> monitor;

    SC_HAS_PROCESS(SharedBusChannel);

    SharedBusChannel(sc_core::sc_module_name name,
                     unsigned initiator_count,
                     unsigned target_count,
                     std::vector<AddressRegion> regions,
                     BusTimingConfig timing = {})
        : sc_core::sc_module(name),
          transport_export("transport_export"),
          target_ports("target_ports", target_count),
          initiator_count_(initiator_count),
          regions_(std::move(regions)),
          target_used_(target_count, false),
          pending_(initiator_count),
          last_granted_(initiator_count == 0U ? 0U
                                               : initiator_count - 1U),
          timing_(timing) {
        if (initiator_count_ == 0U || target_count == 0U) {
            throw std::invalid_argument(
                "shared bus requires initiators and targets");
        }
        validate_address_regions(target_count, regions_);
        for (const AddressRegion& region : regions_) {
            target_used_[region.target_index] = true;
        }
        transport_export.bind(*this);

        SC_THREAD(arbitrate);
        SC_METHOD(handle_reset);
        sensitive << reset.pos();
        dont_initialize();
    }

    template <std::size_t RegionCount>
    SharedBusChannel(sc_core::sc_module_name name,
                     unsigned initiator_count,
                     unsigned target_count,
                     const std::array<AddressRegion, RegionCount>& regions,
                     BusTimingConfig timing = {})
        : SharedBusChannel(name, initiator_count, target_count,
                           std::vector<AddressRegion>(regions.begin(),
                                                      regions.end()),
                           timing) {}

    std::optional<DecodedAddress> decode(std::uint32_t address) const {
        for (const AddressRegion& region : regions_) {
            const std::uint64_t end =
                static_cast<std::uint64_t>(region.base) + region.size;
            if (address >= region.base && address < end) {
                return DecodedAddress{
                    region.target_index, address - region.base, region.name};
            }
        }
        return std::nullopt;
    }

    static void validate_address_regions(
        unsigned target_count,
        const std::vector<AddressRegion>& regions) {
        for (std::size_t index = 0; index < regions.size(); ++index) {
            const AddressRegion& region = regions[index];
            const std::uint64_t end =
                static_cast<std::uint64_t>(region.base) + region.size;
            if (region.size == 0U || end > 0x10000ULL ||
                region.target_index >= target_count) {
                throw std::invalid_argument("invalid shared-bus address region");
            }

            for (std::size_t other_index = index + 1U;
                 other_index < regions.size(); ++other_index) {
                const AddressRegion& other = regions[other_index];
                const std::uint64_t other_end =
                    static_cast<std::uint64_t>(other.base) + other.size;
                if (region.base < other_end && other.base < end) {
                    throw std::invalid_argument(
                        "overlapping shared-bus address regions");
                }
            }
        }
    }

    // Blocking transport is intentionally restricted to SC_THREAD/SC_CTHREAD
    // callers.  The request remains queued until the arbitration thread grants
    // it and the complete target transaction (including errors) finishes.
    void transport(BusTransaction& transaction) override {
        transaction.response = BusResponse::Incomplete;
        if (transaction.initiator_id >= initiator_count_ ||
            transaction.address > 0xFFFFU) {
            transaction.response = BusResponse::InvalidAccess;
            trace_immediate(transaction, "invalid_access");
            return;
        }
        if (reset.read()) {
            transaction.response = BusResponse::Reset;
            trace_immediate(transaction, "reset_asserted");
            return;
        }

        PendingRequest request(transaction, sc_core::sc_time_stamp());
        pending_[transaction.initiator_id].push_back(&request);
        request_event_.notify(sc_core::SC_ZERO_TIME);
        wait(request.completion);
    }

    unsigned last_granted_initiator() const { return last_granted_; }
    const std::vector<unsigned>& grant_history() const {
        return grant_history_;
    }

protected:
    void end_of_elaboration() override {
        for (std::size_t index = 0; index < target_used_.size(); ++index) {
            if (target_used_[index] && target_ports[index].size() == 0U) {
                SC_REPORT_ERROR(name(), "mapped target port is not bound");
            }
        }
    }

private:
    struct PendingRequest {
        PendingRequest(BusTransaction& bus_transaction,
                       sc_core::sc_time requested_at)
            : transaction(&bus_transaction),
              request_time(requested_at),
              request_data(bus_transaction.data) {}
        BusTransaction* transaction = nullptr;
        sc_core::sc_event completion;
        sc_core::sc_time request_time = sc_core::SC_ZERO_TIME;
        sc_core::sc_time grant_time = sc_core::SC_ZERO_TIME;
        std::uint16_t request_data = 0;
    };

    unsigned initiator_count_;
    std::vector<AddressRegion> regions_;
    std::vector<bool> target_used_;
    std::vector<std::deque<PendingRequest*>> pending_;
    unsigned last_granted_;
    std::vector<unsigned> grant_history_;
    PendingRequest* active_ = nullptr;
    bool reset_during_active_ = false;
    sc_core::sc_event request_event_;
    BusTimingConfig timing_;

    bool has_pending_request() const {
        for (const auto& queue : pending_) {
            if (!queue.empty()) {
                return true;
            }
        }
        return false;
    }

    PendingRequest* choose_next() {
        for (unsigned offset = 1U; offset <= initiator_count_; ++offset) {
            const unsigned candidate =
                (last_granted_ + offset) % initiator_count_;
            if (!pending_[candidate].empty()) {
                PendingRequest* request = pending_[candidate].front();
                pending_[candidate].pop_front();
                last_granted_ = candidate;
                grant_history_.push_back(candidate);
                return request;
            }
        }
        return nullptr;
    }

    void handle_reset() {
        last_granted_ = initiator_count_ - 1U;
        reset_during_active_ = active_ != nullptr;
        for (auto& queue : pending_) {
            while (!queue.empty()) {
                PendingRequest* request = queue.front();
                queue.pop_front();
                request->grant_time = sc_core::sc_time_stamp();
                request->transaction->response = BusResponse::Reset;
                trace(*request, nullptr, "reset_before_grant");
                request->completion.notify(sc_core::SC_ZERO_TIME);
            }
        }
        request_event_.notify(sc_core::SC_ZERO_TIME);
    }

    void execute(PendingRequest& request) {
        BusTransaction& transaction = *request.transaction;
        if (!timing_.functional_mode) {
            wait(timing_.arbitration_latency);
        }
        request.grant_time = sc_core::sc_time_stamp();
        const auto decoded = decode(transaction.address);
        if (!decoded.has_value()) {
            if (!timing_.functional_mode) {
                wait(timing_.address_phase_latency);
                wait(transaction.command == BusCommand::Read
                         ? timing_.read_response_latency
                         : timing_.write_response_latency);
            }
            transaction.response = BusResponse::UnmappedAddress;
            trace(request, nullptr);
            request.completion.notify(sc_core::SC_ZERO_TIME);
            return;
        }

        transaction.local_address = decoded->local_address;
        if (!timing_.functional_mode) {
            wait(timing_.address_phase_latency);
        }
        try {
            target_ports[decoded->target_index]->transport_local(transaction);
            if (reset_during_active_ || reset.read()) {
                transaction.response = BusResponse::Reset;
            } else if (transaction.response == BusResponse::Incomplete) {
                transaction.response = BusResponse::TargetError;
            }
        } catch (...) {
            transaction.response = BusResponse::TargetError;
        }
        if (!timing_.functional_mode) {
            wait(transaction.command == BusCommand::Read
                     ? timing_.read_response_latency
                     : timing_.write_response_latency);
        }
        trace(request, &*decoded);
        request.completion.notify(sc_core::SC_ZERO_TIME);
    }

    void trace(PendingRequest& request,
               const DecodedAddress* decoded,
               const char* region_override = nullptr) {
        BusTransaction& transaction = *request.transaction;
        const sc_core::sc_time completion_time = sc_core::sc_time_stamp();
        transaction.delay += completion_time - request.request_time;
        if (monitor.size() == 0U) {
            return;
        }
        BusTraceEntry entry;
        entry.timestamp = completion_time;
        entry.request_time = request.request_time;
        entry.grant_time = request.grant_time;
        entry.completion_time = completion_time;
        entry.wait_duration = request.grant_time - request.request_time;
        entry.initiator_id = transaction.initiator_id;
        entry.target_id = decoded == nullptr
            ? -1 : static_cast<int>(decoded->target_index);
        entry.region = region_override != nullptr
            ? region_override
            : (decoded == nullptr ? "unmapped" : decoded->region_name);
        entry.command = transaction.command;
        entry.global_address = transaction.address;
        entry.local_address = transaction.local_address;
        entry.write_data = transaction.command == BusCommand::Write
            ? request.request_data : 0U;
        entry.read_data = transaction.command == BusCommand::Read
            ? transaction.data : 0U;
        entry.response = transaction.response;
        monitor->record(entry);
    }

    void trace_immediate(BusTransaction& transaction, const char* region) {
        const sc_core::sc_time now = sc_core::sc_time_stamp();
        if (monitor.size() == 0U) {
            return;
        }
        BusTraceEntry entry;
        entry.timestamp = now;
        entry.request_time = now;
        entry.grant_time = now;
        entry.completion_time = now;
        entry.wait_duration = sc_core::SC_ZERO_TIME;
        entry.initiator_id = transaction.initiator_id;
        entry.target_id = -1;
        entry.region = region;
        entry.command = transaction.command;
        entry.global_address = transaction.address;
        entry.local_address = transaction.local_address;
        entry.write_data = transaction.command == BusCommand::Write
            ? transaction.data : 0U;
        entry.read_data = transaction.command == BusCommand::Read
            ? transaction.data : 0U;
        entry.response = transaction.response;
        monitor->record(entry);
    }

    void arbitrate() {
        while (true) {
            while (!has_pending_request()) {
                wait(request_event_);
            }
            while (has_pending_request()) {
                if (reset.read()) {
                    wait(reset.negedge_event());
                    continue;
                }
                active_ = choose_next();
                if (active_ == nullptr) {
                    break;
                }
                reset_during_active_ = false;
                execute(*active_);
                active_ = nullptr;
            }
        }
    }
};

}  // namespace sayac

#endif
