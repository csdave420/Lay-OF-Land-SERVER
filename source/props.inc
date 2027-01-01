// ---------------------------------------------------------------- furniture, barrels, crates and other props
// Each of them is a small world of blocks with its own actor. Scripts can move and destroy such an actor, but not build one or see its blocks, so three
// questions are answered here, at once and on the game's thread:
//   make|address|address of its shape|item   build it, exactly as the game does when a player places one
//   look|address                             blocks now|blocks when new|state     (state: "-" as new, or what has been cut out)
//   ready                                    ok, wait (the world has just loaded), or why not
//   cut|address|state                        take out the blocks that are missing in that state
// state = blocks left , width.depth.height , runs: blocks to keep, blocks to take out, ... in x, then y, then z. Five bits per letter.
// When something breaks in two, the game removes it and makes a new, nameless object for each part of 16 blocks or more. The state of such a bit is written
// as what is missing from the whole thing, so everybody can build it from the shape they have already:  b:x.y.z:state   (x.y.z: the bit's own corner in it)
//   loose|address                            no, or x.y.z|width.depth.height: where in something larger it was cut out
//   bit|address|address of a shape           is it a bit of that? no, or blocks|b:x.y.z:state
//   build|address|address of its shape|state make a bit out of a new, empty object
//   trim|address|address of its shape|state  take out of a bit what is missing in that state
//   rest|address of a shape|bit|bit|...      the state of something that is nothing but these bits any more
//   show|address|state or -|shape or 0|most|address of an effect     let the blocks fly that are there now and missing in that state (-: all of them)
//   middle|address                           where in the world its middle is
//   bare|address|address of an effect or 0|most    take the leaves off a felled tree, as the game does it for the player whose blow was the last
//   free|x|y|z|x|y|z                         is there no ground or wall between these two blocks of the world?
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
#include <array>
typedef void (*FBuild)(void *); static int propGen = 0;
static const char BUILD_SIG[] = "48 89 5C 24 10 57 48 83 EC 60 0F 10 81 BC 02 00 00 4C 8D 44 24 70 48 8B 01";
// Furniture is not the same kind of object as the world: it has functions of its own for these two things, found by what they look like
static uint8_t *gSetAt = nullptr, *gDrawAt = nullptr; static FSetV pSetV = nullptr; static FBox pDraw = nullptr; static int propState = 0;
static bool prop_find() {
    if (propState) return propState > 0; propState = -1; gSetAt = find1("40 55 57 41 56 41 57 48 83 EC 38 41 8B E9 45 8B F0 44 8B FA 48 8B F9 3B 91 BC 02 00 00 0F 8C");
    gDrawAt = find1("40 53 55 56 57 41 56 41 57 48 83 EC 28 8B 42 14 48 8B F1 44 8B 52 04 45 0F B6 F8 44 8B 4A 08 41 FF CA 44 8B 72 0C 41 FF C9 8B 4A 10 41 FF C6"); if (!gSetAt || !gDrawAt) return false; pSetV = (FSetV)gSetAt; pDraw = (FBox)gDrawAt; propState = 1; return true;
}
struct Prop { uint8_t *a; int32_t b[6]; int n[3]; };
static std::string prop_open(uint64_t at_, Prop &p, bool built, double most = 3e6) {      // is it really one, and does this version of the game work as expected?
    if (hookState <= 0 || !fType || !prop_find()) return "?this version of the game is not recognised"; uint8_t *t0, *t1, *f, **vt; text_range(t0, t1); p.a = (uint8_t *)(uintptr_t)at_;
    if (!peek(at_, &vt, 8) || !peek((uint64_t)(uintptr_t)vt + 0x7a0, &f, 8) || f != gSetAt || !peek((uint64_t)(uintptr_t)vt + 0x758, &f, 8) || f != gDrawAt) return "?that is no block object";
    if (!propGen) { propGen = -1; if (!memcmp((uint8_t *)(void *)fType + 0x72, "\x48\xff\xa0", 3)) { int32_t s; memcpy(&s, (uint8_t *)(void *)fType + 0x75, 4); if (s > 0 && s < 0x1000 && !(s & 7)) propGen = s; } } if (propGen < 0) return "?the look-up of blocks is not recognised";
    if (!built) return ""; uint64_t g, d; if (!peek(at_ + 0x2bc, p.b, 24) || !peek(at_ + 0x2e0, &g, 8) || !peek(at_ + 0x2e8, &d, 8) || g < 0x10000 || d < 0x10000) return "?not built yet";
    double v = 1; for (int i = 0; i < 3; i++) { p.n[i] = p.b[i + 3] - p.b[i]; if (p.n[i] < 1 || p.n[i] > 512) return "?not built yet"; v *= p.n[i]; } if (v > most) return "?too large"; return "";
}
static std::string prop_look(uint64_t at_) {
    Prop p; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; uint8_t *g = at<uint8_t *>(p.a, 0x2e0), *t0, *t1; FGet was; text_range(t0, t1); memcpy(&was, at<uint8_t *>(g, 0) + propGen, 8); if ((uint8_t *)(void *)was < t0 || (uint8_t *)(void *)was >= t1) return "?its shape can not be read";
    uint64_t shape; if (!peek(at_ + 0x488, &shape, 8) || shape < 0x10000) return "?it has no shape of its own";      // a piece that broke off something
    std::vector<uint8_t> gone((size_t)p.n[0] * p.n[1] * p.n[2], 0); size_t i = 0; int now_ = 0, new_ = 0; for (int z = p.b[2]; z < p.b[5]; z++) for (int y = p.b[1]; y < p.b[4]; y++) for (int x = p.b[0]; x < p.b[3]; x++, i++) { bool o = was(g, x, y, z) != 0, c = fType(p.a, x, y, z) != 0; new_ += o; now_ += c; gone[i] = o && !c; }
    if (!new_) return "?it has no shape of its own"; int cnt = at<int32_t>(p.a, 0x3c4); return std::to_string(cnt) + "|" + std::to_string(new_) + "|" + (now_ >= new_ ? "-" : cut_text(gone, now_, p.n));
}
static std::string take_out(Prop &p, const std::vector<int> &v, const Box &bx) {
    if (v.empty()) return "ok|0"; int32_t pb[6]; for (int k = 0; k < 3; k++) { pb[k] = bx.b[k] - 1; pb[k + 3] = bx.b[k + 3] + 1; } static const wchar_t NAME[] = L"Multiplayer"; FStr nm{NAME, 12, 12};
    applying = true; if (fPrep) fPrep(p.a, pb, &nm); for (size_t k = 0; k < v.size(); k += 3) pSetV(p.a, v[k], v[k + 1], v[k + 2], 0, 0); int32_t t[6]; memcpy(t, bx.b, 24); pDraw(p.a, t, 1); applying = false; return "ok|" + std::to_string(v.size() / 3);
}
static std::string prop_cut(uint64_t at_, const std::string &st) {
    Prop p; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; std::vector<uint8_t> gone; if (!cut_read(st, p.n, gone)) return "?another shape"; if (busy(p.a, p.b)) return "busy";
    std::vector<int> v; Box bx; size_t i = 0; for (int z = p.b[2]; z < p.b[5]; z++) for (int y = p.b[1]; y < p.b[4]; y++) for (int x = p.b[0]; x < p.b[3]; x++, i++) if (gone[i] && fType(p.a, x, y, z)) { v.push_back(x); v.push_back(y); v.push_back(z); bx.add(x, y, z); }
    return take_out(p, v, bx);
}
static std::string prop_make(uint64_t at_, uint64_t shape, int item) {
    Prop p; std::string e = prop_open(at_, p, false); if (!e.empty()) return e; uint8_t *f; if (!peek(at<uint64_t>(p.a, 0) + 0x748, &f, 8)) return "?it can not be built"; uint8_t *t0, *t1; text_range(t0, t1); if (f < t0 || f + 64 > t1 || !match(f, pat(BUILD_SIG))) return "?building is not recognised";
    int32_t d[3]; if (item < 1 || !peek(shape + 0xa8, d, 12)) return "?it has no shape"; for (int v : d) if (v < 1 || v > 512) return "?it has no shape"; if ((double)d[0] * d[1] * d[2] > 3e6) return "?too large";
    memcpy(p.a + 0x498, &item, 4); memcpy(p.a + 0x488, &shape, 8); applying = true; ((FBuild)f)(p.a); applying = false; p.a[0x398] = 1; return "ok";      // the last one: it obeys gravity
}
// ---- bits
typedef void *(*FNew)(size_t); typedef void *(*FDataNew)(void *, int, int, int); typedef void (*FDataSet)(void *, int, int, int, U8, U8); typedef void (*FAdd)(void *, uint8_t *, int32_t *);
typedef void (*FInit)(void *, int32_t *, void **); typedef void (*FRaise)(void *, U8, uint64_t *); typedef void (*FNameOf)(uint64_t *, const void *); typedef void (*FSetArr)(void *, uint64_t, Arr *);
static FNew fNew = nullptr; static FDataNew fDataNew = nullptr; static FDataSet fDataSet = nullptr; static FAdd fAdd = nullptr; static int bitState = 0; static uint8_t *crumbAt = nullptr; static int crumbState = 0;
static uint8_t *jump_to(uint8_t *call_) { int32_t d; memcpy(&d, call_ + 1, 4); uint8_t *t = call_ + 5 + d, *a, *b; text_range(a, b); return t >= a && t < b ? t : nullptr; }
static bool bit_ready(uint8_t *o) {            // the game's own building blocks, found through functions that are known already
    if (bitState) return bitState > 0; bitState = -1; uint8_t *a, *b, *f; text_range(a, b); if (!peek(at<uint64_t>(o, 0) + 0x750, &f, 8) || f < a || f + 0x100 > b || gSetAt < a || gSetAt + 0x2f0 > b) return false;
    if (!match(f + 0x6b, pat("B9 88 00 00 00 E8 ?? ?? ?? ?? 48 85 C0 74 18 BA 10 00 00 00 41 B1 01 44 8B C2 48 8B C8 E8"))) return false; fNew = (FNew)jump_to(f + 0x70); fDataNew = (FDataNew)jump_to(f + 0x88);
    if (!match(gSetAt + 0x297, pat("4C 8D 44 24 68 C7 44 24 68 01 00 00 00 48 8D 94 24 88 00 00 00 48 8B CE E8")) || !match(gSetAt + 0x2be, pat("0F B6 84 24 88 00 00 00 44 8B CD 48 8B 8F E8 02 00 00 45 8B C6 88 44 24 28 41 8B D7 44 88 6C 24 20 E8"))) return false;
    fAdd = (FAdd)jump_to(gSetAt + 0x2af); fDataSet = (FDataSet)jump_to(gSetAt + 0x2df); if (!fNew || !fDataNew || !fAdd || !fDataSet) return false; bitState = 1; return true;
}
struct Shape { int32_t base[3], n[3]; uint64_t gen[8]; FGet type, id; bool has(int x, int y, int z) { return type(gen, base[0] + x, base[1] + y, base[2] + z) != 0; } int name(int x, int y, int z) { return id(gen, base[0] + x, base[1] + y, base[2] + z); } };      // looked up by the reader of any object, which is told to use this shape
static bool shape_open(uint8_t *o, uint64_t shape, Shape &h) {
    uint64_t g; uint8_t *a, *b; text_range(a, b); if (shape < 0x10000 || !peek(shape + 0x9c, h.base, 12) || !peek(shape + 0xa8, h.n, 12) || !peek((uint64_t)(uintptr_t)o + 0x2e0, &g, 8) || g < 0x10000) return false; memset(h.gen, 0, sizeof h.gen); if (!peek(g, &h.gen[0], 8) || !peek(h.gen[0] + propGen, &h.type, 8) || !peek(h.gen[0] + propGen + 8, &h.id, 8)) return false;
    for (void *f : {(void *)h.type, (void *)h.id}) if ((uint8_t *)f < a || (uint8_t *)f >= b) return false; double v = 1; for (int k : h.n) { if (k < 1 || k > 512) return false; v *= k; } if (v > 3e6) return false; h.gen[5] = shape; return true;
}
static bool bit_where(const Prop &p, int *o) { double f[3]; memcpy(f, p.a + 0x360, 24); for (int i = 0; i < 3; i++) { double v = f[i] / 10; if (!(v > -0.01 && v < 512)) return false; o[i] = (int)std::floor(v + 0.5); if (std::fabs(v - o[i]) > 0.01 || o[i] + p.n[i] > 512) return false; } return true; }
static bool nameless(uint64_t at_) { int32_t item; uint64_t shape; return peek(at_ + 0x498, &item, 4) && peek(at_ + 0x488, &shape, 8) && item == 0 && shape == 0; }
static std::string bit_find(uint64_t at_, uint64_t shape) {
    Prop p; Shape h; int o[3]; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; if (!nameless(at_) || !bit_where(p, o)) return "no"; if (!shape_open(p.a, shape, h)) return "?it has no shape"; for (int i = 0; i < 3; i++) if (o[i] + p.n[i] > h.n[i]) return "no";
    std::vector<uint8_t> gone((size_t)h.n[0] * h.n[1] * h.n[2], 0); int left = 0, odd = 0; size_t i = 0; for (int z = 0; z < h.n[2]; z++) for (int y = 0; y < h.n[1]; y++) for (int x = 0; x < h.n[0]; x++, i++) {
        int a = x - o[0], b = y - o[1], c = z - o[2]; bool in = a >= 0 && b >= 0 && c >= 0 && a < p.n[0] && b < p.n[1] && c < p.n[2] && fType(p.a, p.b[0] + a, p.b[1] + b, p.b[2] + c), was = h.has(x, y, z); if (in && !was) return "no"; if (in) { left++; odd += h.name(x, y, z) != fId(p.a, p.b[0] + a, p.b[1] + b, p.b[2] + c); } gone[i] = was && !in; }
    if (!left || odd * 4 > left) return "no"; std::string s = std::to_string(left) + "|b:"; for (int k = 0; k < 3; k++) s += (k ? "." : "") + std::to_string(o[k] - p.b[k]); return s + ":" + cut_text(gone, left, h.n);
}
static bool bit_read(const std::string &st, const int *n, int *o, std::vector<uint8_t> &gone) { int k = 0; if (sscanf(st.c_str(), "b:%d.%d.%d:%n", &o[0], &o[1], &o[2], &k) != 3 || !k) return false; for (int i = 0; i < 3; i++) if (o[i] < -600 || o[i] > 600) return false; return cut_read(st.substr(k), n, gone); }
static std::string bit_build(uint64_t at_, uint64_t shape, const std::string &st) {
    Prop p; Shape h; int o[3]; std::string e = prop_open(at_, p, false); if (!e.empty()) return e; if (!nameless(at_)) return "?it is something else"; if (!bit_ready(p.a)) return "?building bits is not recognised";
    FInit init; FRaise raise; uint8_t *a, *b; text_range(a, b); if (!peek(at<uint64_t>(p.a, 0) + 0x740, &init, 8) || !peek(at<uint64_t>(p.a, 0) + 0x750, &raise, 8) || (uint8_t *)(void *)init < a || (uint8_t *)(void *)init >= b) return "?building bits is not recognised";
    int32_t dims[3]; std::vector<uint8_t> gone; if (shape < 0x10000 || !peek(shape + 0xa8, dims, 12)) return "?it has no shape"; for (int v : dims) if (v < 1 || v > 512) return "?it has no shape"; if ((double)dims[0] * dims[1] * dims[2] > 3e6) return "?too large"; if (!bit_read(st, dims, o, gone)) return "?another shape";
    bool was = applying; applying = true; struct Back { bool w; ~Back() { applying = w; } } back{was}; int32_t box[6] = {0, 0, 0, 1, 1, 1}; void *none = nullptr; init(p.a, box, &none);      // now it has a reader for shapes
    if (!shape_open(p.a, shape, h)) return "?it has no shape"; Box bx; std::vector<std::array<int, 4>> v; size_t i = 0; int32_t many[256] = {0};
    for (int z = 0; z < h.n[2]; z++) for (int y = 0; y < h.n[1]; y++) for (int x = 0; x < h.n[0]; x++, i++) if (!gone[i] && h.has(x, y, z)) { int id = h.name(x, y, z); v.push_back({x - o[0], y - o[1], z - o[2], id}); bx.add(x - o[0], y - o[1], z - o[2]); many[id & 255]++; }
    if (v.empty()) return "?nothing is left"; for (int k = 0; k < 3; k++) if (bx.b[k] < -250 || bx.b[k + 3] > 250) return "?too large"; void *d = fNew(0x88); if (!d) return "?no memory"; fDataNew(d, 0x10, 0x10, 1); for (auto &q : v) fDataSet(d, q[0], q[1], q[2], 1, (U8)q[3]);
    memcpy(box, bx.b, 24); init(p.a, box, &d); for (int k = 0; k < 256; k++) if (many[k]) { uint8_t key = (uint8_t)k; fAdd(p.a + 0x3c8, &key, &many[k]); } double off[3]; for (int k = 0; k < 3; k++) off[k] = (box[k] + o[k]) * 10.0; memcpy(p.a + 0x360, off, 24);
    uint64_t zero[8] = {0}; raise(p.a, 0, zero); p.a[0x398] = 1; return "ok|" + std::to_string(v.size());
}
static std::string bit_trim(uint64_t at_, uint64_t shape, const std::string &st) {
    Prop p; Shape h; int o[3], q[3]; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; if (!bit_where(p, o) || !shape_open(p.a, shape, h)) return "?another shape"; std::vector<uint8_t> gone; if (!bit_read(st, h.n, q, gone)) return "?another shape"; if (busy(p.a, p.b)) return "busy";
    std::vector<int> v; Box bx; for (int c = 0; c < p.n[2]; c++) for (int b = 0; b < p.n[1]; b++) for (int a = 0; a < p.n[0]; a++) { int x = o[0] + a, y = o[1] + b, z = o[2] + c; if (x >= h.n[0] || y >= h.n[1] || z >= h.n[2] || !gone[((size_t)z * h.n[1] + y) * h.n[0] + x]) continue; int X = p.b[0] + a, Y = p.b[1] + b, Z = p.b[2] + c; if (fType(p.a, X, Y, Z)) { v.push_back(X); v.push_back(Y); v.push_back(Z); bx.add(X, Y, Z); } }
    return take_out(p, v, bx);
}
static std::string bits_rest(const std::vector<std::string> &f) {      // rest|shape|bit|bit...
    int32_t n[3]; uint64_t shape = strtoull(f[1].c_str(), nullptr, 10); if (shape < 0x10000 || !peek(shape + 0xa8, n, 12)) return "?it has no shape"; for (int v : n) if (v < 1 || v > 512) return "?it has no shape"; std::string dims = std::to_string(n[0]) + "." + std::to_string(n[1]) + "." + std::to_string(n[2]);
    if (f.size() < 3 || f[2].empty()) return "0," + dims + ","; std::vector<uint8_t> all, g; int left = 0, o[3]; for (size_t i = 2; i < f.size(); i++) { if (!bit_read(f[i], n, o, g)) return "?another shape"; left += atoi(f[i].c_str() + f[i].find(':', 2) + 1); if (all.empty()) all = g; else for (size_t k = 0; k < g.size(); k++) all[k] &= g[k]; } return cut_text(all, left, n);
}
// ---- blocks that fly
static bool crumb_ready() {                    // the names and functions that the game uses for this effect, read out of its own function
    if (crumbState) return crumbState > 0; crumbState = -1; crumbAt = find1("48 8B C4 48 89 58 20 55 41 56 41 57 48 81 EC D0 00 00 00 83 7A 08 00 4D 8B F1 4D 8B F8 48 8B EA 48 8B D9"); if (!crumbAt) return false; uint8_t *c = crumbAt + 0x11d;
    if (!match(c, pat("E8 ?? ?? ?? ?? 0F B6 9B F8 03 00 00 48 8D 15 ?? ?? ?? ?? 48 8B F0 48 8B 08 48 8B B9 68 0A 00 00 48 8D 8C 24 F8 00 00 00 E8 ?? ?? ?? ?? 44 0F B6 C3 48 8B CE 48 8B 10 FF D7 48 8D 15 ?? ?? ?? ?? 48 8D 8C 24 F8 00 00 00 E8 ?? ?? ?? ?? 4C 8B C5 48 8B CE 48 8B 10 E8 ?? ?? ?? ?? 49 8B 1F 48 8D 15"))) return false;
    if (!match(c + 0x7a, pat("4C 8D 44 24 50 89 4C 24 5C 48 8B CE 48 89 5C 24 50 48 8B 10 89 7C 24 58 E8 ?? ?? ?? ?? 49 8B 1E 48 8D 15")) || !match(c + 0xd3, pat("48 8B 06 33 D2 48 8B CE FF 90 A8 02 00 00"))) return false; crumbState = 1; return true;
}
static const void *text_at(uint8_t *lea) { int32_t d; memcpy(&d, lea + 3, 4); return lea + 7 + d; }
static std::string effect(uint64_t fx, bool flying, std::vector<double> &pos, std::vector<uint8_t> &types, std::vector<uint8_t> &ids) {
    if (!crumb_ready()) return "?that effect is not recognised"; uint8_t *c = crumbAt + 0x11d, *x = (uint8_t *)(uintptr_t)fx, **vt; uint8_t *ta, *tb; text_range(ta, tb); if (fx < 0x10000 || !peek(fx, &vt, 8)) return "?no effect"; typedef void (*FBool)(void *, uint64_t, U8); typedef void (*FGo)(void *, U8); FBool flag; FGo go; if (!peek((uint64_t)(uintptr_t)vt + 0xa68, &flag, 8) || !peek((uint64_t)(uintptr_t)vt + 0x2a8, &go, 8) || (uint8_t *)(void *)flag < ta || (uint8_t *)(void *)flag >= tb || (uint8_t *)(void *)go < ta || (uint8_t *)(void *)go >= tb) return "?no effect";
    FNameOf nm = (FNameOf)jump_to(c + 0x28); FSetArr vec = (FSetArr)jump_to(c + 0x56), byt = (FSetArr)jump_to(c + 0x92); if (!nm || !vec || !byt) return "?no effect"; int cnt = (int)types.size(); Arr a1{pos.data(), cnt, cnt}, a2{types.data(), cnt, cnt}, a3{ids.data(), cnt, cnt}; uint64_t f;
    if (flying) { nm(&f, text_at(c + 0x0c)); flag(x, f, 1); } nm(&f, text_at(c + 0x39)); vec(x, f, &a1); nm(&f, text_at(c + 0x5e)); byt(x, f, &a2); nm(&f, text_at(c + 0x9a)); byt(x, f, &a3); go(x, 0); return "ok|" + std::to_string(cnt);
}
static std::string bits_show(uint64_t at_, const std::string &st, uint64_t shape, int most, uint64_t fx) {
    Prop p; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; if (!crumb_ready()) return "?that effect is not recognised"; std::vector<uint8_t> gone; int o[3] = {0}, q[3], n[3]; memcpy(n, p.n, sizeof n); bool all = st == "-";
    if (!all) { if (shape) { if (!bit_where(p, o) || !peek(shape + 0xa8, n, 12) || !bit_read(st, n, q, gone)) return "?another shape"; } else if (!cut_read(st, n, gone)) return "?another shape"; }
    std::vector<std::array<int, 3>> v; for (int c = 0; c < p.n[2]; c++) for (int b = 0; b < p.n[1]; b++) for (int a = 0; a < p.n[0]; a++) { int x = o[0] + a, y = o[1] + b, z = o[2] + c; if (!all && (x >= n[0] || y >= n[1] || z >= n[2] || !gone[((size_t)z * n[1] + y) * n[0] + x])) continue; if (fType(p.a, p.b[0] + a, p.b[1] + b, p.b[2] + c)) v.push_back({p.b[0] + a, p.b[1] + b, p.b[2] + c}); }
    if (v.empty()) return "ok|0"; std::vector<double> pos; std::vector<uint8_t> types, ids; size_t step = std::max<size_t>(1, (v.size() + most - 1) / most); for (size_t i = 0; i < v.size(); i += step) { for (int k : v[i]) pos.push_back(k); types.push_back(fType(p.a, v[i][0], v[i][1], v[i][2])); ids.push_back(fId(p.a, v[i][0], v[i][1], v[i][2])); }
    return effect(fx, true, pos, types, ids);
}
static bool place_of(const Prop &p, double *t) { uint64_t r; return peek((uint64_t)(uintptr_t)p.a + 0x1b8, &r, 8) && r >= 0x10000 && peek(r + 0x1f0, t, 96); }      // turned, where, how large
static void to_world(const double *t, const double *b, double *o) {      // b: in blocks, inside the object
    double v[3], c[3], u[3]; for (int i = 0; i < 3; i++) v[i] = b[i] * 10.0 * t[8 + i]; auto cross = [](const double *a, const double *b, double *o) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; }; cross(t, v, c); for (int i = 0; i < 3; i++) c[i] *= 2; cross(t, c, u);
    for (int i = 0; i < 3; i++) o[i] = t[4 + i] + v[i] + t[3] * c[i] + u[i];
}
static std::string tree_bare(uint64_t at_, uint64_t fx, int most) {
    Prop p; std::string e = prop_open(at_, p, true, 1.4e8); if (!e.empty()) return e; static uint8_t *leafAt = nullptr; static bool looked = false; if (!looked) { looked = true; leafAt = find1("80 FA 3C 77 10 48 B9 10 00 40 00 00 00 00 10 48 0F A3 D1 72 08 80 FA 5C 74 03 32 C0 C3 B0 01 C3"); } if (!leafAt) return "?leaves are not recognised";
    if (busy(p.a, p.b)) return "busy"; U8 (*leaf)(void *, uint32_t) = (U8 (*)(void *, uint32_t))leafAt; std::vector<int> v; Box bx; for (int x = p.b[0]; x < p.b[3]; x++) for (int y = p.b[1]; y < p.b[4]; y++) for (int z = p.b[2]; z < p.b[5]; z++) if (fType(p.a, x, y, z) == 1 && leaf(nullptr, (uint8_t)fId(p.a, x, y, z))) { v.push_back(x); v.push_back(y); v.push_back(z); bx.add(x, y, z); }
    double t[12]; if (!v.empty() && fx && place_of(p, t)) { std::vector<double> pos; std::vector<uint8_t> types, ids; size_t step = std::max<size_t>(1, (v.size() / 3 + most - 1) / most) * 3; for (size_t i = 0; i < v.size(); i += step) { double b[3] = {(double)v[i], (double)v[i + 1], (double)v[i + 2]}, o[3]; to_world(t, b, o); for (double d : o) pos.push_back(d); types.push_back(1); ids.push_back(fId(p.a, v[i], v[i + 1], v[i + 2])); } effect(fx, false, pos, types, ids); }
    return take_out(p, v, bx);
}
static std::string prop_middle(uint64_t at_) {
    Prop p; std::string e = prop_open(at_, p, true); if (!e.empty()) return e; double t[12], b[3], o[3]; if (!place_of(p, t)) return "?no place"; for (int i = 0; i < 3; i++) b[i] = (p.b[i] + p.b[i + 3]) * 0.5; to_world(t, b, o);
    char s[120]; snprintf(s, sizeof s, "%.1f|%.1f|%.1f", o[0], o[1], o[2]); return s;
}
static std::string world_free(const int *a, const int *b) {
    uint8_t *w = gWorld.load(); if (!w || hookState <= 0 || !fType) return "?no world"; double d[3], m = 0; for (int i = 0; i < 3; i++) { d[i] = b[i] - a[i]; m = std::max(m, std::fabs(d[i])); } if (m > 400) return "no"; int n = (int)m * 2, hit = 0;
    for (int i = 1; i < n; i++) { int q[3]; for (int k = 0; k < 3; k++) q[k] = (int)std::floor(a[k] + 0.5 + d[k] * i / n); if (!in_bounds(w, q[0], q[1], q[2])) continue; int t = fType(w, q[0], q[1], q[2]); if ((t == 1 || t == 4) && ++hit > 2) return "no"; } return "yes";      // a single block at the edge does not protect anybody
}
static std::string on_question(const std::string &q) {
    if (q == "ready") return hookState == 0 ? "wait" : hookState < 0 || !prop_find() ? "?this version of the game is not recognised" : "ok";
    auto f = cut(q, '|', 4); if (f.size() < 2) return "?"; uint64_t a = strtoull(f[1].c_str(), nullptr, 10), b; if (f[0] == "look") return prop_look(a); if (f[0] == "cut" && f.size() == 3) return prop_cut(a, f[2]);
    if (f[0] == "bit" && f.size() == 3) return bit_find(a, strtoull(f[2].c_str(), nullptr, 10)); if (f[0] == "build" && f.size() == 4) return bit_build(a, strtoull(f[2].c_str(), nullptr, 10), f[3]); if (f[0] == "trim" && f.size() == 4) return bit_trim(a, strtoull(f[2].c_str(), nullptr, 10), f[3]);
    if (f[0] == "rest") return bits_rest(cut(q, '|', 70)); if (f[0] == "middle") return prop_middle(a); if (f[0] == "show") { f = cut(q, '|', 6); return f.size() == 6 ? bits_show(a, f[2], strtoull(f[3].c_str(), nullptr, 10), std::max(1, std::min(atoi(f[4].c_str()), 400)), strtoull(f[5].c_str(), nullptr, 10)) : "?"; }
    if (f[0] == "loose") { Prop p; int o[3]; std::string e = prop_open(a, p, true); if (!e.empty()) return e; if (!nameless(a) || !bit_where(p, o)) return "no"; char b_[90]; snprintf(b_, sizeof b_, "%d.%d.%d|%d.%d.%d", o[0], o[1], o[2], p.n[0], p.n[1], p.n[2]); return b_; }
    if (f[0] == "free") { f = cut(q, '|', 7); if (f.size() != 7) return "?"; int v[6]; for (int i = 0; i < 6; i++) v[i] = atoi(f[1 + i].c_str()); return world_free(v, v + 3); }
    if (f[0] == "bare" && f.size() == 4) return tree_bare(a, strtoull(f[2].c_str(), nullptr, 10), std::max(1, std::min(atoi(f[3].c_str()), 2000))); if (f[0] == "make" && f.size() == 4) { b = strtoull(f[2].c_str(), nullptr, 10); return prop_make(a, b, atoi(f[3].c_str())); } return "?";
}
#else
static std::string on_question(const std::string &) { return "?only inside the game"; }
#endif
