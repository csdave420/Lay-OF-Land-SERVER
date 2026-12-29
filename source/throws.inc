// ---------------------------------------------------------------- what flies through the air: bombs, molotovs, gas bombs, webs, boomerangs
// Whoever throws one (or whose game runs the monster that throws it) says so here. The server (or host) gives it a number, tells everybody who is near
// where it is, and sees to it that it goes off once, for everyone, at one place. The flight itself is worked out by the thrower's game: only a game has the
// physics, the furniture and the animals it can hit. When that player drops out in the middle of it, the nearest other player's game takes it over.
// What it does to the ground (the hole, burning oil, gas, webs) is part of the shared world: see world.inc and sim.inc.
//   to the server:  tR|1 (I know about these)   tN|token|item|class|place|velocity   tM|id|place|velocity   tG|id|how|place|hit
//   to a player:    tW|1 (so do I)   tI|token|id (0: no)   tE|id|by|item|class|place|velocity   tM|...   tG|id|how|place|hit   tO|id|place|velocity (it is yours now)
//   how: b it burst or blew up, x it is just gone.   hit: the player it flew against, or -1
// Mods from before 0.11.0 never say tR and are told nothing. Servers from before that do not answer it.
struct Thrown { int by = -1, own = -1, item = 0; std::string cls; double x[3] = {0}, v[3] = {0}, born = 0, seen = 0; std::set<int> has; };
static std::map<uint32_t, Thrown> thrown; static uint32_t thrownId = 0; static std::set<int> thrownOk; static std::map<int, std::deque<double>> thrownWhen; static int thrownLines = 0; static const double EARSHOT = 30000;
static std::string th_name(int id) {
#ifndef LOTL_SERVER
    if (!id) return "The host";
#endif
    for (auto &p : peers) if (p.second.id == id) return p.second.name; return "somebody";
}
static void th_log(const std::string &l) {
#ifdef LOTL_SERVER
    if (thrownLines < 500 && ++thrownLines) game("log\t" + l + (thrownLines == 500 ? ". (No more lines about thrown things)" : ""));
#else
    (void)l;
#endif
}
static std::string th_kind(const Thrown &q) { return q.cls.compare(0, 3, "BP_") ? q.cls : q.cls.substr(3); }
static std::string th_place(const Thrown &q) { char b[160]; snprintf(b, sizeof b, "%.1f|%.1f|%.1f|%.0f|%.0f|%.0f", q.x[0], q.x[1], q.x[2], q.v[0], q.v[1], q.v[2]); return b; }
static void th_all(const Thrown &q, const std::string &l) { for (int id : q.has) if (id != q.own) it_say(id, l); }
static bool th_read(const std::vector<std::string> &f, size_t o, double *x, double *v) { if (f.size() < o + 6) return false; for (int i = 0; i < 3; i++) if (!real(f[o + i], 1e7, x[i]) || !real(f[o + 3 + i], 30000, v[i])) return false; return !nowhere(x); }
static bool th_away(int id, const double *x, double d) { auto i = whereIs.find(id); return i != whereIs.end() && far2(i->second.data(), x) > d * d; }      // not known yet: no
static void th_end(uint32_t id, const char *how, int hit) { auto i = thrown.find(id); if (i == thrown.end()) return; Thrown &q = i->second; char b[120]; snprintf(b, sizeof b, "|%.1f|%.1f|%.1f|%d", q.x[0], q.x[1], q.x[2], hit); th_all(q, "tG|" + std::to_string(id) + "|" + how + b); thrown.erase(i); }
static void th_clear() { thrown.clear(); thrownId = 0; thrownOk.clear(); thrownWhen.clear(); thrownLines = 0; }
static void th_left(int id) {                  // the thrower is gone: somebody near goes on with it
    thrownOk.erase(id); thrownWhen.erase(id); if (thrownOk.empty()) thrownLines = 0; std::vector<uint32_t> lost; for (auto &t : thrown) { t.second.has.erase(id); if (t.second.own == id) lost.push_back(t.first); }
    for (uint32_t i : lost) {
        Thrown &q = thrown[i]; int best = -1; double bd = EARSHOT * EARSHOT; for (int p : q.has) { auto w = whereIs.find(p); double d = w == whereIs.end() ? 1e18 : far2(w->second.data(), q.x); if (d < bd) { bd = d; best = p; } }
        q.own = best; if (best < 0) { th_end(i, "x", -1); continue; } q.has.erase(best); q.seen = now(); it_say(best, "tO|" + std::to_string(i) + "|" + th_place(q)); th_log(th_kind(q) + " #" + std::to_string(i) + ": its thrower is gone, " + th_name(best) + "'s game goes on with it");
    }
}
static bool cg_throws(int id, const std::string &cls);
static void th_from(int id, const std::string &l) {
    auto f = cut(l, '|', 16); const std::string &c = f[0]; long long n, item; double t = now(); if (f.size() < 2) return; if (c == "tR") { thrownOk.insert(id); it_say(id, "tW|1"); return; } if (!thrownOk.count(id)) return;
    if (c == "tN") {
        Thrown q; if (f.size() != 10 || !whole(f[1], 1, 1LL << 40, n)) return; auto &w = thrownWhen[id]; while (!w.empty() && t - w.front() > 5) w.pop_front(); int mine = 0; for (auto &o : thrown) mine += o.second.own == id;
        bool fine = whole(f[2], 0, 1000000, item) && !f[3].empty() && word(f[3], 60) && f[3].find_first_of(",;:.%-+") == std::string::npos && th_read(f, 4, q.x, q.v) && !th_away(id, q.x, EARSHOT) && w.size() < 60 && mine < 60 && thrown.size() < 2000; if (!fine) { it_say(id, "tI|" + f[1] + "|0"); return; }
        w.push_back(t); q.by = q.own = id; q.item = (int)item; q.cls = f[3]; q.born = q.seen = t; for (int p : thrownOk) if (p != id && !th_away(p, q.x, EARSHOT)) q.has.insert(p);
        bool over = cg_throws(id, q.cls) && q.has.count(calcId); uint32_t i = ++thrownId; thrown[i] = q; it_say(id, "tI|" + f[1] + "|" + std::to_string(i)); th_all(q, "tE|" + std::to_string(i) + "|" + std::to_string(id) + "|" + f[2] + "|" + q.cls + "|" + th_place(q));
        th_log(th_kind(q) + " #" + std::to_string(i) + " thrown in " + th_name(id) + "'s game, shown to " + std::to_string(q.has.size()) + (q.has.size() == 1 ? " other player" : " other players")); if (over) { Thrown &o = thrown[i]; o.own = calcId; o.has.erase(calcId); o.has.insert(id); it_say(id, "tH|" + std::to_string(i)); it_say(calcId, "tO|" + std::to_string(i) + "|" + th_place(o)); } return;
    }
    if (!whole(f[1], 1, UINT32_MAX, n)) return; auto i = thrown.find((uint32_t)n); if (i == thrown.end() || i->second.own != id) return; Thrown &q = i->second; double x[3], v[3];
    if (c == "tM") { if (f.size() != 8 || !th_read(f, 2, x, v) || far2(x, q.x) > 1e8) return; memcpy(q.x, x, sizeof x); memcpy(q.v, v, sizeof v); q.seen = t; th_all(q, "tM|" + f[1] + "|" + th_place(q)); }
    else if (c == "tG") {
        if (f.size() != 7 || (f[2] != "b" && f[2] != "x") || !whole(f[6], -1, 255, item)) return; for (int k = 0; k < 3; k++) if (!real(f[3 + k], 1e7, x[k])) return; if (!nowhere(x) && far2(x, q.x) < 1e8) memcpy(q.x, x, sizeof x);
        int hit = (int)item; if (hit >= 0 && (!q.has.count(hit) || th_away(hit, q.x, 1500))) hit = -1;      // that player is not there
        std::string s = th_kind(q) + " #" + f[1] + (f[2] == "b" ? " went off" : " is gone"); if (hit >= 0) s += " on " + th_name(hit); if (f[2] == "b") { int near_ = 0; for (int p : q.has) { auto w = whereIs.find(p); near_ += w != whereIs.end() && far2(w->second.data(), q.x) < 750.0 * 750; } s += ", " + std::to_string(near_) + " of the others within 7.5 meters"; }
        th_log(s); th_end((uint32_t)n, f[2].c_str(), hit);
    }
}
static void th_step() {                        // nothing hangs in the air for ever
    static double at_ = 0; double t = now(); if (t - at_ < 0.5) return; at_ = t; std::vector<uint32_t> old; for (auto &q : thrown) if (t - q.second.seen > 6 || t - q.second.born > 90) old.push_back(q.first); for (uint32_t i : old) { Thrown &q = thrown[i]; if (q.own >= 0) q.has.insert(q.own); q.own = -1; th_end(i, "x", -1); }
}
