#ifndef FINAL_SAYAC_CHANNEL_INTERFACE_CLASSES_H
#define FINAL_SAYAC_CHANNEL_INTERFACE_CLASSES_H

#include <systemc.h>

// These are the master/slave channel interfaces supplied with the SAYAC
// "System with channel interface".  The response carries one 16-bit word.
template <int N>
class masterSide_if : virtual public sc_interface {
public:
    virtual void masterMMreq(sc_lv<N> addr,
                             sc_lv<N> writeData,
                             sc_lv<16>& readData,
                             int masterID,
                             sc_logic readMem,
                             sc_logic writeMem) = 0;
};

template <int N>
class slaveSide_if : virtual public sc_interface {
public:
    virtual void slaveMMcollection(int slaveID,
                                   sc_lv<16>& addr,
                                   sc_lv<16>& data,
                                   sc_logic& readEnable,
                                   sc_logic& writeEnable) = 0;

    virtual void slaveMMresponse(sc_lv<16>& readData) = 0;
};

#endif
