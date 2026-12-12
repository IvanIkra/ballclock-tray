// The Bluetooth LE side: advertising, bonding, the request and reply frames
// (ble_proto.h). NimBLE calls back in its own task; everything here but the
// firmware data runs in loop().
#pragma once
#include <stdint.h>

#include <string>
#include <vector>

#include "rpc.h"

struct BleHandlers {
    rpc::Reply (*request)(const rpc::Request&);  // status 0: answered later with bleReply()
    void (*gone)(uint16_t conn);
    void (*firmware)(uint16_t conn, const uint8_t* data, size_t n);  // in the NimBLE task
};

void bleBegin(const BleHandlers& handlers);
// Takes in requests and sends replies; `between` draws a frame when one is due.
void bleLoop(void (*between)());
void bleReply(uint16_t conn, uint8_t id, const rpc::Reply& reply);
bool bleEvent(uint16_t conn, const uint8_t* data, size_t n);  // false: try again
std::vector<uint16_t> bleConnections();
// The phone's identity address, 12 hex digits, once the link is bonded and
// encrypted; empty before.
std::string bleIdentity(uint16_t conn);
void bleForget(const std::string& id);  // its bond
void bleForgetAll();
void bleAdvertise(uint8_t flags);  // kAdv*; call in every loop
