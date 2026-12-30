// Lay of the Land multiplayer: native networking module.
//
// Loaded into the game by the Lua side (package.loadlib). It owns the peer-to-peer
// connection (Steam's own networking, already loaded by the game) and exchanges text
// lines with Lua through two small files next to the mod. world.inc adds digging and building, items.inc dropped and placed things,
// movers.inc animals and felled trees, throws.inc bombs and other thrown things, props.inc furniture.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstddef>
#include <deque>
#include <map>
#include <set>
#include <unordered_map>
#include <string>
#include <vector>
#include <random>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#define EXPORT extern "C" __declspec(dllexport)
#else
#include <arpa/inet.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

static const uint16_t PROTO = 4;
static const int CHANNEL = 77;
static const size_t MAX_MSG = 200 * 1024;     // one Lua payload
static const size_t MAX_PEERS = 7;            // guests
static const double TIMEOUT_S = 15.0, HELLO_S = 1.0, PING_S = 2.0;

typedef uint64_t Addr;                         // SteamID64 (or port in the test build)
struct Packet { Addr from; std::string data; };

// ---------------------------------------------------------------- transport
struct Transport {
    virtual ~Transport() {}
    virtual bool start(std::string &err) = 0;
    virtual Addr self() = 0;
    virtual std::string name() = 0;
    virtual void allow(Addr a) = 0;            // guest side: the only address we talk to
    virtual void accepting(bool on) = 0;       // host side: accept new sessions
    virtual bool send(Addr to, const std::string &d, bool reliable) = 0;   // false: buffer full, try again later
    virtual void recv(std::vector<Packet> &out) = 0;
    virtual void close(Addr a) = 0;
};

#include "tcp.inc"
#ifdef LOTL_SERVER
static Transport *make_transport();
#elif defined(_WIN32) && !defined(LOTL_TEST)
#pragma pack(push, 1)
struct SNIdentity { int32_t type; int32_t size; uint8_t raw[128]; };
#pragma pack(pop)
static_assert(sizeof(SNIdentity) == 136, "identity size");
struct SNMessage { void *data; int32_t size; uint32_t conn; SNIdentity peer; };
static_assert(offsetof(SNMessage, peer) == 16, "message layout");
struct SessionRequest { SNIdentity peer; };

struct SteamTransport;
static SteamTransport *g_steam = nullptr;
struct SteamTransport : Transport {
    void *msgs = nullptr, *utils = nullptr, *user = nullptr, *friends = nullptr;
    bool accept_ = false; Addr allowed = 0; bool ready = false;
    void *(*f_msgs)(); void *(*f_utils)(); void *(*f_user)(); void *(*f_friends)();
    int (*f_send)(void *, const SNIdentity *, const void *, uint32_t, int, int);
    int (*f_recv)(void *, int, SNMessage **, int);
    bool (*f_accept)(void *, const SNIdentity *);
    bool (*f_closeS)(void *, const SNIdentity *);
    void (*f_release)(SNMessage *);
    void (*f_setid)(SNIdentity *, uint64_t);
    uint64_t (*f_getid)(SNIdentity *);
    uint64_t (*f_self)(void *);
    const char *(*f_name)(void *);
    void (*f_relay)(void *);
    bool (*f_onreq)(void *, void (*)(SessionRequest *));

    static void onRequest(SessionRequest *r) {
        if (!g_steam || !r) return;
        uint64_t id = g_steam->f_getid(&r->peer);
        if (g_steam->accept_ || (id && id == g_steam->allowed)) g_steam->f_accept(g_steam->msgs, &r->peer);
    }
    template <class T> bool sym(HMODULE m, T &f, const char *n, std::string &err) {
        f = (T)(void *)GetProcAddress(m, n);
        if (!f) err = std::string("this Steam version has no ") + n;
        return f != nullptr;
    }
    bool start(std::string &err) override {
        if (ready) return true;
        HMODULE m = GetModuleHandleW(L"steam_api64.dll");
        if (!m) { err = "Steam is not loaded; start the game through Steam"; return false; }
        if (!(sym(m, f_msgs, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002", err) &&
              sym(m, f_utils, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004", err) &&
              sym(m, f_user, "SteamAPI_SteamUser_v023", err) &&
              sym(m, f_friends, "SteamAPI_SteamFriends_v018", err) &&
              sym(m, f_send, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser", err) &&
              sym(m, f_recv, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel", err) &&
              sym(m, f_accept, "SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser", err) &&
              sym(m, f_closeS, "SteamAPI_ISteamNetworkingMessages_CloseSessionWithUser", err) &&
              sym(m, f_release, "SteamAPI_SteamNetworkingMessage_t_Release", err) &&
              sym(m, f_setid, "SteamAPI_SteamNetworkingIdentity_SetSteamID64", err) &&
              sym(m, f_getid, "SteamAPI_SteamNetworkingIdentity_GetSteamID64", err) &&
              sym(m, f_self, "SteamAPI_ISteamUser_GetSteamID", err) &&
              sym(m, f_name, "SteamAPI_ISteamFriends_GetPersonaName", err) &&
              sym(m, f_relay, "SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess", err) &&
              sym(m, f_onreq, "SteamAPI_ISteamNetworkingUtils_SetGlobalCallback_MessagesSessionRequest", err))) return false;
        msgs = f_msgs(); utils = f_utils(); user = f_user(); friends = f_friends();
        if (!msgs || !utils || !user || !friends) { err = "Steam is not ready yet"; return false; }
        g_steam = this;
        f_relay(utils);
        f_onreq(utils, &SteamTransport::onRequest);
        if (auto cfg = (bool (*)(void *, int, int32_t))(void *)GetProcAddress(m, "SteamAPI_ISteamNetworkingUtils_SetGlobalConfigValueInt32")) {   // Steam's defaults (256 KB/s) are low for flowing water
            cfg(utils, 9, 2 * 1024 * 1024); cfg(utils, 11, 2 * 1024 * 1024); }
        return ready = true;
    }
    SNIdentity ident(Addr a) { SNIdentity i; memset(&i, 0, sizeof i); f_setid(&i, a); return i; }
    Addr self() override { return f_self(user); }
    std::string name() override { const char *n = f_name(friends); return n ? n : "Player"; }
    void allow(Addr a) override { allowed = a; }
    void accepting(bool on) override { accept_ = on; }
    bool send(Addr to, const std::string &d, bool rel) override {
        SNIdentity i = ident(to);
        return f_send(msgs, &i, d.data(), (uint32_t)d.size(), rel ? 8 | 32 : 1, CHANNEL) == 1;
    }
    void recv(std::vector<Packet> &out) override {
        SNMessage *m[32]; int n;
        while ((n = f_recv(msgs, CHANNEL, m, 32)) > 0) {
            for (int k = 0; k < n; k++) {
                Addr a = f_getid(&m[k]->peer);
                if (a && m[k]->size > 0 && (size_t)m[k]->size <= MAX_MSG + 64)
                    out.push_back({a, std::string((const char *)m[k]->data, m[k]->size)});
                f_release(m[k]);
            }
            if (n < 32) break;
        }
    }
    void close(Addr a) override { SNIdentity i = ident(a); f_closeS(msgs, &i); }
};
static Transport *make_transport() { return new SteamTransport(); }
#else
// Test transport: UDP on localhost, address = port. Drops some unreliable packets on purpose.
struct UdpTransport : Transport {
    int s = -1; Addr me = 0, allowed = 0; bool acc = false; std::map<Addr, bool> closed; unsigned n = 0;
    bool start(std::string &err) override {
        if (s >= 0) return true;
        
#ifdef _WIN32
        WSADATA wd; WSAStartup(0x202, &wd); s = (int)socket(AF_INET, SOCK_DGRAM, 0); u_long nb = 1; ioctlsocket(s, FIONBIO, &nb);
#else
        s = socket(AF_INET, SOCK_DGRAM, 0); fcntl(s, F_SETFL, O_NONBLOCK);
#endif
        int big = 4 << 20; setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&big, sizeof big);
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = htons(atoi(getenv("LOTL_PORT") ? getenv("LOTL_PORT") : "0"));
        if (bind(s, (sockaddr *)&a, sizeof a)) { err = "bind"; return false; }
        socklen_t l = sizeof a; getsockname(s, (sockaddr *)&a, &l); me = ntohs(a.sin_port); return true;
    }
    Addr self() override { return me; }
    std::string name() override { return getenv("LOTL_NAME") ? getenv("LOTL_NAME") : "P" + std::to_string(me); }
    void allow(Addr a) override { allowed = a; }
    void accepting(bool on) override { acc = on; }
    bool send(Addr to, const std::string &d, bool rel) override {
        if (!rel && ++n % 7 == 0) return true;
        if (rel && d.size() > 1000 && ++n % 5 == 0) return false;
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons(to);
        return sendto(s, d.data(), (int)d.size(), 0, (sockaddr *)&a, sizeof a) == (int)d.size();
    }
    void recv(std::vector<Packet> &out) override {
        static char b[65536]; sockaddr_in a{}; socklen_t l = sizeof a; long long k;
        while ((k = recvfrom(s, b, sizeof b, 0, (sockaddr *)&a, &l)) > 0) {
            Addr f = ntohs(a.sin_port);
            if (acc || f == allowed) out.push_back({f, std::string(b, k)});
        }
    }
    void close(Addr) override {}
};
static Transport *make_transport() { return new UdpTransport(); }
#endif

// ---------------------------------------------------------------- join codes
static const char *B32 = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static uint8_t crc8(const uint8_t *p, size_t n) {
    uint8_t c = 0x5a; for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c & 0x80 ? (uint8_t)(c << 1 ^ 0x07) : (uint8_t)(c << 1); } return c;
}
static std::string make_code(Addr a, uint64_t secret) {             // 8 + 6 bytes + crc = 120 bits = 24 chars
    uint8_t b[15]; for (int i = 0; i < 8; i++) b[i] = a >> (56 - 8 * i);
    for (int i = 0; i < 6; i++) b[8 + i] = secret >> (40 - 8 * i);
    b[14] = crc8(b, 14); std::string o = "LOTL";
    uint32_t acc = 0; int bits = 0, n = 0;
    for (int i = 0; i < 15; i++) { acc = acc << 8 | b[i]; bits += 8; while (bits >= 5) { if (n++ % 6 == 0) o += '-'; o += B32[acc >> (bits - 5) & 31]; bits -= 5; } }
    return o;
}
static bool parse_code(const std::string &in, Addr &a, uint64_t &secret) {
    std::string s; for (char c : in) { if (c >= 'a' && c <= 'z') c -= 32; if (strchr("-_ \t\r\n\"'`", c)) continue; s += c; }
    size_t at = s.find("LOTL"); if (at == std::string::npos || s.size() < at + 28) return false;
    s = s.substr(at + 4, 24); uint8_t b[15]; uint32_t acc = 0; int bits = 0, n = 0;
    for (char c : s) { if (c == 'O') c = '0'; if (c == 'I' || c == 'L') c = '1'; const char *p = strchr(B32, c); if (!p || !*p) return false;
        acc = acc << 5 | (uint32_t)(p - B32); bits += 5; if (bits >= 8) { b[n++] = acc >> (bits - 8) & 255; bits -= 8; } }
    if (n != 15 || crc8(b, 14) != b[14]) return false;
    a = 0; for (int i = 0; i < 8; i++) a = a << 8 | b[i]; secret = 0; for (int i = 0; i < 6; i++) secret = secret << 8 | b[8 + i];
    return a != 0;
}

// ---------------------------------------------------------------- session
#ifdef LOTL_SERVER
#define HOSTWORD "The server"
#else
#define HOSTWORD "The host"
#endif
enum Kind : uint8_t { HELLO = 1, WELCOME, REJECT, GMSG, PEER, BYE, PING, PONG, VOX, SIMK, WORLD, ITEMS };
struct Peer { int id; std::string name; double seen; bool up; uint32_t build = 0; bool same = false; std::deque<std::string> vq; size_t vqb = 0; uint32_t ack = 0; double tok = 0; uint8_t cover[50] = {0}, lead[50] = {0}; bool leads = false; std::vector<bool> sentRegion = std::vector<bool>(400, false); std::deque<std::string> iq, early; };
enum Role { NONE, HOST, JOINING, GUEST, FETCH };      // FETCH: getting the world from the server, not playing yet

static Transport *T, *steamT; static Role role = NONE; static uint32_t build_id(); static uint64_t secret; static Addr hostAddr;
static std::map<Addr, Peer> peers;             // host: guests by address. guest: only the host
static int nextId, myId; static double lastHello, lastPing, joinStart; static std::vector<std::string> toGame;
static std::string dir;
struct Wait { bool sim; std::string body; double t; };
static std::deque<Wait> wq;                    // world changes from other players, waiting to be applied

static double now() {
#ifdef _WIN32
    static LARGE_INTEGER f; if (!f.QuadPart) QueryPerformanceFrequency(&f); LARGE_INTEGER c; QueryPerformanceCounter(&c); return (double)c.QuadPart / f.QuadPart;
#else
    timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9;
#endif
}
// Text from others: no control characters, and never half a letter or bytes that are no UTF-8 at all. UE4SS turns text into the game's own kind with a
// function that throws at those. "letters" limits the length in letters, "max" in bytes.
static int utf8_len(const std::string &s, size_t i) {
    unsigned char c = s[i]; int n = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0; if (!n || i + n > s.size()) return 0;
    for (int k = 1; k < n; k++) if (((unsigned char)s[i + k] & 0xc0) != 0x80) return 0;
    unsigned char d = n > 1 ? s[i + 1] : 0; return (c == 0xe0 && d < 0xa0) || (c == 0xed && d > 0x9f) || (c == 0xf0 && d < 0x90) || (c == 0xf4 && d > 0x8f) ? 0 : n;
}
static std::string clean(const std::string &s, size_t max, size_t letters = (size_t)-1) {
    std::string o; for (size_t i = 0; i < s.size() && letters;) {
        int n = utf8_len(s, i); if (!n) { i++; continue; } if (o.size() + n > max) break; unsigned char c = s[i], d = n > 1 ? s[i + 1] : 0, e = n > 2 ? s[i + 2] : 0;
        bool bad = c < 32 || c == 127 || (c == 0xc2 && d < 0xa0) || (c == 0xe2 && d == 0x80 && (e == 0x8e || e == 0x8f || (e >= 0xa8 && e <= 0xae))) || (c == 0xe2 && d == 0x81 && e >= 0xa6 && e <= 0xa9) || (c == 0xef && d == 0xbb && e == 0xbf);      // also signs that turn the writing direction around
        if (!bad) { o.append(s, i, n); letters--; } i += n;
    } return o;
}
static void game(const std::string &l) { toGame.push_back(l); }
static std::string pk(Kind k) { return std::string(1, (char)k); }
static void put16(std::string &s, unsigned v) { s += (char)(v >> 8); s += (char)v; }
static void put32(std::string &s, uint32_t v) { put16(s, v >> 16); put16(s, v & 65535); }
static unsigned get16(const std::string &s, size_t o) { return (uint8_t)s[o] << 8 | (uint8_t)s[o + 1]; }

static uint32_t build_id();
static bool on_vox(Addr from, const std::string &body);
static bool on_sim(Addr from, const std::string &body); static void srv_guest_reset(bool);
static uint32_t get32(const std::string &s, size_t o) { return get16(s, o) << 16 | get16(s, o + 2); }
static void drop_link();
#include "items.inc"
#include "movers.inc"
#include "throws.inc"
#include "calc.inc"
#ifdef LOTL_SERVER
static void wc_packet(Addr from, const std::string &body); static void wc_reset() {} static std::string wc_joined() { return ""; }
#else
static void wc_client(const std::string &body); static void wc_reset(); static std::string wc_joined(); static void wc_quit(const std::string &why);
#endif
static void end_session(const std::string &why) {
    for (auto &p : peers) { T->send(p.first, pk(BYE), true); }
    if (role == JOINING) T->close(hostAddr);
    if (T) { T->accepting(false); T->allow(0); }
    wc_reset(); it_clear(); mv_clear(); th_clear(); cg_clear(); peers.clear(); wq.clear(); role = NONE; srv_guest_reset(false); drop_link(); if (!why.empty()) game("ended\t" + why);
}
static void drop(Addr a, const std::string &why) {
    auto it = peers.find(a); if (it == peers.end()) return; Peer p = it->second; peers.erase(it); bool hidden = p.id == calcId; it_left(p.id); cg_left(p.id); th_left(p.id); mv_left(p.id); T->close(a);
    if (role == HOST) {
        std::string m = pk(PEER); m += (char)p.id; m += (char)0; m += p.name;
        if (!hidden) for (auto &q : peers) T->send(q.first, m, true);
        game("peer\t" + std::to_string(p.id) + "\tdown\t" + p.name);
    } else { wc_reset(); it_clear(); mv_clear(); th_clear(); cg_clear(); role = NONE; wq.clear(); srv_guest_reset(false); T->allow(0); game("ended\t" + why); }
}
static bool on_server();
#ifdef LOTL_SERVER
static size_t maxPeers = 8; static void srv_hello(bool fresh, uint32_t build); static int new_id(); static bool srv_calc(Addr a);
#undef MAX_PEERS
#define MAX_PEERS maxPeers
#else
static int new_id() { return nextId++; } static bool srv_calc(Addr) { return false; }
#endif
static void on_packet(const Packet &p) {
    const std::string &d = p.data; if (d.empty()) return; Kind k = (Kind)d[0]; auto it = peers.find(p.from); double t = now();
    if (role == HOST) {
        if (k == HELLO) {
            if (d.size() < 13) return;
            uint64_t s = 0; for (int i = 0; i < 6; i++) s = s << 8 | (uint8_t)d[3 + i];
#ifdef LOTL_SERVER
            srv_hello(it == peers.end(), get32(d, 9));
#endif
            bool calc = srv_calc(p.from); std::string bad = get16(d, 1) != PROTO ? (HOSTWORD " has a different mod version") : s != secret ? "That join code is no longer valid" : (it == peers.end() && !calc && (size_t)others() >= MAX_PEERS) ? "The game is full" : "";
            if (!bad.empty()) { T->send(p.from, pk(REJECT) + bad, true); return; }
            bool fresh = it == peers.end();
            if (fresh) {
                Peer q; q.id = new_id(); q.name = clean(d.substr(13), 32); q.seen = t; q.up = true; q.build = get32(d, 9); peers[p.from] = q; it = peers.find(p.from); if (calc) calcId = q.id;
                if (q.build != build_id()) game("log\t" + q.name + " has a different version of the game, so digging and building will not be shared with them");
            }
            it->second.seen = t;
            std::string w = pk(WELCOME); w += (char)it->second.id; put32(w, build_id()); w += clean(T->name(), 32); T->send(p.from, w, true);
            if (fresh) {
                for (auto &q : peers) if (q.first != p.from) {
                    std::string a = pk(PEER); a += (char)it->second.id; a += (char)1; a += it->second.name; if (!calc) T->send(q.first, a, true); if (q.second.id == calcId) continue;
                    std::string b = pk(PEER); b += (char)q.second.id; b += (char)1; b += q.second.name; T->send(p.from, b, true);
                }
                game("peer\t" + std::to_string(it->second.id) + "\tup\t" + it->second.name + "\t" + std::to_string(p.from));
            }
            return;
        }
#ifdef LOTL_SERVER
        if (k == WORLD) { if (it != peers.end()) it->second.seen = t; wc_packet(p.from, d.substr(1)); return; }      // the password was checked when they connected
#endif
        if (it == peers.end()) return;          // not authenticated
        it->second.seen = t;
        if (k == GMSG && d.size() >= 3) {         // [GMSG][target 255=all][flags][payload]; the sender id is set here, never trusted
            int target = it->second.id == calcId ? 0 : (uint8_t)d[1]; bool rel = d[2] & 1; std::string body = d.substr(3);
            if (role == HOST) mv_pos(it->second.id, body); if (target == 0 || target == 255) game("msg\t" + std::to_string(it->second.id) + "\t" + body);
            if (target != 0) { std::string f = pk(GMSG); f += (char)it->second.id; f += (char)rel; f += body;
                for (auto &q : peers) if (q.first != p.from && (target == 255 || q.second.id == target)) T->send(q.first, f, rel); }
        } else if (k == VOX) on_vox(p.from, d.substr(1));
        else if (k == SIMK) on_sim(p.from, d.substr(1));
        else if (k == ITEMS) {               // these are dealt with right here, but the line that says which world they are in takes a turn. Until then, theirs wait
            auto &e = it->second.early; if (it->second.same) it_packet(it->second.id, d.substr(1)); else if (e.size() < 50) e.push_back(d.substr(1)); }
        else if (k == PING) T->send(p.from, pk(PONG), false);
        else if (k == BYE) drop(p.from, "left");
        return;
    }
#if defined(_WIN32) && !defined(LOTL_SERVER)
    if (role == FETCH && k == REJECT) { wc_quit(clean(d.substr(1), 120)); return; }
    if (role != NONE && k == WORLD && p.from == hostAddr && on_server()) { if (it != peers.end()) it->second.seen = t; wc_client(d.substr(1)); return; }
#endif
    if ((role == JOINING || role == GUEST) && p.from == hostAddr) {
        if (role == JOINING) {
            if (k == REJECT) { std::string w = clean(d.substr(1), 120); role = NONE; T->allow(0); game("ended\t" + w); return; }
            if (k == WELCOME && d.size() >= 6) { role = GUEST; myId = (uint8_t)d[1]; std::string n = clean(d.substr(6), 32);
                Peer q; q.id = 0; q.name = n; q.seen = t; q.up = true; q.build = get32(d, 2); peers[hostAddr] = q;
                if (q.build != build_id()) game("log\tYou and the host have different versions of the game, so digging and building will not be shared");
                srv_guest_reset(on_server()); game("joined\t" + std::to_string(myId) + "\t" + n + (on_server() ? "\tserver\t" + wc_joined() : "")); game("peer\t0\tup\t" + n + "\t" + std::to_string(hostAddr)); }
            return;
        }
        it->second.seen = t;
        if (k == GMSG && d.size() >= 3) game("msg\t" + std::to_string((uint8_t)d[1]) + "\t" + d.substr(3));
        else if (k == VOX) on_vox(p.from, d.substr(1));
        else if (k == SIMK) on_sim(p.from, d.substr(1));
        else if (k == ITEMS && d.size() <= MAX_MSG) { for (auto &l : cut(d.substr(1), '\n', 20000)) if (!l.empty()) game("it\t" + l); }
        else if (k == PEER && d.size() >= 3) game("peer\t" + std::to_string((uint8_t)d[1]) + (d[2] ? "\tup\t" : "\tdown\t") + clean(d.substr(3), 32));
        else if (k == BYE) drop(p.from, on_server() ? "The server was stopped or removed you" : "The host closed the game");
    }
}

#ifdef _WIN32
static std::string clip_get() { std::string o; if (!OpenClipboard(nullptr)) return o; HANDLE h = GetClipboardData(CF_TEXT); if (h) { const char *p = (const char *)GlobalLock(h); if (p) { o.assign(p, strnlen(p, 300)); GlobalUnlock(h); } } CloseClipboard(); return o; }
static void clip_set(const std::string &s) { if (!OpenClipboard(nullptr)) return; EmptyClipboard(); HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1); if (h) { memcpy(GlobalLock(h), s.c_str(), s.size() + 1); GlobalUnlock(h); if (!SetClipboardData(CF_TEXT, h)) GlobalFree(h); } CloseClipboard(); }
#else
static std::string clipf() { return dir + "clipboard.txt"; }
static std::string clip_get() { FILE *f = fopen((getenv("LOTL_CLIP") ? getenv("LOTL_CLIP") : clipf()).c_str(), "r"); if (!f) return ""; char b[300]; size_t n = fread(b, 1, 299, f); fclose(f); return std::string(b, n); }
static void clip_set(const std::string &s) { FILE *f = fopen((getenv("LOTL_CLIP") ? getenv("LOTL_CLIP") : clipf()).c_str(), "w"); if (f) { fputs(s.c_str(), f); fclose(f); } }
#endif

// ---------------------------------------------------------------- world edit recorder (reads only, never writes)
#ifndef _WIN32
#include <sys/uio.h>
#endif
static bool peek(uint64_t a, void *out, size_t n) {
    if (a < 0x10000) return false;
#ifdef _WIN32
    SIZE_T g = 0; return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(uintptr_t)a, out, n, &g) && g == n;
#else
    iovec l{out, n}, r{(void *)a, n}; return process_vm_readv(getpid(), &l, 1, &r, 1, 0) == (ssize_t)n;
#endif
}
template <class V> static V rd(uint64_t a, bool &ok) { V v{}; if (!peek(a, &v, sizeof v)) ok = false; return v; }
struct Watch { bool on = false; uint64_t world = 0; int c[3]; struct Ch { std::vector<uint8_t> ids, ed; int32_t cnt = 0; }; std::map<std::string, Ch> m; double next = 0, t0 = 0; long lines = 0; } W;
static void wlog(const std::string &l) { FILE *f = fopen((dir + "voxel_log.txt").c_str(), "ab"); if (f) { fprintf(f, "%s\n", l.c_str()); fclose(f); } }
static void watch_step(bool first) {
    if (!W.on || (!first && now() < W.next)) return; W.next = now() + 0.1; bool ok = true; char b[512];
    uint64_t data = rd<uint64_t>(W.world + 0x2e8, ok), arr = rd<uint64_t>(data + 0x10, ok);
    int32_t my = rd<int32_t>(data + 0x2c, ok), mz = rd<int32_t>(data + 0x30, ok), ox = rd<int32_t>(data + 0x3c, ok), oy = rd<int32_t>(data + 0x40, ok), oz = rd<int32_t>(data + 0x44, ok), bb[6];
    for (int i = 0; i < 6; i++) bb[i] = rd<int32_t>(W.world + 0x2bc + 4 * i, ok);
    if (first) { snprintf(b, sizeof b, "layout ok=%d data=%llx chunks=%llx mulY=%d mulZ=%d off=%d,%d,%d bounds=%d,%d,%d..%d,%d,%d centre=%d,%d,%d", ok, (unsigned long long)data, (unsigned long long)arr, my, mz, ox, oy, oz, bb[0], bb[1], bb[2], bb[3], bb[4], bb[5], W.c[0], W.c[1], W.c[2]); wlog(b); }
    if (!ok || my <= 0 || mz < my) { wlog("layout not recognised, recorder stopped"); W.on = false; game("log\tThe world layout was not recognised (game updated?). Recorder stopped"); return; }
    for (int dz = -2; dz <= 2; dz++) for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
        int x = (W.c[0] >> 5) + dx, y = (W.c[1] >> 5) + dy, z = (W.c[2] >> 5) + dz; if (x * 32 < bb[0] || x * 32 >= bb[3] || y * 32 < bb[1] || y * 32 >= bb[4] || z * 32 < bb[2] || z * 32 >= bb[5]) continue;
        int64_t i = (int64_t)x + ox + (int64_t)(y + oy) * my + (int64_t)(z + oz) * mz; if (i < 0) continue; bool k = true; uint64_t e = arr + i * 48;
        uint64_t ids = rd<uint64_t>(e + 0x18, k), ed = rd<uint64_t>(e + 0x20, k); int32_t cnt = rd<int32_t>(e + 0x28, k); if (!k) continue;
        Watch::Ch n; n.cnt = cnt; if (ids) { n.ids.resize(32768); if (!peek(ids, n.ids.data(), 32768)) n.ids.clear(); } if (ed) { n.ed.resize(262144); if (!peek(ed, n.ed.data(), 262144)) n.ed.clear(); }
        std::string key = std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z); auto o = W.m.find(key);
        if (o != W.m.end() && W.lines < 20000) {
            std::map<int, int> ch; int sx = 0, sy = 0, sz = 0;
            if (n.ids.size() && o->second.ids.size()) for (int q = 0; q < 32768; q++) if (n.ids[q] != o->second.ids[q]) { if (ch.empty()) { sx = q & 31; sy = q >> 5 & 31; sz = q >> 10; } ch[o->second.ids[q] << 8 | n.ids[q]]++; }
            std::map<uint64_t, int> ec; static const uint64_t EMPTY = 0x10100;
            for (int q = 0; q < 32768; q++) { uint64_t A = EMPTY, B = EMPTY; if (o->second.ed.size()) memcpy(&A, &o->second.ed[q * 8], 8); if (n.ed.size()) memcpy(&B, &n.ed[q * 8], 8); if (A != B && ec.size() < 64) ec[B]++; }
            bool swap = (n.ids.empty() != o->second.ids.empty());
            if (!ch.empty() || !ec.empty() || swap || n.cnt != o->second.cnt) {
                snprintf(b, sizeof b, "%.1f chunk %s count %d>%d%s", now() - W.t0, key.c_str(), o->second.cnt, n.cnt, swap ? (n.ids.empty() ? " ids freed" : " ids created") : ""); std::string l = b;
                if (!ch.empty()) { snprintf(b, sizeof b, " first=%d,%d,%d ids:", sx, sy, sz); l += b; int c = 0; for (auto &q : ch) { if (c++ > 11) break; snprintf(b, sizeof b, " %d>%dx%d", q.first >> 8, q.first & 255, q.second); l += b; } }
                if (!ec.empty()) { l += " edits:"; int c = 0; for (auto &q : ec) { if (c++ > 7) break; snprintf(b, sizeof b, " %016llxx%d", (unsigned long long)q.first, q.second); l += b; } }
                wlog(l); W.lines++;
            }
        }
        W.m[key] = std::move(n);
    }
}

static uint32_t mySeq = 0;
#include "world.inc"
static const size_t VOX_MAX = 48 * 1024;
static uint64_t worldAddr = 0; static long long worldSeedNow = 0; static bool worldStarted = false;
static bool shares(const Peer &p) { return p.same && p.build == build_id(); }
static void queue_raw(Peer &p, Kind k, const std::string &body) { std::string s = pk(k); put32(s, p.ack); s += body; p.vqb += s.size(); p.vq.push_back(std::move(s)); }     // ack: the guest's edits already included
#ifdef LOTL_SERVER
static bool srv_vox(Addr from, Peer &p, const std::string &d, std::vector<Item> &v, std::vector<Ph> &ph);
static bool wants(Peer &p, const std::vector<Item> &v) {      // areas a player has not loaded are sent in full when they get there
    bool any = true, first = true; int last = -1; for (auto &i : v) { if (i.ph >= 0) continue; if (first) any = first = false; int r = region_of(i.v.x, i.v.y); if (r == last || r < 0 || r > 399) continue; last = r; if (p.cover[r >> 3] >> (r & 7) & 1) any = true; else p.sentRegion[r] = false; } return any;
}
#else
static bool wants(Peer &, const std::vector<Item> &) { return true; }
#endif
static bool on_vox(Addr from, const std::string &d) {
    auto it = peers.find(from); if (it == peers.end() || d.size() < 5 || d.size() > VOX_MAX + 1024) return false;
    if (role == HOST && !shares(it->second)) return false;
    std::string body = d.substr(4); std::vector<Item> v; std::vector<Ph> ph; if (!decode(body, v, ph)) { wlog("dropped a damaged world packet from " + it->second.name); return false; }
#ifdef LOTL_SERVER
    return srv_vox(from, it->second, d, v, ph);
}
#else
    if (role == HOST) {
        it->second.ack = get32(d, 0); for (auto &q : peers) if (q.first != from && shares(q.second) && wants(q.second, v)) queue_raw(q.second, VOX, body);
#ifdef _WIN32
        note_journal(v, ph);
#endif
    }
    if (wq.size() < 8000) wq.push_back({false, d, now()});
    return true;
}
#endif
#include "sim.inc"
#ifndef LOTL_SERVER
static void start_world() {                    // hooks go in only once they are needed
    if (worldStarted || !worldAddr) return;
    bool waiting = false;
#ifdef _WIN32
    FILE *f = fopen((dir + "waiting_" + std::to_string(worldSeedNow) + ".bin").c_str(), "rb"); if (f) { waiting = true; fclose(f); }
#endif
    if ((role == NONE || role == FETCH) && !waiting) return;
    worldStarted = true; ws_world(worldAddr, worldSeedNow);
}
#endif
static void set_same_(int id, bool on) {
    for (auto &q : peers) if (q.second.id == id && q.second.same != on) {
        q.second.same = on; if (!on) { it_left(id); if (id != calcId) cg_left(id); else calcHas.clear(); th_left(id); mv_left(id); q.second.iq.clear(); q.second.vq.clear(); q.second.vqb = 0; continue; }
#ifdef _WIN32
#ifdef LOTL_SERVER
        std::fill(q.second.sentRegion.begin(), q.second.sentRegion.end(), false); q.second.leads = false; continue;
#else
        if (role != HOST || !shares(q.second) || (journal.empty() && journalFall.empty())) continue;      // tell a late joiner what changed since we started
        std::vector<Item> it; it.reserve(journal.size()); for (auto &j : journal) it.push_back({j.second, -1});
        std::sort(it.begin(), it.end(), [](const Item &a, const Item &b) { return a.v.x != b.v.x ? a.v.x < b.v.x : a.v.y != b.v.y ? a.v.y < b.v.y : a.v.z < b.v.z; });
        for (size_t i = 0; i < journalFall.size(); i++) it.push_back({V{}, (int)i});
        std::vector<std::string> out; encode(it, journalFall, out, VOX_MAX); for (auto &b : out) queue_raw(q.second, VOX, b);
#endif
#endif
    }
}
static void set_same(int id, bool on) {        // what they said before their world was known counts now
    set_same_(id, on); std::deque<std::string> e; for (auto &q : peers) if (q.second.id == id) e.swap(q.second.early); if (on && role == HOST) for (auto &d : e) it_packet(id, d);
}
#ifndef LOTL_SERVER
static void flush_edits() {                    // before anything new is received, so that order and acknowledgements stay exact
#ifdef _WIN32
    if (srvMode) flush_fell(); if (cap.empty()) return;
    std::vector<Item> c; std::vector<Ph> p; c.swap(cap); p.swap(capPh); if (role == NONE) return;
    if (role == HOST) { note_journal(c, p); for (auto &i : c) if (i.ph < 0 && (i.v.k == 1 || i.v.k == 2)) sim_unknown(i.v.x, i.v.y, i.v.z); }
    std::vector<std::string> out; encode(c, p, out, VOX_MAX);
    if (role == GUEST) {
        auto h = peers.find(hostAddr); if (h == peers.end() || !shares(h->second) || out.empty()) return;
        uint32_t seq = ++mySeq; std::vector<uint64_t> keys; for (auto &i : c) if (i.ph < 0 && i.v.k != 8) { uint64_t k = vkey(i.v.x, i.v.y, i.v.z); own[k] = seq; keys.push_back(k); } ownQ.push_back({seq, std::move(keys)});
        for (size_t i = 0; i < out.size(); i++) { h->second.ack = i + 1 == out.size() ? seq : seq - 1; queue_raw(h->second, VOX, out[i]); }
    } else for (auto &q : peers) if (shares(q.second) && wants(q.second, c)) for (auto &b : out) queue_raw(q.second, VOX, b);
#endif
}
static void world_step() {
#ifdef _WIN32
    uint8_t *w = ws_ready();
    if (w) {
        size_t did = 0;
        while (!wq.empty() && did < 200000 && (role == HOST || (peers.count(hostAddr) && shares(peers[hostAddr])))) {
            Wait &q = wq.front(); if (role == GUEST) own_ack(get32(q.body, 0));
            if (q.sim) { if (!sim_apply(w, q.body.substr(4), now() - q.t > 1)) break; did += 2000; }
            else { std::vector<Item> v; std::vector<Ph> p; if (decode(q.body.substr(4), v, p)) { if (now() - q.t < 1 && sim_solids_busy(w, v)) break; did += replay(w, v, p); } }
            wq.pop_front();
        }
        catch_up(w); pend_save(false); sim_tick(w);
    }
#endif
    for (auto &q : peers) { Peer &p = q.second; int n = 0; while (!p.vq.empty() && n++ < 40 && T->send(q.first, p.vq.front(), true)) { p.vqb -= p.vq.front().size(); p.vq.pop_front(); } }
}
static bool ensure() { if (!steamT) steamT = make_transport(); std::string e; if (!steamT->start(e)) { game("ended\t" + e); return false; } T = steamT; return true; }
static TcpClient tcpT; static bool on_server() { return T == &tcpT; } static void drop_link() { if (T == &tcpT) tcpT.close(1); }
static std::string player_name() { std::string e; if (!steamT) steamT = make_transport(); return steamT->start(e) ? steamT->name() : "Player"; }
static std::string file_text(const std::string &f, size_t max) { std::string o; FILE *h = fopen((dir + f).c_str(), "rb"); if (!h) return o; o.resize(max); o.resize(fread(&o[0], 1, max, h)); fclose(h); return o; }
#include "worldcopy.inc"
static std::string calc_key(std::string &link) {     // the server's own game has a link with a key at the end: ...password#32 digits
    size_t a = link.rfind('#'); while (!link.empty() && (unsigned char)link.back() <= ' ') link.pop_back(); if (a == std::string::npos || link.size() != a + 33) return ""; std::string k; for (size_t i = a + 1; i < link.size(); i += 2) { char b[3] = {link[i], link[i + 1], 0}, *e; k += (char)strtol(b, &e, 16); if (*e) return ""; } link.resize(a); return k;
}
static void join_server(std::string link, bool calc = false) {
    std::string own_ = calc ? calc_key(link) : ""; if (calc && own_.empty()) { game("ended\tSERVER-GAME.txt has no valid link"); return; } std::string h, p, w; if (!parse_server(link, h, p, w)) return; if (role != NONE) end_session("");
    std::string key = calc ? own_ : file_text("player_key.bin", 16); if (key.size() != 16) { key = random_bytes(16); FILE *f = fopen((dir + "player_key.bin").c_str(), "wb"); if (f) { fwrite(key.data(), 1, 16, f); fclose(f); } }
    tcpT.host = h; tcpT.port = p; tcpT.pw = w; tcpT.key = key; tcpT.me = calc ? "Server game" : clean(player_name(), 32); T = &tcpT; tcpT.open(); hostAddr = 1; secret = 0; role = JOINING; joinStart = now(); lastHello = 0; wcAsk = 0; game("joining");
    if (calc) return; std::string full = "lotl://" + (h.find(':') == std::string::npos ? h : "[" + h + "]") + ":" + p + "/" + w; FILE *f = fopen((dir + "SERVER.txt").c_str(), "wb"); if (f) { fputs(full.c_str(), f); fclose(f); }
}
#ifndef LOTL_SERVER
#include "flying.inc"
#endif
static void on_command(const std::string &l) {
    size_t a = l.find('\t'); std::string c = l.substr(0, a), r = a == std::string::npos ? "" : l.substr(a + 1);
    if (c == "host") {
        if (!ensure()) return; if (role != NONE) end_session("");
        std::random_device rd; secret = ((uint64_t)rd() << 32 | rd()) & 0xffffffffffffull; nextId = 1; myId = 0; role = HOST; T->accepting(true);
        std::string code = make_code(T->self(), secret); clip_set(code); game("hosting\t" + code + "\t" + T->name() + "\t" + std::to_string(T->self()));
    } else if (c == "join") {
        if (r.empty()) r = clip_get(); Addr h; uint64_t s;
#ifndef LOTL_SERVER
        std::string x, y, z; if (parse_server(r, x, y, z)) { join_server(r); return; }
        if (!parse_code(r, h, s)) { r = file_text("SERVER.txt", 300); if (parse_server(r, x, y, z)) { join_server(r); return; } }      // no code: the last server
#endif
        if (!ensure()) return;
        if (!parse_code(r, h, s)) { game("ended\tNo join code found. Copy the code your host sent you, then press the join key again"); return; }
        if (h == T->self()) { game("ended\tThat is your own join code"); return; }
        if (role != NONE) end_session(""); hostAddr = h; secret = s; role = JOINING; joinStart = now(); lastHello = 0; T->allow(h); game("joining");
    } else if (c == "calc") join_server(r, true);      // this game belongs to a server, see calc.inc
    else if (c == "leave") { if (role != NONE) end_session(role == FETCH ? "Download stopped. Press F8 to continue it later" : "You left the session"); }
    else if (c == "rejoin") join_server(file_text("SERVER.txt", 300));
    else if (c == "played") wc_played();        // the downloaded world has been played in: from now on the inventory in it is this player's own
    else if (c == "show") show(r);
#ifdef _WIN32
    else if (c == "copy") { if (role == GUEST && up.st == 1) { if (wc_folder_ok(r) && job.st == 0) { up.folder = r; up_pack(); } else up_cannot("its name cannot be used"); } }
    else if (c == "nocopy") { if (role == GUEST && up.st == 1) up_cannot(clean(r, 80)); }
#endif
    else if (c == "watch") {                   // watch \t world address \t x \t y \t z (voxel coordinates)
        unsigned long long a; int x, y, z; if (sscanf(r.c_str(), "%llu\t%d\t%d\t%d", &a, &x, &y, &z) != 4) return;
        W = Watch(); W.on = true; W.world = a; W.c[0] = x; W.c[1] = y; W.c[2] = z; W.t0 = now(); wlog("==== recording started"); watch_step(true); if (W.on) game("watching");
    } else if (c == "world") {                   // world \t address (0 = none) \t seed
        unsigned long long a; long long sd; if (sscanf(r.c_str(), "%llu\t%lld", &a, &sd) != 2) return; { size_t q = r.find('\t'); q = q == std::string::npos ? q : r.find('\t', q + 1); worldName = q == std::string::npos ? "" : r.substr(q + 1); }
        if (worldStarted) ws_world(0, 0);
        worldStarted = false; worldAddr = a; worldSeedNow = sd;
    } else if (c == "same") { int id, on; if (sscanf(r.c_str(), "%d\t%d", &id, &on) == 2) set_same(id, on != 0); }
#if defined(_WIN32) && !defined(LOTL_SERVER)
    else if (c == "me") { meOn = sscanf(r.c_str(), "%d\t%d\t%d", &meAt[0], &meAt[1], &meAt[2]) == 3; }
#endif
    else if (c == "it") { if (role == HOST) it_from(0, r); else if (role == GUEST) { auto h = peers.find(hostAddr); if (h != peers.end() && h->second.same) { std::string &s = itOut[1]; s += r; s += '\n'; } } }      // dropped and placed things
    else if (c == "piece") {                   // piece \t address \t blocks: where in the world was this loose piece cut out? The game keeps that, but does not show it to scripts
        unsigned long long a; int n, m = -1; double o[3] = {0}; if (sscanf(r.c_str(), "%llu\t%d", &a, &n) != 2) return; bool ok = peek(a + 0x3c4, &m, 4) && m == n && peek(a + 0x360, o, 24); for (double v : o) if (!(v > -1e6 && v < 1e6)) ok = false;
        char b[120]; snprintf(b, sizeof b, "piece\t%llu\t%.0f,%.0f,%.0f:%d", a, o[0], o[1], o[2], n); game(ok ? b : "piece\t" + std::to_string(a) + "\t");
    }
    else if (c == "thrown") fly_watch(r);       // thrown \t my character \t class of thrown things \t class of all actors: say so when one appears
    else if (c == "note") { if (W.on) { char b[40]; snprintf(b, sizeof b, "%.1f note ", now() - W.t0); wlog(b + clean(r, 200)); } }
#if defined(LOTL_TEST) && defined(_WIN32)
    else if (c == "testcollapse") { int x, y, z; if (sscanf(r.c_str(), "%d\t%d\t%d", &x, &y, &z) == 3) collapsed.push_back(vkey(x >> 5, y >> 5, z >> 5)); }
    else if (c == "teststat") game("stat\t" + std::to_string(simSkipped) + "\t" + std::to_string(simSent) + "\t" + std::to_string(tracks.size()) + "\t" + std::to_string(own.size()));
#endif
    else if (c == "unwatch") { if (W.on) wlog("==== recording stopped"); W = Watch(); }
    else if (c == "send") {                    // send \t target|* \t rel \t payload
        size_t b = r.find('\t'), e = b == std::string::npos ? b : r.find('\t', b + 1); if (e == std::string::npos) return;
        std::string tg = r.substr(0, b); bool rel = r[b + 1] == '1'; std::string body = r.substr(e + 1); if (body.size() > MAX_MSG) { game("log\tmessage too large"); return; }
        int target = tg == "*" ? 255 : atoi(tg.c_str());
        if (role == HOST) { mv_pos(0, body); std::string f = pk(GMSG); f += (char)0; f += (char)rel; f += body; for (auto &q : peers) if (target == 255 || q.second.id == target) T->send(q.first, f, rel); }
        else if (role == GUEST) { std::string f = pk(GMSG); f += (char)target; f += (char)rel; f += body; T->send(hostAddr, f, rel); }
    }
}
#endif
static void it_flush() {                       // small packets, in order, no faster than the line takes them
    for (auto &p : peers) { auto o = itOut.find(role == HOST ? p.second.id : 1); if (o == itOut.end()) { } else if (!p.second.same) o->second.clear(); else { std::string &s = o->second; for (size_t a = 0; a < s.size();) { size_t e = a + 32000 >= s.size() ? s.size() : s.rfind('\n', a + 32000) + 1; if (e <= a) { e = s.find('\n', a); e = e == std::string::npos ? s.size() : e + 1; } p.second.iq.push_back(pk(ITEMS) + s.substr(a, e - a)); a = e; } s.clear(); }
        int n = 0; while (!p.second.iq.empty() && n++ < 16 && T->send(p.first, p.second.iq.front(), true)) p.second.iq.pop_front(); }
#ifndef LOTL_SERVER
    auto me = itOut.find(0); if (role == HOST && me != itOut.end()) { for (auto &l : cut(me->second, '\n', SIZE_MAX)) if (!l.empty()) game("it\t" + l); me->second.clear(); }
#endif
}
static void step() {
    double t = now();
#ifndef LOTL_SERVER
    if (T == &tcpT) up_step(t);
#endif
    if (!T || role == NONE) return;
    std::vector<Packet> in; T->recv(in); for (auto &p : in) { if (role == NONE) break; on_packet(p); }
#ifndef LOTL_SERVER
    if (role == FETCH) { wc_fetch_step(t); return; }
    if (T == &tcpT) { std::string e = tcpT.trouble(); if (!e.empty()) { bool was = role == JOINING; end_session(""); tcpT.close(1); game("ended\t" + (was && tcpT.trouble().empty() && e[0] == 'L' ? std::string("The server closed the connection") : e)); return; } }
#endif
#ifndef LOTL_SERVER
    if (role == JOINING) {
        if (t - joinStart > 20) { end_session("Could not reach the host. Check that they are still hosting"); return; }
        if (wc_join_step(t) && role == JOINING && t - lastHello > HELLO_S) { lastHello = t; std::string h = pk(HELLO); put16(h, PROTO); for (int i = 0; i < 6; i++) h += (char)(secret >> (40 - 8 * i)); put32(h, build_id()); h += clean(T->name(), 32); T->send(hostAddr, h, true); }
    }
#endif
    if ((role == GUEST || role == HOST) && t - lastPing > PING_S) { lastPing = t; for (auto &p : peers) T->send(p.first, pk(PING), false); }
    if (role == GUEST || role == HOST) { std::vector<Addr> gone; for (auto &p : peers) if (t - p.second.seen > TIMEOUT_S) gone.push_back(p.first); for (Addr a : gone) drop(a, "Lost connection to the host"); }
    if (role == HOST) { it_step(); mv_step(); th_step(); } if (role == GUEST || role == HOST) it_flush();
}

// ---------------------------------------------------------------- bridge with Lua: [8 digit length]\n[lines]
static std::string read_box(const std::string &f) {
    std::string o; FILE *h = fopen(f.c_str(), "rb"); if (!h) return o; char n[10] = {0};
    if (fread(n, 1, 9, h) == 9) { size_t k = strtoul(n, nullptr, 10); if (k <= 8 * 1024 * 1024) { o.resize(k); o.resize(fread(&o[0], 1, k, h)); } } fclose(h); return o;
}
static void write_box(const std::string &f, const std::string &d) { FILE *h = fopen(f.c_str(), "wb"); if (!h) return; fprintf(h, "%08zu\n", d.size()); fwrite(d.data(), 1, d.size(), h); fclose(h); }

#ifndef LOTL_SERVER
#include "props.inc"
EXPORT int lotl_ask(void *) { if (dir.empty()) return 0; std::string q = read_box(dir + "ask.box"); write_box(dir + "ask.box", on_question(q)); return 0; }      // one question, answered right away
EXPORT int lotl_tick(void *) {
    if (dir.empty()) return 0;
    flush_edits(); std::string in = read_box(dir + "to_net.box"); size_t p = 0;
    if (!in.empty()) write_box(dir + "to_net.box", "");   // never run a command twice
    while (p < in.size()) { size_t e = in.find('\n', p); if (e == std::string::npos) e = in.size(); on_command(in.substr(p, e - p)); p = e + 1; }
    step(); start_world(); world_step(); watch_step(false); fly_step();
    std::string out; for (auto &l : toGame) { for (char &c : l) if (c == '\n' || c == '\r') c = ' '; out += l; out += '\n'; } toGame.clear();
    write_box(dir + "to_game.box", out); return 0;
}
EXPORT int lotl_start(void *) {
    if (dir.empty()) {
#ifdef _WIN32
        HMODULE m; char b[MAX_PATH * 2]; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCSTR)&lotl_start, &m); GetModuleFileNameA(m, b, sizeof b); std::string s = b;
#else
        Dl_info i; dladdr((void *)&lotl_start, &i); std::string s = getenv("LOTL_DIR") ? getenv("LOTL_DIR") : i.dli_fname;
#endif
        dir = s.substr(0, s.find_last_of("/\\") + 1);
    }
    write_box(dir + "to_net.box", ""); write_box(dir + "to_game.box", ""); write_box(dir + "ask.box", ""); return 0;
}
#endif
#ifdef LOTL_SERVER
#include "server.inc"
#endif
