// ---------------------------------------------------------------- world sync (digging and building)
// Captures the voxel writes made by the game's own tools and replays them on the other PCs with the
// same calls, in the same order, that the game uses: prepare area, write, refresh, let loose parts fall.
struct V { int16_t x, y, z; uint8_t k, type, id, flag; uint64_t sim; };           // k: 0 voxel, 1 simulated voxel, 2 clear simulated, 8 voxel changed by the simulation
struct Ph { double pos[3]; double loc[3]; float radius, strength; int32_t box[6]; uint8_t prio, boxed; };
struct Item { V v; int ph; };                                                     // ph >= 0: "let loose parts fall" call
static uint64_t vkey(int x, int y, int z) { return (uint64_t)(uint16_t)x << 32 | (uint64_t)(uint16_t)y << 16 | (uint16_t)z; }
static int region_of(int x, int y) { return ((x >> 10) + 10) + ((y >> 10) + 10) * 20; }

// ---- packets: runs along z keep big shapes small
static void w16(std::string &s, int v) { s += (char)v; s += (char)(v >> 8); }
template <class X> static void wraw(std::string &s, const X &v) { s.append((const char *)&v, sizeof v); }
static bool same_cell(const V &a, const V &b) { return a.k == b.k && a.type == b.type && a.id == b.id && a.flag == b.flag && a.sim == b.sim; }
static void encode(const std::vector<Item> &in, const std::vector<Ph> &ph, std::vector<std::string> &out, size_t maxp) {
    std::string s;
    for (size_t i = 0; i < in.size();) {
        if (in[i].ph >= 0) { const Ph &p = ph[in[i].ph]; s += (char)3; wraw(s, p.pos); wraw(s, p.loc); wraw(s, p.radius); wraw(s, p.strength); wraw(s, p.box); s += (char)p.prio; s += (char)p.boxed; i++; }
        else {
            const V &v = in[i].v; size_t n = 1;
            while (n < 256 && i + n < in.size() && in[i + n].ph < 0) { const V &q = in[i + n].v; if (q.x != v.x || q.y != v.y || q.z != v.z + (int)n || !same_cell(q, v)) break; n++; }
            s += (char)v.k; w16(s, v.x); w16(s, v.y); w16(s, v.z); s += (char)(n - 1);
            if (v.k == 0 || v.k == 8) { s += (char)v.type; s += (char)v.id; } else if (v.k == 1) { wraw(s, v.sim); s += (char)v.flag; } i += n;
        }
        if (s.size() > maxp - 160) { out.push_back(s); s.clear(); }
    }
    if (!s.empty()) out.push_back(s);
}
static bool fin(double v) { return v == v && v > -1e12 && v < 1e12; }
static bool decode(const std::string &s, std::vector<Item> &out, std::vector<Ph> &ph) {       // everything from the network is checked here
    size_t o = 0; auto need = [&](size_t n) { return s.size() - o >= n; };
    while (o < s.size()) {
        uint8_t k = s[o++];
        if (k == 3) {
            Ph p; if (!need(sizeof p.pos * 2 + 8 + sizeof p.box + 2)) return false;
            memcpy(p.pos, &s[o], 24); memcpy(p.loc, &s[o + 24], 24); memcpy(&p.radius, &s[o + 48], 4); memcpy(&p.strength, &s[o + 52], 4); memcpy(p.box, &s[o + 56], 24); p.prio = s[o + 80] & 1; p.boxed = s[o + 81] & 1; o += 82;
            for (int i = 0; i < 3; i++) if (!fin(p.pos[i]) || !fin(p.loc[i])) return false; if (!fin(p.radius) || !fin(p.strength)) return false;
            if (p.boxed) for (int i = 0; i < 3; i++) if (p.box[i] < -32768 || p.box[i + 3] > 32767 || p.box[i] >= p.box[i + 3] || p.box[i + 3] - p.box[i] > 2048) return false;
            ph.push_back(p); out.push_back({V{}, (int)ph.size() - 1});
        } else if (k <= 2 || k == 8) {
            if (!need(7u + (k == 0 || k == 8 ? 2 : k == 1 ? 9 : 0))) return false; V v{}; v.k = k; memcpy(&v.x, &s[o], 2); memcpy(&v.y, &s[o + 2], 2); memcpy(&v.z, &s[o + 4], 2); int n = (uint8_t)s[o + 6] + 1; o += 7;
            if (k == 0 || k == 8) { v.type = s[o]; v.id = s[o + 1]; o += 2; if (v.type > 14) return false; } if (k == 1) { memcpy(&v.sim, &s[o], 8); v.flag = s[o + 8] & 1; o += 9; }
            if (v.z + n - 1 > 32767) return false; for (int i = 0; i < n; i++) { V q = v; q.z = v.z + i; out.push_back({q, -1}); }
        } else return false;
    }
    return true;
}

#ifdef _WIN32
#include <atomic>
#include <mutex>
#ifndef LOTL_SERVER
extern "C" {
#include "mh_src/MinHook.h"
}
#endif
typedef uint8_t U8; typedef uint64_t (*FSetV)(void *, int, int, int, U8, U8); typedef uint64_t (*FSetS)(void *, int, int, int, const uint64_t *, U8);
typedef uint64_t (*FClr)(void *, int, int, int); typedef uint64_t (*FBox)(void *, int32_t *, U8); struct FStr { const wchar_t *p; int32_t n, m; }; typedef uint64_t (*FPrep)(void *, int32_t *, FStr *);
struct Force { double loc[3]; float radius, strength; }; typedef uint64_t (*FPhy)(void *, double *, Force *, U8); typedef uint64_t (*FPhyB)(void *, double *, int32_t *, Force *, U8);
static FSetV oSetV; static FSetS oSetS; static FClr oClr; static FBox oRender, oSimUp; static FPhy oPhy; static FPhyB oPhyB; static FPrep fPrep;
static std::atomic<uint8_t *> gWorld{nullptr}; static std::atomic<bool> capOn{false}; static DWORD gThread; static bool applying = false; static int hookState = 0;   // 0 no, 1 yes, -1 failed
struct Rng { uintptr_t a = 0, b = 0; bool has(uintptr_t p) const { return p >= a && p < b; } }; static Rng rHelpV, rHelpS, rTools, rBuild, rPath, rImport;
static std::vector<Item> cap; static std::vector<Ph> capPh;
typedef void (*FStep)(uint8_t *); typedef uint8_t (*FGet)(void *, int, int, int); struct Arr { void *p; int32_t n, m; }; typedef void *(*FSpawn)(void *, Arr *, int32_t *, U8); typedef void (*FSpFree)(void *, int32_t); typedef void (*FFree)(void *);
static FStep oStep; static FGet fType, fId; static FSpawn fSpawn; static FSpFree fSpFree; static FFree fFree; static Rng rCollapse; static uint8_t *gSetAt = nullptr, *gDrawAt = nullptr;
static std::atomic<bool> simPhase{false}; static std::mutex simMx; static std::vector<V> touched; static std::vector<uint64_t> collapsed;   // written from the simulation's worker threads

#ifdef LOTL_SERVER
static uint32_t build_id();                 // server.inc
#else
static HMODULE game_module() {
#ifdef LOTL_TEST
    return GetModuleHandleW(L"LayOfTheLand-Win64-Shipping.exe");
#else
    return GetModuleHandleW(nullptr);
#endif
}
static uint32_t build_id() { uint8_t *m = (uint8_t *)game_module(); if (!m) return 0; auto *n = (IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew); return n->FileHeader.TimeDateStamp * 31u + n->OptionalHeader.SizeOfImage; }
#endif
#ifndef LOTL_SERVER
static bool text_range(uint8_t *&a, uint8_t *&b) { uint8_t *m = (uint8_t *)game_module(); if (!m) return false; auto *n = (IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew); auto *s = IMAGE_FIRST_SECTION(n); a = m + s->VirtualAddress; b = a + s->Misc.VirtualSize; return true; }
static std::vector<int> pat(const char *p) { std::vector<int> r; while (*p) { while (*p == ' ') p++; if (!*p) break; if (*p == '?') { r.push_back(-1); p += 2; } else { r.push_back((int)strtol(p, (char **)&p, 16)); } } return r; }
static bool match(const uint8_t *q, const std::vector<int> &p) { for (size_t i = 0; i < p.size(); i++) if (p[i] >= 0 && q[i] != p[i]) return false; return true; }
static uint8_t *find1(const char *ps) {         // must exist exactly once
    uint8_t *a, *b; if (!text_range(a, b)) return nullptr; auto p = pat(ps); uint8_t *hit = nullptr;
    for (uint8_t *q = a; q + p.size() < b;) { q = (uint8_t *)memchr(q, p[0], b - p.size() - q); if (!q) break; if (match(q, p)) { if (hit) return nullptr; hit = q; } q++; } return hit;
}
static const struct { const char *name, *sig; } SIG[] = {
    {"prepare", "40 53 55 56 57 41 56 41 57 48 83 EC 68 44 8B 0A"}, {"set voxel", "48 83 EC 38 48 8B 01 44 88 4C 24 28 44 8B 4A 08 44 88 44 24 20"},
    {"set simulated", "48 83 EC 38 48 8B 01 44 88 4C 24 28 44 8B 4A 08 4C 89 44 24 20"}, {"tools start", "89 54 24 10 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 58 4C 8B 19"},
    {"tools end", "48 8B C4 4C 89 48 20 4C 89 40 18 48 89 48 08 55 53 56 57 41 54 41 56"}, {"build", "4C 8B DC 55 49 8D AB 08 FF FF FF 48 81 EC F0 01 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 A0 00 00 00"},
    {"build path", "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 C0 FE FF FF 48 81 EC 40 02 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 30 01 00 00 48 8B 81 B8 01 00 00"},
    {"simulation", "48 8B C4 55 48 8D 68 A1 48 81 EC C0 00 00 00 48 89 58 10 48 89 70 18"},
    {"get type", "40 53 55 56 57 48 83 EC 28 41 8B F9 41 8B F0 8B EA 48 8B D9 3B 91 BC 02 00 00 7C 5D 3B 91 C8 02 00 00 7D 55 44 3B 81 C0 02 00 00 7C 4C 44 3B 81 CC 02 00 00 7D 43 44 3B 89 C4 02 00 00 7C 3A 44 3B 89 D0 02 00 00 7D 31 48 8B 89 E8 02 00 00 E8 ?? ?? ?? ?? 3C 0F"},
    {"get id", "40 53 55 56 57 48 83 EC 28 41 8B F9 41 8B F0 8B EA 48 8B D9 3B 91 BC 02 00 00 7C 5D 3B 91 C8 02 00 00 7D 55 44 3B 81 C0 02 00 00 7C 4C 44 3B 81 CC 02 00 00 7D 43 44 3B 89 C4 02 00 00 7C 3A 44 3B 89 D0 02 00 00 7D 31 48 8B 89 E8 02 00 00 E8 ?? ?? ?? ?? 3C FF"},
    {"plants", "48 89 4C 24 08 55 41 54 41 55 41 56 41 57 48 83 EC 50 45 33 DB"}, {"plants free", "85 D2 74 1B 48 8D 05 ?? ?? ?? ?? 0F 1F 44 00 00 48 89 01 48 8D 89 90 00 00 00"},
    {"free", "48 85 C9 74 2E 53 48 83 EC 20 48 8B D9 48 8B 0D ?? ?? ?? ??"}, {"collapse 1", "4C 8B DC 49 89 4B 08 53 41 57 48 83 EC 68 4C 8B B9 88 03 00 00"},
    {"collapse 2", "4C 8B DC 4D 89 4B 20 4D 89 43 18 49 89 53 10 49 89 4B 08 55 56 41 54 41 55"},
    {"import", "40 55 53 56 57 41 56 48 8D AC 24 50 FF FF FF 48 81 EC B0 01 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 A0 00 00 00 41 8B 80 A4 00 00 00"}};
static const struct { int slot; const char *name, *sig; } VT[] = {
    {0x7a0, "v set voxel", "3B 91 BC 02 00 00 7C 4A 3B 91 C8 02 00 00 7D 42"}, {0x7b0, "v set simulated", "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 41 8B F8 8B F2"},
    {0x7b8, "v clear simulated", "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 8B F8 8B F2 48 8B D9 3B 91 BC 02 00 00"}, {0x758, "v refresh", "40 53 48 83 EC 20 8B 5A 04 44 8B 5A 08 FF CB 44 8B 52 0C"},
    {0x7a8, "v refresh simulated", "40 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 28 44 8B 5A 0C"}, {0x788, "v fall", "4C 89 44 24 18 55 41 54 41 55 41 57 48 83 EC 78"},
    {0x790, "v fall in box", "40 56 41 54 41 55 41 56 41 57 48 83 EC 30 45 8B 70 08"}};

#endif
// ---- reading the world (game thread only)
template <class X> static X at(const void *p, size_t o) { X v; memcpy(&v, (const uint8_t *)p + o, sizeof v); return v; }
static bool in_bounds(uint8_t *w, int x, int y, int z) { auto *b = (int32_t *)(w + 0x2bc); return x >= b[0] && x < b[3] && y >= b[1] && y < b[4] && z >= b[2] && z < b[5]; }
static uint8_t *chunk(uint8_t *w, int x, int y, int z) {
    uint8_t *D = at<uint8_t *>(w, 0x2e8); int i = (x >> 5) + at<int>(D, 0x3c) + ((y >> 5) + at<int>(D, 0x40)) * at<int>(D, 0x2c) + ((z >> 5) + at<int>(D, 0x44)) * at<int>(D, 0x30); return at<uint8_t *>(D, 0x10) + (int64_t)i * 48;
}
static int cidx(int x, int y, int z) { return (((z & 31) << 5) + (y & 31)) * 32 + (x & 31); }
static bool cell(uint8_t *w, int x, int y, int z, int &type, int &id) {   // false when the voxel still has its generated value
    uint8_t *c = chunk(w, x, y, z), *t = at<uint8_t *>(c, 0x10), *d = at<uint8_t *>(c, 0x18); if (!t || !d) return false; int i = cidx(x, y, z);
    type = at<uint32_t>(t, (size_t)(i >> 3) * 4) >> ((i & 7) * 4) & 15; id = d[i]; return type != 15;
}
static bool has_sim(uint8_t *w, int x, int y, int z) { uint8_t *c = chunk(w, x, y, z); if (!at<int32_t>(c, 0x28)) return false; uint8_t *s = at<uint8_t *>(c, 0x20); return s && (s[(size_t)cidx(x, y, z) * 8] & 0x1e); }
static bool region_ready(uint8_t *w, int x, int y) {
    int rx = (x >> 10) + 10, ry = (y >> 10) + 10; if (rx < 0 || rx > 19 || ry < 0 || ry > 19) return false; uint8_t **r = at<uint8_t **>(w, 0x458); int n = at<int32_t>(w, 0x460), i = rx + ry * 20;
    if (!r || i >= n || !r[i]) return false; return r[i][0x2a8] && r[i][0x3c8];
}

// ---- dedicated server sessions: which PC is in charge of what
static bool srvMode = false; static uint8_t leadMap[50]; static std::unordered_map<uint32_t, double> tileCov, tileBusy;       // tiles are 128x128 columns
static uint32_t tkey(int x, int y) { return (uint32_t)(uint16_t)(int16_t)(x >> 7) << 16 | (uint16_t)(int16_t)(y >> 7); }
static bool leads(int x, int y) { int i = region_of(x, y); return i >= 0 && i < 400 && (x >> 10) >= -10 && (x >> 10) < 10 && leadMap[i >> 3] >> (i & 7) & 1; }
static std::vector<V> fell, fellOld; static double fellAt = 0;

// ---- capture
static inline bool capturing(void *self) { return self == gWorld.load(std::memory_order_relaxed) && self && capOn.load(std::memory_order_relaxed) && GetCurrentThreadId() == gThread && !applying && !simPhase.load(std::memory_order_relaxed); }
static inline bool from_tool(uintptr_t r) { return rTools.has(r) || rHelpV.has(r) || rHelpS.has(r) || rBuild.has(r) || rPath.has(r); }
#define RET ((uintptr_t)__builtin_return_address(0))
static bool sim_writes(void *w) { return simPhase.load(std::memory_order_relaxed) && w == gWorld.load(std::memory_order_relaxed); }
static uint64_t hSetV(void *w, int x, int y, int z, U8 t, U8 id) {
    if (sim_writes(w)) { std::lock_guard<std::mutex> g(simMx); touched.push_back(V{(int16_t)x, (int16_t)y, (int16_t)z, 8, 0, 0, 0, 0}); }
    else if (rCollapse.has(RET) && w == gWorld.load(std::memory_order_relaxed)) { if (srvMode && leads(x, y)) { std::lock_guard<std::mutex> g(simMx); if (fell.size() < 2000000) fell.push_back(V{(int16_t)x, (int16_t)y, (int16_t)z, 0, 0, 0, 0, 0}); return oSetV(w, x, y, z, t, id); } uint64_t k = vkey(x >> 5, y >> 5, z >> 5); std::lock_guard<std::mutex> g(simMx); if (collapsed.empty() || collapsed.back() != k) collapsed.push_back(k); }
    else if (capturing(w) && from_tool(RET) && in_bounds((uint8_t *)w, x, y, z)) cap.push_back({V{(int16_t)x, (int16_t)y, (int16_t)z, 0, (U8)(t & 15), id, 0, 0}, -1}); return oSetV(w, x, y, z, t, id); }
static uint64_t hSetS(void *w, int x, int y, int z, const uint64_t *v, U8 f) { if (capturing(w) && from_tool(RET) && in_bounds((uint8_t *)w, x, y, z)) cap.push_back({V{(int16_t)x, (int16_t)y, (int16_t)z, 1, 0, 0, (U8)(f & 1), *v}, -1}); return oSetS(w, x, y, z, v, f); }
static uint64_t hClr(void *w, int x, int y, int z) { if (capturing(w) && from_tool(RET) && in_bounds((uint8_t *)w, x, y, z)) cap.push_back({V{(int16_t)x, (int16_t)y, (int16_t)z, 2, 0, 0, 0, 0}, -1}); return oClr(w, x, y, z); }
static void cap_fall(double *p, int32_t *box, Force *f, U8 pr) { Ph q; memset(&q, 0, sizeof q); memcpy(q.pos, p, 24); if (f) { memcpy(q.loc, f->loc, 24); q.radius = f->radius; q.strength = f->strength; } if (box) { memcpy(q.box, box, 24); q.boxed = 1; } q.prio = pr & 1; capPh.push_back(q); cap.push_back({V{}, (int)capPh.size() - 1}); }
static void flush_list(std::vector<V> &t);
static void flush_touched() {               // game thread: what the simulation changed for good, with its final value
    std::vector<V> t; { std::lock_guard<std::mutex> g(simMx); t.swap(touched); } flush_list(t);
}
static void flush_fell() {                  // dedicated server: one player per area reports what fell down (a moment later, once it is written)
    if (!srvMode || !gWorld) return; double n = now(); if (!fellOld.empty() && n - fellAt > 0.1) { flush_list(fellOld); fellOld.clear(); } if (fellOld.empty()) { std::lock_guard<std::mutex> g(simMx); fellOld.swap(fell); fellAt = n; }
}
static void flush_list(std::vector<V> &t) {
    if (t.empty()) return; uint8_t *w = gWorld;
    std::sort(t.begin(), t.end(), [](const V &a, const V &b) { return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z; });
    for (size_t i = 0; i < t.size(); i++) { V v = t[i]; if (i && v.x == t[i - 1].x && v.y == t[i - 1].y && v.z == t[i - 1].z) continue; int ty, id; if (srvMode && role == GUEST && !leads(v.x, v.y)) { uint64_t k = vkey(v.x >> 5, v.y >> 5, v.z >> 5); std::lock_guard<std::mutex> g(simMx); if (collapsed.empty() || collapsed.back() != k) collapsed.push_back(k); continue; } /* the player in charge decides: compare a little later */ if (in_bounds(w, v.x, v.y, v.z) && cell(w, v.x, v.y, v.z, ty, id)) { v.type = ty; v.id = id; cap.push_back({v, -1}); } }
}
static bool sim_fall(void *w) { return sim_writes(w) && GetCurrentThreadId() == gThread; }
static uint64_t hPhy(void *w, double *p, Force *f, U8 pr) { if (sim_fall(w)) { flush_touched(); cap_fall(p, nullptr, f, pr); } else if (capturing(w) && from_tool(RET)) cap_fall(p, nullptr, f, pr); return oPhy(w, p, f, pr); }
static uint64_t hPhyB(void *w, double *p, int32_t *b, Force *f, U8 pr) { if (sim_fall(w)) { flush_touched(); cap_fall(p, b, f, pr); } else if (capturing(w) && from_tool(RET)) cap_fall(p, b, f, pr); return oPhyB(w, p, b, f, pr); }
static uint64_t hRender(void *w, int32_t *b, U8 f) {     // imported shapes (grown trees) are written in bulk, so read them back
    if (!(capturing(w) && rImport.has(RET))) return oRender(w, b, f);
    int32_t q[6]; memcpy(q, b, 24); uint64_t r = oRender(w, b, f); uint8_t *W_ = (uint8_t *)w; double vol = 1; for (int i = 0; i < 3; i++) vol *= q[i + 3] - q[i]; int t, id;
    if (vol > 0 && vol < 4e6) for (int x = q[0]; x < q[3]; x++) for (int y = q[1]; y < q[4]; y++) for (int z = q[2]; z < q[5]; z++) if (in_bounds(W_, x, y, z) && cell(W_, x, y, z, t, id) && t) cap.push_back({V{(int16_t)x, (int16_t)y, (int16_t)z, 0, (U8)t, (U8)id, 0, 0}, -1});
    return r;
}
#ifndef LOTL_SERVER
static void hStep(uint8_t *group);
static bool install(uint8_t *w) {
    if (hookState) return hookState > 0; hookState = -1; const int NS = sizeof SIG / sizeof *SIG; uint8_t *a[NS]; std::string bad;
    for (int i = 0; i < NS; i++) if (!(a[i] = find1(SIG[i].sig))) bad += std::string(bad.empty() ? "" : ", ") + SIG[i].name;
    uint8_t **vt = at<uint8_t **>(w, 0), *t0, *t1; text_range(t0, t1); uint8_t *v[7];
    for (int i = 0; i < 7; i++) { v[i] = nullptr; if (!peek((uint64_t)(uintptr_t)vt + VT[i].slot, &v[i], 8) || v[i] < t0 || v[i] + 64 > t1 || !match(v[i], pat(VT[i].sig))) bad += std::string(bad.empty() ? "" : ", ") + VT[i].name; }
    if (bad.empty() && !(a[4] > a[3] && a[4] - a[3] > 0x4000 && a[4] - a[3] < 0x14000)) bad = "tool order";
    if (bad.empty() && !(a[14] > a[13] && a[14] - a[13] < 0x2000)) bad = "collapse order";
    if (!bad.empty()) { wlog("world sync off, not recognised: " + bad); return false; }
    fPrep = (FPrep)a[0]; auto R = [](uint8_t *p, size_t n) { Rng r; r.a = (uintptr_t)p; r.b = r.a + n; return r; };
    rHelpV = R(a[1], 0x26); rHelpS = R(a[2], 0x26); rTools = R(a[3], a[4] - a[3] + 0xa1f); rBuild = R(a[5], 0x79e); rPath = R(a[6], 0x519); rImport = R(a[15], 0x293); fType = (FGet)a[8]; fId = (FGet)a[9]; fSpawn = (FSpawn)a[10]; fSpFree = (FSpFree)a[11]; fFree = (FFree)a[12]; rCollapse.a = (uintptr_t)a[13]; rCollapse.b = (uintptr_t)a[14] + 0x5fa; oSimUp = (FBox)v[4];
    gSetAt = v[0]; gDrawAt = v[3]; if (MH_Initialize() != MH_OK) return false; struct { void *t, *h, **o; } H[] = {{v[0], (void *)hSetV, (void **)&oSetV}, {v[1], (void *)hSetS, (void **)&oSetS}, {v[2], (void *)hClr, (void **)&oClr}, {v[3], (void *)hRender, (void **)&oRender}, {v[5], (void *)hPhy, (void **)&oPhy}, {v[6], (void *)hPhyB, (void **)&oPhyB}, {a[7], (void *)hStep, (void **)&oStep}};
    for (auto &h : H) if (MH_CreateHook(h.t, h.h, h.o) != MH_OK) { MH_Uninitialize(); wlog("world sync off, could not hook"); return false; }
    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) { MH_Uninitialize(); wlog("world sync off, could not enable hooks"); return false; }
    hookState = 1; return true;
}
#endif

// ---- replay
struct Box { int32_t b[6] = {INT32_MAX, INT32_MAX, INT32_MAX, INT32_MIN, INT32_MIN, INT32_MIN}; bool any() const { return b[0] != INT32_MAX; }
    void add(int x, int y, int z) { int p[3] = {x, y, z}; for (int i = 0; i < 3; i++) { if (p[i] < b[i]) b[i] = p[i]; if (p[i] + 1 > b[i + 3]) b[i + 3] = p[i] + 1; } }
    bool fits(int x, int y, int z) const { if (!any()) return true; int p[3] = {x, y, z}; for (int i = 0; i < 3; i++) { int lo = p[i] < b[i] ? p[i] : b[i], hi = p[i] + 1 > b[i + 3] ? p[i] + 1 : b[i + 3]; if (hi - lo > 256) return false; } return true; } };
static long nApplied = 0;
static int busy(uint8_t *w, const int32_t *b) {     // the game's own locks, one per 128 voxels. 1: voxels in use, 2: simulated voxels in use
    uint8_t *D = at<uint8_t *>(w, 0x2e8); if (!at<int32_t>(D, 0) && !at<int32_t>(D, 4) && !at<int32_t>(D, 8)) return 0; int nx = at<int32_t>(D, 0x48), nz = at<int32_t>(D, 0x4c), sz = at<int32_t>(D, 0x50), ox = at<int32_t>(D, 0x54), oy = at<int32_t>(D, 0x58), oz = D[0x28] ? at<int32_t>(D, 0x5c) : 0, r = 0;
    uint8_t *L = at<uint8_t *>(D, 0x18); if (!L) return 0; auto cl = [](int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; };
    for (int x = cl((b[0] >> 7) + ox, nx); x <= cl(((b[3] - 1) >> 7) + ox, nx); x++) for (int y = cl((b[1] >> 7) + oy, nx); y <= cl(((b[4] - 1) >> 7) + oy, nx); y++) for (int z = cl((b[2] >> 7) + oz, nz); z <= cl(((b[5] - 1) >> 7) + oz, nz); z++) {
        uint8_t *e = L + (int64_t)(x + y * nx + z * sz) * 12; if (at<int32_t>(e, 0) > 0 || at<int32_t>(e, 8) > 0) r |= 1; if (at<int32_t>(e, 4) > 0) r |= 2; }
    return r;
}
static void sim_unknown(int x, int y, int z);
static std::unordered_map<uint64_t, uint32_t> own; static std::deque<std::pair<uint32_t, std::vector<uint64_t>>> ownQ;     // guest: own edits the host has not processed yet
static void own_ack(uint32_t ack) { while (!ownQ.empty() && (int32_t)(ack - ownQ.front().first) >= 0) { for (uint64_t k : ownQ.front().second) { auto i = own.find(k); if (i != own.end() && i->second == ownQ.front().first) own.erase(i); } ownQ.pop_front(); } }
static void apply_group(uint8_t *w, const V *const *v, size_t n, const Box &bx, bool prepare) {
    int32_t pb[6]; for (int i = 0; i < 3; i++) { pb[i] = bx.b[i] - 1; pb[i + 3] = bx.b[i + 3] + 1; } static const wchar_t NAME[] = L"Multiplayer"; FStr nm{NAME, 12, 12};
    applying = true; if (prepare && fPrep) fPrep(w, pb, &nm); Box solid, sim;
    for (size_t i = 0; i < n; i++) {
        const V &q = *v[i]; bool s = has_sim(w, q.x, q.y, q.z);
        if (q.k == 0 || q.k == 8) { int t, id; bool same = cell(w, q.x, q.y, q.z, t, id) && t == q.type && (id == q.id || (!t && !q.type)); if (!same) { oSetV(w, q.x, q.y, q.z, q.type, q.id); solid.add(q.x, q.y, q.z); } }
        else if (q.k == 1) { oSetS(w, q.x, q.y, q.z, &q.sim, s ? 1 : q.flag); sim.add(q.x, q.y, q.z); sim_unknown(q.x, q.y, q.z); }
        else { if (s) { oClr(w, q.x, q.y, q.z); sim.add(q.x, q.y, q.z); } sim_unknown(q.x, q.y, q.z); }
    }
    nApplied += (long)n; int32_t t[6]; if (solid.any()) { memcpy(t, solid.b, 24); oRender(w, t, 1); } if (sim.any()) { memcpy(t, sim.b, 24); oSimUp(w, t, 0); } applying = false;
}

#ifndef LOTL_SERVER
// ---- what still has to happen: edits for places that are not loaded yet (kept on disk so nothing is lost)
static std::map<int, std::unordered_map<uint64_t, V>> pend; static bool pendDirty = false; static double pendSaved = 0, pendChecked = 0; static long long worldSeed = 0; static std::unordered_map<uint64_t, V> journal; static std::vector<Ph> journalFall;
static std::string pend_path() { return dir + "waiting_" + std::to_string(worldSeed) + ".bin"; }
static void pend_save(bool force) {
    if (!pendDirty || (!force && now() - pendSaved < 5)) return; pendSaved = now(); pendDirty = false; std::string p = pend_path(), t = p + ".tmp"; size_t n = 0; for (auto &r : pend) n += r.second.size(); if (!n) { remove(p.c_str()); return; }
    FILE *f = fopen(t.c_str(), "wb"); if (!f) return; bool ok = fwrite("LOTLWAIT", 1, 8, f) == 8; for (auto &r : pend) for (auto &q : r.second) ok = ok && fwrite(&q.second, sizeof(V), 1, f) == 1; ok = fclose(f) == 0 && ok; if (ok) MoveFileExA(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING);
}
static void pend_load() { pend.clear(); pendDirty = false; FILE *f = fopen(pend_path().c_str(), "rb"); if (!f) return; char h[8]; V v; if (fread(h, 1, 8, f) == 8 && !memcmp(h, "LOTLWAIT", 8)) while (fread(&v, sizeof v, 1, f) == 1) if (v.k <= 2 && v.type < 15) pend[region_of(v.x, v.y)][vkey(v.x, v.y, v.z)] = v; fclose(f); }
static void put_off(V v) { if (v.k == 8) v.k = 0; pend[region_of(v.x, v.y)][vkey(v.x, v.y, v.z)] = v; pendDirty = true; }

static size_t replay(uint8_t *w, const std::vector<Item> &it, const std::vector<Ph> &ph) {
    std::vector<const V *> g; Box bx; std::map<int, bool> rdy; auto ready = [&](int x, int y) { int r = region_of(x, y); auto i = rdy.find(r); if (i == rdy.end()) i = rdy.emplace(r, region_ready(w, x, y)).first; return i->second; };
    bool simk = false; auto flush = [&] { if (!g.empty()) apply_group(w, g.data(), g.size(), bx, !simk || busy(w, bx.b)); g.clear(); bx = Box(); };
    for (auto &i : it) {
        if (i.ph >= 0) { flush(); const Ph &p = ph[i.ph]; double q[3]; memcpy(q, p.pos, 24); Force f; memcpy(f.loc, p.loc, 24); f.radius = p.radius; f.strength = p.strength; int32_t b[6]; memcpy(b, p.box, 24); bool r = !p.boxed || (in_bounds(w, b[0], b[1], b[2]) && in_bounds(w, b[3] - 1, b[4] - 1, b[5] - 1) && ready(b[0], b[1]) && ready(b[3] - 1, b[4] - 1)); applying = true; if (r) { if (p.boxed) oPhyB(w, q, b, &f, p.prio); else oPhy(w, q, &f, p.prio); } applying = false; continue; }
        const V &v = i.v; if (!in_bounds(w, v.x, v.y, v.z)) continue; if (!own.empty() && own.count(vkey(v.x, v.y, v.z))) continue; if (!ready(v.x, v.y)) { put_off(v); continue; } if (!pend.empty()) { auto r = pend.find(region_of(v.x, v.y)); if (r != pend.end() && r->second.erase(vkey(v.x, v.y, v.z))) pendDirty = true; }
        if (!bx.fits(v.x, v.y, v.z) || (v.k == 8) != simk) flush(); simk = v.k == 8; g.push_back(&v); bx.add(v.x, v.y, v.z);
    }
    flush(); return it.size();
}
static void catch_up(uint8_t *w) {      // a waiting area has loaded: apply what happened there meanwhile
    if (now() - pendChecked < 1) return; pendChecked = now();
    for (auto r = pend.begin(); r != pend.end();) {
        if (r->second.empty()) { r = pend.erase(r); continue; } const V &a = r->second.begin()->second; if (!region_ready(w, a.x, a.y)) { ++r; continue; }
        std::map<uint64_t, std::vector<Item>> by; for (auto &q : r->second) { const V &v = q.second; by[vkey(v.x >> 7, v.y >> 7, v.z >> 7)].push_back({v, -1}); } r = pend.erase(r); pendDirty = true; std::vector<Ph> none; for (auto &g : by) replay(w, g.second, none);
    }
}
static void note_journal(const std::vector<Item> &it, const std::vector<Ph> &ph) { for (auto &i : it) { if (i.ph >= 0) { if (journalFall.size() < 2000) journalFall.push_back(ph[i.ph]); } else if ((i.v.k == 0 || i.v.k == 8) && (journal.size() < 3000000 || journal.count(vkey(i.v.x, i.v.y, i.v.z)))) { V q = i.v; q.k = 0; journal[vkey(q.x, q.y, q.z)] = q; } } }

static void sim_reset();
static void ws_world(uint64_t a, long long seed) {      // called on the game thread whenever the loaded world changes
    pend_save(true); gWorld = nullptr; capOn = false; cap.clear(); capPh.clear(); sim_reset(); if (seed != worldSeed || !a) { journal.clear(); journalFall.clear(); pend.clear(); pendDirty = false; }
    if (!a) return; worldSeed = seed; gThread = GetCurrentThreadId(); bool was = hookState != 0; if (!install((uint8_t *)(uintptr_t)a)) { if (!was) game("log\tThis game version is not recognised, so digging and building will not be shared. Everything else still works"); return; }
    pend_load(); gWorld = (uint8_t *)(uintptr_t)a; capOn = true;
}
#endif
#ifdef LOTL_SERVER
static uint8_t *ws_ready() { return gWorld.load(); }
static bool tile_live(int x, int y);
#else
static uint8_t *ws_ready() { return hookState > 0 ? gWorld.load() : nullptr; }
static bool tile_live(int, int) { return true; }
#endif
#else
static uint32_t build_id() { return 1; }
static uint8_t *ws_ready() { return nullptr; }
static void ws_world(uint64_t, long long) {}
#endif
