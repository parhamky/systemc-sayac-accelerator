#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "internal/address_regions.hpp"
#include "SharedBusChannel.h"

namespace {

SC_MODULE(RecordingTarget), sayac::BusTargetIf {
    sc_core::sc_export<sayac::BusTargetIf> target_export;

    SC_CTOR(RecordingTarget) : target_export("target_export") {
        target_export.bind(*this);
    }

    void transport_local(sayac::BusTransaction& transaction) override {
        initiators.push_back(transaction.initiator_id);
        per_initiator_sequence.at(transaction.initiator_id).push_back(
            transaction.data);
        if (transaction.local_address == 0xEU) {
            wait(10, sc_core::SC_NS);
        } else {
            wait(1, sc_core::SC_NS);
        }
        transaction.response = transaction.local_address == 0xFU
            ? sayac::BusResponse::TargetError
            : sayac::BusResponse::Ok;
    }

    std::vector<unsigned> initiators;
    std::vector<std::vector<std::uint16_t>> per_initiator_sequence{
        3U};
};

SC_MODULE(ArbitrationWorker) {
    sc_core::sc_port<sayac::BusTransportIf> bus;
    sc_core::sc_event launch;
    sc_core::sc_event completed;

    SC_HAS_PROCESS(ArbitrationWorker);
    ArbitrationWorker(sc_core::sc_module_name name, unsigned initiator_id)
        : sc_core::sc_module(name), initiator_id_(initiator_id) {
        SC_THREAD(run);
    }

    void start(std::uint32_t address, unsigned count) {
        address_ = address;
        requested_count_ = count;
        last_response = sayac::BusResponse::Incomplete;
        launch.notify(sc_core::SC_ZERO_TIME);
    }

    unsigned completed_jobs = 0;
    sayac::BusResponse last_response = sayac::BusResponse::Incomplete;

private:
    unsigned initiator_id_;
    std::uint32_t address_ = 0x1000U;
    unsigned requested_count_ = 0;

    void run() {
        while (true) {
            wait(launch);
            const unsigned count = requested_count_;
            const std::uint32_t address = address_;
            for (unsigned index = 0; index < count; ++index) {
                sayac::BusTransaction transaction;
                transaction.address = address;
                transaction.command = sayac::BusCommand::Write;
                transaction.data = static_cast<std::uint16_t>(index);
                transaction.initiator_id = initiator_id_;
                bus->transport(transaction);
                last_response = transaction.response;
                ++completed_jobs;
                completed.notify(sc_core::SC_ZERO_TIME);
            }
        }
    }
};

SC_MODULE(ArbitrationScenario) {
    sc_core::sc_out<bool> reset;
    sc_core::sc_out<bool> done;
    sayac::SharedBusChannel& bus;
    RecordingTarget& target;
    ArbitrationWorker& cpu;
    ArbitrationWorker& legacy_dma;
    ArbitrationWorker& fir_dma;

    SC_HAS_PROCESS(ArbitrationScenario);
    ArbitrationScenario(sc_core::sc_module_name name,
                        sayac::SharedBusChannel& shared_bus,
                        RecordingTarget& recording_target,
                        ArbitrationWorker& cpu_worker,
                        ArbitrationWorker& legacy_dma_worker,
                        ArbitrationWorker& fir_dma_worker)
        : sc_core::sc_module(name),
          bus(shared_bus),
          target(recording_target),
          cpu(cpu_worker),
          legacy_dma(legacy_dma_worker),
          fir_dma(fir_dma_worker) {
        SC_THREAD(run);
    }

private:
    void pulse_reset() {
        reset.write(true);
        wait(sc_core::SC_ZERO_TIME);
        reset.write(false);
        wait(sc_core::SC_ZERO_TIME);
    }

    void wait_for(unsigned cpu_jobs,
                  unsigned legacy_jobs,
                  unsigned fir_jobs) {
        while (cpu.completed_jobs < cpu_jobs ||
               legacy_dma.completed_jobs < legacy_jobs ||
               fir_dma.completed_jobs < fir_jobs) {
            wait(cpu.completed | legacy_dma.completed | fir_dma.completed);
        }
    }

    void require_history(std::size_t begin,
                         const std::vector<unsigned>& expected,
                         const char* message) {
        const auto& history = bus.grant_history();
        if (history.size() < begin + expected.size()) {
            SC_REPORT_ERROR(name(), "grant history is shorter than expected");
            return;
        }
        for (std::size_t index = 0; index < expected.size(); ++index) {
            if (history[begin + index] != expected[index]) {
                SC_REPORT_ERROR(name(), message);
                return;
            }
        }
    }

    void run() {
        done.write(false);
        reset.write(false);
        wait(1, sc_core::SC_NS);

        // Two simultaneous initiators.
        pulse_reset();
        std::size_t begin = bus.grant_history().size();
        const unsigned cpu_goal = cpu.completed_jobs + 1U;
        const unsigned legacy_goal = legacy_dma.completed_jobs + 1U;
        cpu.start(0x1000U, 1U);
        legacy_dma.start(0x1000U, 1U);
        wait_for(cpu_goal, legacy_goal, fir_dma.completed_jobs);
        require_history(begin, {0U, 1U},
                        "two-initiator round robin is not deterministic");

        // Three simultaneous initiators.
        pulse_reset();
        begin = bus.grant_history().size();
        const unsigned cpu_three = cpu.completed_jobs + 1U;
        const unsigned legacy_three = legacy_dma.completed_jobs + 1U;
        const unsigned fir_three = fir_dma.completed_jobs + 1U;
        cpu.start(0x1000U, 1U);
        legacy_dma.start(0x1000U, 1U);
        fir_dma.start(0x1000U, 1U);
        wait_for(cpu_three, legacy_three, fir_three);
        require_history(begin, {0U, 1U, 2U},
                        "three-initiator round robin is not deterministic");

        // Continuous CPU traffic while FIR DMA is active.
        pulse_reset();
        begin = bus.grant_history().size();
        const unsigned cpu_continuous = cpu.completed_jobs + 16U;
        const unsigned fir_active = fir_dma.completed_jobs + 8U;
        cpu.start(0x1000U, 16U);
        fir_dma.start(0x1000U, 8U);
        wait_for(cpu_continuous, legacy_dma.completed_jobs, fir_active);
        const auto& history = bus.grant_history();
        unsigned fir_grants = 0;
        for (std::size_t index = begin; index < history.size(); ++index) {
            fir_grants += history[index] == 2U ? 1U : 0U;
        }
        if (fir_grants != 8U) {
            SC_REPORT_ERROR(name(), "FIR DMA starved under CPU traffic");
        }

        // Continuous legacy DMA traffic while CPU accesses registers.
        pulse_reset();
        begin = bus.grant_history().size();
        const unsigned cpu_controls = cpu.completed_jobs + 10U;
        const unsigned legacy_continuous = legacy_dma.completed_jobs + 20U;
        cpu.start(0x1000U, 10U);
        legacy_dma.start(0x1000U, 20U);
        wait_for(cpu_controls, legacy_continuous, fir_dma.completed_jobs);
        unsigned cpu_grants = 0;
        for (std::size_t index = begin; index < bus.grant_history().size();
             ++index) {
            cpu_grants += bus.grant_history()[index] == 0U ? 1U : 0U;
        }
        if (cpu_grants != 10U) {
            SC_REPORT_ERROR(name(), "CPU starved under legacy DMA traffic");
        }

        // Equal continuous load proves long-run no-starvation and ordering.
        pulse_reset();
        begin = bus.grant_history().size();
        const unsigned cpu_many = cpu.completed_jobs + 30U;
        const unsigned legacy_many = legacy_dma.completed_jobs + 30U;
        const unsigned fir_many = fir_dma.completed_jobs + 30U;
        cpu.start(0x1000U, 30U);
        legacy_dma.start(0x1000U, 30U);
        fir_dma.start(0x1000U, 30U);
        wait_for(cpu_many, legacy_many, fir_many);
        for (unsigned index = 0; index < 90U; ++index) {
            const unsigned expected = index % 3U;
            if (bus.grant_history().at(begin + index) != expected) {
                SC_REPORT_ERROR(name(),
                                "long-run round robin allowed starvation");
                break;
            }
        }

        // Unmapped and target errors must release ownership.
        pulse_reset();
        const unsigned cpu_error = cpu.completed_jobs + 1U;
        const unsigned fir_after_error = fir_dma.completed_jobs + 1U;
        cpu.start(0x2000U, 1U);
        fir_dma.start(0x1000U, 1U);
        wait_for(cpu_error, legacy_dma.completed_jobs, fir_after_error);
        if (cpu.last_response != sayac::BusResponse::UnmappedAddress ||
            fir_dma.last_response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "unmapped error retained bus ownership");
        }
        const unsigned legacy_target_error = legacy_dma.completed_jobs + 1U;
        const unsigned cpu_after_error = cpu.completed_jobs + 1U;
        legacy_dma.start(0x100FU, 1U);
        cpu.start(0x1000U, 1U);
        wait_for(cpu_after_error, legacy_target_error,
                 fir_dma.completed_jobs);
        if (legacy_dma.last_response != sayac::BusResponse::TargetError ||
            cpu.last_response != sayac::BusResponse::Ok) {
            SC_REPORT_ERROR(name(), "target error retained bus ownership");
        }

        // Reset completes both active and queued requests with RESET and
        // restores initiator zero as the deterministic first grant.
        pulse_reset();
        const unsigned cpu_reset = cpu.completed_jobs + 1U;
        const unsigned legacy_reset = legacy_dma.completed_jobs + 1U;
        const unsigned fir_reset = fir_dma.completed_jobs + 1U;
        cpu.start(0x100EU, 1U);
        legacy_dma.start(0x100EU, 1U);
        fir_dma.start(0x100EU, 1U);
        wait(1, sc_core::SC_NS);
        reset.write(true);
        wait_for(cpu_reset, legacy_reset, fir_reset);
        if (cpu.last_response != sayac::BusResponse::Reset ||
            legacy_dma.last_response != sayac::BusResponse::Reset ||
            fir_dma.last_response != sayac::BusResponse::Reset) {
            SC_REPORT_ERROR(name(), "reset did not complete pending requests");
        }
        reset.write(false);
        wait(sc_core::SC_ZERO_TIME);

        begin = bus.grant_history().size();
        const unsigned cpu_final = cpu.completed_jobs + 1U;
        const unsigned legacy_final = legacy_dma.completed_jobs + 1U;
        const unsigned fir_final = fir_dma.completed_jobs + 1U;
        cpu.start(0x1000U, 1U);
        legacy_dma.start(0x1000U, 1U);
        fir_dma.start(0x1000U, 1U);
        wait_for(cpu_final, legacy_final, fir_final);
        require_history(begin, {0U, 1U, 2U},
                        "reset did not restore initial arbitration state");

        done.write(true);
        sc_core::sc_stop();
    }
};

}  // namespace

int sc_main(int, char**) {
    const std::vector<sayac::AddressRegion> regions{
        {0x1000U, 0x10U, 0U, "recording_target"},
    };
    sc_core::sc_signal<bool> reset;
    sc_core::sc_signal<bool> done;
    sayac::SharedBusChannel bus("bus", 3U, 1U, regions);
    bus.reset(reset);
    RecordingTarget target("target");
    bus.target_ports[0](target.target_export);
    sayac::TransactionMonitor monitor("monitor");
    bus.monitor(monitor.monitor_export);

    ArbitrationWorker cpu("cpu", 0U);
    ArbitrationWorker legacy_dma("legacy_dma", 1U);
    ArbitrationWorker fir_dma("fir_dma", 2U);
    cpu.bus(bus.transport_export);
    legacy_dma.bus(bus.transport_export);
    fir_dma.bus(bus.transport_export);

    ArbitrationScenario scenario(
        "scenario", bus, target, cpu, legacy_dma, fir_dma);
    scenario.reset(reset);
    scenario.done(done);

    sc_core::sc_start(1, sc_core::SC_US);
    if (!done.read()) {
        throw std::runtime_error("round-robin arbitration test timed out");
    }
    std::size_t reset_entries = 0U;
    for (const auto& entry : monitor.entries()) {
        reset_entries += entry.response == sayac::BusResponse::Reset ? 1U : 0U;
    }
    if (reset_entries != 3U) {
        throw std::runtime_error("reset transactions were not fully traced");
    }
    return 0;
}
