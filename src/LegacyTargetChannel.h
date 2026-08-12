#ifndef SAYAC_LEGACY_TARGET_CHANNEL_H
#define SAYAC_LEGACY_TARGET_CHANNEL_H

#include <cstdint>
#include <stdexcept>
#include <systemc.h>

#include "BusInterface.h"

namespace sayac {

/*
 * LegacyTargetChannel (Assignment Part 5)
 * Transaction target externally and RTL-style bus master internally.
 * It hides address/data/read/write/chip-select/ready handshaking for an
 * existing SAYAC peripheral.
 */
template <int Width>
class LegacyTargetChannel : public sc_core::sc_module, public BusTargetIf {
public:
    sc_core::sc_in<sc_dt::sc_logic> clk;
    sc_core::sc_in<bool> reset;
    sc_core::sc_export<BusTargetIf> target_export;

    LegacyTargetChannel(sc_core::sc_module_name name,
                        unsigned timeout_cycles = 64U)
        : sc_core::sc_module(name),
          target_export("target_export"),
          timeout_cycles_(timeout_cycles) {
        if (timeout_cycles_ == 0U) {
            throw std::invalid_argument("legacy target timeout must be nonzero");
        }
        target_export.bind(*this);
    }

    void bind_legacy_target(
        sc_core::sc_in<sc_dt::sc_logic>& chip_select,
        sc_core::sc_in<sc_dt::sc_lv<Width>>& address,
        sc_core::sc_in<sc_dt::sc_lv<Width>>& write_data,
        sc_core::sc_out<sc_dt::sc_lv<Width>>& read_data,
        sc_core::sc_in<sc_dt::sc_logic>& write_enable,
        sc_core::sc_in<sc_dt::sc_logic>& read_enable,
        sc_core::sc_out<sc_dt::sc_logic>& ready) {
        chip_select(chip_select_);
        address(address_);
        write_data(write_data_);
        read_data(read_data_);
        write_enable(write_enable_);
        read_enable(read_enable_);
        ready(ready_);
    }

    void transport_local(BusTransaction& transaction) override {
        if (transaction.local_address > 0xFFFFU || reset.read()) {
            transaction.response = reset.read()
                ? BusResponse::Reset : BusResponse::InvalidAccess;
            return;
        }

        address_.write(transaction.local_address);
        write_data_.write(transaction.data);
        read_enable_.write(transaction.command == BusCommand::Read
                               ? sc_dt::SC_LOGIC_1
                               : sc_dt::SC_LOGIC_0);
        write_enable_.write(transaction.command == BusCommand::Write
                                ? sc_dt::SC_LOGIC_1
                                : sc_dt::SC_LOGIC_0);
        chip_select_.write(sc_dt::SC_LOGIC_1);

        bool completed = false;
        for (unsigned cycle = 0; cycle < timeout_cycles_; ++cycle) {
            wait(clk.posedge_event() | reset.posedge_event());
            wait(sc_core::SC_ZERO_TIME);
            if (reset.read()) {
                clear_signals();
                transaction.response = BusResponse::Reset;
                return;
            }
            if (ready_.read() == sc_dt::SC_LOGIC_1) {
                completed = true;
                break;
            }
        }

        if (completed) {
            if (transaction.command == BusCommand::Read) {
                transaction.data = static_cast<std::uint16_t>(
                    read_data_.read().to_uint());
            }
            transaction.response = BusResponse::Ok;
        } else {
            transaction.response = BusResponse::Timeout;
        }

        clear_signals();
        wait(clk.posedge_event() | reset.posedge_event());
        wait(sc_core::SC_ZERO_TIME);
        if (reset.read()) {
            transaction.response = BusResponse::Reset;
        }
    }

private:
    unsigned timeout_cycles_;
    sc_core::sc_signal<sc_dt::sc_logic> chip_select_;
    sc_core::sc_signal<sc_dt::sc_lv<Width>> address_;
    sc_core::sc_signal<sc_dt::sc_lv<Width>> write_data_;
    sc_core::sc_signal<sc_dt::sc_lv<Width>> read_data_;
    sc_core::sc_signal<sc_dt::sc_logic> write_enable_;
    sc_core::sc_signal<sc_dt::sc_logic> read_enable_;
    sc_core::sc_signal<sc_dt::sc_logic> ready_;

    void clear_signals() {
        chip_select_.write(sc_dt::SC_LOGIC_0);
        address_.write(0);
        write_data_.write(0);
        write_enable_.write(sc_dt::SC_LOGIC_0);
        read_enable_.write(sc_dt::SC_LOGIC_0);
    }
};

}  // namespace sayac

#endif
