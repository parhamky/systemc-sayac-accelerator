#ifndef FINAL_SAYAC_TYPED_TRANSACTORS_H
#define FINAL_SAYAC_TYPED_TRANSACTORS_H

#include <cstddef>
#include <cstdint>
#include <systemc.h>

#include "bus_types.hpp"
#include "interfaceClasses.h"

inline final_project::sample_t sayacBitsToSample(const sc_lv<16>& value) {
    std::uint16_t bits = 0;
    for (int bit = 0; bit < 16; ++bit) {
        if (value[bit] == SC_LOGIC_1) {
            bits |= static_cast<std::uint16_t>(1U << bit);
        }
    }
    return static_cast<final_project::sample_t>(bits);
}

// Adapter for the new typed FIR-DMA master port.  It calls the same supplied
// masterSide_if channel interface as the legacy CPU and original DMA.
SC_MODULE(TypedTransactor) {
    sc_in<final_project::address_signal_t> addrBus;
    sc_in<final_project::data_signal_t> dataBusOut;
    sc_in<bool> readMem;
    sc_in<bool> writeMem;
    sc_out<bool> memReady;
    sc_out<final_project::data_signal_t> dataBus;
    sc_port<masterSide_if<16>> bus;

    SC_HAS_PROCESS(TypedTransactor);

    TypedTransactor(sc_module_name name, int masterID)
        : sc_module(name), masterID_(masterID) {
        SC_THREAD(transactor_process);
    }

private:
    int masterID_;

    void transactor_process() {
        dataBus.write(0);
        memReady.write(false);
        while (true) {
            while (!readMem.read() && !writeMem.read()) {
                wait(readMem.value_changed_event() |
                     writeMem.value_changed_event());
            }

            memReady.write(false);
            sc_lv<16> readValue = 0;
            bus->masterMMreq(
                sc_lv<16>(addrBus.read().to_uint()),
                sc_lv<16>(static_cast<std::uint16_t>(
                    dataBusOut.read().to_int())),
                readValue, masterID_,
                readMem.read() ? SC_LOGIC_1 : SC_LOGIC_0,
                writeMem.read() ? SC_LOGIC_1 : SC_LOGIC_0);
            dataBus.write(sayacBitsToSample(readValue));
            memReady.write(true);

            while (readMem.read() || writeMem.read()) {
                wait(readMem.value_changed_event() |
                     writeMem.value_changed_event());
            }
            memReady.write(false);
        }
    }
};

// Adapter for the typed RAM/FIR/FIR-DMA target ports.
SC_MODULE(TypedSlaveTransactor) {
    sc_port<slaveSide_if<16>> bus_port;
    sc_in<bool> clk;
    sc_out<bool> select;
    sc_out<final_project::address_signal_t> addrBus;
    sc_out<final_project::data_signal_t> writeData;
    sc_out<bool> readMem;
    sc_out<bool> writeMem;
    sc_in<final_project::data_signal_t> dataBus;
    sc_in<bool> memReady;

    SC_HAS_PROCESS(TypedSlaveTransactor);

    TypedSlaveTransactor(sc_module_name name, int slaveID)
        : sc_module(name), slaveID_(slaveID) {
        SC_THREAD(slave_process);
    }

private:
    int slaveID_;

    void slave_process() {
        select.write(false);
        readMem.write(false);
        writeMem.write(false);
        addrBus.write(0);
        writeData.write(0);

        while (true) {
            sc_lv<16> address = 0;
            sc_lv<16> data = 0;
            sc_logic readEnable = SC_LOGIC_0;
            sc_logic writeEnable = SC_LOGIC_0;
            bus_port->slaveMMcollection(slaveID_, address, data,
                                        readEnable, writeEnable);

            addrBus.write(address.to_uint());
            writeData.write(sayacBitsToSample(data));
            readMem.write(readEnable == SC_LOGIC_1);
            writeMem.write(writeEnable == SC_LOGIC_1);
            select.write(true);

            wait(clk.posedge_event());
            wait(SC_ZERO_TIME);
            while (!memReady.read()) {
                wait(memReady.value_changed_event());
            }

            sc_lv<16> readValue(static_cast<std::uint16_t>(
                dataBus.read().to_int()));
            bus_port->slaveMMresponse(readValue);
            select.write(false);
            readMem.write(false);
            writeMem.write(false);
            addrBus.write(0);
            writeData.write(0);
        }
    }
};

#endif
