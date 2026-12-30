// ================================================================ dedicated server (LOTLServer.exe)
// A program of its own: players connect to it, nobody has to host and the game does not have to run here.
//   * keeps every change to the world, everything that was dropped or placed, every inventory and the clock on disk
//   * runs water, sand and fire with the game's own simulation code, taken from the installed game's exe. The exe is only read
//     into memory: the game is not started, and nothing of it is included in this program
//   * borrows the ground around moving water, sand and fire from the players, because only a running game can generate terrain
#ifndef _WIN32
#error "the server is a Windows program (on Linux it runs under Wine)"
#endif
#include <iphlpapi.h>
#include <mmsystem.h>
#include <set>
#include <functional>
static const char SERVER_VERSION[] = "0.12.1"; static const uint32_t KNOWN_BUILD = 0x5b269fa9;       // the game build the addresses below belong to
static void say(const std::string &l) { time_t t = time(nullptr); char b[32]; strftime(b, sizeof b, "%H:%M:%S ", localtime(&t)); printf("%s%s\n", b, l.c_str()); fflush(stdout); strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S ", localtime(&t)); FILE *f = fopen((dir + "server_log.txt").c_str(), "ab"); if (f) { fprintf(f, "%s%s\r\n", b, l.c_str()); fclose(f); } }
static std::string hex(const std::string &s) { std::string o; char b[3]; for (unsigned char c : s) { snprintf(b, 3, "%02x", c); o += b; } return o; }
static std::string slurp(const std::string &p, size_t max = 512u << 20) { std::string o; FILE *f = fopen(p.c_str(), "rb"); if (!f) return o; char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0 && o.size() < max) o.append(b, n); fclose(f); return o; }
static bool store(const std::string &p, const std::string &d, bool bak) {       // the old file stays until the new one is complete
    std::string t = p + ".tmp"; FILE *f = fopen(t.c_str(), "wb"); if (!f) { say("CANNOT WRITE " + t); return false; } bool ok = fwrite(d.data(), 1, d.size(), f) == d.size(); ok = fflush(f) == 0 && ok; ok = fclose(f) == 0 && ok; if (!ok) { say("CANNOT WRITE " + t + " (disk full?)"); return false; }
    if (bak) MoveFileExA(p.c_str(), (p + ".bak").c_str(), MOVEFILE_REPLACE_EXISTING); return MoveFileExA(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}
static std::string sealed(const std::string &d) { return d + sha256(d).substr(0, 8); }
static bool unseal(std::string &d) { if (d.size() < 8) return false; std::string b = d.substr(0, d.size() - 8); if (sha256(b).substr(0, 8) != d.substr(b.size())) return false; d = b; return true; }
static std::string load_sealed(const std::string &p) { std::string d = slurp(p); if (d.empty()) { d = slurp(p + ".bak"); if (d.empty()) return ""; } else if (unseal(d)) return d; else { say("damaged file " + p + ", using the previous copy"); MoveFileExA(p.c_str(), (p + ".damaged").c_str(), MOVEFILE_REPLACE_EXISTING); d = slurp(p + ".bak"); } return unseal(d) ? d : ""; }

// ---------------------------------------------------------------- settings
static struct { std::string name = "Lay of the Land server", password, exe; int port = 27800, players = 8, save = 60; bool sim = true; } C;
static void settings() {
    std::string t = slurp(dir + "server.ini"); size_t p = 0; while (p < t.size()) { size_t e = t.find('\n', p); if (e == std::string::npos) e = t.size(); std::string l = t.substr(p, e - p); p = e + 1; while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t')) l.pop_back(); size_t q = l.find('='); if (l.empty() || l[0] == '#' || l[0] == ';' || q == std::string::npos) continue;
        std::string k = l.substr(0, q), v = l.substr(q + 1); while (!k.empty() && k.back() == ' ') k.pop_back(); while (!v.empty() && v[0] == ' ') v.erase(0, 1); if (k == "name") C.name = clean(v, 32); else if (k == "password") C.password = v; else if (k == "port") C.port = atoi(v.c_str()); else if (k == "max_players") C.players = atoi(v.c_str()); else if (k == "save_every_seconds") C.save = atoi(v.c_str()); else if (k == "game_exe") C.exe = v; else if (k == "simulate") C.sim = v != "no"; }
    if (C.port < 1 || C.port > 65535) C.port = 27800; if (C.players < 1) C.players = 1; if (C.players > 32) C.players = 32; if (C.save < 10) C.save = 10; if (C.name.empty()) C.name = "Server"; maxPeers = (size_t)C.players;
    if (!t.empty()) return; std::string r = random_bytes(10); for (char &c : r) C.password += "ABCDEFGHJKMNPQRSTUVWXYZ23456789"[(uint8_t)c % 31];
    store(dir + "server.ini", "# Lay of the Land dedicated server\r\nname=" + C.name + "\r\npassword=" + C.password + "\r\nport=27800\r\nmax_players=8\r\nsave_every_seconds=60\r\n# Full path of LayOfTheLand-Win64-Shipping.exe. Leave empty to find it by itself\r\ngame_exe=\r\n# yes: this server runs water, sand and fire. no: a player's PC does, area by area\r\nsimulate=yes\r\n", false);
}

// ---------------------------------------------------------------- connections
struct TcpServer : Transport {
    struct Con { Pipe p; std::string nonce, key, ip; double t0 = 0, closeAt = 0; bool ok = false; }; Sock ls = NOSOCK; std::map<Addr, Con> c; Addr next = 10; std::map<std::string, std::pair<int, double>> bad;
    bool start(std::string &err) override {
        if (ls != NOSOCK) return true; sock_init(); for (int fam : {AF_INET6, AF_INET}) { Sock s = socket(fam, SOCK_STREAM, 0); if (s == NOSOCK) continue; int one = 1, zero = 0; setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&one, sizeof one); int r;
            if (fam == AF_INET6) { setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&zero, sizeof zero); sockaddr_in6 a{}; a.sin6_family = AF_INET6; a.sin6_port = htons((u_short)C.port); r = ::bind(s, (sockaddr *)&a, sizeof a); } else { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((u_short)C.port); r = ::bind(s, (sockaddr *)&a, sizeof a); }
            if (r == 0 && ::listen(s, 16) == 0) { sock_nb(s); ls = s; return true; } sock_close(s); } err = "Port " + std::to_string(C.port) + " is already in use. Is the server running twice? Otherwise change port= in server.ini"; return false;
    }
    Addr self() override { return 1; } std::string name() override { return C.name; } void allow(Addr) override {} void accepting(bool) override {}
    bool send(Addr to, const std::string &d, bool rel) override { auto i = c.find(to); if (i == c.end() || !i->second.ok || i->second.p.dead) return !rel; if (!room(i->second.p, d, rel)) return !rel; i->second.p.put(d); i->second.p.flush(); return true; }
    void recv(std::vector<Packet> &out) override {
        double t = now(); for (int n = 0; n < 16; n++) { sockaddr_storage a; int l = sizeof a; Sock s = ::accept(ls, (sockaddr *)&a, &l); if (s == NOSOCK) break; char ip[80] = "?"; getnameinfo((sockaddr *)&a, l, ip, sizeof ip, nullptr, 0, NI_NUMERICHOST); auto &b = bad[ip]; if (t - b.second > 60) b.first = 0; size_t open = 0; for (auto &q : c) open += !q.second.ok; if (b.first >= 5 || open >= 32) { sock_close(s); continue; }
            sock_nb(s); int one = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one); Con &k = c[next++]; k.p.s = s; k.ip = ip; k.t0 = t; k.nonce = random_bytes(16); k.p.put(GREET + k.nonce); k.p.flush(); }
        std::vector<Addr> gone; for (auto &q : c) {
            Con &k = q.second; if (k.closeAt) { k.p.flush(); if (t > k.closeAt) gone.push_back(q.first); continue; }
            k.p.read([&](const std::string &d) {
                if (k.ok) { out.push_back({q.first, d}); return; } if (k.closeAt) return;
                std::string want = prove(k.nonce, C.password); uint8_t diff = d.size() != 49 || d[0] != 12; if (!diff) for (int i = 0; i < 32; i++) diff |= (uint8_t)(want[i] ^ d[1 + i]);
                if (diff) { auto &b = bad[k.ip]; b.first++; b.second = t; say("wrong password from " + k.ip); k.p.put(std::string(1, (char)REJECT) + "Wrong server password"); k.closeAt = t + 1.5; return; }
                k.ok = true; k.key = d.substr(33); for (auto &o : c) if (&o.second != &k && o.second.ok && o.second.key == k.key) { out.push_back({o.first, std::string(1, (char)BYE)}); o.second.closeAt = t + 0.5; }       // the same player came back
            });
            if (!k.ok && !k.closeAt && (k.p.in.size() > 256 || t - k.t0 > 8)) k.p.dead = true; k.p.flush(); if (k.p.dead) { if (k.ok) out.push_back({q.first, std::string(1, (char)BYE)}); gone.push_back(q.first); }
        }
        for (Addr a : gone) close(a);
    }
    void close(Addr a) override { auto i = c.find(a); if (i == c.end()) return; i->second.p.flush(); i->second.p.close(); c.erase(i); }
};
static TcpServer net; static Transport *make_transport() { return &net; } static std::string calcKey; static bool srv_calc(Addr a) { auto i = net.c.find(a); return i != net.c.end() && calcKey.size() == 16 && i->second.key == calcKey; } static bool on_server() { return false; } static void drop_link() {}

// ---------------------------------------------------------------- players
struct Pl { std::string key, name; bool told = false; double x = 0, y = 0, z = 0; bool chat = false; double left = 5, spoke = 0, warned = -100; }; static std::map<int, Pl> pls; static long long seed = 0; static bool haveSeed = false; static double tod = -1, todSet = 0; static int keeper = 0, lastId = 0; static uint32_t srvBuild = 0, imgBuild = 0; static bool metaDirty = false;
static uint32_t build_id() { return srvBuild; } static void ws_world(uint64_t, long long) {}
static Peer *peer_by(int id) { for (auto &q : peers) if (q.second.id == id) return &q.second; return nullptr; }
static void purge_id(int id) { for (auto &t : tracks) t.second.drop(id); for (auto i = checks.begin(); i != checks.end();) if (i->second.only == id) i = checks.erase(i); else ++i; }
static int new_id() { for (int n = 0; n < 250; n++) { lastId = lastId % 250 + 1; if (!peer_by(lastId)) break; } purge_id(lastId); return lastId; }
static void gmsg(int id, const std::string &b, bool rel = true) { std::string f = pk(GMSG); f += (char)0; f += (char)rel; f += b; for (auto &q : peers) if (id == 0 || q.second.id == id) T->send(q.first, f, rel); }
// Chat. A player's mod says "X|" when it can show chat, and gets "X|" back. After that "X|text" is a message to everyone, and "X|number|text" is one from
// a player (0: from the server itself). Mods from before 0.8.0 get it as a line from the server, which they show like any other notice.
static void chat(int from, const std::string &name, const std::string &text) {
    say(from ? "[chat] " + name + ": " + text : "[server] " + text);
    for (auto &o : pls) gmsg(o.first, o.second.chat ? "X|" + std::to_string(from) + "|" + text : "C|" + clean((from ? name + ": " : "") + text, 200));
}
static std::string chat_text(const std::string &s) { std::string t = clean(s, 800, 200); while (!t.empty() && t.back() == ' ') t.pop_back(); t.erase(0, std::min(t.find_first_not_of(' '), t.size())); return t; }
static void on_chat(int id, Pl &q, const std::string &b) {
    if (b.empty()) { q.chat = true; gmsg(id, "X|"); return; } std::string t = chat_text(b); if (t.empty()) return; double n = now();
    q.left = std::min(5.0, q.left + (n - q.spoke)); q.spoke = n;                   // five messages at once, then one a second
    if (q.left < 1) { if (n - q.warned > 3) { q.warned = n; gmsg(id, q.chat ? "X|0|You are writing too fast. That message was not sent" : "C|You are writing too fast. That message was not sent"); } return; }
    q.left -= 1; chat(id, q.name, t);
}
static std::string inv_file(int id) { return dir + "inventories/" + std::to_string(seed) + "_" + hex(sha256(pls[id].key)).substr(0, 16) + ".txt"; }
static bool inv_ok(const std::string &s) { if (s.size() > 60000) return false; for (char c : s) if (!((c >= '0' && c <= '9') || c == ',' || c == ';' || c == ':' || c == '-')) return false; return true; }

#include "worldcopy.inc"

// ---------------------------------------------------------------- everything that was ever changed in the world
struct Ed { std::vector<uint16_t> all; std::unordered_map<uint16_t, uint16_t> few; void set(int i, uint16_t v) { if (all.empty()) { few[(uint16_t)i] = v; if (few.size() > 3000) { all.assign(32768, 0xffff); for (auto &q : few) all[q.first] = q.second; std::unordered_map<uint16_t, uint16_t>().swap(few); } } else all[i] = v; }
    void grid(std::vector<uint16_t> &g) const { if (!all.empty()) { g = all; return; } g.assign(32768, 0xffff); for (auto &q : few) g[q.first] = q.second; } };      // value: type << 8 | id, 0xffff: never changed
static std::unordered_map<uint64_t, Ed> eds; static std::map<int, std::set<uint64_t>> edIn; static std::set<int> edDirty; static double savedAt = 0; static size_t nEdits = 0;
static bool in_world(int x, int y, int z) { return x >= -10240 && x < 10240 && y >= -10240 && y < 10240 && z >= -4096 && z < 4096; }
static void ed_set(int x, int y, int z, int t, int id) { uint64_t k = vkey(x >> 5, y >> 5, z >> 5); int r = region_of(x, y); eds[k].set(cidx(x, y, z), (uint16_t)(t << 8 | (t ? id : 0))); edIn[r].insert(k); edDirty.insert(r); nEdits++; }
static std::string region_file(int r) { return dir + "world/region_" + std::to_string(r % 20 - 10) + "_" + std::to_string(r / 20 - 10) + ".dat"; }
static void ed_save() {
    for (int r : edDirty) { std::string s = "LOTLREG1"; std::vector<uint16_t> g; for (uint64_t k : edIn[r]) { eds[k].grid(g); w16(s, kx(k)); w16(s, ky(k)); w16(s, kz(k)); size_t at_ = s.size(); w16(s, 0); int n = 0; for (int i = 0; i < 32768;) { if (g[i] == 0xffff) { i++; continue; } int j = i; while (j < 32768 && g[j] == g[i]) j++; w16(s, i); w16(s, j - i); w16(s, g[i]); n++; i = j; } s[at_] = (char)n; s[at_ + 1] = (char)(n >> 8); } if (!store(region_file(r), sealed(s), true)) return; }
    edDirty.clear();
}
static void ed_load() {
    for (int r = 0; r < 400; r++) { std::string s = load_sealed(region_file(r)); if (s.size() < 8 || s.compare(0, 8, "LOTLREG1")) continue; size_t o = 8; while (o + 8 <= s.size()) { uint64_t k = vkey((int16_t)g16(s, o), (int16_t)g16(s, o + 2), (int16_t)g16(s, o + 4)); int n = g16(s, o + 6); o += 8; if (o + (size_t)n * 6 > s.size()) break; Ed &e = eds[k]; edIn[r].insert(k); for (; n--; o += 6) { int i = g16(s, o), c = g16(s, o + 2), v = g16(s, o + 4); for (int j = 0; j < c && i + j < 32768; j++) { e.set(i + j, (uint16_t)v); nEdits++; } } } }
}
static void ed_send(Peer &p, int r) {        // a player has loaded this area: everything that was changed in it
    auto e = edIn.find(r); if (e == edIn.end()) return; std::vector<Item> it; std::vector<Ph> none; std::vector<uint16_t> g; std::vector<std::string> out;
    for (uint64_t k : e->second) { eds[k].grid(g); for (int c = 0; c < 1024; c++) for (int z = 0; z < 32; z++) { uint16_t v = g[z << 10 | c]; if (v != 0xffff) it.push_back({V{(int16_t)(kx(k) * 32 + (c & 31)), (int16_t)(ky(k) * 32 + (c >> 5)), (int16_t)(kz(k) * 32 + z), 0, (uint8_t)(v >> 8), (uint8_t)v, 0, 0}, -1}); } }
    encode(it, none, out, VOX_MAX); for (auto &b : out) queue_raw(p, VOX, b);
}
static int leader[400];                      // region -> the player whose game counts for what falls down there (0: nobody is near)
static bool covered(int x, int y) { int r = region_of(x, y); return r >= 0 && r < 400 && leader[r]; }

#include "engine.inc"

// ---------------------------------------------------------------- edits from players
static bool srv_vox(Addr from, Peer &p, const std::string &d, std::vector<Item> &v, std::vector<Ph> &ph) {
    p.ack = get32(d, 0); std::vector<Item> keep; keep.reserve(v.size()); double t = now();
    for (auto &i : v) { if (i.ph >= 0) { keep.push_back(i); continue; } V &q = i.v; if (!in_world(q.x, q.y, q.z)) continue;
        if (q.k == 8) { if (tile_live(q.x, q.y)) { uint64_t k = vkey(q.x >> 5, q.y >> 5, q.z >> 5); if (checks.size() < 4000) checks[k] = {t + 1, t + 31, p.id}; continue; } if (leader[region_of(q.x, q.y)] != p.id) continue; }
        if (q.k == 0 || q.k == 8) ed_set(q.x, q.y, q.z, q.type, q.id); keep.push_back(i); }
    if (keep.empty()) return true; std::vector<std::string> out; if (keep.size() == v.size()) out.push_back(d.substr(4)); else encode(keep, ph, out, VOX_MAX);
    for (auto &q : peers) if (q.first != from && shares(q.second) && wants(q.second, keep)) for (auto &b : out) queue_raw(q.second, VOX, b);
    eng_edits(keep); return true;
}
static void srv_flush() {                    // what the simulation changed for good
    flush_touched(); if (cap.empty()) return; std::vector<Item> c; std::vector<Ph> p; c.swap(cap); p.swap(capPh); for (auto &i : c) if (i.ph < 0) ed_set(i.v.x, i.v.y, i.v.z, i.v.type, i.v.id);
    std::vector<std::string> out; encode(c, p, out, VOX_MAX); for (auto &q : peers) if (shares(q.second) && wants(q.second, c)) for (auto &b : out) queue_raw(q.second, VOX, b);
}

// ---------------------------------------------------------------- the part the host's game plays in a normal session
static void it_save();
static void srv_hello(bool fresh, uint32_t build) { if (fresh && !others() && build != srvBuild) { srvBuild = build; metaDirty = true; eng_stop("another version of the game connected"); } }
static void on_line(const std::string &l) {
    std::vector<std::string> f; size_t p = 0; for (;;) { size_t e = l.find('\t', p); f.push_back(l.substr(p, e == std::string::npos ? e : e - p)); if (e == std::string::npos) break; p = e + 1; }
    if (f[0] == "log" && f.size() > 1) { say(f[1]); return; } if (f.size() < 3) return; int id = atoi(f[1].c_str());
    if (f[0] == "peer") {
        if (f[2] == "up" && f.size() > 4) { Pl q; q.name = f[3]; auto c = net.c.find(strtoull(f[4].c_str(), nullptr, 10)); if (c != net.c.end()) q.key = c->second.key; pls[id] = q; if (id == calcId) { say("the server's own game is here. It calculates animals, monsters, trees and explosions from now on"); return; } say(q.name + " joined (player " + std::to_string(id) + (c != net.c.end() ? ", " + c->second.ip : "") + ")"); }
        else { bool own_ = pls.count(id) && pls[id].key == calcKey; say(own_ ? "the server's own game is gone. The players' games calculate now" : f.size() > 3 ? f[3] + " left" : "a player left"); pls.erase(id); purge_id(id); if (keeper == id) keeper = 0; if (!others() && !own_) { ed_save(); it_save(); say("nobody is online: the world is saved and stands still"); } } return;
    }
    if (f[0] != "msg" || !pls.count(id)) return; Pl &q = pls[id]; std::string body = l.substr(l.find('\t', l.find('\t') + 1) + 1); std::vector<std::string> a; p = 0; for (;;) { size_t e = body.find('|', p); a.push_back(body.substr(p, e == std::string::npos ? e : e - p)); if (e == std::string::npos) break; p = e + 1; } Peer *pr = peer_by(id); if (!pr) return;
    if (a[0] == "S" && a.size() > 4) { q.x = atof(a[1].c_str()); q.y = atof(a[2].c_str()); q.z = atof(a[3].c_str()); return; }
    if (a[0] == "W" && a.size() > 1) {
        char *e; long long s = strtoll(a[1].c_str(), &e, 10); if (e == a[1].c_str() || s < INT32_MIN || s > INT32_MAX) return; if (!haveSeed) { haveSeed = true; seed = s; metaDirty = true; say("this server now belongs to " + q.name + "'s world (seed " + std::to_string(s) + ")"); }
        bool on = s == seed, was = pr->same; if (on != was) { set_same(id, on); if (on) { gmsg(id, "W|" + std::to_string(seed)); if (tod >= 0) gmsg(id, "T|" + std::to_string(tod)); if (!keeper || id == calcId) { keeper = id; todSet = now(); } eng_welcome(*pr); } } else if (!on) pr->early.clear();
        if (on != was || !q.told) { q.told = true; gmsg(id, "W|" + std::to_string(seed)); say((id == calcId ? std::string("the server's own game") : q.name) + (on ? " is in the server's world" : " is in a DIFFERENT world (seed " + std::to_string(s) + ", the server has " + std::to_string(seed) + "). In the main menu, F8 gets them the server's world")); } return;
    }
    if (a[0] == "X" && a.size() > 1) return on_chat(id, q, body.substr(2));
    if (!pr->same) return;
    if (a[0] == "T" && a.size() > 1 && id == keeper) { double v = atof(a[1].c_str()); if (!(v >= 0 && v <= 10000)) return; if (tod >= 0 && now() - todSet < 6 && fabs(v - tod) > 10) return; tod = v; for (auto &o : pls) if (o.first != id) gmsg(o.first, "T|" + a[1], false); return; }       // the first player's clock is everyone's clock
    if (q.key.size() != 16 || id == calcId) return; std::string file = inv_file(id), inv = a.size() > 1 ? a[1] : "";
    if (a[0] == "I") { if (inv_ok(inv) && store(file, inv, false)) gmsg(id, "K"); }
    else if (a[0] == "R") { std::string d = slurp(file, 1 << 20); gmsg(id, !d.empty() && inv_ok(d) ? "D|" + d : "N"); }
    else if (a[0] == "Q") { std::string d = slurp(file, 1 << 20); gmsg(id, !d.empty() && d != inv ? "Q|1" : "Q|0"); }
}
static void meta_load() { std::string s = slurp(dir + "world/world.txt"); long long sd; unsigned b; double t; if (sscanf(s.c_str(), "seed=%lld\nbuild=%x\ntime=%lf", &sd, &b, &t) == 3) { haveSeed = true; seed = sd; srvBuild = b; tod = t; } }
static void meta_save() { if (!haveSeed) return; char b[200]; snprintf(b, sizeof b, "seed=%lld\nbuild=%x\ntime=%.3f\n", seed, srvBuild, tod); store(dir + "world/world.txt", b, true); metaDirty = false; }
static void it_load() { std::string s = load_sealed(dir + "world/things.dat"); if (!s.empty() && !it_restore(s)) say("the list of dropped and placed things could not be read, it is made again");
    s = load_sealed(dir + "world/movers.dat"); if (!s.empty() && !mv_restore(s)) say("the list of animals and loose pieces could not be read, it is made again");
    if (int n = it_repair()) say("put " + std::to_string(n) + " dropped items back where they were dropped. An error had moved them to the middle of the map"); }
static void it_save() { if (thingsDirty && store(dir + "world/things.dat", sealed(it_store()), true)) thingsDirty = false; if (moversDirty && store(dir + "world/movers.dat", sealed(mv_store()), true)) moversDirty = false; }
static void save_all() { ed_save(); eng_save(); it_save(); meta_save(); savedAt = now(); }
static void lead_step() {                    // one player per area reports falls, and lends the server the ground
    static double at_ = 0; double t = now(); if (t - at_ < 0.5) return; at_ = t; if (!keeper || !peer_by(keeper) || !peer_by(keeper)->same) { keeper = 0; for (auto &q : peers) if (q.second.same && (!keeper || q.second.id < keeper)) keeper = q.second.id; todSet = t; }
    { static int told = -2, to = -1; if (calcId != to) { to = calcId; told = -2; } Peer *g = calcId >= 0 ? peer_by(calcId) : nullptr; if (g && g->same && told != others()) { told = others(); it_say(calcId, "zP|" + std::to_string(told)); } }
    for (int r = 0; r < 400; r++) {              // the server's own game comes first. When nobody plays it leads nothing, and the world stands still
        auto cov = [&](Peer &p) { return shares(p) && (p.cover[r >> 3] >> (r & 7) & 1); }; Peer *g = calcId >= 0 ? peer_by(calcId) : nullptr; if (g && others() && cov(*g)) { leader[r] = calcId; continue; }
        Peer *l = leader[r] && leader[r] != calcId ? peer_by(leader[r]) : nullptr; if (l && cov(*l)) continue; leader[r] = 0; for (auto &q : peers) if (q.second.id != calcId && cov(q.second) && (!leader[r] || q.second.id < leader[r])) leader[r] = q.second.id; }
    for (auto &q : peers) { Peer &p = q.second; if (!shares(p)) { p.leads = false; continue; } uint8_t m[50] = {0}; for (int r = 0; r < 400; r++) if (leader[r] == p.id) m[r >> 3] |= 1 << (r & 7); if (!p.leads || memcmp(m, p.lead, 50)) { p.leads = true; memcpy(p.lead, m, 50); queue_raw(p, SIMK, std::string(1, (char)13) + std::string((char *)m, 50)); } }
    for (auto &q : peers) if (shares(q.second) && q.second.vqb < 65536) for (int r = 0; r < 400; r++) if ((q.second.cover[r >> 3] >> (r & 7) & 1) && !q.second.sentRegion[r]) { q.second.sentRegion[r] = true; ed_send(q.second, r); if (q.second.vqb > 262144) break; }
}

// ---------------------------------------------------------------- program
static std::mutex conMx; static std::vector<std::string> conIn; static std::atomic<bool> stopping{false}, stopped{false};
static LONG WINAPI last_words(EXCEPTION_POINTERS *e) {      // our own bug: note where, keep the players' work
    static bool once = false; if (once) return EXCEPTION_EXECUTE_HANDLER; once = true; char b[400]; auto *r = e->ExceptionRecord; uintptr_t me = (uintptr_t)GetModuleHandleA(nullptr), at_ = (uintptr_t)r->ExceptionAddress; int n = snprintf(b, sizeof b, "THE SERVER CRASHED (%lx at %s+0x%llx, address %llx, build %s) stack", (unsigned long)r->ExceptionCode, img && at_ >= (uintptr_t)img && at_ < (uintptr_t)img + imgSize ? "game" : "server", (unsigned long long)(at_ - (img && at_ >= (uintptr_t)img && at_ < (uintptr_t)img + imgSize ? (uintptr_t)img : me)), (unsigned long long)(r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0), SERVER_VERSION);
    auto *q = (uintptr_t *)e->ContextRecord->Rsp; for (int i = 0, c = 0; i < 400 && c < 12 && n < 380; i++) { uintptr_t v; SIZE_T g; if (!ReadProcessMemory(GetCurrentProcess(), q + i, &v, 8, &g)) break; if (v > me + 0x1000 && v < me + 0x60000) { n += snprintf(b + n, sizeof b - n, " %llx", (unsigned long long)(v - me)); c++; } } say(b); ed_save(); it_save(); meta_save(); say("the world was saved"); return EXCEPTION_EXECUTE_HANDLER;
}
static BOOL WINAPI on_ctrl(DWORD) { stopping = true; for (int i = 0; i < 90 && !stopped; i++) Sleep(100); return TRUE; }
static std::string link(const std::string &h) { return "lotl://" + h + ":" + std::to_string(C.port) + "/" + C.password; }
static void show(const std::string &l) { printf("%s\n", l.c_str()); fflush(stdout); }       // links hold the password, so they stay out of the log
static void show_links() {
    std::string t = link("127.0.0.1"), o = "Join links. A player copies one and presses F8 in the game's main menu.\r\n\r\nOn this PC:\r\n  " + t + "\r\n\r\nIn your home network:\r\n"; show("on this PC:            " + t); std::string home;
    std::vector<uint8_t> b(64 * 1024); ULONG n = (ULONG)b.size(); auto *a = (IP_ADAPTER_ADDRESSES *)b.data(); if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, a, &n) == 0) for (; a; a = a->Next) if (a->OperStatus == IfOperStatusUp) for (auto *u = a->FirstUnicastAddress; u; u = u->Next) { char ip[64]; if (getnameinfo(u->Address.lpSockaddr, u->Address.iSockaddrLength, ip, sizeof ip, nullptr, 0, NI_NUMERICHOST) || !strncmp(ip, "127.", 4) || !strncmp(ip, "169.254.", 8)) continue; t = link(ip); show("in your home network:  " + t); o += "  " + t + "\r\n"; home += "  " + t + "#" + hex(calcKey) + "\r\n"; }
    t = link("YOUR-PUBLIC-ADDRESS"); show("over the internet:     " + t + "   (forward TCP port " + std::to_string(C.port) + " to this PC)"); if (calcKey.size() == 16) show("the server's own game: links in SERVER_GAME_LINK.txt, for RUN-SERVER-GAME.bat"); if (calcKey.size() == 16) store(dir + "SERVER_GAME_LINK.txt", "For the server's own game only, not for players. RUN-SERVER-GAME.bat asks for one of these links.\r\nWhoever has it can act as the server's game, so keep it to yourself.\r\n\r\nWhen the game runs on the same PC as this server:\r\n  " + link("127.0.0.1") + "#" + hex(calcKey) + "\r\n\r\nWhen it runs on another PC in your network (this PC's addresses):\r\n" + home + "\r\nIf none of these addresses is the one that other PCs use for this server, for example in a container, put the right one here:\r\n  " + link("ADDRESS") + "#" + hex(calcKey) + "\r\n", false);
    store(dir + "JOIN_LINKS.txt", o + "\r\nOver the internet (forward TCP port " + std::to_string(C.port) + " on your router to this PC, and put your public address in the link):\r\n  " + t + "\r\n", false);
}
static void console(std::string l) {
    while (!l.empty() && (l.back() == '\r' || l.back() == '\n' || l.back() == ' ')) l.pop_back(); size_t s = l.find(' '); std::string c = l.substr(0, s), r = s == std::string::npos ? "" : l.substr(s + 1); if (c.empty()) return;
    if (c == "stop" || c == "quit" || c == "exit") stopping = true; else if (c == "save") { save_all(); say("saved"); } else if (c == "links") show_links(); else if (c == "newcopy") cp_renew();
    else if (c == "say") { r = chat_text(r); if (!r.empty()) chat(0, "", r); }
    else if (c == "kick") { int id = atoi(r.c_str()); for (auto &q : peers) if (q.second.id == id) { T->send(q.first, pk(BYE), true); drop(q.first, ""); break; } }
    else if (c == "players" || c == "status") { say(std::to_string(others()) + " of " + std::to_string(C.players) + " players, " + std::to_string(eds.size()) + " changed blocks, " + eng_status()); say(std::to_string(things.size()) + " dropped or placed things in " + std::to_string(areas.size()) + " areas"); { int a = 0, v = 0; for (auto &m : movers) (m.second.kind == 'A' ? a : v)++; say(std::to_string(a) + " animals and monsters, " + std::to_string(v) + " loose pieces (felled trees and such)"); } say(cp_status()); for (auto &q : pls) { char b[200]; Peer *p = peer_by(q.first); snprintf(b, sizeof b, "  %d  %s  %s  at %.0f, %.0f, %.0f", q.first, q.second.name.c_str(), p && p->same ? "in the world" : "not in this world", q.second.x, q.second.y, q.second.z); say(b); } }
#ifdef LOTL_TEST
    else if (c == "hash") { say("hash " + eng_hash(r)); } else if (c == "crash") eng_crash_test(); else if (c == "mem") say(eng_mem());
#endif
    else say("commands: players, say <text>, kick <number>, save, links, newcopy, stop");
}
int main() {
    { char b[MAX_PATH * 2]; GetModuleFileNameA(nullptr, b, sizeof b); dir = b; dir = dir.substr(0, dir.find_last_of("\\/") + 1); } SetConsoleTitleA("Lay of the Land server"); SetConsoleOutputCP(CP_UTF8); setvbuf(stdout, nullptr, _IONBF, 0);
    say(std::string("Lay of the Land dedicated server ") + SERVER_VERSION); CreateDirectoryA((dir + "world").c_str(), nullptr); CreateDirectoryA((dir + "inventories").c_str(), nullptr); settings(); T = &net; std::string err;
    if (!net.start(err)) { say(err); say("press Enter to close"); getchar(); return 1; }
    { std::string k = slurp(dir + "world/server_game.key", 64); if (k.size() < 32) { k = hex(random_bytes(16)); store(dir + "world/server_game.key", k, false); } calcKey = wc_unhex(k.substr(0, 32)); }
    meta_load(); ed_load(); if (haveSeed) { cp_load(); it_load(); } if (haveSeed) say("world loaded: seed " + std::to_string(seed) + ", " + std::to_string(eds.size()) + " changed blocks, " + cp_status()); else say("new server: the first player to join decides which world this is"); eng_find(); show_links();
    role = HOST; secret = 0; nextId = 1; savedAt = now(); SetConsoleCtrlHandler(on_ctrl, TRUE); SetUnhandledExceptionFilter(last_words); timeBeginPeriod(1);
    std::thread([] { char b[1024]; while (fgets(b, sizeof b, stdin)) { std::lock_guard<std::mutex> g(conMx); conIn.push_back(b); } }).detach(); say("ready. Type help for commands");
    while (!stopping) {
        { std::vector<std::string> c; { std::lock_guard<std::mutex> g(conMx); c.swap(conIn); } for (auto &l : c) console(l); }
        step(); { std::vector<std::string> l; l.swap(toGame); for (auto &x : l) on_line(x); }
        { static double at_ = 0; if (now() - at_ > 2) { at_ = now(); if (haveSeed) for (auto &q : pls) if (q.second.told) gmsg(q.first, "W|" + std::to_string(seed)); } }      // not before they said which world they are in: mods up to 0.12.0 then start too early
        lead_step(); wc_step(); eng_tick(); srv_flush(); eng_send();
        for (auto &q : peers) { Peer &p = q.second; int n = 0; while (!p.vq.empty() && n++ < 200 && T->send(q.first, p.vq.front(), true)) { p.vqb -= p.vq.front().size(); p.vq.pop_front(); } }
        if (metaDirty) meta_save(); if (now() - savedAt > C.save) save_all(); Sleep(3);
    }
    say("saving"); save_all(); for (auto &q : peers) T->send(q.first, pk(BYE), true); Sleep(300); say("stopped"); stopped = true; return 0;
}
