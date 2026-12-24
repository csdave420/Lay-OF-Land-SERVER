// ---------------------------------------------------------------- direct connections (dedicated server): TCP, password checked with a one-time challenge
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock; static const Sock NOSOCK = INVALID_SOCKET; static void sock_init() { static bool d = false; if (!d) { WSADATA w; WSAStartup(0x202, &w); d = true; } }
static void sock_close(Sock s) { closesocket(s); } static void sock_nb(Sock s) { u_long n = 1; ioctlsocket(s, FIONBIO, &n); } static bool sock_wait() { int e = WSAGetLastError(); return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS; }
#else
#include <errno.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <netinet/in.h>
#include <sys/select.h>
typedef int Sock; static const Sock NOSOCK = -1; static void sock_init() {} static void sock_close(Sock s) { ::close(s); } static void sock_nb(Sock s) { fcntl(s, F_SETFL, O_NONBLOCK); } static bool sock_wait() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS; }
#endif
#include <atomic>
#include <memory>
#include <thread>
struct Sha {                                   // SHA-256, fed piece by piece
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; uint8_t b[64]; size_t n = 0; uint64_t len = 0;
    static uint32_t R(uint32_t x, int k) { return x >> k | x << (32 - k); }
    void block(const uint8_t *p) {
        static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
        uint32_t w[64], v[8]; for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (R(w[i - 15], 7) ^ R(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (R(w[i - 2], 17) ^ R(w[i - 2], 19) ^ w[i - 2] >> 10); memcpy(v, h, 32);
        for (int i = 0; i < 64; i++) { uint32_t a = v[7] + (R(v[4], 6) ^ R(v[4], 11) ^ R(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i], c = (R(v[0], 2) ^ R(v[0], 13) ^ R(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2])); v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + a; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = a + c; }
        for (int i = 0; i < 8; i++) h[i] += v[i];
    }
    void add(const void *d, size_t s) { const uint8_t *p = (const uint8_t *)d; len += s; if (n) { size_t k = std::min(s, 64 - n); memcpy(b + n, p, k); n += k; p += k; s -= k; if (n < 64) return; block(b); n = 0; } for (; s >= 64; p += 64, s -= 64) block(p); memcpy(b, p, s); n = s; }
    std::string end() { uint64_t bits = len * 8; uint8_t z[72] = {0x80}; size_t k = (n < 56 ? 56 : 120) - n; for (int i = 0; i < 8; i++) z[k + i] = (uint8_t)(bits >> (56 - i * 8)); add(z, k + 8); std::string r; for (uint32_t x : h) for (int i = 3; i >= 0; i--) r += (char)(x >> i * 8); return r; }
};
static std::string sha256(const std::string &m) { Sha s; s.add(m.data(), m.size()); return s.end(); }
static std::string random_bytes(size_t n) { std::random_device d; std::string s; while (s.size() < n) s += (char)d(); return s; }
static std::string prove(const std::string &nonce, const std::string &pw) { return sha256(nonce + sha256("lotl" + pw) + nonce); }
static const char GREET[] = "LOTLSRV1"; static const size_t FRAME_MAX = 512 * 1024;
#ifdef MSG_NOSIGNAL
static const int NOSIG = MSG_NOSIGNAL;
#else
static const int NOSIG = 0;
#endif
struct Pipe {                                  // length-prefixed messages over a non-blocking socket
    Sock s = NOSOCK; std::string in, out; size_t at = 0; bool dead = false;
    void put(const std::string &d) { uint32_t n = (uint32_t)d.size(); if (at > 1 << 20) { out.erase(0, at); at = 0; } for (int i = 0; i < 4; i++) out += (char)(n >> i * 8); out += d; }
    size_t waiting() const { return out.size() - at; }
    void flush() { while (!dead && at < out.size()) { auto n = ::send(s, out.data() + at, (int)std::min<size_t>(out.size() - at, 1 << 18), NOSIG); if (n > 0) at += (size_t)n; else { if (!(n < 0 && sock_wait())) dead = true; break; } } if (at == out.size()) { out.clear(); at = 0; } }
    template <class F> void read(F f) {
        char b[65536]; for (int k = 0; k < 64 && !dead; k++) { auto n = ::recv(s, b, sizeof b, 0); if (n > 0) in.append(b, (size_t)n); else { if (!(n < 0 && sock_wait())) dead = true; break; } }
        size_t o = 0; while (in.size() - o >= 4) { uint32_t n = 0; for (int i = 0; i < 4; i++) n |= (uint32_t)(uint8_t)in[o + i] << i * 8; if (n > FRAME_MAX) { dead = true; break; } if (in.size() - o - 4 < n) break; f(in.substr(o + 4, n)); o += 4 + n; } in.erase(0, o);
    }
    void close() { if (s != NOSOCK) sock_close(s); s = NOSOCK; }
};
static bool room(Pipe &p, const std::string &d, bool rel) { size_t w = p.waiting(); if (!rel) return w < 1u << 16; if (d[0] == 9 || d[0] == 10) return w < 192 * 1024; if (w > 8u << 20) p.dead = true; return !p.dead; }      // 9, 10: world data waits its turn
#ifndef LOTL_SERVER
struct TcpClient : Transport {                 // the server is always address 1
    struct Conn { std::atomic<int> st{0}; Sock s = NOSOCK; std::string err; };      // 0 connecting, 1 connected, 2 failed
    std::string host, port, pw, me, key; std::shared_ptr<Conn> c; Pipe p; bool greeted = false; std::vector<std::string> early;
    bool start(std::string &) override { return true; } Addr self() override { return 2; } std::string name() override { return me; } void allow(Addr) override {} void accepting(bool) override {}
    void open() { close(1); sock_init(); c = std::make_shared<Conn>(); greeted = false; early.clear(); auto k = c; std::string h = host, q = port;
        std::thread([k, h, q] { addrinfo hint{}, *r = nullptr; hint.ai_socktype = SOCK_STREAM; if (getaddrinfo(h.c_str(), q.c_str(), &hint, &r) || !r) { k->err = "The server address could not be found"; k->st = 2; return; }
            for (addrinfo *a = r; a; a = a->ai_next) { Sock s = socket(a->ai_family, SOCK_STREAM, 0); if (s == NOSOCK) continue; sock_nb(s); if (::connect(s, a->ai_addr, (int)a->ai_addrlen) == 0 || sock_wait()) { fd_set w, e; FD_ZERO(&w); FD_SET(s, &w); e = w; timeval t{6, 0}; if (select((int)s + 1, nullptr, &w, &e, &t) > 0 && FD_ISSET(s, &w)) { int v = 0; socklen_t l = sizeof v; getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&v, &l); if (!v) { int one = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one); k->s = s; k->st = 1; freeaddrinfo(r); return; } } } sock_close(s); }
            freeaddrinfo(r); k->err = "The server did not answer. Check the address, that the server is running, and its firewall"; k->st = 2; }).detach(); }
    std::string trouble() { if (c && c->st == 2) return c->err; if (p.dead) return "Lost connection to the server"; return ""; }
    bool send(Addr, const std::string &d, bool rel) override { if (!greeted) { if (rel && early.size() < 4) early.push_back(d); return true; } if (p.dead) return false; if (!room(p, d, rel)) return !rel; p.put(d); p.flush(); return true; }
    void recv(std::vector<Packet> &out) override {
        if (!c || c->st != 1) return; if (p.s == NOSOCK) p.s = c->s;
        p.read([&](const std::string &d) { if (!greeted) { if (d.size() == 24 && !d.compare(0, 8, GREET)) { greeted = true; p.put(std::string(1, (char)12) + prove(d.substr(8), pw) + key); for (auto &e : early) p.put(e); early.clear(); } return; } out.push_back({1, d}); }); p.flush();
    }
    void close(Addr) override { if (p.s != NOSOCK) p.flush(); p.close(); p = Pipe(); c.reset(); greeted = false; }
};
static bool parse_server(std::string s, std::string &host, std::string &port, std::string &pw) {      // lotl://address:port/password
    size_t a = s.find("lotl://"); if (a == std::string::npos) return false; s = s.substr(a + 7); size_t e = s.find_first_of(" \t\r\n\"'<>"); if (e != std::string::npos) s = s.substr(0, e);
    size_t sl = s.find('/'); pw = sl == std::string::npos ? "" : s.substr(sl + 1); s = s.substr(0, sl); size_t c = s.rfind(':'); if (!s.empty() && s[0] == '[') { size_t b = s.find(']'); if (b == std::string::npos) return false; host = s.substr(1, b - 1); port = b + 1 < s.size() && s[b + 1] == ':' ? s.substr(b + 2) : ""; } else { host = s.substr(0, c); port = c == std::string::npos ? "" : s.substr(c + 1); }
    if (port.empty()) port = "27800"; for (char q : port) if (q < '0' || q > '9') return false; return !host.empty() && port.size() < 6;
}
#endif
