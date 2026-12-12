// The clock's small API apart from its transport: a request (method, path,
// form fields) in, a reply (status, type, body) out, the same whether it came
// over HTTP or over Bluetooth LE. Also the BLE framing (ble_proto.h). No
// Arduino dependencies but the String type for reply bodies, so it builds and
// is tested on a desktop (make fwtest).
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <utility>
#include <vector>

#ifdef ARDUINO
#include <WString.h>
#endif

#include "ble_proto.h"

namespace rpc {

#ifdef ARDUINO
using Text = String;
#else
using Text = std::string;
#endif

struct Request {
    std::string method, path;
    int peer = -1;   // the BLE connection, -1 over HTTP
    uint8_t id = 0;  // of the BLE request
    std::vector<std::pair<std::string, std::string>> params;

    bool has(const char* key) const;
    // The first value of `key`, empty when there is none, as WebServer::arg().
    const std::string& arg(const char* key) const;
    // As String::toInt() and toFloat(): 0 when it is not a number.
    long num(const char* key) const;
    float real(const char* key) const;
};

// status 0: not answered yet.
struct Reply {
    Reply() = default;
    Reply(int status, const char* type, const Text& body) : status(status), type(type), body(body) {}
    int status = 204;
    const char* type = "";  // empty when there is no body
    Text body;
    void (*after)() = nullptr;  // runs once the reply has gone out
};

// application/x-www-form-urlencoded into params; a part without '=' is skipped.
void parseForm(const char* s, size_t n, Request& out);
// "<METHOD> <PATH>\n<form body>"; false when the first line is not that.
bool parseRequest(const std::string& payload, Request& out);

// Puts one request back together from its frames.
class Reassembler {
   public:
    // True when this frame completed a request: id() and payload() hold it.
    bool feed(const uint8_t* frame, size_t n, uint32_t ms);
    uint8_t id() const { return id_; }
    const std::string& payload() const { return payload_; }
    void reset();

   private:
    std::string payload_;
    uint32_t since_ = 0;
    uint8_t id_ = 0;
    bool active_ = false;
};

// Cuts a reply, "<STATUS> <TYPE>\n<body>", into frames for one MTU. The body
// is not copied: it must outlive this.
class ReplyFrames {
   public:
    ReplyFrames() = default;
    ReplyFrames(uint8_t id, int status, const char* type, const uint8_t* body, size_t n);
    bool done() const { return at_ >= total_; }
    // Writes the next frame for `mtu` into `out` (at most kMaxValue bytes) and
    // returns its length; advance() moves on once it has been sent.
    size_t frame(uint8_t* out, size_t mtu) const;
    void advance(size_t frameLen) { at_ += frameLen - 2; }

   private:
    std::string head_;
    const uint8_t* body_ = nullptr;
    size_t total_ = 0, at_ = 0;
    uint8_t id_ = 0;
};

}  // namespace rpc
