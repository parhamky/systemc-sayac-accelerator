#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <systemc.h>

#include "address_map.hpp"
#include "half_speed_processor.hpp"
#include "internal/audio_utils.hpp"
#include "transform_system.hpp"

int sc_main(int argc, char* argv[]) {
    try {
        const std::string input_path =
            argc > 1 ? argv[1] : "results/clean.txt";
        const std::string output_path =
            argc > 2 ? argv[2] : "results/clean_0_5x.txt";
        const std::string summary_path =
            argc > 3 ? argv[3] : "build/work/phase2_0_5x_summary.txt";
        const auto clean = final_project::read_text_samples(input_path);
        if (clean.empty() || clean.size() * 2U >
                                 final_project::kAudioWindowSamples) {
            throw std::runtime_error(
                "0.5x output must fit inside the SAYAC audio RAM window");
        }

        sc_clock clk("clk", 10, SC_NS);
        sc_signal<bool> reset("reset");
        final_project::TransformSystem<final_project::HalfSpeedProcessor>
            system("half_speed_system", clean.size());
        system.clk(clk);
        system.reset(reset);
        reset.write(false);
        system.memory->load_vector(final_project::kAudioMemoryBase, clean);

        sc_start();

        const auto output = system.memory->read_vector(
            final_project::kAudioMemoryBase,
            system.processor->output_samples());
        final_project::require_equal(
            output, final_project::expected_half_speed(clean), "0.5x output");
        final_project::write_text_samples(output_path, output);

        std::ofstream summary(summary_path);
        summary << "status=PASS\n"
                << "program=half_speed\n"
                << "address_bits=16\n"
                << "storage=in_place_backward\n"
                << "input_samples=" << clean.size() << '\n'
                << "output_samples=" << output.size() << '\n'
                << "simulation_time=" << sc_time_stamp() << '\n';

        std::cout << "[0.5x verification] PASS: " << output.size()
                  << " backward-expanded in-place samples\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "[0.5x error] " << error.what() << '\n';
        return 1;
    }
}
