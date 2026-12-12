// Desktop test of rpc.h against the vectors shared with the Android app
// (tests/data/rpc_vectors.json): make fwtest.
#include <stdio.h>
#include <stdlib.h>

#include <fstream>
#include <map>
#include <memory>
#include <sstream>

#include "../src/rpc.h"

// Just enough JSON for the vectors: objects, lists, strings and whole numbers.
struct Json {
    std::string text;
    std::vector<std::shared_ptr<Json>> list;
    std::map<std::string, std::shared_ptr<Json>> map;
    const Json& at(const std::string& k) const { return *map.at(k); }
};

static void skip(const std::string& s, size_t& i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == ',' || s[i] == ':')) i++;
}

static std::string readString(const std::string& s, size_t& i) {
    std::string out;
    for (i++; s[i] != '"'; i++) {
        if (s[i] != '\\') {
            out += s[i];
            continue;
        }
        i++;
        out += s[i] == 'n' ? '\n' : s[i];
    }
    i++;
    return out;
}

static std::shared_ptr<Json> read(const std::string& s, size_t& i) {
    auto j = std::make_shared<Json>();
    skip(s, i);
    if (s[i] == '{') {
        for (i++, skip(s, i); s[i] != '}'; skip(s, i)) {
            const std::string k = readString(s, i);
            j->map[k] = read(s, i);
        }
        i++;
    } else if (s[i] == '[') {
        for (i++, skip(s, i); s[i] != ']'; skip(s, i)) j->list.push_back(read(s, i));
        i++;
    } else if (s[i] == '"') {
        j->text = readString(s, i);
    } else {
        while (s[i] >= '0' && s[i] <= '9') j->text += s[i++];
    }
    return j;
}

static std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < s.size(); i += 2) out.push_back(uint8_t(strtoul(s.substr(i, 2).c_str(), nullptr, 16)));
    return out;
}

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (ok) return;
    fprintf(stderr, "FAIL: %s\n", what.c_str());
    failures++;
}

int main(int argc, char** argv) {
    std::ifstream f(argc > 1 ? argv[1] : "tests/data/rpc_vectors.json");
    std::stringstream buf;
    buf << f.rdbuf();
    const std::string src = buf.str();
    if (src.empty()) {
        fprintf(stderr, "no vectors\n");
        return 1;
    }
    size_t at = 0;
    const auto root = read(src, at);

    for (const auto& v : root->at("requests").list) {
        const std::string name = v->at("name").text;
        rpc::Reassembler r;
        const auto& frames = v->at("frames").list;
        bool done = false;
        for (size_t k = 0; k < frames.size(); k++) {
            const auto b = unhex(frames[k]->text);
            done = r.feed(b.data(), b.size(), 1000);
            check(done == (k + 1 == frames.size()), name + ": complete at the last frame only");
        }
        rpc::Request q;
        check(done && rpc::parseRequest(r.payload(), q), name + ": parses");
        check(r.id() == atoi(v->at("id").text.c_str()), name + ": id");
        check(q.method == v->at("method").text && q.path == v->at("path").text, name + ": method and path");
        check(q.params.size() == v->at("params").map.size(), name + ": number of fields");
        for (const auto& p : v->at("params").map)
            check(q.has(p.first.c_str()) && q.arg(p.first.c_str()) == p.second->text, name + ": field " + p.first);
    }

    for (const auto& v : root->at("rejected").list) {
        rpc::Reassembler r;
        for (const auto& h : v->at("frames").list) {
            const auto b = unhex(h->text);
            check(!r.feed(b.data(), b.size(), 1000), v->at("name").text + ": no request");
        }
    }

    for (const auto& v : root->at("replies").list) {
        const std::string name = v->at("name").text, type = v->at("type").text, body = v->at("body").text;
        for (const auto& m : v->at("frames").map) {
            const size_t mtu = atoi(m.first.c_str());
            rpc::ReplyFrames frames(uint8_t(atoi(v->at("id").text.c_str())), atoi(v->at("status").text.c_str()),
                                    type.c_str(), reinterpret_cast<const uint8_t*>(body.data()), body.size());
            std::vector<uint8_t> out(kMaxValue);
            size_t k = 0;
            for (; !frames.done(); k++) {
                const size_t n = frames.frame(out.data(), mtu);
                const bool same = k < m.second->list.size() &&
                                  unhex(m.second->list[k]->text) == std::vector<uint8_t>(out.begin(), out.begin() + n);
                check(same, name + ": frame at MTU " + m.first);
                frames.advance(n);
            }
            check(k == m.second->list.size(), name + ": number of frames at MTU " + m.first);
        }
    }

    // a request left unfinished is dropped after the timeout, and one too long at once
    {
        rpc::Reassembler r;
        const uint8_t first[] = {1, kFrameFirst, 'G'}, last[] = {1, kFrameLast, 'x'};
        r.feed(first, sizeof(first), 1000);
        check(!r.feed(last, sizeof(last), 1000 + kRequestTimeoutMs), "timeout");
        std::vector<uint8_t> big(kMaxRequest + 3, 'a');
        big[0] = 2, big[1] = kFrameFirst | kFrameLast;
        check(!r.feed(big.data(), big.size(), 0), "too long");
    }
    {
        rpc::Request q;
        check(!rpc::parseRequest("GET /api/state", q), "no newline");
        check(!rpc::parseRequest("GET\n", q), "no path");
        rpc::parseForm("a=1&a=2&n=x", 11, q);
        check(q.num("a") == 1 && q.num("n") == 0 && q.num("missing") == 0 && q.arg("missing").empty(), "lookups");
    }
    if (!failures) printf("rpc: all vectors pass\n");
    return failures ? 1 : 0;
}
