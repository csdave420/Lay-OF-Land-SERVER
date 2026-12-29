// ---------------------------------------------------------------- dropped and placed things
// The server (or the player who hosts) keeps one list per area of everything that lies around or was placed there. The first
// player who has an area loaded reads it out; everyone after that gets the list, and from then on only changes travel.
// Every line is checked here, so a player can only send others something their mod can read safely.
//   to the server:  R|area  U|area  F|area  B/X/N|token|area|thing  G|id|taken  M|id|area|place  S|id|state  C|id|slot|content
//   to a player:    A|area  L|area  E/N|id|area|thing|live|home  C|...  T|area|kind|item|x|y|z  F|area|strict  I|token|id  G|id  M|...  S|...  D|id
//   thing = kind (P lying around, B placed)|item|x|y|z|pitch|yaw|roll|state
// Furniture, barrels, crates and the like (kind R) are small worlds of blocks: they can be pushed, thrown and cut to pieces. They have a list of their own for
// each area, under the area's number + 400. Whoever does not know them never asks for one, so mods and servers from before 0.9.0 still work together.
//   both ways:      V|id|place  it is being moved right now          to a player: W|area  somebody is reading it out, wait
struct Thing { int r = 0; char kind = 'P'; int item = 0; std::string pos, st, inv; std::map<int, std::string> slot; double x[3] = {0}, home[3] = {0}; bool live = false; double t = 0; };
struct Gone { char kind; int item; double x[3]; };
struct Area { int st = 0, from = -1; double t = 0; std::set<int> subs, wait; std::map<int, double> listed; std::vector<Gone> gone; std::set<uint32_t> ids; };      // st: 0 unknown, 1 somebody is reading it out, 2 known
static std::map<uint32_t, Thing> things; static std::map<int, Area> areas; static uint32_t thingId = 0; static bool thingsDirty = false; static const int NOBODY = -1, LAYER = 400, AREAS = 799;
static int calcId = -1;                      // the server's own running game, see calc.inc
static std::map<int, std::string> itOut;       // lines waiting for each player. 0 is the host's own game
static std::vector<std::string> cut(const std::string &s, char c, size_t max = 64) { std::vector<std::string> v; size_t p = 0; while (v.size() + 1 < max) { size_t e = s.find(c, p); if (e == std::string::npos) break; v.push_back(s.substr(p, e - p)); p = e + 1; } v.push_back(s.substr(p)); return v; }
static bool whole(const std::string &s, long long lo, long long hi, long long &v) { if (s.empty() || s.size() > 18) return false; for (size_t i = 0; i < s.size(); i++) if (!(s[i] >= '0' && s[i] <= '9') && !(i == 0 && s[i] == '-' && s.size() > 1)) return false; v = strtoll(s.c_str(), nullptr, 10); return v >= lo && v <= hi; }
static bool real(const std::string &s, double lim, double &v) { if (s.empty() || s.size() > 24) return false; for (char c : s) if (!((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E')) return false; char *e; v = strtod(s.c_str(), &e); return !*e && v == v && v >= -lim && v <= lim; }
static bool word(const std::string &s, size_t max) { if (s.size() > max) return false; for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || strchr(",;:.%-_+", c))) return false; return s.find('\0') == std::string::npos; }
static bool fits(char kind, long long r) { return kind == 'R' ? r >= LAYER : r < LAYER; }
static double far2(const double *a, const double *b) { double d = 0; for (int i = 0; i < 3; i++) d += (a[i] - b[i]) * (a[i] - b[i]); return d; }
static std::string it_num(double v) { char b[40]; snprintf(b, sizeof b, "%.1f", v); return b; }
static void it_say(int id, const std::string &l) { std::string &s = itOut[id]; s += l; s += '\n'; }
static void it_all(int r, const std::string &l, int but) { auto a = areas.find(r); if (a != areas.end()) for (int id : a->second.subs) if (id != but) it_say(id, l); }
static std::string it_line(uint32_t id, const Thing &t) { return std::to_string(id) + "|" + std::to_string(t.r) + "|" + t.kind + "|" + std::to_string(t.item) + "|" + t.pos + "|" + t.st + "|" + (t.live ? "1" : "0") + "|" + it_num(t.home[0]) + "|" + it_num(t.home[1]) + "|" + it_num(t.home[2]); }
static std::string it_inv(const Thing &t) { std::string s; for (auto &q : t.slot) if (!q.second.empty()) s += (s.empty() ? "" : ";") + std::to_string(q.first) + "," + q.second; return s; }
static void it_list(int id, int r) {           // everything in one area
    Area &a = areas[r]; std::string n = std::to_string(r); it_say(id, "L|" + n);
    for (uint32_t i : a.ids) { Thing &t = things[i]; it_say(id, "E|" + it_line(i, t)); if (!t.slot.empty()) it_say(id, "C|" + std::to_string(i) + "|*|" + it_inv(t)); }
    for (auto &g : a.gone) it_say(id, "T|" + n + "|" + g.kind + "|" + std::to_string(g.item) + "|" + it_num(g.x[0]) + "|" + it_num(g.x[1]) + "|" + it_num(g.x[2]));
#ifdef LOTL_SERVER
    int strict = 0;                            // things only this player has are added
#else
    int strict = id == 0 ? 2 : a.from == 0 ? 1 : 0;      // the host's own world counts: 1 = remove what only you have, 2 = what only a guest had is wrong
#endif
    it_say(id, "F|" + n + "|" + std::to_string(strict)); a.subs.insert(id); a.listed[id] = now();
}
static void it_ask(int r) {                    // the next player who has it loaded reads it out
    Area &a = areas[r]; if (a.st == 2) return; a.st = 0; a.from = NOBODY; if (a.wait.empty()) return;
    a.from = *a.wait.begin(); a.wait.erase(a.wait.begin()); a.st = 1; a.t = now(); it_say(a.from, "A|" + std::to_string(r));
}
static void it_known(int r) { Area &a = areas[r]; a.st = 2; a.subs.insert(a.from); a.listed[a.from] = now(); thingsDirty = true; std::set<int> w; w.swap(a.wait); for (int id : w) it_list(id, r); }
static void it_unsub(int id, int r) { auto i = areas.find(r); if (i == areas.end()) return; Area &a = i->second; a.subs.erase(id); a.wait.erase(id); a.listed.erase(id); if (a.st == 1 && a.from == id) { for (uint32_t t : a.ids) things.erase(t); a.ids.clear(); it_ask(r); } }
static void it_left(int id) { itOut.erase(id); std::vector<int> v; for (auto &a : areas) v.push_back(a.first); for (int r : v) it_unsub(id, r); }
static void it_clear() { things.clear(); areas.clear(); itOut.clear(); thingId = 0; thingsDirty = false; }
static bool it_pos(const std::vector<std::string> &f, size_t o, double *x, std::string &pos) { if (f.size() < o + 6) return false; double v; pos.clear(); for (size_t i = 0; i < 6; i++) { if (!real(f[o + i], i < 3 ? 1e7 : 1e4, v)) return false; if (i < 3) x[i] = v; pos += (i ? "|" : "") + f[o + i]; } return true; }
// Mods before 0.6.2 took the answer of a destroyed thing for its place: exactly 0,0,0. Nothing real is there.
static bool nowhere(const double *x) { return x[0] == 0 && x[1] == 0 && x[2] == 0; }
static int area_at(const double *x) { int a = (int)std::floor(x[0] / 10240) + 10, b = (int)std::floor(x[1] / 10240) + 10; return a >= 0 && a < 20 && b >= 0 && b < 20 ? a + b * 20 : -1; }
static void it_bury(Area &a, const Thing &t) {   // remembered, so that an old copy of the world does not bring it back
    for (const double *p : {t.x, t.home}) { bool have = false; for (auto &g : a.gone) if (g.kind == t.kind && g.item == t.item && far2(g.x, p) < 25) have = true; if (have) continue; if (a.gone.size() >= 600) a.gone.erase(a.gone.begin()); a.gone.push_back({t.kind, t.item, {p[0], p[1], p[2]}}); }
}
static void cg_from(int id, const std::string &l); static void mv_from(int id, const std::string &l); static void th_from(int id, const std::string &l); static void mv_left(int id); static void mv_clear(); static void mv_step();
static void it_from(int id, const std::string &l) {
    if (l[0] == 'm') { mv_from(id, l); return; } if (l[0] == 't') { th_from(id, l); return; } if (l[0] == 'z') { cg_from(id, l); return; }
    auto f = cut(l, '|'); const std::string &c = f[0]; long long r, n, v; double t = now(); if (f.size() < 2) return;
    if (c == "R" || c == "U" || c == "F") {
        if (!whole(f[1], 0, AREAS, r)) return; if (c == "U") { it_unsub(id, (int)r); return; } Area &a = areas[(int)r];
        if (c == "F") { if (a.st == 1 && a.from == id) it_known((int)r); else if (a.st == 2) it_list(id, (int)r); return; }
        if (a.st == 2) it_list(id, (int)r); else if (!(a.st == 1 && a.from == id)) { a.wait.insert(id); if (a.st == 0) it_ask((int)r); if (r >= LAYER && a.from != id) it_say(id, "W|" + f[1]); } else it_say(id, "A|" + f[1]);
    } else if (c == "B" || c == "X" || c == "N") {            // B: reading out an area. X: only this player had it. N: just dropped or placed
        Thing q; if (f.size() != 12 || !whole(f[1], 1, 1LL << 40, n) || !whole(f[2], 0, AREAS, r) || f[3].size() != 1 || !strchr("PBR", f[3][0]) || !fits(f[3][0], r) || !whole(f[4], 1, 1000000, v) || !it_pos(f, 5, q.x, q.pos) || !word(f[11], f[3][0] == 'R' ? 20000 : 3000)) return;
        if (nowhere(q.x)) { it_say(id, "I|" + f[1] + "|0"); return; }
        Area &a = areas[(int)r]; q.r = (int)r; q.kind = f[3][0]; q.item = (int)v; q.st = f[11]; q.live = c == "N"; q.t = t; memcpy(q.home, q.x, sizeof q.x);
        if (things.size() >= 100000 || a.ids.size() >= 8000 || (a.st != 2 && !(a.st == 1 && a.from == id))) { it_say(id, "I|" + f[1] + "|0"); return; }
        if (c == "X" || a.st == 2 && c == "B") { double since = a.listed.count(id) ? a.listed[id] : t; for (uint32_t i : a.ids) { Thing &o = things[i]; if (o.t >= since && !o.live && o.kind == q.kind && o.item == q.item && far2(o.home, q.x) < 25) { it_say(id, "I|" + f[1] + "|" + std::to_string(i)); return; } } }      // two players brought the same old thing at the same time
        uint32_t i = ++thingId; things[i] = q; a.ids.insert(i); it_say(id, "I|" + f[1] + "|" + std::to_string(i)); if (a.st == 2) it_all((int)r, "N|" + it_line(i, q), id); thingsDirty = true;
    } else {
        if (!whole(f[1], 1, UINT32_MAX, n)) return; auto i = things.find((uint32_t)n); Thing *q = i == things.end() ? nullptr : &i->second;
        if (c == "G" && id == calcId && q && q->live && f.size() > 2 && f[2] == "1") { it_say(id, "N|" + it_line((uint32_t)n, *q)); return; }      // what a player dropped is for players. The server's own game never takes it
        if (c == "G") { if (!q) { if (f.size() > 2 && f[2] == "1") it_say(id, "D|" + f[1]); return; } int ar = q->r; it_bury(areas[ar], *q); areas[ar].ids.erase((uint32_t)n); things.erase(i); it_all(ar, "G|" + f[1] + (ar >= LAYER && f.size() > 2 && f[2] == "2" ? "|2" : ""), id); thingsDirty = true; return; }      // 2: it blew up or was broken
        if (!q) return;
        if (c == "V") { double x[3]; std::string pos; if (q->kind != 'R' || f.size() != 8 || !it_pos(f, 2, x, pos) || nowhere(x)) return; if (area_at(x) == q->r - LAYER) { memcpy(q->x, x, sizeof x); q->pos = pos; } it_all(q->r, l, id); }
        else if (c == "M") {
            double x[3]; std::string pos; if (f.size() != 9 || !whole(f[2], 0, AREAS, r) || !fits(q->kind, r) || !it_pos(f, 3, x, pos)) return; if (nowhere(x)) { it_from(id, "G|" + f[1] + "|0"); return; } memcpy(q->x, x, sizeof x); q->pos = pos; int was = q->r; thingsDirty = true;
            if (was != r) { Area &a = areas[was], &b = areas[(int)r]; a.ids.erase((uint32_t)n); b.ids.insert((uint32_t)n); q->r = (int)r; for (int s : b.subs) if (s != id && !a.subs.count(s)) it_say(s, "N|" + it_line((uint32_t)n, *q)); } it_all(was, l, q->kind == 'R' ? NOBODY : id);      // props can be moved by two players at once. Everybody, the sender too, ends with the place that came last
        } else if (c == "S") { if (f.size() != 3 || !word(f[2], q->kind == 'R' ? 20000 : 3000)) return; q->st = f[2]; it_all(q->r, l, id); thingsDirty = true; }
        else if (c == "C") {                   // one slot, or * for the whole content
            if (f.size() != 4 || !word(f[3], 30000)) return; if (f[2] == "*") { std::map<int, std::string> m; if (!f[3].empty()) for (auto &s : cut(f[3], ';', 1000)) { size_t k = s.find(','); if (k == std::string::npos || !whole(s.substr(0, k), 0, 500, v)) return; m[(int)v] = s.substr(k + 1); } if (m.empty()) m[0] = ""; q->slot.swap(m); }
            else { if (!whole(f[2], 0, 500, v) || f[3].size() > 300 || f[3].find(';') != std::string::npos) return; q->slot[(int)v] = f[3]; } it_all(q->r, l, id); thingsDirty = true; }
    }
}
static void it_packet(int id, const std::string &d) { if (d.size() > MAX_MSG) return; for (auto &l : cut(d, '\n', 20000)) if (!l.empty()) it_from(id, l); }
static void it_step() {                        // nobody waits for a player who does not answer
    static double at_ = 0; double t = now(); if (t - at_ < 1) return; at_ = t; std::vector<int> late; for (auto &a : areas) if (a.second.st == 1 && t - a.second.t > 30) late.push_back(a.first);
    for (int r : late) { Area &a = areas[r]; for (uint32_t i : a.ids) things.erase(i); a.ids.clear(); int slow = a.from; it_ask(r); if (areas[r].st == 0) { areas[r].wait.insert(slow); it_ask(r); } }
}
static std::string it_store() {
    std::string s = "LOTLTHINGS1|" + std::to_string(thingId) + "\n"; for (auto &a : areas) if (a.second.st == 2) { s += "K|" + std::to_string(a.first) + "\n"; for (auto &g : a.second.gone) s += "T|" + std::to_string(a.first) + "|" + g.kind + "|" + std::to_string(g.item) + "|" + it_num(g.x[0]) + "|" + it_num(g.x[1]) + "|" + it_num(g.x[2]) + "\n"; for (uint32_t i : a.second.ids) { Thing &t = things[i]; s += "E|" + it_line(i, t) + "\n"; if (!t.slot.empty()) s += "C|" + std::to_string(i) + "|" + it_inv(t) + "\n"; } }
    return s;
}
// Lists saved by server 0.6 are full of things at 0,0,0. What somebody dropped goes back to where it was dropped, the rest was taken long ago.
static int it_repair() {
    std::vector<uint32_t> v; for (auto &t : things) if (nowhere(t.second.x)) v.push_back(t.first); int back = 0;
    for (uint32_t i : v) {
        Thing &t = things[i]; areas[t.r].ids.erase(i); int r = nowhere(t.home) ? -1 : area_at(t.home); auto a = areas.find(r); if (a == areas.end() || a->second.st != 2) { things.erase(i); continue; }
        if (t.kind != 'P') { memcpy(t.x, t.home, sizeof t.x); it_bury(a->second, t); things.erase(i); continue; }
        memcpy(t.x, t.home, sizeof t.x); t.pos = it_num(t.x[0]) + "|" + it_num(t.x[1]) + "|" + it_num(t.x[2]) + "|0.0|0.0|0.0"; t.r = r; t.live = true; a->second.ids.insert(i); back++;
    }
    if (!v.empty()) thingsDirty = true; return back;
}
static bool it_restore(const std::string &d) {
    it_clear(); auto ls = cut(d, '\n', SIZE_MAX); long long v, r; auto h = cut(ls[0], '|'); if (h.size() != 2 || h[0] != "LOTLTHINGS1" || !whole(h[1], 0, UINT32_MAX, v)) return false; thingId = (uint32_t)v;
    for (auto &l : ls) { auto f = cut(l, '|');
        if (f[0] == "K" && f.size() == 2 && whole(f[1], 0, AREAS, r)) areas[(int)r].st = 2;
        else if (f[0] == "T" && f.size() == 7 && whole(f[1], 0, AREAS, r) && f[2].size() == 1 && whole(f[3], 1, 1000000, v)) { Gone g{f[2][0], (int)v, {0}}; if (real(f[4], 1e7, g.x[0]) && real(f[5], 1e7, g.x[1]) && real(f[6], 1e7, g.x[2])) areas[(int)r].gone.push_back(g); }
        else if (f[0] == "E" && f.size() == 16) { Thing q; long long id; if (!whole(f[1], 1, UINT32_MAX, id) || !whole(f[2], 0, AREAS, r) || f[3].size() != 1 || !fits(f[3][0], r) || !whole(f[4], 1, 1000000, v) || !it_pos(f, 5, q.x, q.pos)) continue; q.r = (int)r; q.kind = f[3][0]; q.item = (int)v; q.st = f[11]; q.live = f[12] == "1"; for (int i = 0; i < 3; i++) real(f[13 + i], 1e7, q.home[i]); things[(uint32_t)id] = q; areas[(int)r].ids.insert((uint32_t)id); thingId = std::max(thingId, (uint32_t)id); }
        else if (f[0] == "C" && f.size() == 3 && whole(f[1], 1, UINT32_MAX, v) && things.count((uint32_t)v)) { auto &m = things[(uint32_t)v].slot; m[0] = ""; if (!f[2].empty()) for (auto &s : cut(f[2], ';', 1000)) { size_t k = s.find(','); if (k != std::string::npos && whole(s.substr(0, k), 0, 500, r)) m[(int)r] = s.substr(k + 1); } }
    }
    return true;
}
