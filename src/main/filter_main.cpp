#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <systemc.h>

#include "System.h"
#include "address_map.hpp"
#include "internal/audio_utils.hpp"

int sc_main(int argc, char* argv[]) {
    try {
        const std::string input_path =
            argc > 1 ? argv[1] : "build/work/noisy.txt";
        const std::string coefficient_path =
            argc > 2 ? argv[2] : "data/coefficients.txt";
        const std::string output_path =
            argc > 3 ? argv[3] : "results/clean.txt";
        const std::string summary_path =
            argc > 4 ? argv[4] : "build/work/phase3_filter_summary.txt";
        const std::string trace_path =
            argc > 5 ? argv[5] : "build/work/phase3_filter_trace.csv";
        const auto noisy = final_project::read_text_samples(input_path);
        const auto coefficients =
            final_project::read_text_samples(coefficient_path);

        if (noisy.empty() ||
            noisy.size() > final_project::kAudioWindowSamples) {
            throw std::runtime_error(
                "Phase 3 filter input must fit the SAYAC audio RAM window");
        }
        if (coefficients.size() != final_project::kFirTapCount) {
            throw std::runtime_error("Phase 3 FIR requires exactly 31 taps");
        }

        sc_core::sc_clock clk("clk", 10, sc_core::SC_NS);
        sc_core::sc_signal<bool> reset;
        const sayac::ProcessorWorkload workload{
            filter_program, noisy.size(), 5U};
        sayac::System system("system", workload, noisy.size());
        system.clk(clk);
        system.reset(reset);
        reset.write(false);

        system.memory.load_vector(final_project::kCoefficientMemoryBase,
                                  coefficients);
        system.memory.load_vector(final_project::kAudioMemoryBase, noisy);

        sc_core::sc_start();

        const auto clean = system.memory.read_vector(
            final_project::kAudioMemoryBase, noisy.size());
        final_project::require_equal(
            clean, final_project::golden_filter(noisy, coefficients),
            "Phase 3 abstract-channel clean output");
        final_project::write_text_samples(output_path, clean);
        system.bus_monitor.write_csv(trace_path);

        std::ofstream summary(summary_path);
        summary << "status=PASS\n"
                << "implementation=abstract_channel\n"
                << "program=filter\n"
                << "processor=transaction_level_processor_bracket\n"
                << "channel=SharedBusChannel\n"
                << "legacy_adapters=Hierarchical Channels with RTL-style interfaces\n"
                << "initiators=processor+legacy_dma+fir_dma\n"
                << "targets=ram+mma+legacy_dma+pic+fir_dma+fir\n"
                << "memory_map_source=include/address_map.h\n"
                << "storage=in_place\n"
                << "legacy_devices=present_and_idle\n"
                << "input_samples=" << noisy.size() << '\n'
                << "chunks=" << system.fir.processed_chunks() << '\n'
                << "fir_processed_samples="
                << system.fir.processed_samples() << '\n'
                << "simulation_time=" << sc_core::sc_time_stamp() << '\n';

        std::cout << "[Phase 3 verification] PASS: " << clean.size()
                  << " FIR samples completed on the full abstract-channel "
                     "SAYAC platform\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "[Phase 3 filter error] " << error.what() << '\n';
        return 1;
    }
}
