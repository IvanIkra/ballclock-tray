#include "ble.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/queue.h>
#include <freertos/ringbuf.h>

#include <list>

static constexpr int kMaxLinks = 2;
static constexpr size_t kInboxBytes = 8192;
static constexpr uint32_t kSendGiveUpMs = 5000;

static BleHandlers hooks;
static NimBLEServer* server = nullptr;
static NimBLECharacteristic* rsp = nullptr;
static NimBLECharacteristic* events = nullptr;
static RingbufHandle_t inbox = nullptr;  // written frames: [connection][frame]
static QueueHandle_t goneQueue = nullptr;

static struct Link {
    int conn = -1;
    rpc::Reassembler frames;
} links[kMaxLinks];

struct Out {
    uint16_t conn;
    rpc::Reply reply;
    rpc::ReplyFrames frames;  // points into reply.body: list nodes stay put
    uint32_t since;
};
static std::list<Out> outbox;

class ServerEvents : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* s, NimBLEConnInfo& info) override {
        s->setDataLen(info.getConnHandle(), 251);
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int) override {
        const uint16_t conn = info.getConnHandle();
        xQueueSend(goneQueue, &conn, 0);
    }
};

class Requests : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        if (!info.isEncrypted()) return;
        const NimBLEAttValue v = c->getValue();
        static uint8_t item[2 + BLE_ATT_ATTR_MAX_LEN];  // not on the small stack of this one task
        const uint16_t conn = info.getConnHandle();
        memcpy(item, &conn, 2);
        const size_t n = v.size() < BLE_ATT_ATTR_MAX_LEN ? v.size() : BLE_ATT_ATTR_MAX_LEN;
        memcpy(item + 2, v.data(), n);
        // waits for loop() to make room, which slows the phone down
        xRingbufferSend(inbox, item, n + 2, pdMS_TO_TICKS(100));
    }
};

class Firmware : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        if (!info.isEncrypted()) return;
        const NimBLEAttValue v = c->getValue();
        hooks.firmware(info.getConnHandle(), v.data(), v.size());
    }
};

void bleBegin(const BleHandlers& handlers) {
    hooks = handlers;
    inbox = xRingbufferCreate(kInboxBytes, RINGBUF_TYPE_NOSPLIT);
    goneQueue = xQueueCreate(8, sizeof(uint16_t));
    NimBLEDevice::init(kBleName);
    NimBLEDevice::setMTU(517);
    NimBLEDevice::setSecurityAuth(true, false, true);  // bonding, LE Secure Connections, Just Works
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
    // the identity key, to know a phone again behind its changing address
    NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
    NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

    server = NimBLEDevice::createServer();
    server->setCallbacks(new ServerEvents());
    NimBLEService* service = server->createService(kBleService);
    NimBLECharacteristic* req = service->createCharacteristic(
        kBleRpcReq, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE_ENC);
    req->setCallbacks(new Requests());
    rsp = service->createCharacteristic(kBleRpcRsp, NIMBLE_PROPERTY::NOTIFY);
    events = service->createCharacteristic(kBleEvent, NIMBLE_PROPERTY::NOTIFY);
    NimBLECharacteristic* ota = service->createCharacteristic(
        kBleOtaData, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE_ENC);
    ota->setCallbacks(new Firmware());
    server->start();
}

static Link* linkOf(uint16_t conn) {
    for (auto& l : links)
        if (l.conn == conn) return &l;
    for (auto& l : links)
        if (l.conn < 0) {
            l.conn = conn;
            l.frames.reset();
            return &l;
        }
    return nullptr;
}

static uint16_t mtuOf(uint16_t conn) { return server->getPeerMTU(conn); }

void bleReply(uint16_t conn, uint8_t id, const rpc::Reply& reply) {
    outbox.push_back(Out{conn, reply, rpc::ReplyFrames(), millis()});
    Out& o = outbox.back();
    o.frames = rpc::ReplyFrames(id, o.reply.status, o.reply.type,
                                reinterpret_cast<const uint8_t*>(o.reply.body.c_str()), o.reply.body.length());
}

// A few frames of the first reply; a full radio buffer leaves the rest for
// the next pass.
static void sendReplies(void (*between)()) {
    if (outbox.empty()) return;
    Out& o = outbox.front();
    const uint16_t mtu = mtuOf(o.conn);
    uint8_t frame[BLE_ATT_ATTR_MAX_LEN];
    for (int k = 0; k < 6 && !o.frames.done(); k++) {
        const size_t n = o.frames.frame(frame, mtu);
        if (!n || !rsp->notify(frame, n, o.conn)) break;
        o.frames.advance(n);
        o.since = millis();
        between();
    }
    if (o.frames.done() || !mtu || millis() - o.since > kSendGiveUpMs) {
        void (*after)() = o.reply.after;
        outbox.pop_front();
        if (after) after();
    }
}

static void takeRequest() {
    size_t size = 0;
    for (;;) {
        uint8_t* item = static_cast<uint8_t*>(xRingbufferReceive(inbox, &size, 0));
        if (!item) return;
        uint16_t conn;
        memcpy(&conn, item, 2);
        Link* link = linkOf(conn);
        const bool complete = link && link->frames.feed(item + 2, size - 2, millis());
        vRingbufferReturnItem(inbox, item);
        if (!complete) continue;
        rpc::Request r;
        const bool ok = rpc::parseRequest(link->frames.payload(), r);
        r.peer = conn;
        r.id = link->frames.id();
        link->frames.reset();
        const rpc::Reply reply = ok ? hooks.request(r) : rpc::Reply(400, "text/plain", "bad request");
        if (reply.status) bleReply(conn, r.id, reply);
        return;  // one at a time
    }
}

void bleLoop(void (*between)()) {
    uint16_t conn;
    while (xQueueReceive(goneQueue, &conn, 0)) {
        for (auto& l : links)
            if (l.conn == conn) l.conn = -1;
        for (auto it = outbox.begin(); it != outbox.end();) {
            if (it->conn != conn) {
                ++it;
                continue;
            }
            void (*after)() = it->reply.after;
            it = outbox.erase(it);
            if (after) after();
        }
        hooks.gone(conn);
    }
    if (outbox.empty()) takeRequest();
    sendReplies(between);
}

bool bleEvent(uint16_t conn, const uint8_t* data, size_t n) { return events->notify(data, n, conn); }

std::vector<uint16_t> bleConnections() { return server->getPeerDevices(); }

static std::string hex(const NimBLEAddress& a) {
    std::string out;
    for (const char c : a.toString())
        if (c != ':') out += c;
    return out;
}

std::string bleIdentity(uint16_t conn) {
    const NimBLEConnInfo info = server->getPeerInfoByHandle(conn);
    if (!info.isEncrypted() || !info.isBonded()) return "";
    return hex(info.getIdAddress());
}

void bleForget(const std::string& id) {
    for (int i = NimBLEDevice::getNumBonds() - 1; i >= 0; i--) {
        const NimBLEAddress a = NimBLEDevice::getBondedAddress(i);
        if (hex(a) == id) NimBLEDevice::deleteBond(a);
    }
}

void bleForgetAll() { NimBLEDevice::deleteAllBonds(); }

void bleAdvertise(uint8_t flags) {
    static int shown = -1;
    static uint32_t checkedAt = 0;
    const uint32_t now = millis();
    if (now - checkedAt < 500) return;
    checkedAt = now;
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if (flags != shown) {
        shown = flags;
        adv->stop();
        NimBLEAdvertisementData data, scan;
        data.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
        data.setCompleteServices(NimBLEUUID(kBleService));  // phones filter on it
        scan.setName(kBleName);
        const uint8_t extra[4] = {kCompanyId & 0xff, kCompanyId >> 8, kProto, flags};
        scan.setManufacturerData(extra, sizeof(extra));
        adv->enableScanResponse(true);
        adv->setAdvertisementData(data);
        adv->setScanResponseData(scan);
        adv->setMinInterval(480);  // 300 ms in 0.625 ms units
        adv->setMaxInterval(520);
    }
    // two phones at once are plenty
    if (server->getConnectedCount() < kMaxLinks && !adv->isAdvertising()) adv->start();
}
