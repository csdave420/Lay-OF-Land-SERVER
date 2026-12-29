// ---------------------------------------------------------------- noticing that something was thrown
// A bomb is in the air for two seconds, a molotov often for less than one. Scripts can only find new things by looking at everything the game has, which
// takes too long to do twenty times a second. But the game keeps the actors of a level in one list and puts new ones at the end, so looking there is enough.
// Reads only. Where the list is follows from the player's own character being in it, so nothing here depends on the exact version of the game.
struct Flying { uint64_t pawn = 0, cls = 0, level = 0; int sup = 0, off = 0, last = 0, roll = 0; bool on = false; std::map<uint64_t, bool> kind; std::map<uint64_t, uint64_t> told; } fly;      // told: address and name. The memory of something destroyed is used again, often for the next bomb
static bool fly_list(uint64_t &p, int &n) { int32_t v[2]; return peek(fly.level + fly.off, &p, 8) && peek(fly.level + fly.off + 8, v, 8) && (n = v[0], p > 0x10000 && !(p & 7) && n > 0 && n <= v[1] && v[1] < 8000000); }
static bool fly_is(uint64_t cls) {             // is it a thrown thing? From the class and what that is made from
    auto i = fly.kind.find(cls); if (i != fly.kind.end()) return i->second; bool r = false; uint64_t c = cls; for (int k = 0; k < 40 && c; k++) { if (c == fly.cls) { r = true; break; } uint64_t up; if (!peek(c + fly.sup, &up, 8)) break; c = up; }
    if (fly.kind.size() > 20000) fly.kind.clear(); fly.kind[cls] = r; return r;
}
static bool fly_new(uint64_t a) { uint64_t nm = 0; if (!peek(a + 0x18, &nm, 8)) return false; auto i = fly.told.find(a); if (i != fly.told.end() && i->second == nm) return false; fly.told[a] = nm; return true; }
static std::string fly_start(uint64_t pawn, uint64_t cls, uint64_t actor) {
    fly = Flying(); fly.pawn = pawn; fly.cls = cls;
    for (int o = 0x30; o <= 0x60 && !fly.sup; o += 8) { uint64_t c = cls; for (int k = 0; k < 6; k++) { if (!peek(c + o, &c, 8) || c < 0x10000) break; if (c == actor) { fly.sup = o; break; } } } uint64_t me = 0; if (!fly.sup) return "how classes are built on each other was not recognised";
    peek(pawn + 0x10, &me, 8); for (int k = 0; k < 40 && me != actor; k++) if (!peek(me + fly.sup, &me, 8) || me < 0x10000) return "your character was not recognised";
    if (!peek(pawn + 0x20, &fly.level, 8) || fly.level < 0x10000) return "the level was not found";
    for (fly.off = 0x28; fly.off < 0x400; fly.off += 8) {
        uint64_t p; int n; if (!fly_list(p, n)) continue; std::vector<uint64_t> a(std::min(n, 400000)); if (!peek(p, a.data(), a.size() * 8)) continue; if (std::find(a.begin(), a.end(), pawn) == a.end()) continue;
        int good = 0, bad = 0; for (size_t i = a.size(), k = 0; i-- && k < 40;) { if (!a[i]) continue; k++; uint64_t up; (peek(a[i] + 0x20, &up, 8) && up == fly.level ? good : bad)++; } if (bad || !good) continue;
        fly.last = n; fly.on = true; for (size_t i = 0; i < a.size(); i++) { uint64_t c; if (a[i] && peek(a[i] + 0x10, &c, 8) && fly_is(c)) fly_new(a[i]); } return "ok";      // what flies already was thrown before this began
    } return "the list of actors was not found";
}
static void fly_watch(const std::string &r) {
    unsigned long long a, b, c; if (sscanf(r.c_str(), "%llu\t%llu\t%llu", &a, &b, &c) != 3 || !a || !b || !c) { fly = Flying(); return; } std::string e = fly_start(a, b, c); if (e != "ok") fly = Flying(); game("thrown\t" + e);
}
static void fly_step() {
    if (!fly.on) return; uint64_t p, up; int n; if (!peek(fly.pawn + 0x20, &up, 8) || up != fly.level || !fly_list(p, n)) { fly = Flying(); game("thrown\tlost"); return; }
    auto look = [&](int from, int to) { std::vector<uint64_t> a(to - from); if (a.empty() || !peek(p + 8ull * from, a.data(), a.size() * 8)) return; for (uint64_t x : a) { uint64_t c; if (!x || !peek(x + 0x10, &c, 8)) continue; if (fly_is(c) && fly_new(x)) game("thrown\t" + std::to_string(x)); } };
    if (n > fly.last) look(std::max(fly.last, n - 3000), n); fly.last = n;      // the new ones
    if (fly.roll >= n) fly.roll = 0; int e = std::min(n, fly.roll + 200); look(fly.roll, e); fly.roll = e;      // and a few of the others, for when the list was tidied up in between
    if (fly.told.size() > 500) fly.told.clear();
}
