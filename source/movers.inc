// ---------------------------------------------------------------- what moves by itself: animals, monsters, and loose pieces of the world such as felled trees
// Physics and the minds of animals take the whole game engine, and only a player's game has that. So the server (or host) picks one player's game to run
// each of them, and keeps the truth itself: what there is, where it is, how much health it has left and who runs it. Everybody else shows exactly that.
//   to the server:  mR|area  mU|area  mK|area (read out)  mB/mN|token|area|kind|key|health|max|place|state   mL|id (unloaded here)   mT|id (I am touching it)
//                   mM|id|area|place|velocity|health|rest|state   mH|id|loss   mG|id|how
//   to a player:    mF|area|1 (read it out) or 0 (that was all)   mW|area|do you decide about new ones|how many others are there   mI|token|id|own|place|velocity|health|rest   mE|id|area|kind|key|health|max|place|velocity|rest|state|own
//                   mM|id|place|velocity|health|rest|state   mH|id|health   mD|id|loss|by   mG|id|how   mO|id|own
//   kind: A animal or monster (key: its name in the game), V loose piece (key: where in the world it was cut out)
struct Mover { char kind = 'A'; int r = 0; std::string key, st; double x[3] = {0}, a[3] = {0}, v[3] = {0}; int hp = 0, max = 0, own = -1; bool rest = false; std::set<int> has; double born = 0, hit = -99, since = -99; bool looked = false; };
struct Herd { int st = 0, from = -1, run = -1; double t = 0; std::set<int> subs, wait; std::set<uint32_t> ids; std::map<int, int> told; };       // st as in Area. run: whose game makes new animals here
static std::map<uint32_t, Mover> movers; static std::map<int, Herd> herds; static uint32_t moverId = 0; static bool moversDirty = false; static std::deque<std::pair<std::string, double>> buried; static std::map<int, std::vector<double>> whereIs;
static void mv_pos(int id, const std::string &b) {      // S|x|y|z|... : where a player is
    if (b.size() < 3 || b[0] != 'S' || b[1] != '|') return; auto f = cut(b, '|', 6); double x[3]; if (f.size() < 4) return; for (int i = 0; i < 3; i++) if (!real(f[1 + i], 1e7, x[i])) return; whereIs[id] = {x[0], x[1], x[2]};
}
static double mv_dist(int id, const Mover &m) { auto i = whereIs.find(id); return i == whereIs.end() ? 1e9 : sqrt(far2(i->second.data(), m.x)); }
static std::string mv_place(const Mover &m) { char b[200]; snprintf(b, sizeof b, "%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%.0f|%.0f|%.0f", m.x[0], m.x[1], m.x[2], m.a[0], m.a[1], m.a[2], m.v[0], m.v[1], m.v[2]); return b; }
static std::string mv_line(uint32_t id, const Mover &m, int to) { return "mE|" + std::to_string(id) + "|" + std::to_string(m.r) + "|" + m.kind + "|" + m.key + "|" + std::to_string(m.hp) + "|" + std::to_string(m.max) + "|" + mv_place(m) + "|" + (m.rest ? "1|" : "0|") + m.st + "|" + (m.own == to ? "1" : "0"); }
static void mv_all(const Mover &m, const std::string &l, int but) { if (m.kind == 'V') { for (int id : m.has) if (id != but) it_say(id, l); } else for (int id : herds[m.r].subs) if (id != but) it_say(id, l); }
static void mv_own(uint32_t id, Mover &m, int p) { if (m.own == p) return; int old = m.own; m.own = p; m.since = now(); std::string n = "mO|" + std::to_string(id); if (old >= 0) it_say(old, n + "|0"); if (p >= 0) it_say(p, n + "|1"); }
static void mv_list(int id, int r) { Herd &h = herds[r]; for (uint32_t i : h.ids) it_say(id, mv_line(i, movers[i], id)); it_say(id, "mF|" + std::to_string(r) + "|0"); h.subs.insert(id); h.told.erase(id); }
static void mv_ask(int r) { Herd &h = herds[r]; if (h.st == 2) return; h.st = 0; h.from = -1; if (h.wait.empty()) return; h.from = *h.wait.begin(); h.wait.erase(h.wait.begin()); h.st = 1; h.t = now(); it_say(h.from, "mF|" + std::to_string(r) + "|1"); }
static void mv_drop(uint32_t id) { auto i = movers.find(id); if (i == movers.end()) return; if (i->second.kind == 'V') { buried.push_back({i->second.key, now()}); if (buried.size() > 3000) buried.pop_front(); } else herds[i->second.r].ids.erase(id); movers.erase(i); moversDirty = true; }
static void mv_unsub(int id, int r) {
    auto i = herds.find(r); if (i == herds.end()) return; Herd &h = i->second; h.subs.erase(id); h.wait.erase(id); h.told.erase(id); if (h.run == id) h.run = -1;
    for (uint32_t m : h.ids) if (movers[m].own == id) movers[m].own = -1; if (h.st == 1 && h.from == id) { for (uint32_t m : h.ids) movers.erase(m); h.ids.clear(); mv_ask(r); }
}
static void mv_left(int id) { std::vector<int> v; for (auto &h : herds) v.push_back(h.first); for (int r : v) mv_unsub(id, r); for (auto &m : movers) { m.second.has.erase(id); if (m.second.own == id) m.second.own = -1; } whereIs.erase(id); }
static void mv_clear() { movers.clear(); herds.clear(); moverId = 0; moversDirty = false; buried.clear(); whereIs.clear(); }
static bool mv_read(const std::vector<std::string> &f, size_t o, double *x, double *a) { if (f.size() < o + 6) return false; for (int i = 0; i < 3; i++) if (!real(f[o + i], 1e7, x[i]) || !real(f[o + 3 + i], 1e4, a[i])) return false; return !nowhere(x); }
static void mv_from(int id, const std::string &l) {
    auto f = cut(l, '|'); const std::string &c = f[0]; long long n, r, hp, mx; double t = now(); if (f.size() < 2) return;
    if (c == "mR" || c == "mU" || c == "mK") {
        if (!whole(f[1], 0, 399, r)) return; if (c == "mU") { mv_unsub(id, (int)r); return; } Herd &h = herds[(int)r];
        if (c == "mK") { if (h.st != 1 || h.from != id) return; h.st = 2; h.subs.insert(id); h.run = id; moversDirty = true; std::set<int> w; w.swap(h.wait); for (int q : w) mv_list(q, (int)r); return; }
        if (h.st == 2) mv_list(id, (int)r); else if (h.st == 1 && h.from == id) it_say(id, "mF|" + f[1] + "|1"); else { h.wait.insert(id); if (h.st == 0) mv_ask((int)r); } return;
    }
    if (c == "mN" || c == "mB") {
        Mover m; if (f.size() != 14 || !whole(f[1], 1, 1LL << 40, n) || !whole(f[2], 0, 399, r) || (f[3] != "A" && f[3] != "V") || f[4].empty() || !word(f[4], 80) || !whole(f[5], -100000000, 100000000, hp) || !whole(f[6], 0, 100000000, mx) || !mv_read(f, 7, m.x, m.a) || !word(f[13], 200)) return;
        m.kind = f[3][0]; m.r = (int)r; m.key = f[4]; m.st = f[13]; m.hp = (int)hp; m.max = (int)mx; m.born = t; m.own = id; m.has.insert(id); auto say_ = [&](uint32_t i, const Mover &q) { it_say(id, "mI|" + f[1] + "|" + std::to_string(i) + "|" + (q.own == id ? "1|" : "0|") + mv_place(q) + "|" + std::to_string(q.hp) + (q.rest ? "|1" : "|0")); };
        if (m.kind == 'A') { Herd &h = herds[(int)r]; if (!(c == "mB" ? h.st == 1 && h.from == id : h.st == 2 && h.run == id) || h.ids.size() >= 1000 || movers.size() >= 60000) { it_say(id, "mI|" + f[1] + "|-1"); return; } }
        else {                                 // the same piece breaks loose in everybody's game at about the same time. One that was saved comes back much later
            Mover *twin = nullptr; uint32_t ti = 0; for (auto &q : movers) if (q.second.kind == 'V' && q.second.key == m.key && !q.second.has.count(id) && (c == "mB" || t - q.second.born < 10) && (!twin || q.second.born > twin->born)) { twin = &q.second; ti = q.first; }
            if (twin) { twin->has.insert(id); if (twin->own < 0) { twin->own = id; twin->since = t; } else if (id == calcId && twin->own != id && !twin->rest) mv_own(ti, *twin, id); say_(ti, *twin); return; }
            for (auto &b : buried) if (b.first == m.key && (c == "mB" || t - b.second < 8)) { it_say(id, "mI|" + f[1] + "|-1"); return; } if (movers.size() >= 60000) { it_say(id, "mI|" + f[1] + "|0"); return; }
        }
        uint32_t i = ++moverId; movers[i] = m; if (m.kind == 'A') { herds[(int)r].ids.insert(i); mv_all(m, mv_line(i, m, -1), id); } say_(i, movers[i]); moversDirty = true; return;
    }
    if (!whole(f[1], 1, UINT32_MAX, n)) return; uint32_t i = (uint32_t)n; auto q = movers.find(i); if (q == movers.end()) { if (c != "mL" && c != "mH") it_say(id, "mG|" + f[1] + "|x"); return; } Mover &m = q->second;
    if (c == "mL") { m.has.erase(id); if (m.own == id) m.own = -1; }
    else if (c == "mT") { m.has.insert(id); if (m.own != id && (m.own < 0 || (m.kind == 'A' ? m.st.find('R') == std::string::npos : t - m.since > 1.5))) { mv_own(i, m, id); m.hit = t; } }
    else if (c == "mH") {
        if (f.size() != 3 || !whole(f[2], 1, 1000000, hp)) return; m.hp -= (int)hp; m.hit = t; moversDirty = true; mv_all(m, "mH|" + f[1] + "|" + std::to_string(m.hp), -1); if (m.kind == 'A' && m.own >= 0 && m.own != id) it_say(m.own, "mD|" + f[1] + "|" + f[2] + "|" + std::to_string(id));
    } else if (c == "mG") {
        if (f.size() != 3 || f[2].size() != 1 || !isalpha((unsigned char)f[2][0]) || (m.kind == 'A' ? m.own != id && m.own >= 0 : !m.has.count(id))) return; mv_all(m, l, id); mv_drop(i);
    } else if (c == "mM") {
        double x[3], a[3], v[3]; if (m.own != id || f.size() != 15 || !whole(f[2], 0, 399, r) || !mv_read(f, 3, x, a) || !real(f[9], 1e6, v[0]) || !real(f[10], 1e6, v[1]) || !real(f[11], 1e6, v[2]) || !whole(f[12], -100000000, 100000000, hp) || !word(f[14], 200)) return;
        memcpy(m.x, x, sizeof x); memcpy(m.a, a, sizeof a); memcpy(m.v, v, sizeof v); m.hp = (int)hp; m.rest = f[13] == "1"; m.st = f[14]; moversDirty = true; int was = m.r; std::string s = "mM|" + f[1] + "|" + mv_place(m) + "|" + std::to_string(m.hp) + (m.rest ? "|1|" : "|0|") + m.st;
        if (m.kind == 'A' && was != r) { Herd &A = herds[was], &B = herds[(int)r]; mv_all(m, s, id); A.ids.erase(i); B.ids.insert(i); m.r = (int)r; for (int p : B.subs) if (p != id && !A.subs.count(p)) it_say(p, mv_line(i, m, p)); } else { m.r = (int)r; mv_all(m, s, id); }
    }
}
static bool cg_wants(const Mover &m, int nearest, double dist, double t); static bool looked_after(int id);
static void mv_step() {                        // who runs what
    static double at_ = 0; double t = now(); if (t - at_ < 0.5) return; at_ = t; std::vector<int> late; for (auto &h : herds) if (h.second.st == 1 && t - h.second.t > 30) late.push_back(h.first);
    for (int r : late) { Herd &h = herds[r]; for (uint32_t i : h.ids) movers.erase(i); h.ids.clear(); int slow = h.from; mv_ask(r); if (herds[r].st == 0) { herds[r].wait.insert(slow); mv_ask(r); } }
    for (auto &q : herds) { Herd &h = q.second; if (h.st != 2 || h.subs.empty()) continue; int cares = -1, first = -1; for (int id : h.subs) { if (looked_after(id)) cares = calcId; if (id != calcId && first < 0) first = id; } if (cares >= 0 && h.subs.count(cares)) h.run = cares; else if (!h.subs.count(h.run) || (h.run == calcId && first >= 0)) h.run = first >= 0 ? first : *h.subs.begin(); int o = (int)h.subs.size() - 1; for (int id : h.subs) { int k = o * 2 + (id == h.run); auto w = h.told.find(id); if (w != h.told.end() && w->second == k) continue; h.told[id] = k; it_say(id, "mW|" + std::to_string(q.first) + (id == h.run ? "|1|" : "|0|") + std::to_string(o)); } }
    std::vector<uint32_t> taken; for (auto &q : movers) {
        Mover &m = q.second; Herd *h = nullptr; if (m.kind == 'V' && !m.looked && t - m.born > 5) {      // small pieces go into the bag of whoever stands close, often before the mod there has seen them: then nobody else should keep one
            m.looked = true; size_t c = m.key.find(':'); int n = c == std::string::npos ? 1000 : atoi(m.key.c_str() + c + 1); if (n < 75 && m.has.size() == 1 && t - m.born < 60) for (auto &w : whereIs) if (!m.has.count(w.first) && sqrt(far2(w.second.data(), m.x)) < 2500) { taken.push_back(q.first); break; } }
 if (m.kind == 'A') { auto i = herds.find(m.r); if (i == herds.end() || i->second.st != 2) continue; h = &i->second; } const std::set<int> &who = h ? h->subs : m.has; if (who.empty()) { m.own = -1; continue; }
        int best = -1; double bd = 1e18; for (int id : who) { if (id == calcId) continue; double d = mv_dist(id, m); if (d < bd) { bd = d; best = id; } }
        if (calcId >= 0 && who.count(calcId) && cg_wants(m, best, bd, t)) { mv_own(q.first, m, calcId); continue; } if (best < 0) best = calcId; if (m.own < 0) { mv_own(q.first, m, best); continue; }
        if (!who.count(m.own) && !(h && t - m.since < 30)) { mv_own(q.first, m, best); continue; }       // it may walk just beyond what its own player has loaded
        if (h && best != m.own && m.st.find_first_of("RT") == std::string::npos && t - m.hit > 3 && t - m.since > 4) { double d = m.own == calcId ? 1e9 : mv_dist(m.own, m); if (d > 1200 && bd < d * 0.6) mv_own(q.first, m, best); }      // animals and monsters go for the player whose game runs them, so that is the closest one
    }
    for (uint32_t i : taken) { mv_all(movers[i], "mG|" + std::to_string(i) + "|t", -1); mv_drop(i); }
}
static std::string mv_store() {
    std::string s = "LOTLMOVERS1|" + std::to_string(moverId) + "\n"; for (auto &h : herds) if (h.second.st == 2) s += "K|" + std::to_string(h.first) + "\n"; for (auto &b : buried) s += "G|" + b.first + "\n";
    for (auto &q : movers) { const Mover &m = q.second; if (m.kind == 'A' && herds[m.r].st != 2) continue; s += mv_line(q.first, m, -2) + "\n"; } return s;
}
static bool mv_restore(const std::string &d) {
    mv_clear(); auto ls = cut(d, '\n', SIZE_MAX); long long v, r, id, hp, mx; auto h = cut(ls[0], '|'); if (h.size() != 2 || h[0] != "LOTLMOVERS1" || !whole(h[1], 0, UINT32_MAX, v)) return false; moverId = (uint32_t)v;
    for (auto &l : ls) { auto f = cut(l, '|'); if (f[0] == "K" && f.size() == 2 && whole(f[1], 0, 399, r)) herds[(int)r].st = 2; else if (f[0] == "G" && f.size() == 2 && word(f[1], 80)) buried.push_back({f[1], -1e9});
        else if (f[0] == "mE" && f.size() == 19) { Mover m; if (!whole(f[1], 1, UINT32_MAX, id) || !whole(f[2], 0, 399, r) || (f[3] != "A" && f[3] != "V") || !word(f[4], 80) || !whole(f[5], -100000000, 100000000, hp) || !whole(f[6], 0, 100000000, mx) || !mv_read(f, 7, m.x, m.a) || !word(f[17], 200)) continue; m.kind = f[3][0]; m.r = (int)r; m.key = f[4]; m.hp = (int)hp; m.max = (int)mx; m.rest = f[16] == "1"; m.st = f[17]; m.born = -1e9; if (m.kind == 'A') { if (herds[m.r].st != 2) continue; herds[m.r].ids.insert((uint32_t)id); } movers[(uint32_t)id] = m; if ((uint32_t)id > moverId) moverId = (uint32_t)id; } }
    return true;
}
