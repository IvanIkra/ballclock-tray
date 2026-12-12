#include "rpc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace rpc {

bool Request::has(const char* key) const {
    for (const auto& p : params)
        if (p.first == key) return true;
    return false;
}

const std::string& Request::arg(const char* key) const {
    static const std::string kNone;
    for (const auto& p : params)
        if (p.first == key) return p.second;
    return kNone;
}

long Request::num(const char* key) const { return atol(arg(key).c_str()); }
float Request::real(const char* key) const { return float(atof(arg(key).c_str())); }

static int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::string decode(const char* s, size_t n) {
    std::string out;
    out.reserve(n);
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '+') {
            out += ' ';
        } else if (s[i] == '%' && i + 2 < n && hexDigit(s[i + 1]) >= 0 && hexDigit(s[i + 2]) >= 0) {
            out += char(hexDigit(s[i + 1]) * 16 + hexDigit(s[i + 2]));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

void parseForm(const char* s, size_t n, Request& out) {
    size_t from = 0;
    while (from < n) {
        size_t to = from;
        while (to < n && s[to] != '&') to++;
        size_t eq = from;
        while (eq < to && s[eq] != '=') eq++;
        if (eq < to) out.params.emplace_back(decode(s + from, eq - from), decode(s + eq + 1, to - eq - 1));
        from = to + 1;
    }
}

bool parseRequest(const std::string& payload, Request& out) {
    const size_t line = payload.find('\n');
    if (line == std::string::npos) return false;
    const size_t space = payload.find(' ');
    if (space == std::string::npos || space == 0 || space + 1 >= line) return false;
    out.method = payload.substr(0, space);
    out.path = payload.substr(space + 1, line - space - 1);
    out.params.clear();
    parseForm(payload.data() + line + 1, payload.size() - line - 1, out);
    return true;
}

void Reassembler::reset() {
    active_ = false;
    payload_.clear();
}

bool Reassembler::feed(const uint8_t* frame, size_t n, uint32_t ms) {
    if (active_ && ms - since_ >= kRequestTimeoutMs) reset();
    if (n < 2) return false;
    const uint8_t id = frame[0], flags = frame[1];
    if (flags & kFrameFirst) {
        reset();
        active_ = true;
        id_ = id;
        since_ = ms;
    } else if (!active_ || id != id_) {
        return false;
    }
    if (payload_.size() + n - 2 > kMaxRequest) {
        reset();
        return false;
    }
    payload_.append(reinterpret_cast<const char*>(frame + 2), n - 2);
    if (!(flags & kFrameLast)) return false;
    active_ = false;
    return true;
}

ReplyFrames::ReplyFrames(uint8_t id, int status, const char* type, const uint8_t* body, size_t n)
    : body_(body), id_(id) {
    char code[8];
    snprintf(code, sizeof(code), "%d ", status);
    head_ = code;
    head_ += type && *type ? type : "-";
    head_ += '\n';
    total_ = head_.size() + n;
}

size_t ReplyFrames::frame(uint8_t* out, size_t mtu) const {
    if (done() || mtu < 6) return 0;
    const size_t room = (mtu - 3 < kMaxValue ? mtu - 3 : kMaxValue) - 2;
    const size_t len = total_ - at_ < room ? total_ - at_ : room;
    out[0] = id_;
    out[1] = (at_ == 0 ? kFrameFirst : 0) | (at_ + len == total_ ? kFrameLast : 0);
    for (size_t i = 0; i < len; i++) {
        const size_t p = at_ + i;
        out[2 + i] = p < head_.size() ? uint8_t(head_[p]) : body_[p - head_.size()];
    }
    return len + 2;
}

}  // namespace rpc
