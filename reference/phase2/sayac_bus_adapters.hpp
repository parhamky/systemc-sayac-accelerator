#ifndef FINAL_SAYAC_BUS_ADAPTERS_HPP
#define FINAL_SAYAC_BUS_ADAPTERS_HPP

#include <cstdint>
#include <systemc.h>

#include "bus_types.hpp"

namespace final_project {

/*
 * Signal-type adapters for the supplied SAYAC wired Bus.
 *
 * The original bus remains unchanged and continues to carry sc_logic/sc_lv
 * handshakes. These adapters only connect the newer typed FIR, FIR-DMA, and
 * processor bracket ports to those existing wires.
 */
SC_MODULE(SayacTargetAdapter) {
    sc_in<sc_logic> t_cs;
    sc_in<sc_lv<16>> t_addr;
    sc_in<sc_lv<16>> t_in;
    sc_out<sc_lv<16>> t_out;
    sc_in<sc_logic> t_wr;
    sc_in<sc_logic> t_rd;
    sc_out<sc_logic> t_ready;

    sc_out<bool> select;
    sc_out<address_signal_t> addr;
    sc_out<data_signal_t> wdata;
    sc_in<data_signal_t> rdata;
    sc_out<bool> write;
    sc_out<bool> read;
    sc_in<bool> ready;

    SC_CTOR(SayacTargetAdapter) {
        SC_METHOD(forward_request);
        sensitive << t_cs << t_addr << t_in << t_wr << t_rd;
        SC_METHOD(return_response);
        sensitive << rdata << ready;
    }

private:
    void forward_request() {
        select.write(t_cs.read() == SC_LOGIC_1);
        addr.write(t_addr.read().to_uint());
        wdata.write(t_in.read().to_int());
        write.write(t_wr.read() == SC_LOGIC_1);
        read.write(t_rd.read() == SC_LOGIC_1);
    }

    void return_response() {
        t_out.write(sc_lv<16>(
            static_cast<std::uint16_t>(rdata.read().to_int())));
        t_ready.write(ready.read() ? SC_LOGIC_1 : SC_LOGIC_0);
    }
};

SC_MODULE(SayacInitiatorAdapter) {
    sc_in<address_signal_t> addr;
    sc_out<data_signal_t> rdata;
    sc_in<data_signal_t> wdata;
    sc_in<bool> read;
    sc_in<bool> write;
    sc_out<bool> ready;

    sc_out<sc_lv<16>> i_addr;
    sc_in<sc_lv<16>> i_in;
    sc_out<sc_lv<16>> i_out;
    sc_out<sc_logic> i_rd;
    sc_out<sc_logic> i_wr;
    sc_in<sc_logic> i_ready;

    SC_CTOR(SayacInitiatorAdapter) {
        SC_METHOD(forward_request);
        sensitive << addr << wdata << read << write;
        SC_METHOD(return_response);
        sensitive << i_in << i_ready;
    }

private:
    void forward_request() {
        i_addr.write(sc_lv<16>(addr.read().to_uint()));
        i_out.write(sc_lv<16>(
            static_cast<std::uint16_t>(wdata.read().to_int())));
        i_rd.write(read.read() ? SC_LOGIC_1 : SC_LOGIC_0);
        i_wr.write(write.read() ? SC_LOGIC_1 : SC_LOGIC_0);
    }

    void return_response() {
        rdata.write(i_in.read().to_int());
        ready.write(i_ready.read() == SC_LOGIC_1);
    }
};

}  // namespace final_project

#endif
