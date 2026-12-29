// ---------------------------------------------------------------- the calculating game
// Animals, monsters, falling trees, bombs and furniture need the whole game engine. A dedicated server can have one of its own: the real game, running without
// a window on some PC with the game and Steam (RUN-SERVER-GAME.bat). It joins like a player, but proves with a key that it belongs to the server. Nobody sees it
// and it takes nobody's place. It puts up to four of its characters where players stand, so that areas load and monsters live around them, and whatever it has
// loaded it runs instead of a player's game. When it is not there, or an area is not loaded there, a player's game does it, as it was before 0.12.0.
//   to the server:  zR|1 (I know about this)      zC|id|id|... (these players have a character in the calculating game now, and their surroundings are loaded)
//                   zH|player|damage|mover or 0|cause   zA|mover|animation|what   (only the calculating game may say these)
//                   zE|player|effect|seconds (poison and the like)
//   to a player:    zW|1 or 0 (it looks after you: monsters and explosions in your own game do you no harm)   zD|damage|mover|cause|x|y|z   zA|mover|animation|what   zE|effect|seconds
//   to the calculating game:  zP|number of players (0: stand still)
static std::set<int> calcOk, calcHas; static std::map<int, std::pair<double, int>> calcHurt;
static bool looked_after(int id) { return calcId >= 0 && id != calcId && calcHas.count(id) && calcOk.count(id); }
static int others() { return (int)peers.size() - (calcId >= 0 ? 1 : 0); }
static void cg_told(int id) { it_say(id, looked_after(id) ? "zW|1" : "zW|0"); }
static void cg_left(int id) { calcOk.erase(id); calcHas.erase(id); calcHurt.erase(id); if (id == calcId) { calcId = -1; std::set<int> had; had.swap(calcHas); for (int p : had) if (calcOk.count(p)) it_say(p, "zW|0"); } }
static void cg_clear() { calcId = -1; calcOk.clear(); calcHas.clear(); calcHurt.clear(); }
static void cg_from(int id, const std::string &l) {
    auto f = cut(l, '|', 260); const std::string &c = f[0]; long long n, d, m; if (f.size() < 2) { if (c == "zC") f.push_back(""); else return; }
    if (c == "zR") { calcOk.insert(id); cg_told(id); return; } if (id != calcId || id < 0) return;
    if (c == "zC") {
        std::set<int> s; for (size_t i = 1; i < f.size(); i++) if (whole(f[i], 0, 255, n) && n != calcId) { bool here = false; for (auto &p : peers) here |= p.second.id == n && p.second.same; if (here) s.insert((int)n); }
        std::set<int> was = calcHas; calcHas = s; for (auto &p : peers) { int q = p.second.id; if (calcOk.count(q) && was.count(q) != s.count(q)) cg_told(q); }
    } else if (c == "zH") {
        if (f.size() != 5 || !whole(f[1], 0, 255, n) || !whole(f[2], 1, 100000, d) || !whole(f[3], 0, UINT32_MAX, m) || !word(f[4], 40) || !looked_after((int)n)) return;
        auto &h = calcHurt[(int)n]; double t = now(); if (t - h.first > 1) h = {t, 0}; if (++h.second > 40) return;      // nobody can be hit that often
        char p[100] = "0|0|0"; auto i = movers.find((uint32_t)m); if (i != movers.end()) snprintf(p, sizeof p, "%.0f|%.0f|%.0f", i->second.x[0], i->second.x[1], i->second.x[2]); else m = 0;
        it_say((int)n, "zD|" + f[2] + "|" + std::to_string(m) + "|" + f[4] + "|" + p);
    } else if (c == "zA") {
        if (f.size() != 4 || !whole(f[1], 1, UINT32_MAX, n) || !(f[2].compare(0, 6, "/Game/") == 0 && f[2].size() < 200) || !word(f[3], 40)) return; for (char q : f[2]) if (!isalnum((unsigned char)q) && !strchr("/_-.", q)) return;
        auto i = movers.find((uint32_t)n); if (i == movers.end() || i->second.kind != 'A' || i->second.own != id) return; for (int p : herds[i->second.r].subs) if (p != id && calcOk.count(p) && mv_dist(p, i->second) < 9000) it_say(p, l);
    } else if (c == "zE") {
        double sec; if (f.size() != 4 || !whole(f[1], 0, 255, n) || f[2].compare(0, 31, "/Game/Blueprints/StatusEffects/") != 0 || f[2].size() > 150 || !real(f[3], 600, sec) || !looked_after((int)n)) return; for (char q : f[2]) if (!isalnum((unsigned char)q) && !strchr("/_.", q)) return;
        it_say((int)n, "zE|" + f[2] + "|" + f[3]);
    }
}
// Should it run this one? Not a pet or a horse with a rider: those listen to their player. Not next to somebody it has no character for: a monster would not notice that player.
static bool cg_wants(const Mover &m, int nearest, double dist, double t) {
    if (calcId < 0 || (m.own >= 0 && m.own != calcId && t - m.since < 4)) return false; if (m.kind == 'V') return m.own < 0 || m.own == calcId || (m.rest && t - m.since > 60);
    return m.st.find_first_of("RT") == std::string::npos && (nearest < 0 || dist > 8000 || looked_after(nearest));
}
static bool cg_throws(int id, const std::string &cls) { return calcId >= 0 && id != calcId && looked_after(id) && cls != "BP_Shuriken" && cls != "BP_Boomerang"; }      // those come back to their thrower
