#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <systemc.h>

#include "address_map.hpp"
#include "internal/audio_utils.hpp"
#include "filter_system.hpp"

int sc_main(int argc, char* argv[]) {
    try {
        const std::string input_path =
            argc > 1 ? argv[1] : "build/work/noisy.txt";
        const std::string coefficient_path =
            argc > 2 ? argv[2] : "data/coefficients.txt";
        const std::string output_path =
            argc > 3 ? argv[3] : "results/clean.txt";
        const std::string summary_path =
            argc > 4 ? argv[4] : "build/work/phase2_filter_summary.txt";

        const auto noisy = final_project::read_text_samples(input_path);
        const auto coefficients =
            final_project::read_text_samples(coefficient_path);
        if (noisy.empty() ||
            noisy.size() > final_project::kAudioWindowSamples) {
            throw std::runtime_error(
                "wired filter input must fit the SAYAC audio RAM window");
        }
        if (coefficients.size() != final_project::kFirTapCount) {
            throw std::runtime_error("the FIR requires exactly 31 taps");
        }

        sc_clock clk("clk", 10, SC_NS);
        sc_signal<bool> reset("reset");
        final_project::WiredFilterSystem system("wired_filter_system",
                                                noisy.size());
        system.clk(clk);
        system.reset(reset);
        reset.write(false);
        system.memory->load_vector(final_project::kCoefficientMemoryBase,
                                   coefficients);
        system.memory->load_vector(final_project::kAudioMemoryBase, noisy);

        sc_start();

        const auto clean = system.memory->read_vector(
            final_project::kAudioMemoryBase, noisy.size());
        final_project::require_equal(
            clean, final_project::golden_filter(noisy, coefficients),
            "wired clean output");
        final_project::write_text_samples(output_path, clean);

        std::ofstream summary(summary_path);
        summary << "status=PASS\n"
                << "implementation=wired_bus\n"
                << "address_bits=16\n"
                << "storage=in_place\n"
                << "input_samples=" << noisy.size() << '\n'
                << "fir_taps=" << coefficients.size() << '\n'
                << "chunks=" << system.fir->processed_chunks() << '\n'
                << "fir_processed_samples="
                << system.fir->processed_samples() << '\n'
                << "clean_samples=" << clean.size() << '\n'
                << "simulation_time=" << sc_time_stamp() << '\n';

        std::cout << "[wired verification] PASS: " << clean.size()
                  << " in-place samples match the reference\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "[wired filter error] " << error.what() << '\n';
        return 1;
    }
}
