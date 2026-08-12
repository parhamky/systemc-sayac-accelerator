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
            argc > 1 ? argv[1] : "results/clean.txt";
        const std::string output_path =
            argc > 2 ? argv[2] : "results/clean_0_5x.txt";
        const std::string summary_path =
            argc > 3 ? argv[3] : "build/work/phase3_0_5x_summary.txt";
        const std::string trace_path =
            argc > 4 ? argv[4] : "build/work/phase3_0_5x_trace.csv";
        const auto clean = final_project::read_text_samples(input_path);
        if (clean.empty() || clean.size() * 2U >
                                 final_project::kAudioWindowSamples) {
            throw std::runtime_error(
                "channel 0.5x output must fit the SAYAC audio RAM window");
        }

        sc_core::sc_clock clk("clk", 10, sc_core::SC_NS);
        sc_core::sc_signal<bool> reset;
        const sayac::ProcessorWorkload workload{
            half_speed_program, clean.size() * 2U, 1U};
        sayac::System system("system", workload, clean.size());
        system.clk(clk);
        system.reset(reset);
        reset.write(false);
        system.memory.load_vector(final_project::kAudioMemoryBase, clean);
        sc_core::sc_start();

        const auto output = system.memory.read_vector(
            final_project::kAudioMemoryBase,
            system.processor.output_samples());
        final_project::require_equal(
            output, final_project::expected_half_speed(clean),
            "channel 0.5x output");
        final_project::write_text_samples(output_path, output);
        system.bus_monitor.write_csv(trace_path);

        std::ofstream summary(summary_path);
        summary << "status=PASS\n"
                << "implementation=abstract_channel\n"
                << "program=half_speed\n"
                << "channel=SharedBusChannel\n"
                << "storage=in_place_backward\n"
                << "input_samples=" << clean.size() << '\n'
                << "output_samples=" << output.size() << '\n'
                << "simulation_time=" << sc_core::sc_time_stamp() << '\n';
        std::cout << "[channel 0.5x verification] PASS: " << output.size()
                  << " exact backward-expanded samples\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "[channel 0.5x error] " << error.what() << '\n';
        return 1;
    }
}
