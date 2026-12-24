// ---------------------------------------------------------------- water, sand and fire, simulated by the host only
// The host runs the game's simulation step and streams the state of active areas (32x32x32 blocks) as differences.
// Guests skip that step wherever the host has the area loaded and show the host's state instead. Every block is
// repeated in full now and then, and guests ask about anything the host has not confirmed, so errors heal.
// With a dedicated server the server runs the step, tile by tile (128x128 columns), and borrows the ground from the players:
//   9 = tiles (server: simulated here; player: moving things in a tile nobody covers), 10 = "send me these blocks",
//   11 = "that was the whole tile", 12 = material tables, 13 = areas this player reports falls for, 14 = "not loaded here", 15 = "send the tables"
//   4 = simulated voxels of a block, 5 = solid voxels of a block, 6 = areas this PC has loaded, 7 = "please send this block"
#ifndef _WIN32
static bool on_sim(Addr, const std::string &) { return true; }
static void srv_guest_reset(bool) {}
#else
static const double SIM_EVERY = 0.1, FULL_EVERY = 8, SIM_RATE = 400 * 1024; static const uint32_t UNKNOWN = 1;
typedef std::vector<std::pair<uint16_t, uint64_t>> Cells;
struct Track { std::vector<uint32_t> sh; std::vector<int> synced; double sent = 0, full = 0, last = 0; bool has(int id) const { return std::find(synced.begin(), synced.end(), id) != synced.end(); } void drop(int id) { synced.erase(std::remove(synced.begin(), synced.end(), id), synced.end()); } };
static std::unordered_map<uint64_t, Track> tracks; struct Check { double due, until; int only; }; static std::unordered_map<uint64_t, Check> checks;          // host
struct Heard { double heard = -99, asked = -99; }; static std::unordered_map<uint64_t, Heard> heard; static std::unordered_map<uint64_t, double> askSolid; static std::vector<std::pair<uint64_t, uint8_t>> asks;   // guest
static uint8_t myCover[50]; static double coverAt = 0, askAt = 0, simClock = 0; static long simSent = 0, simSkipped = 0;

static int16_t kx(uint64_t k) { return (int16_t)(k >> 32); } static int16_t ky(uint64_t k) { return (int16_t)(k >> 16); } static int16_t kz(uint64_t k) { return (int16_t)k; }
static bool covers(const uint8_t *c, int x, int y) { int rx = (x >> 10) + 10, ry = (y >> 10) + 10; if (rx < 0 || rx > 19 || ry < 0 || ry > 19) return false; int i = rx + ry * 20; return c[i >> 3] >> (i & 7) & 1; }
static uint64_t canon(uint64_t v) { return v & 0x1e ? v : 0; }
static uint32_t mix(uint64_t v) { if (!v) return 0; v *= 0x9E3779B97F4A7C15ull; return (uint32_t)(v >> 32) | 2; }
static void sim_reset() { tracks.clear(); checks.clear(); heard.clear(); askSolid.clear(); asks.clear(); own.clear(); ownQ.clear(); memset(myCover, 0, sizeof myCover); coverAt = 0; std::lock_guard<std::mutex> g(simMx); touched.clear(); collapsed.clear(); }
static Track &track(uint64_t k) { Track &t = tracks[k]; if (t.sh.empty()) t.sh.assign(32768, 0); t.last = now(); return t; }
static void sim_unknown(int x, int y, int z) { if (role != HOST) return; track(vkey(x >> 5, y >> 5, z >> 5)).sh[cidx(x, y, z)] = UNKNOWN; }      // someone's tool touched it: send whatever it becomes
struct Fetch { uint64_t k; int f; double t; }; static std::deque<Fetch> fetches; static bool wantRules = false; static double busyAt = 0;
static void srv_guest_reset(bool on) { srvMode = on; memset(leadMap, 0, sizeof leadMap); tileCov.clear(); tileBusy.clear(); fetches.clear(); wantRules = false; std::lock_guard<std::mutex> g(simMx); fell.clear(); fellOld.clear(); }
static const Peer *host_peer() { auto i = peers.find(hostAddr); return role == GUEST && i != peers.end() && shares(i->second) ? &i->second : nullptr; }

static bool host_covers(const Peer &h, int x, int y) { return srvMode ? tileCov.count(tkey(x, y)) != 0 : covers(h.cover, x, y); }
#ifndef LOTL_SERVER
// Burning oil and acid hurt players inside the step that guests skip, so guests check their own surroundings (same reach and amounts as the game)
static int meAt[3]; static bool meOn = false; static double hurtAt = 0;
static void hurt_step(uint8_t *w) {
    double t = now(); if (t - hurtAt < 0.0625) return; hurtAt = t; const Peer *h = host_peer(); if (!meOn || !h || !in_bounds(w, meAt[0], meAt[1], meAt[2]) || !region_ready(w, meAt[0], meAt[1]) || !host_covers(*h, meAt[0], meAt[1])) return;
    int oil = 0, acid = 0; for (int dz = -7; dz <= 7; dz++) for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) { if (dx * dx + dy * dy > 10) continue; int x = meAt[0] + dx, y = meAt[1] + dy, z = meAt[2] + dz; if (!in_bounds(w, x, y, z) || !region_ready(w, x, y)) continue;
        uint8_t *c = chunk(w, x, y, z), *s = at<uint8_t *>(c, 0x20); if (at<int32_t>(c, 0x28) <= 0 || !s) continue; int k = s[(size_t)cidx(x, y, z) * 8] & 0x1e; oil += k == 0x10; acid += k == 8; }
    if (oil) game("hurt\toil\t0.1"); if (acid) { double miss = 1; for (int i = 0; i < acid; i++) miss *= 0.75; static std::mt19937 g(std::random_device{}()); if (g() / 4294967296.0 >= miss) game("hurt\tacid\t15"); }
}

// ---- the simulation step of one 128x128 column
static void hStep(uint8_t *g) {
    uint8_t *w = gWorld; uint8_t *e = at<uint8_t *>(g, 0x150); int n = at<int32_t>(g, 0x158); uint8_t *first = e && n > 0 ? at<uint8_t *>(e, 0) : nullptr;
    if (!w || !capOn || role == NONE || role == JOINING || !first || at<uint8_t *>(first, 0) != w || GetCurrentThreadId() != gThread) { oStep(g); return; }
    const Peer *h = host_peer();
    if (h && host_covers(*h, at<int32_t>(first, 0x18), at<int32_t>(first, 0x1c))) {          // the host does this one
        double t = now(); simSkipped++; g[0x160] = 0;
        for (int i = 0; i < n; i++) { uint8_t *c = at<uint8_t *>(e, (size_t)i * 32); int x = at<int32_t>(c, 0x18), y = at<int32_t>(c, 0x1c), z = at<int32_t>(c, 0x20); if (at<int32_t>(chunk(w, x, y, z), 0x28) <= 0) continue;
            uint64_t k = vkey(x >> 5, y >> 5, z >> 5); Heard &q = heard[k]; if (t - q.heard > 20 && t - q.asked > 3 && asks.size() < 200) { q.asked = t; asks.push_back({k, 1}); } }
        return;
    }
    simPhase = true; oStep(g); simPhase = false; flush_touched();
    if (srvMode && h && at<int32_t>(g, 0x138) > 0 && tileBusy.size() < 2000) tileBusy[tkey(at<int32_t>(first, 0x18), at<int32_t>(first, 0x1c))] = now();
    if (role == HOST) for (int i = 0; i < n; i++) { uint8_t *c = at<uint8_t *>(e, (size_t)i * 32); int x = at<int32_t>(c, 0x18), y = at<int32_t>(c, 0x1c), z = at<int32_t>(c, 0x20); if (at<int32_t>(chunk(w, x, y, z), 0x28) > 0 && (tracks.size() < 1000 || tracks.count(vkey(x >> 5, y >> 5, z >> 5)))) track(vkey(x >> 5, y >> 5, z >> 5)); }
}

#endif

// ---- packets
static void head(std::string &s, uint64_t k) { w16(s, kx(k)); w16(s, ky(k)); w16(s, kz(k)); }
static void enc_sim(uint64_t k, bool full, const Cells &c, std::vector<std::string> &out) {
    size_t i = 0; do {
        std::unordered_map<uint64_t, int> dict; std::vector<uint64_t> vals; std::string runs; int nr = 0;
        while (i < c.size() && nr < 8000) {
            auto d = dict.find(c[i].second); if (d == dict.end()) { if (vals.size() == 256) break; d = dict.emplace(c[i].second, (int)vals.size()).first; vals.push_back(c[i].second); }
            size_t n = 1; while (n < 256 && i + n < c.size() && c[i + n].first == c[i].first + n && c[i + n].second == c[i].second) n++;
            w16(runs, c[i].first); runs += (char)(n - 1); runs += (char)d->second; nr++; i += n;
        }
        std::string s(1, (char)4); head(s, k); s += (char)full; w16(s, (int)vals.size()); for (uint64_t v : vals) wraw(s, v); w16(s, nr); s += runs; out.push_back(s); full = false;
    } while (i < c.size());
}
static void enc_solid(uint8_t *w, uint64_t k, std::string &s) {
    s += (char)5; head(s, k); size_t at_ = s.size(); w16(s, 0); int nr = 0, x0 = kx(k) * 32, y0 = ky(k) * 32, z0 = kz(k) * 32, run = 0, lt = -1, li = -1; auto put = [&] { if (run) { s += (char)lt; s += (char)li; w16(s, run); nr++; } };
    for (int i = 0; i < 32768; i++) { int x = x0 + (i & 31), y = y0 + (i >> 5 & 31), z = z0 + (i >> 10), t, d; if (!cell(w, x, y, z, t, d)) { t = fType(w, x, y, z); d = fId(w, x, y, z); } if (!t) d = 0; if (t != lt || d != li) { put(); run = 0; lt = t; li = d; } run++; } put(); s[at_] = (char)nr; s[at_ + 1] = (char)(nr >> 8);
}
static unsigned g16(const std::string &s, size_t o) { return (uint8_t)s[o] | (uint8_t)s[o + 1] << 8; }
#ifdef LOTL_SERVER
static bool srv_on_sim(Addr from, Peer &p, const std::string &d);
#endif
static bool on_sim(Addr from, const std::string &d) {
    auto it = peers.find(from); if (it == peers.end() || d.size() < 5 || d.size() > VOX_MAX * 2 || !shares(it->second)) return false; Peer &p = it->second;
    if (d[4] == 6) { if (d.size() == 55) memcpy(p.cover, &d[5], 50); return true; }
#ifdef LOTL_SERVER
    if (d[4] != 7 || !ws_ready()) return srv_on_sim(from, p, d);
#else
    if (srvMode) switch (d[4]) {
        case 9: { size_t n = d.size() < 7 ? 0 : g16(d, 5); if (d.size() != 7 + n * 4) return false; tileCov.clear(); for (size_t i = 0; i < n; i++) { uint32_t k; memcpy(&k, &d[7 + i * 4], 4); tileCov[k] = 1; } return true; }
        case 10: for (size_t o = 5; o + 7 <= d.size() && fetches.size() < 4000; o += 7) fetches.push_back({vkey((int16_t)g16(d, o), (int16_t)g16(d, o + 2), (int16_t)g16(d, o + 4)), d[o + 6], now()}); return true;
        case 13: if (d.size() == 55) memcpy(leadMap, &d[5], 50); return true;
        case 15: wantRules = true; return true;
    }
#endif
    if (role == GUEST) { if (wq.size() < 8000) wq.push_back({true, d, now()}); return true; }
    size_t o = 4; int n = 0; double t = now();
    while (o + 8 <= d.size() && d[o] == 7 && n++ < 200) {
        uint64_t k = vkey((int16_t)g16(d, o + 1), (int16_t)g16(d, o + 3), (int16_t)g16(d, o + 5)); int f = d[o + 7]; o += 8; uint8_t *w = ws_ready(); if (!w || !in_bounds(w, kx(k) * 32, ky(k) * 32, kz(k) * 32)) continue;
        if ((f & 1) && tile_live(kx(k) * 32, ky(k) * 32) && (tracks.size() < 1500 || tracks.count(k))) { Track &q = track(k); q.drop(p.id); q.sent = 0; } if ((f & 2) && checks.size() < 4000 && !checks.count(k)) checks[k] = {t, t + 30, p.id};
    }
    return true;
}
#ifndef LOTL_SERVER
static void send_sims(uint8_t *w, Peer &h, uint64_t k) {
    uint8_t *c = chunk(w, kx(k) * 32, ky(k) * 32, kz(k) * 32), *s = at<int32_t>(c, 0x28) > 0 ? at<uint8_t *>(c, 0x20) : nullptr; Cells all; if (s) for (int i = 0; i < 32768; i++) { uint64_t v; memcpy(&v, s + (size_t)i * 8, 8); v = canon(v); if (v) all.push_back({(uint16_t)i, v}); }
    std::vector<std::string> out; enc_sim(k, true, all, out); for (auto &r : out) queue_raw(h, SIMK, r);
}
// ---- what a dedicated server borrows from this PC
static void answer_fetches(uint8_t *w, Peer &h) {
    double t0 = now(); if (!wq.empty() && !fetches.empty() && t0 - fetches.front().t < 1) return;       // first show everything the server already said
    while (!fetches.empty() && now() - t0 < 0.006) {
        Fetch q = fetches.front(); fetches.pop_front(); int x = kx(q.k) * 32, y = ky(q.k) * 32, z = kz(q.k) * 32; std::string no(1, (char)14); head(no, q.k); no += (char)q.f; if (q.f & 2) { auto *b = (int32_t *)(w + 0x2bc); x = std::max(x, b[0]); y = std::max(y, b[1]); z = std::max(z, b[2]); }
        if (!in_bounds(w, x, y, z) || !region_ready(w, x, y)) { queue_raw(h, SIMK, no); continue; }
        if (q.f & 2) {                       // every block of this tile with something moving in it
            bool wait = false; auto *b = (int32_t *)(w + 0x2bc); int x0 = x & ~127, y0 = y & ~127; std::vector<uint64_t> l;
            for (int zz = b[2]; zz < b[5]; zz += 32) for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int cx = x0 + i * 32, cy = y0 + j * 32; if (in_bounds(w, cx, cy, zz) && at<int32_t>(chunk(w, cx, cy, zz), 0x28) > 0) l.push_back(vkey(cx >> 5, cy >> 5, zz >> 5)); }
            int32_t bb[6] = {x0, y0, b[2], x0 + 128, y0 + 128, b[5]}; wait = (busy(w, bb) & 2) && t0 - q.t < 2; if (wait) { fetches.push_back(q); return; }
            for (uint64_t k : l) { std::string s; enc_solid(w, k, s); queue_raw(h, SIMK, s); send_sims(w, h, k); } std::string s(1, (char)11); head(s, q.k); queue_raw(h, SIMK, s); continue;
        }
        int32_t bb[6] = {x, y, z, x + 32, y + 32, z + 32}; if (busy(w, bb) && t0 - q.t < 2) { fetches.push_back(q); return; }
        std::string s; enc_solid(w, q.k, s); queue_raw(h, SIMK, s);
    }
}
// The tables that decide what burns, how fast and into what, read from this PC's running game. The server keeps them on disk
static void send_rules(uint8_t *w, Peer &h) {
    bool ok = true; uint64_t W_ = (uint64_t)(uintptr_t)w, m = rd<uint64_t>(W_ + 0x2b0, ok), D = rd<uint64_t>(W_ + 0x2e8, ok), g = rd<uint64_t>(W_ + 0x3b0, ok); std::string s(1, (char)12); auto i32 = [&](uint64_t a) { wraw(s, rd<int32_t>(a, ok)); };
    wraw(s, build_id()); s += (char)rd<uint8_t>(W_ + 0x2b8, ok); for (int i = 0; i < 6; i++) i32(W_ + 0x2bc + i * 4); for (int o : {0x2c, 0x30, 0x3c, 0x40, 0x44}) i32(D + o); for (int o : {0x18, 0x1c, 0x24}) i32(g + o);
    for (int o : {0x2b0, 0x358}) { uint64_t p = rd<uint64_t>(m + o, ok); int n = rd<int32_t>(m + o + 8, ok); if (n < 0 || n > 256) n = 0; w16(s, n); std::string b(n, 0); if (n && !peek(p, &b[0], n)) ok = false; s += b; }
    { uint64_t p = rd<uint64_t>(m + 0x368, ok), f = rd<uint64_t>(m + 0x368 + 0x20, ok); int n = rd<int32_t>(m + 0x370, ok); if (n < 0 || n > 200) n = 0; if (!f) f = m + 0x378; std::string b; int c = 0; for (int i = 0; i < n; i++) { uint32_t bits = rd<uint32_t>(f + (i >> 5) * 4, ok); if (!(bits >> (i & 31) & 1)) continue; b += (char)rd<uint8_t>(p + i * 24, ok); char v[12]; if (!peek(p + i * 24 + 4, v, 12)) ok = false; b.append(v, 12); c++; } s += (char)c; s += b; }
    { char v[12]; if (!peek(m + 0x3b8, v, 12)) ok = false; s.append(v, 12); }
    for (int o : {0x5c0, 0x5d0, 0x5e0}) { uint64_t p = rd<uint64_t>(m + o, ok); int n = rd<int32_t>(m + o + 8, ok); if (n < 0 || n > 255) n = 0; s += (char)n; for (int i = 0; i < n * 3; i++) s += (char)rd<int32_t>(p + i * 4, ok); }
    if (!ok) { wlog("the material tables could not be read"); return; } queue_raw(h, SIMK, s);
}
static void srv_guest_tick(uint8_t *w, Peer &h) {
    double t = now(); if (wantRules) { wantRules = false; send_rules(w, h); } answer_fetches(w, h);
    if (t - busyAt > 0.2 && !tileBusy.empty()) { busyAt = t; std::string s; int n = 0; for (auto i = tileBusy.begin(); i != tileBusy.end();) { if (t - i->second > 1 || tileCov.count(i->first)) { i = tileBusy.erase(i); continue; } if (n < 200) { wraw(s, i->first); n++; } ++i; } if (n) { std::string p(1, (char)9); w16(p, n); queue_raw(h, SIMK, p + s); } }
}
#endif
#ifndef LOTL_SERVER
static bool sim_solids_busy(uint8_t *w, const std::vector<Item> &v) { int lx = INT_MIN, ly = 0, lz = 0; for (auto &i : v) if (i.ph < 0 && i.v.k == 8) { int x = i.v.x >> 5, y = i.v.y >> 5, z = i.v.z >> 5; if (x == lx && y == ly && z == lz) continue; lx = x; ly = y; lz = z; int32_t b[6] = {i.v.x - 1, i.v.y - 1, i.v.z - 1, i.v.x + 2, i.v.y + 2, i.v.z + 2}; if (busy(w, b) & 1) return true; } return false; }

// ---- guest: show the host's state. Returns false to try again in a moment
static bool sim_apply(uint8_t *w, const std::string &d, bool force) {
    size_t o = 0; auto need = [&](size_t n) { return d.size() - o >= n; }; bool dry = !force;
    for (int pass = dry ? 0 : 1; pass < 2; pass++) {
        o = 0;
        while (o < d.size()) {
            int kind = d[o++]; if ((kind != 4 && kind != 5) || !need(6)) return true; int cx = (int16_t)g16(d, o), cy = (int16_t)g16(d, o + 2), cz = (int16_t)g16(d, o + 4); o += 6; int x0 = cx * 32, y0 = cy * 32, z0 = cz * 32; bool here = in_bounds(w, x0, y0, z0) && region_ready(w, x0, y0); int32_t b[6] = {x0 - 1, y0 - 1, z0 - 1, x0 + 33, y0 + 33, z0 + 33}; uint64_t key = vkey(cx, cy, cz);
            if (kind == 4) {
                if (!need(3)) return true; bool full = d[o] & 1; int nv = g16(d, o + 1); o += 3; if (nv > 256 || !need((size_t)nv * 8 + 2)) return true; const char *vals = &d[o]; o += (size_t)nv * 8; int nr = g16(d, o); o += 2; if (!need((size_t)nr * 4)) return true; const char *runs = d.data() + o; o += (size_t)nr * 4;
                if (!here) continue; if (!pass) { if (busy(w, b) & 2) return false; continue; }
                heard[key].heard = now(); static std::vector<uint64_t> want; static std::vector<uint8_t> set; want.assign(32768, 0); set.assign(32768, full ? 1 : 0);
                for (int r = 0; r < nr; r++) { unsigned i = (uint8_t)runs[r * 4] | (uint8_t)runs[r * 4 + 1] << 8, n = (uint8_t)runs[r * 4 + 2] + 1u, vi = (uint8_t)runs[r * 4 + 3]; if (vi >= (unsigned)nv || i + n > 32768) return true; uint64_t v; memcpy(&v, vals + vi * 8, 8); for (unsigned q = 0; q < n; q++) { want[i + q] = canon(v); set[i + q] = 1; } }
                uint8_t *c = chunk(w, x0, y0, z0); Box ch; bool any = false; applying = true;
                for (int i = 0; i < 32768; i++) {
                    if (!set[i]) continue; uint8_t *s = at<int32_t>(c, 0x28) > 0 ? at<uint8_t *>(c, 0x20) : nullptr; uint64_t cur = 0; if (s) memcpy(&cur, s + (size_t)i * 8, 8); cur = canon(cur); any |= want[i] != 0; if (cur == want[i]) continue;
                    int x = x0 + (i & 31), y = y0 + (i >> 5 & 31), z = z0 + (i >> 10); if (!own.empty() && own.count(vkey(x, y, z))) continue; if (want[i]) oSetS(w, x, y, z, &want[i], 1); else oClr(w, x, y, z); ch.add(x, y, z);
                }
                if (ch.any()) { int32_t t[6]; memcpy(t, ch.b, 24); oSimUp(w, t, 0); }
                if (any) { Arr a = {nullptr, 0, 0}; int32_t t[6]; memcpy(t, b, 24); fSpawn(w, &a, t, 0); fSpFree(a.p, a.n); if (a.p) fFree(a.p); }       // water and fire clear small plants, as in the game's own step
                applying = false;
            } else {
                if (!need(2)) return true; int nr = g16(d, o); o += 2; if (!need((size_t)nr * 4)) return true; const char *q = d.data() + o; o += (size_t)nr * 4; if (!here) continue; if (!pass) { if (busy(w, b) & 1) return false; continue; }
                std::vector<V> diff; int i = 0;
                for (int r = 0; r < nr; r++) { int t = (uint8_t)q[r * 4], id = (uint8_t)q[r * 4 + 1], n = (uint8_t)q[r * 4 + 2] | (uint8_t)q[r * 4 + 3] << 8; if (t > 14 || i + n > 32768) return true; for (; n--; i++) { int x = x0 + (i & 31), y = y0 + (i >> 5 & 31), z = z0 + (i >> 10), ct, ci; if (!cell(w, x, y, z, ct, ci)) { ct = fType(w, x, y, z); ci = fId(w, x, y, z); } if (ct == t && (!t || ci == id)) continue; if (!own.empty() && own.count(vkey(x, y, z))) continue; diff.push_back(V{(int16_t)x, (int16_t)y, (int16_t)z, 0, (uint8_t)t, (uint8_t)id, 0, 0}); } }
                askSolid.erase(key); if (diff.empty()) continue; Box bx; std::vector<const V *> v; for (auto &e : diff) { v.push_back(&e); bx.add(e.x, e.y, e.z); } apply_group(w, v.data(), v.size(), bx, busy(w, bx.b) != 0);
            }
        }
    }
    return true;
}

#endif
// ---- host: stream the state
static void sim_emit(uint8_t *w, uint64_t k, Track &t, double tm) {
    int x0 = kx(k) * 32, y0 = ky(k) * 32, z0 = kz(k) * 32; std::vector<Peer *> to; bool stall = false;
    for (auto &q : peers) { Peer &p = q.second; if (!shares(p) || !covers(p.cover, x0, y0)) { t.drop(p.id); continue; } bool rdy = p.tok > 0 && p.vqb < 65536; if (rdy) to.push_back(&p); else if (t.has(p.id)) { if (tm - t.sent < 2) stall = true; else t.drop(p.id); } }
    if (to.empty() || stall) return; if (tm - t.full > FULL_EVERY) { t.synced.clear(); t.full = tm; }
    uint8_t *c = chunk(w, x0, y0, z0); uint8_t *s = at<int32_t>(c, 0x28) > 0 ? at<uint8_t *>(c, 0x20) : nullptr; bool wantFull = false, wantDiff = false; for (Peer *p : to) (t.has(p->id) ? wantDiff : wantFull) = true;
    Cells diff, all; for (int i = 0; i < 32768; i++) { uint64_t v = 0; if (s) { memcpy(&v, s + (size_t)i * 8, 8); v = canon(v); } uint32_t h = mix(v); if (h != t.sh[i]) { t.sh[i] = h; if (wantDiff) diff.push_back({(uint16_t)i, v}); } if (v && wantFull) all.push_back({(uint16_t)i, v}); }
    t.sent = tm; std::vector<std::string> d, f; if (wantDiff && !diff.empty()) enc_sim(k, false, diff, d); if (wantFull) enc_sim(k, true, all, f);
    for (Peer *p : to) { bool sy = t.has(p->id); for (auto &r : sy ? d : f) { queue_raw(*p, SIMK, r); p->tok -= (double)r.size(); simSent += (long)r.size(); } if (!sy) t.synced.push_back(p->id); }
}
#ifndef LOTL_SERVER
static void sim_tick(uint8_t *w) {
    double t = now(), dt = t - simClock; simClock = t; if (dt > 0.5) dt = 0.5; if (role != HOST && role != GUEST) { if (!tracks.empty() || !heard.empty() || !own.empty()) sim_reset(); return; }
    if (t - coverAt > 1) { coverAt = t; memset(myCover, 0, sizeof myCover); for (int i = 0; i < 400; i++) if (region_ready(w, (i % 20 - 10) * 1024, (i / 20 - 10) * 1024)) myCover[i >> 3] |= 1 << (i & 7); for (auto &q : peers) if (shares(q.second)) queue_raw(q.second, SIMK, std::string(1, (char)6) + std::string((char *)myCover, 50)); }
    std::vector<uint64_t> col; { std::lock_guard<std::mutex> g(simMx); col.swap(collapsed); }
    if (role == GUEST) {
        const Peer *hp = host_peer(); if (!hp) return; Peer &h = peers[hostAddr];
#ifndef LOTL_SERVER
        if (srvMode) srv_guest_tick(w, h); hurt_step(w);
#endif
         for (uint64_t k : col) if (askSolid.size() < 4000) askSolid.emplace(k, t + 4);       // this PC let something fall: compare with the host afterwards
        if (t - askAt > 0.3) { askAt = t; for (auto i = askSolid.begin(); i != askSolid.end() && asks.size() < 200;) { if (i->second <= t) { if (srvMode || covers(h.cover, kx(i->first) * 32, ky(i->first) * 32)) asks.push_back({i->first, 2}); i = askSolid.erase(i); } else ++i; }
            if (!asks.empty()) { std::string s; for (auto &a : asks) { s += (char)7; head(s, a.first); s += (char)a.second; } asks.clear(); queue_raw(h, SIMK, s); } }
        if (heard.size() > 20000) heard.clear(); return;
    }
    for (uint64_t k : col) if (checks.size() < 4000) checks[k] = {t + 3, t + 33, -1};
    if (!wq.empty()) return;                   // guests' edits first, or this state would claim to include them
    for (auto &q : peers) { double &tk = q.second.tok; tk += dt * SIM_RATE; if (tk > 80 * 1024) tk = 80 * 1024; }
    std::vector<std::pair<double, uint64_t>> due; for (auto i = tracks.begin(); i != tracks.end();) { Track &q = i->second; int x = kx(i->first) * 32, y = ky(i->first) * 32; if (!region_ready(w, x, y) || (t - q.last > 10 && at<int32_t>(chunk(w, x, y, kz(i->first) * 32), 0x28) <= 0 && q.sent > q.last)) { i = tracks.erase(i); continue; } if (t - q.sent >= SIM_EVERY) due.push_back({q.sent, i->first}); ++i; }
    std::sort(due.begin(), due.end()); for (auto &e : due) { if (now() - t > 0.003) break; sim_emit(w, e.second, tracks[e.second], t); }
    for (auto i = checks.begin(); i != checks.end();) {
        if (now() - t > 0.005) break; Check &c = i->second; if (c.due > t) { ++i; continue; } int x = kx(i->first) * 32, y = ky(i->first) * 32; if (t > c.until || !region_ready(w, x, y)) { i = checks.erase(i); continue; }
        std::string s; bool later = false; for (auto &q : peers) { Peer &p = q.second; if ((c.only >= 0 && p.id != c.only) || !shares(p) || !covers(p.cover, x, y)) continue; if (p.tok <= 0 || p.vqb > 65536) { later = true; continue; } if (s.empty()) enc_solid(w, i->first, s); if (s.size() < VOX_MAX * 2 - 64) { queue_raw(p, SIMK, s); p.tok -= (double)s.size(); } }
        if (later) { c.due = t + 0.5; ++i; } else i = checks.erase(i);
    }
}
#endif
#endif
