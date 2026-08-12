#ifndef FINAL_SAYAC_CHANNEL_MEMORY_H
#define FINAL_SAYAC_CHANNEL_MEMORY_H

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "bus_types.hpp"

// Channel-package Memory interface with deterministic test-bench loading.
// This replaces the supplied machine-specific Windows initialization path.
template <int N>
SC_MODULE(Memory) {
    sc_in<sc_logic> clk;
    sc_in<sc_logic> t_cs;
    sc_in<sc_lv<N>> t_addr;
    sc_in<sc_lv<N>> t_in;
    sc_out<sc_lv<N>> t_out;
    sc_in<sc_logic> t_wr;
    sc_in<sc_logic> t_rd;
    sc_out<sc_logic> t_ready;

    SC_HAS_PROCESS(Memory);

    Memory(sc_module_name name, std::size_t words)
        : sc_module(name), words_(words, 0) {
        SC_THREAD(run);
    }

    void load_word(std::size_t address, final_project::sample_t value) {
        words_.at(address) = value;
    }

    void load_vector(
        std::size_t address,
        const std::vector<final_project::sample_t>& values) {
        if (address + values.size() > words_.size()) {
            throw std::out_of_range("initial data does not fit SAYAC memory");
        }
        for (std::size_t index = 0; index < values.size(); ++index) {
            words_[address + index] = values[index];
        }
    }

    std::vector<final_project::sample_t> read_vector(
        std::size_t address, std::size_t count) const {
        if (address + count > words_.size()) {
            throw std::out_of_range("requested data does not fit SAYAC memory");
        }
        return std::vector<final_project::sample_t>(
            words_.begin() + static_cast<std::ptrdiff_t>(address),
            words_.begin() + static_cast<std::ptrdiff_t>(address + count));
    }

private:
    std::vector<final_project::sample_t> words_;

    void run() {
        t_out.write(0);
        t_ready.write(SC_LOGIC_0);
        bool servicing = false;

        while (true) {
            wait(clk.posedge_event());
            if (!servicing && t_cs.read() == SC_LOGIC_1 &&
                (t_rd.read() == SC_LOGIC_1 || t_wr.read() == SC_LOGIC_1)) {
                const std::size_t address = t_addr.read().to_uint();
                if (address >= words_.size()) {
                    SC_REPORT_ERROR(name(), "memory address is out of range");
                    t_out.write(0);
                } else if (t_wr.read() == SC_LOGIC_1) {
                    words_[address] = static_cast<final_project::sample_t>(
                        t_in.read().to_int());
                } else {
                    t_out.write(static_cast<std::uint16_t>(words_[address]));
                }
                t_ready.write(SC_LOGIC_1);
                servicing = true;
            } else if (servicing && t_cs.read() != SC_LOGIC_1) {
                t_ready.write(SC_LOGIC_0);
                servicing = false;
            }
        }
    }
};

#endif
