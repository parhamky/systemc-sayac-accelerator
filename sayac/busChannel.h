#ifndef FINAL_SAYAC_BUS_CHANNEL_H
#define FINAL_SAYAC_BUS_CHANNEL_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <systemc.h>

#include "bus_types.hpp"
#include "interfaceClasses.h"

// Corrected and extended form of the supplied SAYAC busChannel.  It preserves
// the class interfaces used in the course model while making all mappings
// explicit and translating global addresses into slave-local addresses.
class busChannel : public sc_channel,
                   public masterSide_if<16>,
                   public slaveSide_if<16> {
public:
    struct Mapping {
        bool valid = false;
        std::uint16_t base = 0;
        std::uint32_t size = 0;
    };

    struct DecodedAddress {
        int slave = -1;
        std::uint16_t localAddress = 0;
    };

    explicit busChannel(sc_module_name name) : sc_channel(name) {}

    void mapSlave(int slaveID, std::uint16_t base, std::uint32_t size) {
        validateSlave(slaveID);
        if (size == 0U || static_cast<std::uint32_t>(base) + size > 0x10000U) {
            throw std::invalid_argument("invalid SAYAC channel mapping");
        }

        const std::uint32_t end = static_cast<std::uint32_t>(base) + size;
        for (std::size_t index = 0; index < mappings_.size(); ++index) {
            if (!mappings_[index].valid || static_cast<int>(index) == slaveID) {
                continue;
            }
            const std::uint32_t otherBegin = mappings_[index].base;
            const std::uint32_t otherEnd = otherBegin + mappings_[index].size;
            if (static_cast<std::uint32_t>(base) < otherEnd &&
                otherBegin < end) {
                throw std::invalid_argument("overlapping SAYAC channel mapping");
            }
        }
        mappings_[static_cast<std::size_t>(slaveID)] = {true, base, size};
    }

    DecodedAddress decodeAddress(std::uint16_t address) const {
        for (std::size_t index = 0; index < mappings_.size(); ++index) {
            const Mapping& mapping = mappings_[index];
            if (!mapping.valid) {
                continue;
            }
            const std::uint32_t begin = mapping.base;
            const std::uint32_t end = begin + mapping.size;
            if (address >= begin && address < end) {
                return {static_cast<int>(index),
                        static_cast<std::uint16_t>(address - begin)};
            }
        }
        std::ostringstream message;
        message << "unmapped SAYAC channel address 0x" << std::hex << address;
        throw std::out_of_range(message.str());
    }

    // Name retained from the supplied implementation for defense traceability.
    int decodeSlave(sc_uint<16> address) {
        return decodeAddress(static_cast<std::uint16_t>(address.to_uint())).slave;
    }

    int getPriorityMaster() const {
        for (std::size_t master = 0; master < requesting_.size(); ++master) {
            if (requesting_[master]) {
                return static_cast<int>(master);
            }
        }
        return -1;
    }

    void masterMMreq(sc_lv<16> addr,
                     sc_lv<16> writeData,
                     sc_lv<16>& readData,
                     int masterID,
                     sc_logic readMem,
                     sc_logic writeMem) override {
        validateMaster(masterID);
        requesting_[static_cast<std::size_t>(masterID)] = true;
        while (getPriorityMaster() != masterID) {
            wait(operationCompleted_);
        }

        busBusy_.lock();
        requesting_[static_cast<std::size_t>(masterID)] = false;

        const DecodedAddress decoded = decodeAddress(
            static_cast<std::uint16_t>(addr.to_uint()));
        activeSlave_ = decoded.slave;
        localAddress_ = decoded.localAddress;
        writeData_ = writeData;
        readEnable_ = readMem;
        writeEnable_ = writeMem;

        request_[static_cast<std::size_t>(activeSlave_)].notify(SC_ZERO_TIME);
        wait(slaveOperationCompleted_);
        readData = readData_;

        activeSlave_ = -1;
        busBusy_.unlock();
        operationCompleted_.notify(SC_ZERO_TIME);
    }

    void slaveMMcollection(int slaveID,
                           sc_lv<16>& addr,
                           sc_lv<16>& data,
                           sc_logic& readEnable,
                           sc_logic& writeEnable) override {
        validateSlave(slaveID);
        // Each notification represents exactly one transaction.  Waiting
        // unconditionally here prevents an idle-high legacy target from
        // collecting the still-active request twice before the master wakes.
        wait(request_[static_cast<std::size_t>(slaveID)]);
        addr = localAddress_;
        data = writeData_;
        readEnable = readEnable_;
        writeEnable = writeEnable_;
    }

    void slaveMMresponse(sc_lv<16>& readData) override {
        readData_ = readData;
        slaveOperationCompleted_.notify(SC_ZERO_TIME);
    }

private:
    std::array<Mapping, final_project::kChannelTargetCount> mappings_{};
    std::array<bool, final_project::kChannelInitiatorCount> requesting_{};
    std::array<sc_event, final_project::kChannelTargetCount> request_;
    sc_mutex busBusy_;
    sc_event slaveOperationCompleted_;
    sc_event operationCompleted_;

    int activeSlave_ = -1;
    sc_lv<16> localAddress_ = 0;
    sc_lv<16> writeData_ = 0;
    sc_lv<16> readData_ = 0;
    sc_logic readEnable_ = SC_LOGIC_0;
    sc_logic writeEnable_ = SC_LOGIC_0;

    static void validateMaster(int masterID) {
        if (masterID < 0 ||
            masterID >= static_cast<int>(final_project::kChannelInitiatorCount)) {
            throw std::out_of_range("invalid SAYAC channel master ID");
        }
    }

    static void validateSlave(int slaveID) {
        if (slaveID < 0 ||
            slaveID >= static_cast<int>(final_project::kChannelTargetCount)) {
            throw std::out_of_range("invalid SAYAC channel slave ID");
        }
    }
};

#endif
