#ifndef SAYAC_LEGACY_INITIATOR_CHANNEL_H
#define SAYAC_LEGACY_INITIATOR_CHANNEL_H

#include <cstdint>
#include <systemc.h>

#include "BusInterface.h"

namespace sayac {

/*
 * LegacyInitiatorChannel (Assignment Part 5)
 * Converts the existing SAYAC DMA's RTL-style master handshake into an
 * abstract BusTransportIf transaction while keeping those wires private.
 */
template <int Width>
class LegacyInitiatorChannel : public sc_core::sc_module {
public:
    sc_core::sc_in<sc_dt::sc_logic> clk;
    sc_core::sc_in<bool> reset;
    sc_core::sc_port<BusTransportIf> bus;

    SC_HAS_PROCESS(LegacyInitiatorChannel);

    LegacyInitiatorChannel(sc_core::sc_module_name name,
                           unsigned initiator_id)
        : sc_core::sc_module(name), initiator_id_(initiator_id) {
        SC_THREAD(run);
    }

    void bind_legacy_initiator(
        sc_core::sc_out<sc_dt::sc_lv<Width>>& address,
        sc_core::sc_in<sc_dt::sc_lv<Width>>& read_data,
        sc_core::sc_out<sc_dt::sc_lv<Width>>& write_data,
        sc_core::sc_out<sc_dt::sc_logic>& write_enable,
        sc_core::sc_out<sc_dt::sc_logic>& read_enable,
        sc_core::sc_in<sc_dt::sc_logic>& ready) {
        address(address_);
        read_data(read_data_);
        write_data(write_data_);
        write_enable(write_enable_);
        read_enable(read_enable_);
        ready(ready_);
    }

    BusResponse last_response() const { return last_response_; }

private:
    unsigned initiator_id_;
    BusResponse last_response_ = BusResponse::Incomplete;
    sc_core::sc_signal<sc_dt::sc_lv<Width>> address_;
    sc_core::sc_signal<sc_dt::sc_lv<Width>> read_data_;
    sc_core::sc_signal<sc_dt::sc_lv<Width>> write_data_;
    sc_core::sc_signal<sc_dt::sc_logic> write_enable_;
    sc_core::sc_signal<sc_dt::sc_logic> read_enable_;
    sc_core::sc_signal<sc_dt::sc_logic> ready_;

    void run() {
        read_data_.write(0);
        ready_.write(sc_dt::SC_LOGIC_0);
        while (true) {
            while (reset.read() ||
                   (read_enable_.read() != sc_dt::SC_LOGIC_1 &&
                    write_enable_.read() != sc_dt::SC_LOGIC_1)) {
                wait(reset.negedge_event() | read_enable_.value_changed_event() |
                     write_enable_.value_changed_event());
            }

            BusTransaction transaction;
            transaction.address = address_.read().to_uint();
            transaction.data = static_cast<std::uint16_t>(
                write_data_.read().to_uint());
            transaction.command =
                read_enable_.read() == sc_dt::SC_LOGIC_1
                    ? BusCommand::Read : BusCommand::Write;
            transaction.initiator_id = initiator_id_;
            bus->transport(transaction);
            last_response_ = transaction.response;
            if (transaction.response == BusResponse::Ok &&
                transaction.command == BusCommand::Read) {
                read_data_.write(transaction.data);
            } else if (transaction.response != BusResponse::Ok) {
                read_data_.write(0);
            }
            ready_.write(sc_dt::SC_LOGIC_1);

            while (!reset.read() &&
                   (read_enable_.read() == sc_dt::SC_LOGIC_1 ||
                    write_enable_.read() == sc_dt::SC_LOGIC_1)) {
                wait(reset.posedge_event() | read_enable_.value_changed_event() |
                     write_enable_.value_changed_event());
            }
            ready_.write(sc_dt::SC_LOGIC_0);
        }
    }
};

}  // namespace sayac

#endif
