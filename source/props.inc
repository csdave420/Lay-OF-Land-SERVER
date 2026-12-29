// ---------------------------------------------------------------- furniture, barrels, crates and other props
// Each of them is a small world of blocks with its own actor. Scripts can move and destroy such an actor, but not build one or see its blocks, so three
// questions are answered here, at once and on the game's thread:
//   make|address|address of its shape|item   build it, exactly as the game does when a player places one
//   look|address                             blocks now|blocks when new|state     (state: "-" as new, or what has been cut out)
//   ready                                    ok, wait (the world has just loaded), or why not
//   cut|address|state                        take out the blocks that are missing in that state
// state = blocks left , width.depth.height , runs: blocks to keep, blocks to take out, ... in x, then y, then z. Five bits per letter.
static const char P64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static void run_put(std::string &s, uint32_t v) { do { uint32_t k = v & 31; v >>= 5; s += P64[k | (v ? 32 : 0)]; } while (v); }
static bool run_get(const std::string &s, size_t &p, uint32_t &v) { v = 0; for (int sh = 0; sh < 30; sh += 5) { if (p >= s.size()) return false; const char *q = strchr(P64, s[p]); if (!q || !s[p]) return false; p++; uint32_t k = (uint32_t)(q - P64); v |= (k & 31) << sh; if (!(k & 32)) return true; } return false; }
static std::string cut_text(const std::vector<uint8_t> &gone, int left, const int *n) {      // gone: one byte per cell, 1 = taken out
    std::string s = std::to_string(left) + "," + std::to_string(n[0]) + "." + std::to_string(n[1]) + "." + std::to_string(n[2]) + ","; size_t i = 0; bool on = false;
    while (i < gone.size()) { size_t j = i; while (j < gone.size() && (gone[j] != 0) == on) j++; if (j == gone.size() && !on) break; run_put(s, (uint32_t)(j - i)); i = j; on = !on; } return s;
}
static bool cut_read(const std::string &s, const int *n, std::vector<uint8_t> &gone) {
    int l, a, b, c, k = 0; if (sscanf(s.c_str(), "%d,%d.%d.%d,%n", &l, &a, &b, &c, &k) != 4 || !k || a != n[0] || b != n[1] || c != n[2]) return false;
    gone.assign((size_t)n[0] * n[1] * n[2], 0); size_t i = 0, p = (size_t)k; bool on = false; uint32_t v; while (p < s.size()) { if (!run_get(s, p, v) || v > gone.size() - i) return false; if (on) std::fill(gone.begin() + i, gone.begin() + i + v, 1); i += v; on = !on; } return true;
}
#if defined(_WIN32) && (!defined(LOTL_SERVER) || defined(LOTL_PROPTEST))
typedef void (*FBuild)(void *); static int propGen = 0;
static const char BUILD_SIG[] = "48 89 5C 24 10 57 48 83 EC 60 0F 10 81 BC 02 00 00 4C 8D 44 24 70 48 8B 01";
struct Prop { uint8_t *a; int32_t b[6]; int n[3]; };
static std::string prop_open(uint64_t at_, Prop &p, bool built) {      // is it really one, and does this version of the game work as expected?
    if (hookState <= 0 || !fType || !gSetAt) return "?this version of the game is not recognised"; uint8_t *t0, *t1, *f, **vt; text_range(t0, t1); p.a = (uint8_t *)(uintptr_t)at_;
    if (!peek(at_, &vt, 8) || !peek((uint64_t)(uintptr_t)vt + 0x7a0, &f, 8) || f != gSetAt || !peek((uint64_t)(uintptr_t)vt + 0x758, &f, 8) || f != gDrawAt) return "?that is no block object";
    if (!propGen) { propGen = -1; if (!memcmp((uint8_t *)(void *)fType + 0x72, "\x48\xff\xa0", 3)) { int32_t s; memcpy(&s, (uint8_t *)(void *)fType + 0x75, 4); if (s > 0 && s < 0x1000 && !(s & 7)) propGen = s; } } if (propGen < 0) return "?the look-up of blocks is not recognised";
    if (!built) return ""; uint64_t g, d; if (!peek(at_ + 0x2bc, p.b, 24) || !peek(at_ + 0x2e0, &g, 8) || !peek(at_ + 0x2e8, &d, 8) || g < 0x10000 || d < 0x10000) return "?not built yet";
    double v = 1; for (int i = 0; i < 3; i++) { p.n[i] = p.b[i + 3] - p.b[i]; if (p.n[i] < 1 || p.n[i] > 512) return "?not built yet"; v *= p.n[i]; } if (v > 3e6) return "?too large"; return "";
}
static std::string prop_look(uint64_t at_) {
    Prop p; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; uint8_t *g = at<uint8_t *>(p.a, 0x2e0), *t0, *t1; FGet was; text_range(t0, t1); memcpy(&was, at<uint8_t *>(g, 0) + propGen, 8); if ((uint8_t *)(void *)was < t0 || (uint8_t *)(void *)was >= t1) return "?its shape can not be read";
    uint64_t shape; if (!peek(at_ + 0x488, &shape, 8) || shape < 0x10000) return "?it has no shape of its own";      // a piece that broke off something
    std::vector<uint8_t> gone((size_t)p.n[0] * p.n[1] * p.n[2], 0); size_t i = 0; int now_ = 0, new_ = 0; for (int z = p.b[2]; z < p.b[5]; z++) for (int y = p.b[1]; y < p.b[4]; y++) for (int x = p.b[0]; x < p.b[3]; x++, i++) { bool o = was(g, x, y, z) != 0, c = fType(p.a, x, y, z) != 0; new_ += o; now_ += c; gone[i] = o && !c; }
    if (!new_) return "?it has no shape of its own"; int cnt = at<int32_t>(p.a, 0x3c4); return std::to_string(cnt) + "|" + std::to_string(new_) + "|" + (now_ >= new_ ? "-" : cut_text(gone, now_, p.n));
}
static std::string prop_cut(uint64_t at_, const std::string &st) {
    Prop p; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; std::vector<uint8_t> gone; if (!cut_read(st, p.n, gone)) return "?another shape"; if (busy(p.a, p.b)) return "busy";
    std::vector<int> v; Box bx; size_t i = 0; for (int z = p.b[2]; z < p.b[5]; z++) for (int y = p.b[1]; y < p.b[4]; y++) for (int x = p.b[0]; x < p.b[3]; x++, i++) if (gone[i] && fType(p.a, x, y, z)) { v.push_back(x); v.push_back(y); v.push_back(z); bx.add(x, y, z); }
    if (v.empty()) return "ok|0"; int32_t pb[6]; for (int k = 0; k < 3; k++) { pb[k] = bx.b[k] - 1; pb[k + 3] = bx.b[k + 3] + 1; } static const wchar_t NAME[] = L"Multiplayer"; FStr nm{NAME, 12, 12};
    applying = true; if (fPrep) fPrep(p.a, pb, &nm); for (size_t k = 0; k < v.size(); k += 3) oSetV(p.a, v[k], v[k + 1], v[k + 2], 0, 0); int32_t t[6]; memcpy(t, bx.b, 24); oRender(p.a, t, 1); applying = false; return "ok|" + std::to_string(v.size() / 3);
}
static std::string prop_make(uint64_t at_, uint64_t shape, int item) {
    Prop p; std::string e = prop_open(at_, p, false); if (!e.empty()) return e; uint8_t *f; if (!peek(at<uint64_t>(p.a, 0) + 0x748, &f, 8)) return "?it can not be built"; uint8_t *t0, *t1; text_range(t0, t1); if (f < t0 || f + 64 > t1 || !match(f, pat(BUILD_SIG))) return "?building is not recognised";
    int32_t d[3]; if (item < 1 || !peek(shape + 0xa8, d, 12)) return "?it has no shape"; for (int v : d) if (v < 1 || v > 512) return "?it has no shape"; if ((double)d[0] * d[1] * d[2] > 3e6) return "?too large";
    memcpy(p.a + 0x498, &item, 4); memcpy(p.a + 0x488, &shape, 8); applying = true; ((FBuild)f)(p.a); applying = false; p.a[0x398] = 1; return "ok";      // the last one: it obeys gravity
}
static std::string on_question(const std::string &q) {
    if (q == "ready") return hookState == 0 ? "wait" : hookState < 0 ? "?this version of the game is not recognised" : "ok";
    auto f = cut(q, '|', 4); if (f.size() < 2) return "?"; uint64_t a = strtoull(f[1].c_str(), nullptr, 10), b; if (f[0] == "look") return prop_look(a); if (f[0] == "cut" && f.size() == 3) return prop_cut(a, f[2]);
    if (f[0] == "make" && f.size() == 4) { b = strtoull(f[2].c_str(), nullptr, 10); return prop_make(a, b, atoi(f[3].c_str())); } return "?";
}
#else
static std::string on_question(const std::string &) { return "?only inside the game"; }
#endif
