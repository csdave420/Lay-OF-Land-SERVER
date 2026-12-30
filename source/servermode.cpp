// Lets Lay of the Land run without any graphics (-nullrhi), so that it can calculate on a server.
// Without graphics a texture has no graphics side. The engine copes with that, seven places in the game itself do not and crash.
// Those places, and only those, get an empty stand-in: no picture, size 0. Everything they do with it then does nothing.
// It is the same with particle effects, which do not exist without graphics: two functions that only make debris fly are left out, and two that set a value of an
// effect or a sound do nothing when there is none.
// Particle effects are the same everywhere else: the engine makes none without graphics, and the game goes on with the one it did not get (fireflies at night, for
// example). So the engine is told to make them. It never switches them on without graphics, so nothing moves, and the mod removes those that are left over.
// The sounds and fireflies around a player (the ambience) are left out completely. They are for ears and eyes, and need sounds that do not exist here either.
// Big changes to the ground (more than 64 voxels high, a bomb for example) are worked out on the graphics card. The game can do them on the processor too,
// as it does with small ones, so that is what it is told to do.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "../native/mh_src/MinHook.h"
static const char *SIG = "40 53 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ?? 84 C0 75 43 E8 ?? ?? ?? ?? 84 C0 75 3A E8 ?? ?? ?? ?? 84 C0 75 31 FF 15 ?? ?? ?? ?? 84 C0 75 27";
static uint8_t *ta, *tb; static volatile LONG used; static void *(*oRes)(void *);
static void *vt[256]; alignas(16) static uint8_t blank[4096];
static uint64_t none(void *) { return 0; }
static void *self(void *p) { return p; }
// does the code after the call use the answer without looking whether there is one? (mov rcx,[rax+10h] / mov rcx,rax; mov r8,[rax] / kept for a later copy)
static bool careless(const uint8_t *r) {
    static const uint8_t a[] = {0x48, 0x8B, 0x48, 0x10, 0x48, 0x85, 0xC9}, b[] = {0x48, 0x8B, 0xC8, 0x4C, 0x8B, 0x00}, c[] = {0x48, 0x8B, 0xCE, 0x4C, 0x8B, 0xE0}, d[] = {0x48, 0x8B, 0xCE, 0x4C, 0x8B, 0xE8}, e[] = {0x48, 0x63, 0xBB, 0xD0, 0x00, 0x00, 0x00};
    return r > ta && r + 8 < tb && (!memcmp(r, a, sizeof a) || !memcmp(r, b, sizeof b) || !memcmp(r, c, sizeof c) || !memcmp(r, d, sizeof d) || !memcmp(r, e, sizeof e));
}
static void *hRes(void *t) { void *r = oRes(t); if (r || !careless((uint8_t *)__builtin_return_address(0))) return r; InterlockedIncrement(&used); return blank; }
static void hSkip(void *, void *, void *, void *) { InterlockedIncrement(&used); }
static void (*oSet)(void *, uint64_t, int, void *); static void hSet(void *c, uint64_t n, int v, void *x) { if (c) oSet(c, n, v, x); else InterlockedIncrement(&used); }
static void (*oVol)(void *, float); static void hVol(void *c, float v) { if (c) oVol(c, v); else InterlockedIncrement(&used); }
static uint8_t *find(const char *sig) {        // must exist exactly once
    int p[128], k = 0; for (const char *q = sig; *q;) { while (*q == ' ') q++; if (!*q) break; if (*q == '?') { p[k++] = -1; q += 2; } else p[k++] = (int)strtol(q, (char **)&q, 16); }
    uint8_t *hit = nullptr; for (uint8_t *q = ta; q + k < tb; q++) { q = (uint8_t *)memchr(q, p[0], tb - k - q); if (!q) break; int i = 1; while (i < k && (p[i] < 0 || q[i] == p[i])) i++; if (i == k) { if (hit) return nullptr; hit = q; } } return hit;
}
static void note(const char *s) {                // into the mod's log
    HMODULE m; char f[MAX_PATH]; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCSTR)&note, &m); GetModuleFileNameA(m, f, sizeof f); char *p = strrchr(f, '\\'); if (!p) return; SYSTEMTIME t; GetLocalTime(&t);
#ifdef SM_TRY
    strcpy(p + 1, "server_test_report.txt"); if (FILE *h = fopen(f, "ab")) { fprintf(h, "        %s\r\n", s); fclose(h); }
#else
    strcpy(p + 1, "multiplayer_log.txt"); if (FILE *h = fopen(f, "a")) { fprintf(h, "%02d:%02d:%02d %s\n", t.wHour, t.wMinute, t.wSecond, s); fclose(h); }
#endif
}
extern "C" __declspec(dllexport) int no_graphics(void *) {
    static bool on; if (on) return 0;
#ifdef SM_TEST
    uint8_t *m = (uint8_t *)0x140000000;
#else
    uint8_t *m = (uint8_t *)GetModuleHandleW(nullptr);
#endif
    auto *n = (IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew); auto *s = IMAGE_FIRST_SECTION(n); ta = m + s->VirtualAddress; tb = ta + s->Misc.VirtualSize;
    struct { const char *sig; void *h, **o; } H[] = {{SIG, (void *)hRes, (void **)&oRes},
        {"48 8B C4 48 89 58 20 55 41 56 41 57 48 81 EC D0 00 00 00 83 7A 08 00", (void *)hSkip, nullptr}, {"48 8B C4 48 89 58 18 48 89 70 20 55 57 41 56 48 8D 68 98 48 81 EC 50 01 00 00 0F 29 70 D8 0F 29 78 C8 44 0F 29 40 B8 44 0F 29 48 A8 44 0F 29 50 98 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 F0 48 8B F1 E8 ?? ?? ?? ?? 45 33 F6 41 8B FE 44 39 B6 58 04 00 00", (void *)hSkip, nullptr},
        {"4C 8B DC 55 56 41 56 49 8D 6B C8 48 81 EC 20 01 00 00", (void *)hSkip, nullptr},
        {"48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 50 48 8B DA 48 89 54 24 30 48 8B F1 48 8D 15 ?? ?? ?? ?? 48 8D 4C 24 38 41 8B F8 E8", (void *)hSet, (void **)&oSet}, {"40 53 48 83 EC 60 F6 81 9A 00 00 00 10 48 8B D9 0F 29 74 24 50 0F 28 F1 F3 0F 11 B1 58 04 00 00", (void *)hVol, (void **)&oVol}};
    void *at[8]; int n_ = 0; for (auto &q : H) if (!(at[n_++] = find(q.sig))) { note("the helper for running without graphics does not know this version of the game"); return 0; }
    uint8_t *big = find("41 8B 44 24 14 41 2B 44 24 08 83 F8 40 0F 8E ?? ?? ?? ?? 41 80 BD F8 03 00 00 00 0F 85"); uint8_t *fx = find("44 38 25 ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? 48 85 DB 0F 84 ?? ?? ?? ?? 40 84 ED 0F 85 ?? ?? ?? ?? 48 85 F6"); DWORD was, wfx;
    if (!big || !fx || !VirtualProtect(big + 13, 6, PAGE_EXECUTE_READWRITE, &was) || !VirtualProtect(fx + 7, 6, PAGE_EXECUTE_READWRITE, &wfx)) { note("the helper for running without graphics does not know this version of the game"); return 0; }
    for (auto &v : vt) v = (void *)none; vt[0x58 / 8] = (void *)self; *(void ***)blank = vt; MH_Initialize(); n_ = 0;
    for (auto &q : H) { if (MH_CreateHook(at[n_], q.h, q.o) != MH_OK || MH_EnableHook(at[n_]) != MH_OK) { note("the helper for running without graphics could not start"); return 0; } n_++; }
    static const uint8_t always[] = {0x90, 0xE9}; memcpy(big + 13, always, 2); VirtualProtect(big + 13, 6, was, &was); FlushInstructionCache(GetCurrentProcess(), big, 32);      // "if it is small" becomes "always"
    static const uint8_t nothing[] = {0x66, 0x0F, 0x1F, 0x44, 0, 0}; memcpy(fx + 7, nothing, 6); VirtualProtect(fx + 7, 6, wfx, &wfx); FlushInstructionCache(GetCurrentProcess(), fx, 16);      // "not without graphics" is taken out
    on = true; note("the helper for running without graphics is on"); return 0;
}
extern "C" __declspec(dllexport) int no_graphics_count(void *) { char b[80]; snprintf(b, sizeof b, "missing pictures, effects and sounds dealt with: %ld", used); note(b); return 0; }
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
