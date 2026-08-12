#ifndef FINAL_SAYAC_MASTER_TRANSACTOR_H
#define FINAL_SAYAC_MASTER_TRANSACTOR_H

#include <systemc.h>

#include "busChannel.h"

// Supplied SAYAC master transactor, with request-release handling added so an
// asserted hardware request cannot be accepted twice.
SC_MODULE(Transactor) {
    int masterID = 0;
    sc_in<sc_lv<16>> addrBus;
    sc_in<sc_lv<16>> dataBusOut;
    sc_in<sc_logic> readMem;
    sc_in<sc_logic> writeMem;
    sc_out<sc_logic> memReady;
    sc_out<sc_lv<16>> dataBus;
    sc_port<masterSide_if<16>> bus;

    SC_CTOR(Transactor) {
        SC_THREAD(transactor_process);
    }

    void transactor_process() {
        dataBus.write(0);
        memReady.write(SC_LOGIC_0);
        while (true) {
            while (readMem.read() != SC_LOGIC_1 &&
                   writeMem.read() != SC_LOGIC_1) {
                wait(readMem.value_changed_event() |
                     writeMem.value_changed_event());
            }

            memReady.write(SC_LOGIC_0);
            sc_lv<16> readValue = 0;
            bus->masterMMreq(addrBus.read(), dataBusOut.read(), readValue,
                             masterID, readMem.read(), writeMem.read());
            dataBus.write(readValue);
            memReady.write(SC_LOGIC_1);

            while (readMem.read() == SC_LOGIC_1 ||
                   writeMem.read() == SC_LOGIC_1) {
                wait(readMem.value_changed_event() |
                     writeMem.value_changed_event());
            }
            memReady.write(SC_LOGIC_0);
        }
    }
};

#endif
