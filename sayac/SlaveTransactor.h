#ifndef FINAL_SAYAC_SLAVE_TRANSACTOR_H
#define FINAL_SAYAC_SLAVE_TRANSACTOR_H

#include <systemc.h>

#include "interfaceClasses.h"

// Supplied SAYAC slave transactor with a clocked acceptance guard.  The guard
// supports both ordinary low-to-high ready targets and the preserved legacy
// targets whose ready output is high while idle.
SC_MODULE(SlaveTransactor) {
    sc_port<slaveSide_if<16>> bus_port;
    sc_in<sc_logic> clk;
    sc_out<sc_logic> readMem;
    sc_out<sc_logic> writeMem;
    sc_out<sc_logic> cs;
    sc_in<sc_logic> memReady;
    sc_out<sc_lv<16>> addrBus;
    sc_out<sc_lv<16>> writeData;
    sc_in<sc_lv<16>> dataBus;
    int slaveID = 0;

    SC_CTOR(SlaveTransactor) {
        SC_THREAD(slave_process);
    }

    void slave_process() {
        cs.write(SC_LOGIC_0);
        readMem.write(SC_LOGIC_0);
        writeMem.write(SC_LOGIC_0);
        addrBus.write(0);
        writeData.write(0);

        while (true) {
            sc_lv<16> addr = 0;
            sc_lv<16> data = 0;
            sc_logic readEnable = SC_LOGIC_0;
            sc_logic writeEnable = SC_LOGIC_0;
            bus_port->slaveMMcollection(slaveID, addr, data,
                                        readEnable, writeEnable);

            addrBus.write(addr);
            writeData.write(data);
            readMem.write(readEnable);
            writeMem.write(writeEnable);
            cs.write(SC_LOGIC_1);

            wait(clk.posedge_event());
            wait(SC_ZERO_TIME);
            while (memReady.read() != SC_LOGIC_1) {
                wait(memReady.value_changed_event());
            }

            sc_lv<16> readValue = dataBus.read();
            bus_port->slaveMMresponse(readValue);
            cs.write(SC_LOGIC_0);
            readMem.write(SC_LOGIC_0);
            writeMem.write(SC_LOGIC_0);
            addrBus.write(0);
            writeData.write(0);
        }
    }
};

#endif
