// ---------------------------------------------------------------- the world itself, kept by the server and sent to players who do not have it
// The first player's PC saves its world and sends the saved files to the server as one package. A player without the world
// downloads that package, gets it as a new world in the game's own list, and joins. Changes made since then come from the server
// as always. Existing worlds are never touched. Package: "LOTLWORLD1", number of files, then name, size and content of each.
// Messages (kind WORLD), client -> server: q = what do you have, g = send from this position, u = here comes the world, x = cannot, d = data
//                            server -> client: i = information, d = data, w = please give me the world, k = go ahead, n = no, f = got it all
static const char WC_MAGIC[] = "LOTLWORLD1"; static const uint64_t WC_MAX = 4ull << 30; static const size_t WC_CHUNK = 32 * 1024;
static void put64(std::string &s, uint64_t v) { put32(s, (uint32_t)(v >> 32)); put32(s, (uint32_t)v); }
static uint64_t get64(const std::string &s, size_t o) { return (uint64_t)get32(s, o) << 32 | get32(s, o + 4); }
static std::string wc_hex(const std::string &s) { std::string o; char b[3]; for (unsigned char c : s) { snprintf(b, 3, "%02x", c); o += b; } return o; }
static std::string wc_mb(uint64_t n) { char b[32]; snprintf(b, sizeof b, "%.0f MB", n / 1048576.0 + 0.49); return b; }
static bool wc_device(std::string u) { for (char &c : u) if (c >= 'a' && c <= 'z') c -= 32; return u == "CON" || u == "PRN" || u == "AUX" || u == "NUL" || (u.size() == 4 && (!u.compare(0, 3, "COM") || !u.compare(0, 3, "LPT")) && u[3] >= '0' && u[3] <= '9'); }      // names Windows keeps for itself
// Names come from another PC: only "Name.dat" or "Folder/Name.dat", nothing that could lead out of the world's folder.
static bool wc_name_ok(const std::string &n) {
    if (n.size() < 5 || n.size() > 80 || n.compare(n.size() - 4, 4, ".dat")) return false; std::string s = n.substr(0, n.size() - 4); size_t sl = s.find('/'); if (sl != std::string::npos && s.find('/', sl + 1) != std::string::npos) return false;
    for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '=' || c == '-' || c == ' ' || c == '/')) return false;
    std::vector<std::string> part; if (sl == std::string::npos) part = {s}; else part = {s.substr(0, sl), s.substr(sl + 1)};
    for (auto &p : part) if (p.empty() || p[0] == ' ' || p.back() == ' ' || wc_device(p)) return false;
    return part.size() == 1 || part[0] != "CustomPrefabs";       // a player's own building templates stay private
}
#ifdef _WIN32
static bool wc_seek(FILE *f, uint64_t p) { return _fseeki64(f, (long long)p, SEEK_SET) == 0; }
// Checks a finished package without unpacking it. For each file: name, position, size.
struct WcFile { std::string name; uint64_t at, size; };
static bool wc_index(FILE *f, uint64_t total, std::vector<WcFile> &out, std::string &err) {
    err = "the package is damaged"; char m[14]; if (!wc_seek(f, 0) || fread(m, 1, 14, f) != 14 || memcmp(m, WC_MAGIC, 10)) return false; uint32_t n = get32(std::string(m, 14), 10); if (!n || n > 20000) return false; uint64_t p = 14; bool main = false;
    for (uint32_t i = 0; i < n; i++) {
        unsigned char b[2]; char nm[80], z[8]; if (!wc_seek(f, p) || fread(b, 1, 2, f) != 2) return false; size_t l = (size_t)b[0] << 8 | b[1]; if (l > 80 || fread(nm, 1, l, f) != l || fread(z, 1, 8, f) != 8) return false; std::string name(nm, l); uint64_t s = get64(std::string(z, 8), 0);
        if (!wc_name_ok(name)) { err = "the package contains a file name that is not allowed"; return false; } p += 10 + l; if (s > total || p + s > total) return false;
        if (name == "World.dat") { unsigned char g[4]; if (s < 32 || fread(g, 1, 4, f) != 4 || g[0] != 0xc1 || g[1] != 0x83 || g[2] != 0x2a || g[3] != 0x9e) return false; main = true; }
        out.push_back({name, p, s}); p += s; }
    if (p != total) return false; if (!main) { err = "the package has no World.dat"; return false; } err.clear(); return true;
}
static uint64_t wc_free(const std::wstring &w) { ULARGE_INTEGER a; return GetDiskFreeSpaceExW(w.c_str(), &a, nullptr, nullptr) ? a.QuadPart : ~0ull; }
static std::wstring wc_wide(const std::string &s, UINT cp = CP_UTF8) { int n = MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w((size_t)n, 0); if (n) MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), &w[0], n); return w; }
#endif

#ifndef LOTL_SERVER
// ================================================================ the player's side
struct WInfo { bool have = false, known = false; std::string id, sha, name; int32_t seed = 0; uint32_t build = 0; uint64_t size = 0; };
static WInfo wi; static int wcAsk = 0; static double wcAt = 0; static std::string worldName;      // wcAsk: 0 ask the server first, 1 waiting for its answer, 2 join
static void show(const std::string &s, double sec = 8);
#ifdef _WIN32
static std::string wc_utf8(const std::wstring &w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s((size_t)n, 0); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
static std::wstring wc_saved() { wchar_t b[1024];
#ifdef LOTL_TEST
    if (getenv("LOTL_SAVED")) return wc_wide(getenv("LOTL_SAVED"));
#endif
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, 1024); return n && n < 1024 ? std::wstring(b, n) + L"\\LayOfTheLand\\Saved\\" : L""; }
static std::wstring wc_saves() { std::wstring s = wc_saved(); return s.empty() ? s : s + L"SaveGames\\"; }
static bool wc_exists(const std::wstring &p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static bool wc_folder_ok(const std::string &n) { if (n.empty() || n.size() > 200 || n == "." || n == ".." || n.back() == '.' || n.back() == ' ' || n[0] == ' ') return false; for (unsigned char c : n) if (c < 32 || strchr("/\\:*?\"<>|", c)) return false; return true; }

// ---------------- a small box on top of the game: the main menu has no other place for messages
static struct { std::mutex m; std::string text; double until = 0; bool run = false; } ov;
static LRESULT CALLBACK ov_proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_TIMER) {
        std::wstring t; { std::lock_guard<std::mutex> g(ov.m); if (now() < ov.until) t = wc_wide(ov.text); } HWND f = GetForegroundWindow(); DWORD pid = 0; if (f) GetWindowThreadProcessId(f, &pid); RECT r;
        if (t.empty() || pid != GetCurrentProcessId() || !GetWindowRect(f, &r)) { ShowWindow(w, SW_HIDE); return 0; }
        int wd = std::min<int>(760, (int)(r.right - r.left) - 40); SetWindowPos(w, HWND_TOPMOST, (r.left + r.right - wd) / 2, r.top + 48, wd, 84, SWP_NOACTIVATE | SWP_SHOWWINDOW); InvalidateRect(w, nullptr, TRUE); return 0;
    }
    if (m == WM_PAINT) {
        PAINTSTRUCT p; HDC h = BeginPaint(w, &p); RECT r; GetClientRect(w, &r); HBRUSH k = CreateSolidBrush(RGB(24, 28, 34)); FillRect(h, &r, k); DeleteObject(k); std::wstring t; { std::lock_guard<std::mutex> g(ov.m); t = wc_wide(ov.text); }
        static HFONT fo = CreateFontW(-19, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); HGDIOBJ old = SelectObject(h, fo); SetBkMode(h, TRANSPARENT); SetTextColor(h, RGB(240, 240, 240)); InflateRect(&r, -16, -8); RECT c = r; DrawTextW(h, t.c_str(), (int)t.size(), &c, DT_WORDBREAK | DT_CENTER | DT_CALCRECT); r.top += std::max<int>(0, (int)((r.bottom - r.top) - (c.bottom - c.top)) / 2);
        DrawTextW(h, t.c_str(), (int)t.size(), &r, DT_WORDBREAK | DT_CENTER | DT_END_ELLIPSIS); SelectObject(h, old); EndPaint(w, &p); return 0;
    }
    return DefWindowProcW(w, m, a, b);
}
static void ov_run() {
    WNDCLASSW c{}; c.lpfnWndProc = ov_proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"LOTLMultiplayerNote"; RegisterClassW(&c);
    HWND w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED, c.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, c.hInstance, nullptr); if (!w) return;
    SetLayeredWindowAttributes(w, 0, 235, LWA_ALPHA); SetTimer(w, 1, 200, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
}
static void show(const std::string &s, double sec) {
#ifdef LOTL_TEST
    game("shown\t" + s);
#endif
    std::lock_guard<std::mutex> g(ov.m); ov.text = s; ov.until = now() + sec; if (!ov.run) { ov.run = true; std::thread(ov_run).detach(); }
}

// ---------------- which server's world is in which folder: worlds.txt, "id <tab> new|joined|own <tab> folder"
static std::vector<std::string> wmap_load() { std::vector<std::string> r; std::string t = file_text("worlds.txt", 1 << 20); size_t p = 0; while (p < t.size()) { size_t e = t.find('\n', p); if (e == std::string::npos) e = t.size(); std::string l = t.substr(p, e - p); if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.size() > 34) r.push_back(l); p = e + 1; } return r; }
static std::string wmap_get(const std::string &id, std::string &state) {      // the folder, if it still exists
    std::string h = wc_hex(id); for (auto &l : wmap_load()) if (!l.compare(0, 32, h) && l[32] == '\t') { size_t t = l.find('\t', 33); if (t == std::string::npos) continue; state = l.substr(33, t - 33); std::string f = l.substr(t + 1); if (wc_folder_ok(f) && wc_exists(wc_saves() + wc_wide(f) + L"\\World.dat")) return f; } state.clear(); return "";
}
static void wmap_put(const std::string &id, const std::string &state, const std::string &folder) {
    std::string h = wc_hex(id), o; for (auto &l : wmap_load()) if (l.compare(0, 32, h)) o += l + "\r\n"; o += h + "\t" + state + "\t" + folder + "\r\n"; FILE *f = fopen((dir + "worlds.txt").c_str(), "wb"); if (f) { fwrite(o.data(), 1, o.size(), f); fclose(f); }
}

// ---------------- work that takes a moment runs beside the game
static struct { std::atomic<int> st{0}; bool ok = false, get = false; std::string err, folder, sha, id; uint64_t size = 0; } job;      // 0 idle, 1 running, 2 finished; get: unpacking a download
static bool wc_list(const std::wstring &root, std::map<std::string, std::pair<uint64_t, uint64_t>> &out) {      // name -> size, time
    auto scan = [&](const std::string &sub) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((root + wc_wide(sub.empty() ? "*" : sub + "\\*")).c_str(), &d); std::vector<std::string> dirs; if (h == INVALID_HANDLE_VALUE) return dirs;
        do { std::string n = wc_utf8(d.cFileName); if (n == "." || n == "..") continue; if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { dirs.push_back(n); continue; } std::string f = sub.empty() ? n : sub + "/" + n; if (wc_name_ok(f)) out[f] = {(uint64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow, (uint64_t)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime}; } while (FindNextFileW(h, &d)); FindClose(h); return dirs; };
    for (auto &s : scan("")) if (wc_name_ok(s + "/a.dat")) scan(s); return out.count("World.dat") != 0;
}
static bool wc_pack(const std::wstring &root, const std::string &to, std::string &sha, uint64_t &size, std::string &err) {
    std::map<std::string, std::pair<uint64_t, uint64_t>> a, b; if (!wc_list(root, a)) { err = "the saved world was not found"; return false; } if (a.size() > 20000) { err = "the world has too many files"; return false; }
    FILE *o = fopen(to.c_str(), "wb"); if (!o) { err = "the mod folder is not writable"; return false; } Sha s; size = 0; bool ok = true; auto w = [&](const void *d, size_t n) { s.add(d, n); size += n; if (ok && fwrite(d, 1, n, o) != n) { ok = false; err = "the disk is full"; } };
    std::string h = WC_MAGIC; put32(h, (uint32_t)a.size()); w(h.data(), h.size()); std::vector<char> buf(1 << 20);
    for (auto &q : a) { if (!ok) break; h.clear(); put16(h, (unsigned)q.first.size()); h += q.first; put64(h, q.second.first); w(h.data(), h.size()); std::wstring p = root + wc_wide(q.first); for (wchar_t &c : p) if (c == '/') c = '\\'; FILE *f = _wfopen(p.c_str(), L"rb"); if (!f) { ok = false; err = "changed"; break; }
        uint64_t left = q.second.first; while (left && ok) { size_t n = fread(buf.data(), 1, (size_t)std::min<uint64_t>(left, buf.size()), f); if (!n) { ok = false; err = "changed"; break; } w(buf.data(), n); left -= n; } if (ok && fgetc(f) != EOF) { ok = false; err = "changed"; } fclose(f); }
    if (fclose(o) != 0 && ok) { ok = false; err = "the disk is full"; } if (ok && (!wc_list(root, b) || a != b)) { ok = false; err = "changed"; } if (ok && size > WC_MAX) { ok = false; err = "the world is too large"; } sha = s.end(); if (!ok) remove(to.c_str()); return ok;
}
static void wc_wipe(const std::wstring &d) {      // only ever used on our own half-finished folder
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { std::wstring n = f.cFileName; if (n == L"." || n == L"..") continue; if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) wc_wipe(d + L"\\" + n); else DeleteFileW((d + L"\\" + n).c_str()); } while (FindNextFileW(h, &f)); FindClose(h); } RemoveDirectoryW(d.c_str());
}
static bool wc_unpack(const std::string &from, const std::string &sha, std::string want, std::string &folder, std::string &err) {
    FILE *f = fopen(from.c_str(), "rb"); if (!f) { err = "the download is gone"; return false; } struct C { FILE *f; ~C() { fclose(f); } } c{f}; std::vector<char> buf(1 << 20); Sha s; size_t n; while ((n = fread(buf.data(), 1, buf.size(), f)) > 0) s.add(buf.data(), n); uint64_t total = s.len; if (s.end() != sha) { err = "damaged"; return false; }
    std::vector<WcFile> l; if (!wc_index(f, total, l, err)) return false; std::wstring saves = wc_saves(), tmp = wc_saved() + L"LOTLIncoming"; if (saves.empty()) { err = "the game's save folder was not found"; return false; } CreateDirectoryW(wc_saved().c_str(), nullptr); CreateDirectoryW(saves.c_str(), nullptr); if (wc_exists(tmp)) wc_wipe(tmp); if (!CreateDirectoryW(tmp.c_str(), nullptr)) { err = "the save folder is not writable"; return false; }
    for (auto &q : l) { std::wstring p = tmp + L"\\" + wc_wide(q.name); size_t sl = q.name.find('/'); if (sl != std::string::npos) { CreateDirectoryW((tmp + L"\\" + wc_wide(q.name.substr(0, sl))).c_str(), nullptr); for (wchar_t &x : p) if (x == '/') x = '\\'; }
        FILE *o = _wfopen(p.c_str(), L"wb"); bool ok = o && wc_seek(f, q.at); uint64_t left = q.size; while (ok && left) { n = fread(buf.data(), 1, (size_t)std::min<uint64_t>(left, buf.size()), f); ok = n && fwrite(buf.data(), 1, n, o) == n; left -= n; } if (o) ok = fclose(o) == 0 && ok; if (!ok) { wc_wipe(tmp); err = "the disk is full or the save folder is not writable"; return false; } }
    std::string base; for (char ch : want) base += (unsigned char)ch < 32 || strchr("/\\:*?\"<>|", ch) ? '-' : ch; while (!base.empty() && (base.back() == ' ' || base.back() == '.')) base.pop_back(); while (!base.empty() && base[0] == ' ') base.erase(0, 1); { std::wstring w = wc_wide(base); if (w.size() > 24) base = wc_utf8(w.substr(0, 24)); while (!base.empty() && base.back() == ' ') base.pop_back(); } if (!wc_folder_ok(base) || wc_device(base.substr(0, base.find('.')))) base = "Server world";
    for (int i = 0; i < 100; i++) { folder = i == 0 ? base : i == 1 ? base + " online" : base + " online " + std::to_string(i); std::wstring to = saves + wc_wide(folder); if (wc_exists(to)) continue; if (MoveFileExW(tmp.c_str(), to.c_str(), 0)) return true; if (GetLastError() == ERROR_ALREADY_EXISTS) continue; break; }      // never into a folder that exists
    wc_wipe(tmp); err = "the world could not be put into the save folder"; return false;
}

// ---------------- giving the server the world
static struct { int st = 0; FILE *f = nullptr; uint64_t sent = 0; int tries = 0; double t = 0; std::string folder; } up;      // 1 the game is saving, 2 packing, 3 offered, 4 sending, 5 sent
static void up_stop() { if (up.f) fclose(up.f); if (up.st >= 3) remove((dir + "upload.tmp").c_str()); up = {}; }
static void up_pack() { up.st = 2; std::string f = up.folder; job.get = false; job.st = 1; std::thread([f] { job.err.clear(); job.ok = wc_pack(wc_saves() + wc_wide(f) + L"\\", dir + "upload.tmp", job.sha, job.size, job.err); job.st = 2; }).detach(); }
static void up_cannot(const std::string &why) { T->send(hostAddr, pk(WORLD) + "x" + why, true); game("log\tThe server could not get a copy of this world: " + why); up_stop(); }
static void up_step(double t) {
    if (job.st == 2 && up.st != 2 && role != FETCH) { job.st = 0; if (!job.get) remove((dir + "upload.tmp").c_str()); else if (job.ok) wmap_put(job.id, "new", job.folder); }      // the player left meanwhile
    if (up.st == 2 && job.st == 2) { job.st = 0; if (job.ok) { std::string m = pk(WORLD) + "u"; put32(m, (uint32_t)worldSeedNow); put32(m, build_id()); put64(m, job.size); m += job.sha + up.folder; T->send(hostAddr, m, true); up.st = 3; up.t = t; } else if (job.err == "changed" && up.tries++ < 5) { up.t = t + 4; up.st = 6; } else up_cannot(job.err == "changed" ? "the game kept saving it" : job.err); }
    if (up.st == 6 && t > up.t) up_pack();       // the game saved again while we were reading
    if (up.st == 3 && t - up.t > 60) up_stop();
    if (up.st == 4) { char b[WC_CHUNK]; for (int i = 0; i < 48 && !tcpT.p.waiting(); i++) { size_t n = fread(b, 1, sizeof b, up.f); if (!n) { up.st = 5; up.t = t; break; } std::string m = pk(WORLD) + "d"; put64(m, up.sent); m.append(b, n); T->send(hostAddr, m, true); up.sent += n; } show("Giving the server a copy of this world: " + std::to_string(up.sent * 100 / std::max<uint64_t>(job.size, 1)) + "%", 2); }
}

// ---------------- getting the world from the server
static struct { FILE *f = nullptr; uint64_t got = 0, g0 = 0; double seen = 0, t0 = 0, again = 0; int tries = 0; std::string path; bool all = false; } dl;
static void dl_stop() { if (dl.f) fclose(dl.f); dl = {}; }
static void wc_quit(const std::string &why) { dl_stop(); if (T == &tcpT) tcpT.close(1); role = NONE; T->allow(0); game("ended\t" + why); }
static void wc_open(const std::string &folder) { dl_stop(); tcpT.close(1); role = NONE; game("open\t" + folder); }
static void wc_go() { wcAsk = 2; joinStart = now(); lastHello = 0; role = JOINING; }
static void dl_finish() { if (dl.f) fclose(dl.f); dl.f = nullptr; dl.all = true; tcpT.close(1); std::string p = dl.path, s = wi.sha, n = wi.name; job.get = true; job.id = wi.id; job.st = 1; std::thread([p, s, n] { job.err.clear(); job.folder.clear(); job.ok = wc_unpack(p, s, n, job.folder, job.err); job.st = 2; }).detach(); show("Unpacking the world...", 60); }
static void dl_ask() { std::string m = pk(WORLD) + "g"; put64(m, dl.got); T->send(hostAddr, m, true); dl.seen = now(); }
static void dl_begin() {
    if (wc_saves().empty()) { wc_quit("The game's save folder was not found"); return; } CreateDirectoryW(wc_saved().c_str(), nullptr); if (wc_free(wc_saved()) < wi.size * 2 + (64u << 20) || wc_free(wc_wide(dir, CP_ACP)) < wi.size + (64u << 20)) { wc_quit("Not enough free disk space for the server's world. It needs about " + wc_mb(wi.size * 3)); return; }
    int tries = dl.tries; dl_stop(); dl.tries = tries; std::string keep = "download_" + wc_hex(wi.sha).substr(0, 16) + ".part"; WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA((dir + "download_*.part").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do if (keep != d.cFileName) DeleteFileA((dir + d.cFileName).c_str()); while (FindNextFileA(h, &d)); FindClose(h); }
    dl.path = dir + keep; dl.f = fopen(dl.path.c_str(), "ab"); if (!dl.f) { wc_quit("The download could not be stored in the mod folder"); return; } _fseeki64(dl.f, 0, SEEK_END); dl.got = (uint64_t)_ftelli64(dl.f); if (dl.got > wi.size) { fclose(dl.f); dl.f = fopen(dl.path.c_str(), "wb"); dl.got = 0; if (!dl.f) { wc_quit("The download could not be stored in the mod folder"); return; } }
    role = FETCH; dl.g0 = dl.got; dl.t0 = dl.seen = now(); if (dl.got == wi.size) dl_finish(); else dl_ask();
}
static void wc_decide() {
    std::string st, f; bool in = worldAddr != 0; if (!wi.known) { if (in) wc_go(); else wc_quit("This server is new and has no world yet. Load the world you want to play on it, then press F8"); return; }
    if (in && worldSeedNow == wi.seed) { wc_go(); return; } f = wmap_get(wi.id, st); if (!f.empty()) { wc_open(f); return; }
    if (!wi.have) { wc_quit(in ? "The server has a different world and no copy of it to give you yet. Someone who has that world must join first" : "The server has no copy of its world yet. Someone who has the world must join once, then try again"); return; }
    dl.tries = 0; dl_begin();
}
static void wc_client(const std::string &b) {
    if (b.empty()) return; char c = b[0]; double t = now();
    if (c == 'i' && b.size() >= 66 && (role == JOINING ? wcAsk == 1 : role == FETCH)) {
        WInfo n; n.have = b[1] & 1; n.known = b[1] & 2; n.seed = (int32_t)get32(b, 2); n.build = get32(b, 6); n.size = get64(b, 10); n.id = b.substr(18, 16); n.sha = b.substr(34, 32); n.name = clean(b.substr(66), 200); if (n.size > WC_MAX) n.have = false; bool again = role == FETCH; std::string was = wi.sha; wi = n;
        if (!again) wc_decide(); else if (!wi.have) wc_quit("The server no longer has a copy of its world"); else if (was != wi.sha || !dl.f) dl_begin(); else { dl.t0 = t; dl.g0 = dl.got; dl_ask(); }
    } else if (c == 'n' && role == FETCH) wc_quit(clean(b.substr(1), 120));
    else if (c == 'd' && role == FETCH && dl.f && b.size() > 9 && get64(b, 1) == dl.got && dl.got + b.size() - 9 <= wi.size) {
        if (fwrite(b.data() + 9, 1, b.size() - 9, dl.f) != b.size() - 9) { wc_quit("The disk is full"); return; } dl.got += b.size() - 9; dl.seen = t; dl.tries = 0; if (dl.got == wi.size) dl_finish();
    } else if (role == GUEST && c == 'w') { if (!up.st && job.st == 0) { up.st = 1; up.t = t; game("wantcopy"); } }
    else if (role == GUEST && c == 'k' && up.st == 3) { up.f = fopen((dir + "upload.tmp").c_str(), "rb"); if (up.f) up.st = 4; else up_cannot("the package is gone"); }
    else if (role == GUEST && c == 'n' && up.st) { game("log\tThe server did not take the copy of this world: " + clean(b.substr(1), 120)); up_stop(); }
    else if (role == GUEST && c == 'f' && b.size() >= 17 && up.st >= 4 && up.sent == job.size) { wmap_put(b.substr(1, 16), "own", up.folder); up_stop(); game("log\tThe server now has a copy of this world. Players who join get it by themselves"); }
}
static bool wc_join_step(double t) {            // before joining: which world does the server have? true: go on joining
    if (!on_server() || wcAsk == 2) return true; if (!wcAsk) { wcAsk = 1; wcAt = t; T->send(hostAddr, pk(WORLD) + "q", true); } if (!tcpT.greeted) wcAt = t;
    if (t - wcAt > 4) { if (worldAddr) { wi = WInfo(); wc_go(); return true; } wc_quit("This is an older server that cannot send its world. Load your copy of the world first, then press F8"); } return false;
}
static void wc_fetch_step(double t) {
    if (dl.all) {
        if (job.st != 2) return; job.st = 0; std::string p = dl.path; if (job.ok) { remove(p.c_str()); wmap_put(wi.id, "new", job.folder); show("The world is ready", 6); wc_open(job.folder); return; }
        if (job.err == "damaged") remove(p.c_str()); wc_quit(job.err == "damaged" ? "The download was damaged. Press F8 to try again" : "The server's world could not be stored: " + job.err); return; }
    std::string e = tcpT.trouble(); if (e.empty() && dl.again <= 0 && t - dl.seen > 30) e = "stalled";
    if (!e.empty() && dl.again <= 0) { if (dl.tries++ >= 6) { wc_quit("Lost connection to the server. Press F8 to continue the download"); return; } if (dl.f) fflush(dl.f); tcpT.close(1); dl.again = t + 1 + dl.tries * 2; show("Connection lost. Trying again...", 20); }
    if (dl.again > 0) { if (t < dl.again) return; dl.again = 0; dl.seen = t; tcpT.open(); T->send(hostAddr, pk(WORLD) + "q", true); return; }
    static double shown = 0; if (t - shown > 0.5) { shown = t; double v = (dl.got - dl.g0) / std::max(t - dl.t0, 0.1); std::string s = "Getting the world \"" + wi.name + "\" from the server: " + std::to_string(dl.got * 100 / std::max<uint64_t>(wi.size, 1)) + "% of " + wc_mb(wi.size); if (t - dl.t0 > 3 && v > 1000) { int left = (int)((wi.size - dl.got) / v) + 1; s += left > 90 ? ", about " + std::to_string(left / 60 + 1) + " minutes left" : ", about " + std::to_string(left) + " seconds left"; } show(s, 5); }
}
static std::string wc_joined() {                 // for the game side: the folder of a freshly downloaded world that nobody has played in yet
    if (!on_server() || !wi.known || wi.id.empty() || worldSeedNow != wi.seed) return ""; std::string st, f = wmap_get(wi.id, st); if (f.empty() && wc_folder_ok(worldName)) wmap_put(wi.id, "own", worldName); return st == "new" ? f : "";
}
static void wc_played() { std::string st, f = wmap_get(wi.id, st); if (!f.empty()) wmap_put(wi.id, "joined", f); }
static void wc_reset() { if (role == FETCH) { dl_stop(); } if (up.st) { if (job.st == 1) up.st = 1; up_stop(); } wcAsk = 0; }
#else
static void show(const std::string &, double) {}
static void wc_client(const std::string &) {} static bool wc_join_step(double) { return true; } static void wc_fetch_step(double) {} static std::string wc_joined() { return ""; } static void wc_played() {} static void wc_reset() {} static void up_step(double) {} static void up_cannot(const std::string &) {}
#endif
#else
// ================================================================ the server's side
static struct { bool have = false; std::string id, sha, name; uint64_t size = 0; uint32_t build = 0; } cp;      // the copy this server keeps: world/copy.pack and world/copy.txt
static bool cpRenew = false; static std::set<Addr> canCopy;      // players whose mod knows about this
static struct { Addr from = 0; int st = 0; FILE *f = nullptr; uint64_t size = 0, got = 0; uint32_t build = 0; Sha h; std::string sha, name; double t = 0; int shown = 0; } up;      // 1 asked, 2 receiving
struct Feed { FILE *f; uint64_t at; std::string who; }; static std::map<Addr, Feed> feeds; static std::map<Addr, double> upTried;
static std::string cp_file(const char *n) { return dir + "world/" + n; }
static std::string wc_unhex(const std::string &s) { std::string o; for (size_t i = 0; i + 1 < s.size(); i += 2) o += (char)strtol(s.substr(i, 2).c_str(), nullptr, 16); return o; }
static void cp_store() { store(cp_file("copy.txt"), "id=" + wc_hex(cp.id) + "\r\nsha256=" + wc_hex(cp.sha) + "\r\nsize=" + std::to_string(cp.size) + "\r\nbuild=" + std::to_string(cp.build) + "\r\nname=" + cp.name + "\r\n", false); }
static void cp_load() {
    std::string t = slurp(cp_file("copy.txt")); size_t p = 0; while (p < t.size()) { size_t e = t.find('\n', p); if (e == std::string::npos) e = t.size(); std::string l = t.substr(p, e - p); p = e + 1; if (!l.empty() && l.back() == '\r') l.pop_back(); size_t q = l.find('='); if (q == std::string::npos) continue; std::string k = l.substr(0, q), v = l.substr(q + 1); if (k == "id") cp.id = wc_unhex(v); else if (k == "sha256") cp.sha = wc_unhex(v); else if (k == "size") cp.size = strtoull(v.c_str(), nullptr, 10); else if (k == "build") cp.build = (uint32_t)strtoul(v.c_str(), nullptr, 10); else if (k == "name") cp.name = v; }
    if (cp.id.size() != 16) cp.id = random_bytes(16); if (cp.sha.size() != 32) return; FILE *f = fopen(cp_file("copy.pack").c_str(), "rb"); if (!f) return; Sha s; std::vector<char> b(1 << 20); size_t n; while ((n = fread(b.data(), 1, b.size(), f)) > 0) s.add(b.data(), n); uint64_t l = s.len; fclose(f); cp.have = l == cp.size && s.end() == cp.sha; if (!cp.have) say("the stored copy of the world is damaged. The next player who has the world will be asked for a new one");
}
static std::string cp_status() { return cp.have ? "copy of the world \"" + cp.name + "\": " + wc_mb(cp.size) : "no copy of the world yet"; }
static void wc_to(Addr a, const std::string &b) { T->send(a, pk(WORLD) + b, true); }
static void wc_drop(Addr a) { auto i = feeds.find(a); if (i != feeds.end()) { fclose(i->second.f); feeds.erase(i); } }
static void up_end(const std::string &why) { if (up.f) { fclose(up.f); remove(cp_file("copy.tmp").c_str()); } if (!why.empty()) say("no copy of the world from this player: " + why); up = {}; }
static void wc_done() {
    fclose(up.f); up.f = nullptr; std::string tmp = cp_file("copy.tmp"), err; bool ok = up.h.end() == up.sha; if (!ok) err = "it arrived damaged"; FILE *f = ok ? fopen(tmp.c_str(), "rb") : nullptr; std::vector<WcFile> l; if (ok) { ok = f && wc_index(f, up.size, l, err); if (f) fclose(f); }
    while (ok && !feeds.empty()) wc_drop(feeds.begin()->first);      // they notice, and start again with the new copy
    if (ok && !MoveFileExA(tmp.c_str(), cp_file("copy.pack").c_str(), MOVEFILE_REPLACE_EXISTING)) { ok = false; err = "it could not be stored"; } if (!ok) { remove(tmp.c_str()); wc_to(up.from, "n" + err); up_end(err); return; }
    if (cp.id.size() != 16) cp.id = random_bytes(16); cp.have = true; cpRenew = false; cp.sha = up.sha; cp.size = up.size; cp.build = up.build; cp.name = up.name; cp_store(); say("got a copy of the world \"" + cp.name + "\" (" + std::to_string(l.size()) + " files, " + wc_mb(cp.size) + "). New players get it by themselves"); wc_to(up.from, "f" + cp.id); up = {};
}
static void wc_packet(Addr a, const std::string &b) {
    if (b.empty()) return; char c = b[0]; canCopy.insert(a);
    if (c == 'q') { if (haveSeed && cp.id.size() != 16) { cp.id = random_bytes(16); cp_store(); } std::string m = "i"; m += (char)((cp.have ? 1 : 0) | (haveSeed ? 2 : 0)); put32(m, (uint32_t)seed); put32(m, cp.build); put64(m, cp.size); m += cp.id.size() == 16 ? cp.id : std::string(16, 0); m += cp.sha.size() == 32 ? cp.sha : std::string(32, 0); wc_to(a, m + cp.name); }
    else if (c == 'g' && b.size() >= 9) {
        wc_drop(a); uint64_t at_ = get64(b, 1); if (!cp.have || at_ >= cp.size) { wc_to(a, "nThe server has no copy of its world right now"); return; } if (feeds.size() >= 8) { wc_to(a, "nThe server is busy sending its world to others. Try again in a minute"); return; }
        FILE *f = fopen(cp_file("copy.pack").c_str(), "rb"); if (!f || !wc_seek(f, at_)) { if (f) fclose(f); wc_to(a, "nThe server could not read its copy of the world"); return; } auto k = net.c.find(a); std::string who = k == net.c.end() ? "?" : k->second.ip; feeds[a] = {f, at_, who}; say("sending the world to " + who + (at_ ? " (continuing at " + std::to_string(at_ * 100 / cp.size) + "%)" : "")); }
    else if (up.from == a && c == 'x' && up.st == 1) up_end(clean(b.substr(1), 100));
    else if (up.from == a && c == 'u' && up.st == 1 && b.size() >= 49) {
        int32_t s = (int32_t)get32(b, 1); up.build = get32(b, 5); up.size = get64(b, 9); up.sha = b.substr(17, 32); up.name = clean(b.substr(49), 200); std::string why = s != seed ? "it is a different world" : up.size < 64 || up.size > WC_MAX ? "it is too large" : wc_free(wc_wide(dir, CP_ACP)) < up.size + (256u << 20) ? "the server's disk is almost full" : ""; if (why.empty() && !(up.f = fopen(cp_file("copy.tmp").c_str(), "wb"))) why = "the server cannot store it";
        if (!why.empty()) { wc_to(a, "n" + why); up_end(why); return; } up.st = 2; up.t = now(); wc_to(a, "k"); say("getting a copy of the world \"" + up.name + "\" (" + wc_mb(up.size) + ")"); }
    else if (up.from == a && c == 'd' && up.st == 2 && b.size() > 9) {
        size_t n = b.size() - 9; if (get64(b, 1) != up.got || up.got + n > up.size || fwrite(b.data() + 9, 1, n, up.f) != n) { wc_to(a, "nThe server could not store it"); up_end("it could not be stored"); return; } up.h.add(b.data() + 9, n); up.got += n; up.t = now(); int pc = (int)(up.got * 100 / up.size); if (pc >= up.shown + 25 && pc < 100) { up.shown = pc / 25 * 25; say("  " + std::to_string(up.shown) + "%"); } if (up.got == up.size) wc_done(); }
}
static void wc_step() {
    double t = now(); for (auto i = feeds.begin(); i != feeds.end();) { auto k = net.c.find(i->first); Feed &f = i->second; bool gone = k == net.c.end() || k->second.p.dead, all = false;
        while (!gone && !all && k->second.p.waiting() < 256 * 1024) { char b[WC_CHUNK]; size_t n = fread(b, 1, sizeof b, f.f); if (!n) { all = true; break; } std::string m = "d"; put64(m, f.at); m.append(b, n); f.at += n; wc_to(i->first, m); }
        if (gone || all) { say(all ? f.who + " has the world" : f.who + " stopped the download"); fclose(f.f); if (all) k->second.t0 = t; i = feeds.erase(i); } else ++i; }
    static double at_ = 0; if (t - at_ < 1) return; at_ = t;
    for (auto &q : net.c) if (q.second.ok && !q.second.closeAt && !peers.count(q.first) && !feeds.count(q.first) && t - q.second.t0 > 60 && !q.second.p.waiting()) q.second.closeAt = t + 0.1;      // connected, but neither playing nor downloading
    if (up.st && (!peers.count(up.from) || t - up.t > (up.st == 1 ? 400 : 60))) up_end(peers.count(up.from) ? "no answer" : "they left");
    for (auto i = canCopy.begin(); i != canCopy.end();) if (net.c.count(*i)) ++i; else i = canCopy.erase(i);
    if ((cp.have && !cpRenew) || up.st || !haveSeed) return; Addr best = 0; int id = 0; for (auto &q : peers) if (q.second.same && q.second.id != calcId && canCopy.count(q.first) && t - upTried[q.first] > (upTried[q.first] ? 600 : 0) && (!best || q.second.id == keeper || (id != keeper && q.second.id < id))) { best = q.first; id = q.second.id; }
    if (best) { upTried[best] = t; up.from = best; up.st = 1; up.t = t; say("asking " + peers[best].name + "'s game for a copy of the world, so that new players can get it from here"); wc_to(best, "w"); }
}
static void cp_renew() { if (up.st) { say("a copy is already on its way"); return; } bool any = false; for (auto &q : peers) any |= q.second.same && canCopy.count(q.first); if (!any) { say("nobody who has the world is online. The old copy stays"); return; } cpRenew = true; upTried.clear(); say("the copy of the world will be replaced by a new one"); }
#endif
