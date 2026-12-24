// ---------------------------------------------------------------- water, sand and fire on the server
// The game's exe is copied into memory as data, its voxel code is given a world of our own to work on, and every call it would
// make into the engine (sounds, overlap tests, rendering) is answered with "nothing there". A crash inside that code switches the
// simulation off and leaves the server running; the players' games then simulate, one player per area being in charge.
static uint8_t *img; static size_t imgSize; static uintptr_t A(uintptr_t va) { return (uintptr_t)img + (va - 0x140000000ull); }
static bool engOn = false, engBroken = false; static std::string rules, engWhy = "waiting for the first player"; static double rulesAsked = 0; static uint32_t rulesBuild = 0;
static void **s_mem(size_t n, size_t al, uint32_t tag) { uint8_t *raw = (uint8_t *)calloc(1, n + al + 32); if (!raw) { say("out of memory"); abort(); } uint8_t *p = (uint8_t *)(((uintptr_t)raw + 16 + al - 1) & ~(uintptr_t)(al - 1)); memcpy(p - 16, &raw, 8); memcpy(p - 8, &tag, 4); uint32_t z = (uint32_t)n; memcpy(p - 4, &z, 4); return (void **)p; }
static const uint32_t OURS = 0x4c4f544c, SHARED = 0x53485244; static uint32_t tag_of(const void *p) { return at<uint32_t>(p, (size_t)-8); } static long nAlloc = 0; static long long nBytes = 0;
static void *g_alloc(void *, size_t n, uint32_t al) { nAlloc++; nBytes += (long long)n; return s_mem(n, al > 16 ? al : 16, OURS); } static void *op_new(size_t n) { return g_alloc(nullptr, n, 16); }
static void g_free(void *, void *p) { if (!p || ((uintptr_t)p & 15) || tag_of(p) != OURS) return; nAlloc--; nBytes -= at<uint32_t>(p, (size_t)-4); void *raw = at<void *>(p, (size_t)-16); memset((uint8_t *)p - 16, 0, 16); free(raw); }
static void *g_re(void *s, void *p, size_t n, uint32_t al) { if (!p) return g_alloc(s, n, al); if (!n) { g_free(s, p); return nullptr; } void *q = g_alloc(s, n, al); if (tag_of(p) == OURS) { size_t o = at<uint32_t>(p, (size_t)-4); memcpy(q, p, o < n ? o : n); g_free(s, p); } return q; }
static size_t g_q(void *, size_t n, uint32_t) { return n; } static void *gvt[64], *gobj[8] = {gvt};
static void *n_set(void *a, int v, size_t n) { volatile uint8_t *p = (uint8_t *)a; while (n--) *p++ = (uint8_t)v; return a; } static void *n_cpy(void *a, const void *b, size_t n) { return memmove(a, b, n); }
static void *n_str(void **d, void *) { d[0] = d[1] = nullptr; return d; } static uint64_t n_zero() { return 0; } static uint64_t n_wall() { return 1; } static double *n_v2g(void *, double *o, int32_t *v) { for (int i = 0; i < 3; i++) o[i] = v[i]; return o; } static int32_t *n_g2v(void *, int32_t *o, double *v) { for (int i = 0; i < 3; i++) o[i] = (int)floor(v[i]); return o; }
struct FRef { void (*fn)(void *, int *); void *ctx; }; static void n_par(const char *, int n, int, FRef *f) { for (int i = 0; i < n; i++) f->fn(f->ctx, &i); }
static void jump(uintptr_t va, void *f) { uint8_t *p = (uint8_t *)A(va), c[12] = {0x48, 0xb8}; memcpy(c + 2, &f, 8); c[10] = 0xff; c[11] = 0xe0; memcpy(p, c, 12); }

// ---- guard: a fault inside the game's code comes back here
static CONTEXT back; static volatile bool inside = false, faulted = false; static uint64_t faultAt = 0; static uint8_t *cells = nullptr; static size_t cellsSize = 0;
static LONG CALLBACK on_fault(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters > 1) { auto a = (uint8_t *)e->ExceptionRecord->ExceptionInformation[1]; if (cells && a >= cells && a < cells + cellsSize) { size_t o = (size_t)(a - cells) & ~(size_t)0xffff, n = cellsSize - o < 0x20000 ? cellsSize - o : 0x20000; if (VirtualAlloc(cells + o, n, MEM_COMMIT, PAGE_READWRITE)) return EXCEPTION_CONTINUE_EXECUTION; } }      // the block table is 1.2 GB if fully used, so it grows on demand
    DWORD c = e->ExceptionRecord->ExceptionCode; if (!inside || (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != EXCEPTION_PRIV_INSTRUCTION && c != EXCEPTION_BREAKPOINT && c != EXCEPTION_IN_PAGE_ERROR && c != EXCEPTION_DATATYPE_MISALIGNMENT)) return EXCEPTION_CONTINUE_SEARCH;
    faultAt = (uint64_t)(uintptr_t)e->ExceptionRecord->ExceptionAddress - (uint64_t)(uintptr_t)img; faulted = true; inside = false; *e->ContextRecord = back; return EXCEPTION_CONTINUE_EXECUTION;
}
static __attribute__((noinline)) bool guarded(void (*f)(void *), void *a) { faulted = false; RtlCaptureContext(&back); if (faulted) return false; inside = true; f(a); inside = false; return true; }
template <class F> static bool safely(F f) { return guarded([](void *p) { (*(F *)p)(); }, &f); }

// ---- the exe
static bool map_exe(const std::string &path, std::string &why) {
    FILE *f = fopen(path.c_str(), "rb"); if (!f) { why = "cannot open " + path; return false; } std::vector<uint8_t> h(8192); if (fread(h.data(), 1, h.size(), f) != h.size() || h[0] != 'M' || h[1] != 'Z') { fclose(f); why = "not a program: " + path; return false; }
    uint32_t o = at<uint32_t>(h.data(), 0x3c); if (o > 4096 || at<uint32_t>(h.data(), o) != 0x4550) { fclose(f); why = "not a program: " + path; return false; } auto *n = (IMAGE_NT_HEADERS64 *)&h[o]; imgBuild = n->FileHeader.TimeDateStamp * 31u + n->OptionalHeader.SizeOfImage;
    if (imgBuild != KNOWN_BUILD) { fclose(f); char b[160]; snprintf(b, sizeof b, "the game was updated (build %08x) and this server only knows build %08x. It needs a new version of the server", imgBuild, KNOWN_BUILD); why = b; return false; }
    imgSize = n->OptionalHeader.SizeOfImage; img = (uint8_t *)VirtualAlloc(nullptr, imgSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!img) { fclose(f); why = "not enough memory for the game's code"; return false; } memcpy(img, h.data(), n->OptionalHeader.SizeOfHeaders < h.size() ? n->OptionalHeader.SizeOfHeaders : h.size());
    auto *s = IMAGE_FIRST_SECTION(n); bool ok = true; for (int i = 0; i < n->FileHeader.NumberOfSections; i++) { size_t z = s[i].SizeOfRawData < s[i].Misc.VirtualSize ? s[i].SizeOfRawData : s[i].Misc.VirtualSize; if ((size_t)s[i].VirtualAddress + z > imgSize) { ok = false; break; } if (_fseeki64(f, s[i].PointerToRawData, SEEK_SET) || fread(img + s[i].VirtualAddress, 1, z, f) != z) ok = false; } fclose(f); if (!ok) { why = "the game file is damaged"; return false; }
    auto rel = n->OptionalHeader.DataDirectory[5]; int64_t dl = (int64_t)(uintptr_t)img - (int64_t)n->OptionalHeader.ImageBase; for (uint32_t q = 0; q + 8 <= rel.Size;) { auto *b = (IMAGE_BASE_RELOCATION *)(img + rel.VirtualAddress + q); if (b->SizeOfBlock < 8) break; auto *e = (uint16_t *)(b + 1); for (uint32_t i = 0; i < (b->SizeOfBlock - 8) / 2; i++) if (e[i] >> 12 == 10) { uint32_t rva = b->VirtualAddress + (e[i] & 4095); if (rva + 8 <= imgSize) { int64_t v; memcpy(&v, img + rva, 8); v += dl; memcpy(img + rva, &v, 8); } } q += b->SizeOfBlock; }
    auto dd = n->OptionalHeader.DataDirectory[1]; for (auto *d = (IMAGE_IMPORT_DESCRIPTOR *)(img + dd.VirtualAddress); d->Name; d++) { const char *nm = (const char *)img + d->Name; HMODULE m = !_strnicmp(nm, "api-ms-win-crt", 14) || !_stricmp(nm, "kernel32.dll") ? LoadLibraryA(nm) : nullptr; auto *t = (uint64_t *)(img + d->FirstThunk), *q = (uint64_t *)(img + d->OriginalFirstThunk); for (; *q; q++, t++) { const char *fnm = *q >> 63 ? "" : (const char *)img + *q + 2; void *fn = !strcmp(fnm, "memset") ? (void *)n_set : !strcmp(fnm, "memcpy") || !strcmp(fnm, "memmove") ? (void *)n_cpy : !strcmp(fnm, "memcmp") ? (void *)memcmp : m && *fnm ? (void *)GetProcAddress(m, fnm) : nullptr; *t = (uint64_t)(uintptr_t)(fn ? fn : (void *)n_zero); } }
    for (auto &q : gvt) q = (void *)g_q; gvt[5] = gvt[6] = (void *)g_alloc; gvt[7] = gvt[8] = (void *)g_re; gvt[9] = (void *)g_free; *(void **)A(0x149927230) = gobj;
    jump(0x144f210c0, (void *)op_new); jump(0x141253b90, (void *)n_str); jump(0x141253990, (void *)n_str); jump(0x144c0aa10, (void *)n_v2g); jump(0x144bea200, (void *)n_g2v); jump(0x141251a40, (void *)n_par);
    for (uintptr_t a : {0x144c0abc0, 0x144c07ea0, 0x144c06f10, 0x144c007d0, 0x144bd2430, 0x144c03a20, 0x1412c43f0}) jump(a, (void *)n_zero);         // locks, meshes, effects, physics
    for (uintptr_t a : {0x142613b90, 0x142865600, 0x142a84d60, 0x142baddb0, 0x142adb460, 0x142abc230, 0x142dee350, 0x141535b10, 0x142b76120, 0x144a99ca0, 0x1449d8110, 0x144a92bc0, 0x144a99060, 0x14498e1e0, 0x1412693f0}) jump(a, (void *)n_zero);      // world, traces, overlaps, sounds, damage, particles
    DWORD old; for (int i = 0; i < n->FileHeader.NumberOfSections; i++) if (s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) VirtualProtect(img + s[i].VirtualAddress, s[i].Misc.VirtualSize, PAGE_EXECUTE_READ, &old); FlushInstructionCache(GetCurrentProcess(), img, imgSize); AddVectoredExceptionHandler(1, on_fault); return true;
}
static bool exists(const std::string &p) { DWORD a = GetFileAttributesA(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static std::string find_exe() {
    static const char E[] = "LayOfTheLand-Win64-Shipping.exe", S_[] = "LayOfTheLand\\Binaries\\Win64\\"; std::string e = E, sub = S_; if (!C.exe.empty()) return C.exe; std::vector<std::string> l = {dir + e, dir + sub + e}; std::string up = dir; for (int i = 0; i < 6; i++) { up += "..\\"; l.push_back(up + e); l.push_back(up + sub + e); }
    char b[1024]; DWORD n = sizeof b; std::vector<std::string> st = {"C:\\Program Files (x86)\\Steam"}; if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, nullptr, b, &n) == 0) st.insert(st.begin(), b); std::vector<std::string> libs = st;
    for (auto &s : st) { std::string v = slurp(s + "\\steamapps\\libraryfolders.vdf", 1 << 20); size_t p = 0; while ((p = v.find("\"path\"", p)) != std::string::npos) { size_t a = v.find('"', p + 6), z = a == std::string::npos ? a : v.find('"', a + 1); if (z == std::string::npos) break; std::string x; for (size_t i = a + 1; i < z; i++) { x += v[i]; if (v[i] == '\\' && v[i + 1] == '\\') i++; } libs.push_back(x); p = z; } }
    for (auto &s : libs) l.push_back(s + "\\steamapps\\common\\Lay of the Land\\" + sub + e); for (auto &p : l) if (exists(p)) return p; return "";
}

// ---- the world the game's code works on
static const int WN = 0x2000; alignas(16) static uint8_t gw[WN], gd[0x200], gm[0x200], gv[WN], greg[WN], dummy[0x800]; static uint8_t *regs[400]; static void *vtab[0x130]; static std::vector<uint8_t *> gridP; static uint8_t surf[256], burns[256]; static std::vector<uint8_t> fireEl; static std::vector<int32_t> nb[3]; static int gDim, gOff;
struct Ent { void *c; uint64_t a[3]; }; struct Grp { alignas(16) uint8_t m[0x400]; std::vector<Ent> e; };
struct Ch { bool loaded = false, fake = false, obj = false; int peer = 0, fails = 0; double asked = 0, used = 0; uint32_t ok = 0; std::vector<Item> parked; }; static std::unordered_map<uint64_t, Ch> chs; static uint32_t epoch = 1;
struct Tile { bool wall = false; int st = 0, peer = 0; double asked = 0, used = 0; Grp *g = nullptr; std::vector<std::pair<uint64_t, Cells>> snap; std::vector<uint64_t> k; }; static std::unordered_map<uint32_t, Tile> tiles; static bool tilesChanged = false;
static std::unordered_map<uint32_t, std::vector<std::string>> stored; static bool storedDirty = false; static std::unordered_map<uint32_t, Grp *> pool;       // moving voxels of places nobody is near; simulation objects are reused
static std::map<uint16_t, std::pair<uint8_t *, uint8_t *>> flat; static double stepAt = 0; static long nSteps = 0; static double tStep = 0, tWorst = 0;
static FSetV rawV; static FSetS rawS; static FClr rawC;
static uint32_t tk_of(uint64_t k) { return tkey(kx(k) * 32, ky(k) * 32); } static bool tile_live(int x, int y) { if (!engOn) return false; auto i = tiles.find(tkey(x, y)); return i != tiles.end() && i->second.st == 2; }
static Ch *loaded(int x, int y, int z) { auto i = chs.find(vkey(x >> 5, y >> 5, z >> 5)); return i != chs.end() && i->second.loaded ? &i->second : nullptr; }
static void own_arrays(uint8_t *c) {         // blocks made of one material share their storage until somebody changes them
    uint8_t *t = at<uint8_t *>(c, 0x10), *d = at<uint8_t *>(c, 0x18); if (t && tag_of(t) == SHARED) { uint8_t *n = (uint8_t *)op_new(16384); memcpy(n, t, 16384); memcpy(c + 0x10, &n, 8); } if (d && tag_of(d) == SHARED) { uint8_t *n = (uint8_t *)op_new(32768); memcpy(n, d, 32768); memcpy(c + 0x18, &n, 8); }
}
static uint64_t e_set(void *w, int x, int y, int z, U8 t, U8 id) { if (!in_bounds(gw, x, y, z)) return 0; Ch *c = loaded(x, y, z); if (!c || c->fake) return 0; if (simPhase) touched.push_back(V{(int16_t)x, (int16_t)y, (int16_t)z, 8, 0, 0, 0, 0}); own_arrays(chunk(gw, x, y, z)); return rawV(w, x, y, z, t, id); }
static uint64_t e_setS(void *w, int x, int y, int z, const uint64_t *v, U8 f) { if (!in_bounds(gw, x, y, z) || !tile_live(x, y)) return 0; Ch *c = loaded(x, y, z); if (!c || c->fake) return 0; return rawS(w, x, y, z, v, f); }
static uint64_t e_clr(void *w, int x, int y, int z) { if (!in_bounds(gw, x, y, z) || !tile_live(x, y) || !loaded(x, y, z)) return 0; return rawC(w, x, y, z); }
static uint64_t e_fall(void *, double *p, Force *f, U8 pr) { if (simPhase) { flush_touched(); cap_fall(p, nullptr, f, pr); } return 0; }
static uint64_t e_fallB(void *, double *p, int32_t *b, Force *f, U8 pr) { if (simPhase) { flush_touched(); cap_fall(p, b, f, pr); } return 0; }
template <class X> static void P(uint8_t *b, size_t o, X v) { memcpy(b + o, &v, sizeof v); }
static void *wallVt[0x200], *wallGen[8];         // stands in for the terrain generator: ground we do not have is solid
static bool eng_start(const std::string &r, std::string &why) {      // r: material tables read from a player's running game
    if (!img) return false; size_t o = 0; auto need = [&](size_t n) { return r.size() - o >= n; }; auto u8 = [&] { return (uint8_t)r[o++]; }; auto i32 = [&] { int32_t v; memcpy(&v, &r[o], 4); o += 4; return v; }; why = "the material tables are incomplete"; if (!need(4 + 1 + 24 + 20 + 12 + 2)) return false; if ((uint32_t)i32() != imgBuild) { why = "the material tables belong to another version of the game"; return false; }
    memset(gw, 0, WN); memset(gd, 0, sizeof gd); memset(gm, 0, sizeof gm); memset(gv, 0, WN); memset(greg, 0, WN); int flag = u8(); int32_t b[6], q[5], g[3]; for (auto &x : b) x = i32(); for (auto &x : q) x = i32(); for (auto &x : g) x = i32();
    bool ok = b[0] < b[3] && b[1] < b[4] && b[2] < b[5] && q[0] > 0 && q[0] <= 2048 && q[1] > 0 && q[1] <= 2048 * 2048 && g[0] > 0 && g[0] <= 1024 && g[1] >= 0 && g[1] < g[0] && g[2] == 7; for (int i = 0; i < 6; i++) ok = ok && b[i] >= -16384 && b[i] <= 16384 && !(b[i] & 31); if (!ok) { why = "the world has an unknown size"; return false; }
    int64_t lo = (int64_t)(b[0] >> 5) + q[2] + (int64_t)((b[1] >> 5) + q[3]) * q[0] + (int64_t)((b[2] >> 5) + q[4]) * q[1], hi = (int64_t)((b[3] - 1) >> 5) + q[2] + (int64_t)(((b[4] - 1) >> 5) + q[3]) * q[0] + (int64_t)(((b[5] - 1) >> 5) + q[4]) * q[1]; if (lo < 0 || hi > 60000000 || (b[0] >> 7) + g[1] < 0 || ((b[3] - 1) >> 7) + g[1] >= g[0] || (b[1] >> 7) + g[1] < 0 || ((b[4] - 1) >> 7) + g[1] >= g[0]) { why = "the world has an unknown layout"; return false; }
    memset(surf, 0, 256); memset(burns, 0, 256); for (uint8_t *t : {surf, burns}) { if (!need(2)) return false; size_t n = g16(r, o); o += 2; if (n > 256 || !need(n)) return false; memcpy(t, &r[o], n); o += n; } if (!need(1)) return false; int nf = u8(); if (nf > 128 || !need((size_t)nf * 13 + 12)) return false;
    fireEl.assign((size_t)(nf + 1) * 24, 0); uint32_t bits[4] = {0}; for (int i = 0; i < nf; i++) { uint8_t *e = &fireEl[(size_t)i * 24]; e[0] = u8(); memcpy(e + 4, &r[o], 12); o += 12; P(e, 0x10, i - 1); P(e, 0x14, 0); bits[i >> 5] |= 1u << (i & 31); }
    memcpy(gv + 0x3b8, &r[o], 12); o += 12; for (auto &n : nb) { if (!need(1)) return false; size_t c = u8(); if (!need(c * 3)) return false; n.assign(c * 3 + 3, 0); for (size_t i = 0; i < c * 3; i++) { n[i] = (int8_t)r[o++]; if (n[i] < -8 || n[i] > 8) return false; } }
    P(gv, 0x2b0, (void *)surf); P(gv, 0x2b8, 256); P(gv, 0x2bc, 256); P(gv, 0x358, (void *)burns); P(gv, 0x360, 256); P(gv, 0x364, 256); P(gv, 0x368, (void *)fireEl.data()); P(gv, 0x370, nf); P(gv, 0x374, nf); memcpy(gv + 0x378, bits, 16); P(gv, 0x390, nf); P(gv, 0x394, 128); P(gv, 0x398, -1); P(gv, 0x3a0, nf - 1); P(gv, 0x3b0, nf ? 1 : 0);
    for (int i = 0; i < 3; i++) { int n = (int)(nb[i].size() / 3) - 1; P(gv, 0x5c0 + (size_t)i * 16, (void *)nb[i].data()); P(gv, 0x5c8 + (size_t)i * 16, n); P(gv, 0x5cc + (size_t)i * 16, n); }
    cellsSize = (size_t)(hi + 1) * 48; if (cells) VirtualFree(cells, 0, MEM_RELEASE); cells = (uint8_t *)VirtualAlloc(nullptr, cellsSize, MEM_RESERVE, PAGE_READWRITE); if (!cells) { why = "not enough memory for the world"; return false; }
    P(gd, 0x10, (void *)cells); for (int i = 0; i < 2; i++) P(gd, 0x2c + (size_t)i * 4, q[i]); for (int i = 0; i < 3; i++) P(gd, 0x3c + (size_t)i * 4, q[2 + i]); P(gd, 0x80, (uint64_t)0x10100);
    gDim = g[0]; gOff = g[1]; gridP.assign((size_t)gDim * gDim, dummy); memset(dummy, 0, sizeof dummy); P(gm, 8, (void *)gridP.data()); P(gm, 0x18, gDim); P(gm, 0x1c, gOff); P(gm, 0x24, 7);
    memcpy(vtab, (void *)A(0x148574d30), sizeof vtab); auto slot = [&](int s, void *f) { void *old_ = vtab[s / 8]; if (f) vtab[s / 8] = f; return old_; }; rawV = (FSetV)slot(0x7a0, (void *)e_set); rawS = (FSetS)slot(0x7b0, (void *)e_setS); rawC = (FClr)slot(0x7b8, (void *)e_clr); slot(0x788, (void *)e_fall); slot(0x790, (void *)e_fallB); oRender = (FBox)slot(0x758, nullptr); oSimUp = (FBox)slot(0x7a8, nullptr);
    oSetV = e_set; oSetS = e_setS; oClr = e_clr; fPrep = nullptr; fType = (FGet)A(0x144bea060); fId = (FGet)A(0x144be6e90);
    P(gw, 0, (void *)vtab); memcpy(gw + 0x2bc, b, 24); P(gw, 0x2b0, (void *)gv); P(gw, 0x2e8, (void *)gd); P(gw, 0x3b0, (void *)gm); for (auto &q : wallVt) q = (void *)n_wall; wallGen[0] = wallVt; P(gw, 0x2e0, (void *)wallGen); gw[0x2b8] = (uint8_t)(flag != 0); greg[0x2a8] = greg[0x3c8] = 1; P(greg, 0x250, (void *)gw); P(greg, 0x258, (void *)gv); for (auto &p : regs) p = greg; P(gw, 0x458, (void *)regs); P(gw, 0x460, 400); P(gw, 0x464, 400);
    gThread = GetCurrentThreadId(); gWorld = gw; engOn = true; stepAt = now(); return true;
}
static std::string eng_mem() { size_t o = 0, st = 0; for (auto &g : pool) o += g.second->e.size(); for (auto &q : stored) for (auto &r : q.second) st += r.size(); char b[200]; snprintf(b, sizeof b, "mem: %ld pieces, %lld KB, %zu objects in %zu areas, stored %zu KB, %zu tracks, %zu checks", nAlloc, nBytes / 1024, o, pool.size(), st / 1024, tracks.size(), checks.size()); return b; }
static std::string eng_status() { if (!engOn) return "water, sand and fire run on the players' PCs (" + engWhy + ")"; int l = 0, mv = 0; size_t v = 0; for (auto &t : tiles) if (t.second.st == 2) l++; for (auto &c : chs) if (c.second.loaded) { int n = at<int32_t>(chunk(gw, kx(c.first) * 32, ky(c.first) * 32, kz(c.first) * 32), 0x28); if (n > 0) { mv++; v += (size_t)n; } } char b[240]; snprintf(b, sizeof b, "simulating %zu moving voxels in %d blocks, %d areas, %zu blocks in memory, step %.2f ms (worst %.1f)", v, mv, l, chs.size(), nSteps ? tStep / nSteps * 1000 : 0.0, tWorst * 1000); return b; }

// ---- borrowing the ground
static void ask(int id, const std::vector<std::pair<uint64_t, int>> &l) { Peer *p = peer_by(id); if (!p || l.empty()) return; std::string s(1, (char)10); for (auto &q : l) { head(s, q.first); s += (char)q.second; } queue_raw(*p, SIMK, s); }
static std::map<int, std::vector<std::pair<uint64_t, int>>> toAsk;
static void free_chunk(uint64_t k) { uint8_t *c = chunk(gw, kx(k) * 32, ky(k) * 32, kz(k) * 32); for (size_t o : {0x10, 0x18, 0x20}) { uint8_t *p = at<uint8_t *>(c, o); if (p) g_free(nullptr, p); P(c, o, (void *)nullptr); } P(c, 0x28, (int32_t)0); }
static void fill(uint64_t k, int t, int id) { uint8_t *c = chunk(gw, kx(k) * 32, ky(k) * 32, kz(k) * 32); auto &f = flat[(uint16_t)(t << 8 | id)]; if (!f.first) { f.first = (uint8_t *)s_mem(16384, 16, SHARED); f.second = (uint8_t *)s_mem(32768, 16, SHARED); memset(f.first, t * 17, 16384); memset(f.second, id, 32768); } P(c, 0x10, (void *)f.first); P(c, 0x18, (void *)f.second); }
static Ch &want_chunk(uint64_t k, double t) {
    Ch &c = chs[k]; c.used = t; int x = kx(k) * 32, y = ky(k) * 32; if (c.loaded && !(c.fake && covered(x, y))) return c; if (c.fake) { free_chunk(k); c.loaded = c.fake = false; epoch++; }
    if (c.asked && t - c.asked < 4 && peer_by(c.peer)) return c; if (c.asked) c.fails++; int r = region_of(x, y), id = r >= 0 && r < 400 ? leader[r] : 0;
    if (!id || c.fails > 3) { fill(k, 1, 1); c.loaded = c.fake = true; c.asked = 0; c.fails = 0; return c; }       // nobody has this place loaded: a wall, until somebody comes near
    if (c.fails) for (auto &q : peers) if (shares(q.second) && (q.second.cover[r >> 3] >> (r & 7) & 1) && q.second.id != c.peer) { id = q.second.id; break; }
    c.asked = t; c.peer = id; toAsk[id].push_back({k, 0}); return c;
}
static void make_live(uint32_t tkk, Tile &t) { t.st = 2; t.used = now(); auto p = pool.find(tkk); if (p != pool.end()) t.g = p->second; else { void *m = _aligned_malloc(sizeof(Grp), 16); memset(m, 0, sizeof(Grp)); t.g = new (m) Grp(); memset(t.g->m, 0, sizeof t.g->m); pool[tkk] = t.g; } int tx = (int16_t)(tkk >> 16), ty = (int16_t)tkk; gridP[(size_t)(tx + gOff) + (size_t)(ty + gOff) * gDim] = t.g->m; tilesChanged = true; }
static void add_object(uint64_t k, Ch &c) {   // the game's simulation object of one block
    c.obj = true; Tile &t = tiles[tk_of(k)]; for (auto &e : t.g->e) if (at<int32_t>(e.c, 0x18) == kx(k) * 32 && at<int32_t>(e.c, 0x1c) == ky(k) * 32 && at<int32_t>(e.c, 0x20) == kz(k) * 32) return;
    void *o = op_new(0x200); int32_t q[3] = {kx(k) * 32, ky(k) * 32, kz(k) * 32}; ((void (*)(void *, void *, void *, int32_t *, uint8_t))A(0x144bc4740))(o, gw, gw, q, 0); t.g->e.push_back({o, {0, 0, 0}}); P(t.g->m, 0x150, (void *)t.g->e.data()); P(t.g->m, 0x158, (int32_t)t.g->e.size()); P(t.g->m, 0x15c, (int32_t)t.g->e.capacity());
}
static void eng_stop(const std::string &why) { if (engWhy.empty() || engOn) engWhy = why; if (!engOn) return; engOn = false; for (auto &c : chs) free_chunk(c.first); chs.clear(); tiles.clear(); pool.clear(); tracks.clear(); checks.clear(); toAsk.clear(); touched.clear(); epoch++; tilesChanged = true; gWorld = nullptr; }
static void eng_fail(const char *where) { char b[200]; snprintf(b, sizeof b, "the simulation stopped working in %s (game code +0x%llx)", where, (unsigned long long)faultAt); say(std::string(b) + ". Players' games take over until the server is restarted. Please keep server_log.txt"); simPhase = false; applying = false; engBroken = true; eng_stop("switched off after a fault"); }
static bool want_tile(uint32_t tkk, double tm) {
    Tile &t = tiles[tkk]; t.used = tm; if (t.st == 2) return true; int x = std::max((int16_t)(tkk >> 16) * 128, at<int32_t>(gw, 0x2bc)), y = std::max((int16_t)tkk * 128, at<int32_t>(gw, 0x2c0)); if (!in_bounds(gw, x, y, at<int32_t>(gw, 0x2c4))) return true; if (t.st == 1 && tm - t.asked < 6 && peer_by(t.peer)) return false; if (tiles.size() > 900) return false;
    auto s = stored.find(tkk); if (s != stored.end() && covered(x, y)) {       // moving things from an earlier visit
        make_live(tkk, t); for (auto &r : s->second) { if (r.size() < 12) continue; uint64_t k = vkey((int16_t)g16(r, 1), (int16_t)g16(r, 3), (int16_t)g16(r, 5)); if (tk_of(k) != tkk) continue; size_t nv = g16(r, 8), o = 10 + nv * 8; if (nv > 256 || r.size() < o + 2) continue; size_t nr = g16(r, o); o += 2; if (r.size() < o + nr * 4) continue; Ch &c = want_chunk(k, tm); int cx = kx(k) * 32, cy = ky(k) * 32, cz = kz(k) * 32;
            for (size_t i = 0; i < nr; i++, o += 4) { size_t a = g16(r, o), n = (uint8_t)r[o + 2] + 1u, vi = (uint8_t)r[o + 3]; if (vi >= nv || a + n > 32768) break; uint64_t v; memcpy(&v, &r[10 + vi * 8], 8); for (size_t j = a; j < a + n; j++) c.parked.push_back({V{(int16_t)(cx + (int)(j & 31)), (int16_t)(cy + (int)(j >> 5 & 31)), (int16_t)(cz + (int)(j >> 10)), 1, 0, 0, 1, v}, -1}); } }
        stored.erase(s); storedDirty = true; return true; }
    int r = region_of(x, y); if (r < 0 || r > 399 || !leader[r]) { make_live(tkk, t); t.wall = true; return true; }       // nobody near: empty, behind walls
    t.st = 1; t.asked = tm; t.peer = leader[r]; t.snap.clear(); toAsk[t.peer].push_back({vkey(x >> 5, y >> 5, at<int32_t>(gw, 0x2c4) >> 5), 2}); return false;
}
static bool run_items(const std::vector<Item> &v) {      // write to our copy, in groups the game's refresh accepts
    std::vector<const V *> g; Box bx; bool ok = true; auto flush = [&] { if (!g.empty() && ok) ok = safely([&] { apply_group(gw, g.data(), g.size(), bx, false); }); g.clear(); bx = Box(); };
    for (auto &i : v) { if (i.ph >= 0) continue; if (!bx.fits(i.v.x, i.v.y, i.v.z)) flush(); g.push_back(&i.v); bx.add(i.v.x, i.v.y, i.v.z); } flush(); if (!ok) eng_fail("an edit"); return ok;
}
static void after_load(uint64_t k, Ch &c) { if (c.parked.empty()) return; auto t = tiles.find(tk_of(k)); if (t == tiles.end() || t->second.st != 2) return; std::vector<Item> p; p.swap(c.parked); run_items(p); }
static void load_chunk(uint64_t k, const char *q, int nr) {
    std::vector<uint16_t> g(32768), e; int i = 0; for (int r = 0; r < nr; r++) { int t = (uint8_t)q[r * 4], id = (uint8_t)q[r * 4 + 1], n = (uint8_t)q[r * 4 + 2] | (uint8_t)q[r * 4 + 3] << 8; if (t > 14 || i + n > 32768) return; for (; n--; i++) g[i] = (uint16_t)(t << 8 | (t ? id : 0)); } if (i != 32768) return;
    auto ed = eds.find(k); if (ed != eds.end()) { ed->second.grid(e); for (i = 0; i < 32768; i++) if (e[i] != 0xffff) g[i] = e[i]; } Ch &c = chs[k]; if (c.fake) { free_chunk(k); c.fake = false; epoch++; }
    bool one = true; for (i = 1; i < 32768 && one; i++) one = g[i] == g[0]; if (one) fill(k, g[0] >> 8, g[0] & 255); else { uint8_t *ch = chunk(gw, kx(k) * 32, ky(k) * 32, kz(k) * 32), *t = (uint8_t *)op_new(16384), *d = (uint8_t *)op_new(32768); for (i = 0; i < 32768; i++) { t[i >> 1] |= (uint8_t)((g[i] >> 8) << (i & 1) * 4); d[i] = (uint8_t)g[i]; } P(ch, 0x10, (void *)t); P(ch, 0x18, (void *)d); }
    c.loaded = true; c.asked = 0; c.fails = 0; c.used = now(); after_load(k, c);
}
static void adopt(uint32_t tkk, Tile &t) {   // the tile's moving voxels have arrived: from now on it runs here
    make_live(tkk, t); std::vector<Item> v; for (auto &s : t.snap) { if (!chs[s.first].loaded) continue; int x = kx(s.first) * 32, y = ky(s.first) * 32, z = kz(s.first) * 32; for (auto &c : s.second) v.push_back({V{(int16_t)(x + (c.first & 31)), (int16_t)(y + (c.first >> 5 & 31)), (int16_t)(z + (c.first >> 10)), 1, 0, 0, 1, c.second}, -1}); if (checks.size() < 4000) checks[s.first] = {now() + 0.5, now() + 30, -1}; }
    t.snap.clear(); t.snap.shrink_to_fit(); run_items(v); if (!engOn) return; std::vector<uint64_t> l; for (auto &c : chs) if (c.second.loaded && !c.second.parked.empty() && tk_of(c.first) == tkk) l.push_back(c.first); for (uint64_t k : l) if (engOn) after_load(k, chs[k]);
}
static bool srv_on_sim(Addr, Peer &p, const std::string &d) {
    int kind = d[4]; double t = now();
    if (kind == 12) { std::string r = d.substr(5); if (engOn || engBroken || !img || !C.sim || r.size() > 8192) return true; std::string why; if (r.size() > 4 && at<uint32_t>(r.data(), 0) == srvBuild && eng_start(r, why)) { rules = r; store(dir + "world/materials.dat", sealed(r), false); say("water, sand and fire now run on this server"); } else { engWhy = why.empty() ? "another version of the game" : why; } return true; }
    if (!engOn) {                            // players simulate: pass on how a block looks for the player in charge of it
        static std::map<uint64_t, std::pair<double, std::set<int>>> want; static double cl = 0; if (t - cl > 5) { cl = t; for (auto i = want.begin(); i != want.end();) if (t - i->second.first > 20) i = want.erase(i); else ++i; }
        if (kind == 7) { std::vector<std::pair<uint64_t, int>> l; int r = -1, id = 0; for (size_t o = 4; o + 8 <= d.size() && d[o] == 7 && l.size() < 200; o += 8) { if (!(d[o + 7] & 2)) continue; uint64_t k = vkey((int16_t)g16(d, o + 1), (int16_t)g16(d, o + 3), (int16_t)g16(d, o + 5)); if (!in_world(kx(k) * 32, ky(k) * 32, kz(k) * 32)) continue; r = region_of(kx(k) * 32, ky(k) * 32); if (!leader[r] || leader[r] == p.id || want.size() > 5000) continue; if (id && leader[r] != id) { ask(id, l); l.clear(); } id = leader[r]; auto &w = want[k]; w.first = t; w.second.insert(p.id); l.push_back({k, 0}); } if (id) ask(id, l); return true; }
        if (kind == 5 && d.size() >= 13) { uint64_t k = vkey((int16_t)g16(d, 5), (int16_t)g16(d, 7), (int16_t)g16(d, 9)); auto w = want.find(k); if (w == want.end() || !in_world(kx(k) * 32, ky(k) * 32, 0) || leader[region_of(kx(k) * 32, ky(k) * 32)] != p.id) return true; for (int id : w->second.second) { Peer *q = peer_by(id); if (q && shares(*q)) queue_raw(*q, SIMK, d.substr(4)); } want.erase(w); }
        return true; }
    if (kind == 9) { size_t n = d.size() < 7 ? 0 : g16(d, 5); if (d.size() != 7 + n * 4 || n > 300) return false; for (size_t i = 0; i < n; i++) { uint32_t k; memcpy(&k, &d[7 + i * 4], 4); int x = (int16_t)(k >> 16) * 128, y = (int16_t)k * 128; if (in_world(x, y, 0) && covers(p.cover, x, y) && covered(x, y)) want_tile(k, t); } return true; }
    if (d.size() < 11) return false; uint64_t k = vkey((int16_t)g16(d, 5), (int16_t)g16(d, 7), (int16_t)g16(d, 9)); if (!in_bounds(gw, kx(k) * 32, ky(k) * 32, kz(k) * 32)) return false; auto ti = tiles.find(tk_of(k)); bool snap = ti != tiles.end() && ti->second.st == 1 && ti->second.peer == p.id;
    if (kind == 5) { if (d.size() < 13) return false; int nr = g16(d, 11); if (d.size() < 13 + (size_t)nr * 4) return false; auto c = chs.find(k); bool asked = c != chs.end() && c->second.asked && c->second.peer == p.id; if (!(asked || snap) || (c != chs.end() && c->second.loaded && !c->second.fake)) return true; load_chunk(k, &d[13], nr); return true; }
    if (kind == 4 && snap) { if (d.size() < 16) return false; size_t nv = g16(d, 12), o = 14 + nv * 8; if (nv > 256 || d.size() < o + 2) return false; size_t nr = g16(d, o); o += 2; if (d.size() < o + nr * 4) return false; auto &sn = ti->second.snap; if (sn.empty() || sn.back().first != k) sn.push_back({k, {}}); for (size_t i = 0; i < nr; i++, o += 4) { size_t a = g16(d, o), n = (uint8_t)d[o + 2] + 1u, vi = (uint8_t)d[o + 3]; if (vi >= nv || a + n > 32768) return false; uint64_t v; memcpy(&v, &d[14 + vi * 8], 8); v = canon(v); if (v) for (size_t j = a; j < a + n; j++) sn.back().second.push_back({(uint16_t)j, v}); } return true; }
    if (kind == 11 && snap) { adopt(ti->first, ti->second); return true; }
    if (kind == 14 && d.size() == 12) { if (d[11] & 2) { if (snap) { ti->second.st = 0; ti->second.asked = t; } } else { auto c = chs.find(k); if (c != chs.end() && !c->second.loaded && c->second.peer == p.id && c->second.asked) c->second.asked = t - 3.5; } }
    return true;
}
static void eng_edits(const std::vector<Item> &v) {
    if (!engOn) return; std::vector<Item> now_; double t = now(); for (auto &i : v) { if (i.ph >= 0) continue; const V &q = i.v; if (!in_bounds(gw, q.x, q.y, q.z)) continue; uint64_t k = vkey(q.x >> 5, q.y >> 5, q.z >> 5); auto c = chs.find(k); bool l = c != chs.end() && c->second.loaded && !c->second.fake;
        if (q.k == 0 || q.k == 8) { if (l) now_.push_back(i); continue; } if (!want_tile(tkey(q.x, q.y), t)) continue; if (l) { now_.push_back(i); continue; } Ch &w = want_chunk(k, t); if (w.parked.size() < 200000) w.parked.push_back(i); }
    run_items(now_);
}

// ---- stepping
static void release(uint32_t tkk, Tile &t, bool keep) {      // nothing moves here any more, or nobody is near
    if (t.st == 2) { std::vector<std::string> s; std::vector<Item> clr; for (auto &e : t.g->e) { int x = at<int32_t>(e.c, 0x18), y = at<int32_t>(e.c, 0x1c), z = at<int32_t>(e.c, 0x20); uint64_t k = vkey(x >> 5, y >> 5, z >> 5); auto c = chs.find(k); if (c == chs.end() || !c->second.loaded) continue; uint8_t *h = chunk(gw, x, y, z), *S = at<int32_t>(h, 0x28) > 0 ? at<uint8_t *>(h, 0x20) : nullptr; if (!S) continue; Cells all; for (int i = 0; i < 32768; i++) { uint64_t v; memcpy(&v, S + (size_t)i * 8, 8); v = canon(v); if (v) { all.push_back({(uint16_t)i, v}); clr.push_back({V{(int16_t)(x + (i & 31)), (int16_t)(y + (i >> 5 & 31)), (int16_t)(z + (i >> 10)), 2, 0, 0, 0, 0}, -1}); } } if (keep) enc_sim(k, true, all, s); }
        if (!run_items(clr)) return; if (!s.empty()) { stored[tkk] = std::move(s); storedDirty = true; } gridP[(size_t)((int16_t)(tkk >> 16) + gOff) + (size_t)((int16_t)tkk + gOff) * gDim] = dummy; tilesChanged = true; }
    for (auto i = chs.begin(); i != chs.end();) if (tk_of(i->first) == tkk) { free_chunk(i->first); tracks.erase(i->first); i = chs.erase(i); } else ++i; epoch++;
}
static void eng_step() {
    double t = now(); std::vector<uint32_t> run; std::vector<uint64_t> act; for (auto &q : tiles) if (q.second.st == 2 && at<int32_t>(q.second.g->m, 0x138) > 0) run.push_back(q.first);
    for (auto &c : chs) if (c.second.loaded && !c.second.fake && at<int32_t>(chunk(gw, kx(c.first) * 32, ky(c.first) * 32, kz(c.first) * 32), 0x28) > 0) act.push_back(c.first);
    std::set<uint32_t> hold; for (uint64_t k : act) {
        uint32_t me = tk_of(k); if (!covered(kx(k) * 32, ky(k) * 32)) { hold.insert(me); continue; } tiles[me].used = t; if (!chs[k].obj) { Ch *c = &chs[k]; if (!safely([&] { add_object(k, *c); })) { eng_fail("starting an area"); return; } } bool all = true;
        for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int x = (kx(k) + dx) * 32, y = (ky(k) + dy) * 32, z = (kz(k) + dz) * 32; if (!in_bounds(gw, x, y, z)) continue; if (!want_tile(tkey(x, y), t)) all = false; if (!want_chunk(vkey(kx(k) + dx, ky(k) + dy, kz(k) + dz), t).loaded) all = false; }
        if (!all) hold.insert(me); track(k);
    }
    double t0 = now(); for (uint32_t k : run) { if (hold.count(k)) continue; auto i = tiles.find(k); if (i == tiles.end() || i->second.st != 2 || i->second.g->e.empty()) continue; uint8_t *m = i->second.g->m; simPhase = true; bool ok = safely([&] { ((void (*)(void *))A(0x144bfdcc0))(m); }); simPhase = false; if (!ok) { eng_fail("a step"); return; } m[0x161] = 1; flush_touched(); }
    if (!run.empty()) { double d = now() - t0; nSteps++; tStep += d; if (d > tWorst) tWorst = d; }
}
static void eng_tick() {
    double t = now(); if (!engOn) { if (img && C.sim && !engBroken && srvBuild == imgBuild && imgBuild) { if (!rules.empty() && at<uint32_t>(rules.data(), 0) == imgBuild) { std::string why; if (eng_start(rules, why)) say("water, sand and fire run on this server"); else { rules.clear(); engWhy = why; } } else if (t - rulesAsked > 3) for (auto &q : peers) if (shares(q.second)) { rulesAsked = t; queue_raw(q.second, SIMK, std::string(1, (char)15)); break; } } return; }
    if (t - stepAt > 0.0625) { stepAt = t - stepAt > 0.25 ? t : stepAt + 0.0625; eng_step(); if (!engOn) return; }
    static double clean_ = 0; if (t - clean_ > 1) { clean_ = t; std::vector<uint32_t> go; for (auto &q : tiles) { int x = (int16_t)(q.first >> 16) * 128, y = (int16_t)q.first * 128; bool cov = covered(x, y), moving = q.second.st == 2 && at<int32_t>(q.second.g->m, 0x138) > 0; if (cov && moving) q.second.used = t; if (t - q.second.used > (cov ? 20 : 8) || (cov && q.second.wall)) go.push_back(q.first); } for (uint32_t k : go) { release(k, tiles[k], true); if (!engOn) return; tiles.erase(k); }
        std::vector<uint64_t> old; for (auto &c : chs) if (t - c.second.used > 60 && !tiles.count(tk_of(c.first))) old.push_back(c.first); for (uint64_t k : old) { free_chunk(k); chs.erase(k); epoch++; }
        for (auto i = stored.begin(); i != stored.end();) { uint32_t k = (i++)->first; if (covered((int16_t)(k >> 16) * 128, (int16_t)k * 128)) want_tile(k, t); } }
    for (auto &q : toAsk) for (size_t i = 0; i < q.second.size(); i += 200) ask(q.first, std::vector<std::pair<uint64_t, int>>(q.second.begin() + i, q.second.begin() + std::min(i + 200, q.second.size()))); toAsk.clear();
}
static void eng_send() {
    double t = now(); static double clock = t, listed = 0; double dt = t - clock; clock = t; if (dt > 0.5) dt = 0.5; for (auto &q : peers) { double &k = q.second.tok; k += dt * SIM_RATE; if (k > 80 * 1024) k = 80 * 1024; }
    if (tilesChanged || t - listed > 5) { tilesChanged = false; listed = t; std::string l; int n = 0; if (engOn) for (auto &q : tiles) if (q.second.st == 2) { wraw(l, q.first); n++; } std::string s(1, (char)9); w16(s, n); s += l; for (auto &q : peers) if (shares(q.second)) queue_raw(q.second, SIMK, s); }
    if (!engOn) return; std::vector<std::pair<double, uint64_t>> due;
    for (auto i = tracks.begin(); i != tracks.end();) { Track &q = i->second; int x = kx(i->first) * 32, y = ky(i->first) * 32, z = kz(i->first) * 32; auto w = chs.find(i->first); if (w != chs.end() && !w->second.loaded && !w->second.parked.empty()) { ++i; continue; } if (!tile_live(x, y) || (t - q.last > 10 && at<int32_t>(chunk(gw, x, y, z), 0x28) <= 0 && q.sent > q.last)) { i = tracks.erase(i); continue; } if (t - q.sent >= SIM_EVERY) due.push_back({q.sent, i->first}); ++i; }
    std::sort(due.begin(), due.end()); for (auto &e : due) { if (now() - t > 0.01) break; sim_emit(gw, e.second, tracks[e.second], t); }
    for (auto i = checks.begin(); i != checks.end();) { if (now() - t > 0.015) break; Check &c = i->second; if (c.due > t) { ++i; continue; } int x = kx(i->first) * 32, y = ky(i->first) * 32, z = kz(i->first) * 32; if (t > c.until || !in_bounds(gw, x, y, z) || !covered(x, y)) { i = checks.erase(i); continue; }
        if (!loaded(x, y, z)) { if (leader[region_of(x, y)] == c.only) { i = checks.erase(i); continue; } want_chunk(i->first, t); c.due = t + 0.3; ++i; continue; } if (chs[i->first].fake) { i = checks.erase(i); continue; }
        std::string s; bool later = false; for (auto &q : peers) { Peer &p = q.second; if ((c.only >= 0 && p.id != c.only) || !shares(p) || !covers(p.cover, x, y)) continue; if (p.tok <= 0 || p.vqb > 65536) { later = true; continue; } if (s.empty()) enc_solid(gw, i->first, s); if (s.size() < VOX_MAX * 2 - 64) { queue_raw(p, SIMK, s); p.tok -= (double)s.size(); } } if (later) { c.due = t + 0.5; ++i; } else i = checks.erase(i); }
}
static void eng_welcome(Peer &) { tilesChanged = true; }
static void eng_save() {                     // moving voxels, so a flood goes on after a restart
    static bool had = false; std::unordered_map<uint32_t, std::vector<std::string>> all = stored; bool live = false; if (engOn) for (auto &q : tiles) if (q.second.st == 2) for (auto &e : q.second.g->e) { int x = at<int32_t>(e.c, 0x18), y = at<int32_t>(e.c, 0x1c), z = at<int32_t>(e.c, 0x20); if (!loaded(x, y, z)) continue; uint8_t *h = chunk(gw, x, y, z), *S = at<int32_t>(h, 0x28) > 0 ? at<uint8_t *>(h, 0x20) : nullptr; if (!S) continue; Cells c; for (int i = 0; i < 32768; i++) { uint64_t v; memcpy(&v, S + (size_t)i * 8, 8); v = canon(v); if (v) c.push_back({(uint16_t)i, v}); } if (!c.empty()) { enc_sim(vkey(x >> 5, y >> 5, z >> 5), true, c, all[q.first]); live = true; } }
    if (!storedDirty && !live && !had) return; had = live; storedDirty = false; std::string s = "LOTLSIM1"; for (auto &t : all) for (auto &r : t.second) { wraw(s, t.first); wraw(s, (uint32_t)r.size()); s += r; } store(dir + "world/moving.dat", sealed(s), true);
}
static void eng_find() {
    std::string s = load_sealed(dir + "world/moving.dat"); if (s.size() > 8 && !s.compare(0, 8, "LOTLSIM1")) { size_t o = 8; while (o + 8 <= s.size()) { uint32_t k, n; memcpy(&k, &s[o], 4); memcpy(&n, &s[o + 4], 4); o += 8; if (n > s.size() - o) break; stored[k].push_back(s.substr(o, n)); o += n; } }
    rules = load_sealed(dir + "world/materials.dat"); if (!C.sim) { engWhy = "simulate=no in server.ini"; say("water, sand and fire run on the players' PCs (simulate=no)"); return; } std::string p = find_exe(), why; if (p.empty()) why = "the game was not found on this PC. Set game_exe= in server.ini, or copy LayOfTheLand-Win64-Shipping.exe from your own installation next to this program";
    else if (map_exe(p, why)) { say("using the simulation code of " + p); return; } if (img) { VirtualFree(img, 0, MEM_RELEASE); img = nullptr; } engWhy = why; say("WATER, SAND AND FIRE WILL NOT RUN ON THIS SERVER: " + why + ". Everything else works; players' PCs simulate instead");
}
#ifdef LOTL_TEST
static std::string eng_hash(const std::string &a) {      // same fingerprint as the test game's "simhash", for the blocks we hold
    if (!engOn) return "off"; std::map<uint64_t, uint64_t> all; for (auto &c : chs) { if (!c.second.loaded) continue; int x = kx(c.first) * 32, y = ky(c.first) * 32, z = kz(c.first) * 32; uint8_t *h = chunk(gw, x, y, z), *S = at<int32_t>(h, 0x28) > 0 ? at<uint8_t *>(h, 0x20) : nullptr; int64_t i = (h - cells) / 48; if (S) for (int j = 0; j < 32768; j++) if (S[j * 8] & 0x1e) { uint64_t q; memcpy(&q, S + j * 8, 8); all[(uint64_t)i * 32768 + j] = q; } }
    uint64_t f = 1469598103934665603ull; for (auto &q : all) { f = (f ^ q.second) * 1099511628211ull; f = (f ^ q.first) * 1099511628211ull; } char b[64]; snprintf(b, sizeof b, "%zu:%016llx", all.size(), (unsigned long long)f); return b;
}
static void eng_crash_test() { if (engOn && !safely([] { *(volatile int *)16 = 1; })) eng_fail("a test"); }
#endif
