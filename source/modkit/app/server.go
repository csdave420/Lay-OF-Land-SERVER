package main

import (
	"bytes"
	"crypto/rand"
	"crypto/subtle"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"sync"
	"sync/atomic"
	"time"
)

type App struct {
	mu     sync.Mutex // one change at a time
	game   Game
	conf   Conf
	host   string // 127.0.0.1:port, the only address we answer to
	token  string
	plans  map[string]*Plan
	subs   map[chan []byte]bool
	subMu  sync.Mutex
	liveMu sync.Mutex  // one question to the game at a time
	viewed atomic.Bool // a window has been open
	quit   chan struct{}
}
type Conf struct {
	Game   string `json:"game"`
	Author string `json:"author"`
}

func confFile() string {
	d, err := os.UserConfigDir()
	if err != nil {
		d = "."
	}
	return filepath.Join(d, "LOTLModKit", "settings.json")
}
func newApp() *App {
	a := &App{plans: map[string]*Plan{}, subs: map[chan []byte]bool{}, quit: make(chan struct{})}
	if d, err := os.ReadFile(confFile()); err == nil {
		json.Unmarshal(d, &a.conf)
	}
	if g, ok := findGame(a.conf.Game); ok {
		a.game = g
	}
	a.token = random()
	return a
}
func (a *App) save() {
	if d, err := json.MarshalIndent(a.conf, "", "  "); err == nil {
		writeFile(confFile(), d)
	}
}
func random() string { b := make([]byte, 16); rand.Read(b); return hex.EncodeToString(b) }

// guard keeps web pages out: only our own window has the cookie, and requests from other sites are refused.
func (a *App) guard(h http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Host != a.host {
			http.Error(w, "not here", http.StatusMisdirectedRequest)
			return
		}
		w.Header().Set("Content-Security-Policy", "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; frame-ancestors 'none'; form-action 'none'; base-uri 'none'")
		w.Header().Set("X-Content-Type-Options", "nosniff")
		w.Header().Set("Referrer-Policy", "no-referrer")
		w.Header().Set("Cache-Control", "no-store")
		if t := r.URL.Query().Get("t"); t != "" && r.URL.Path == "/" {
			if subtle.ConstantTimeCompare([]byte(t), []byte(a.token)) == 1 {
				http.SetCookie(w, &http.Cookie{Name: "kit", Value: a.token, Path: "/", HttpOnly: true, SameSite: http.SameSiteStrictMode})
				// not a redirect: browsers hold back a Strict cookie on a redirect that began outside the site
				w.Header().Set("Content-Type", "text/html; charset=utf-8")
				io.WriteString(w, `<!doctype html><meta http-equiv="refresh" content="0;url=/"><title>LOTL Mod Kit</title><link rel="icon" href="data:,">`)
				return
			}
		}
		c, err := r.Cookie("kit")
		if err != nil || subtle.ConstantTimeCompare([]byte(c.Value), []byte(a.token)) != 1 {
			http.Error(w, "Open the Mod Kit with LOTLModKit.exe.", http.StatusForbidden)
			return
		}
		if r.Method != "GET" && (r.Header.Get("Origin") != "http://"+a.host || r.Header.Get("X-Kit") != "1") {
			http.Error(w, "not allowed", http.StatusForbidden)
			return
		}
		h.ServeHTTP(w, r)
	})
}

type problem struct {
	code int
	msg  string
}

func (p problem) Error() string { return p.msg }

func reply(w http.ResponseWriter, v any, err error) {
	w.Header().Set("Content-Type", "application/json; charset=utf-8")
	if err != nil {
		code := http.StatusBadRequest
		var p problem
		if errors.As(err, &p) {
			code = p.code
		}
		w.WriteHeader(code)
		v = map[string]any{"error": err.Error()}
	}
	if v == nil {
		v = map[string]any{"ok": true}
	}
	json.NewEncoder(w).Encode(v)
}

func (a *App) routes() http.Handler {
	m := http.NewServeMux()
	ui, _ := fs.Sub(uiFS, "ui")
	m.Handle("GET /", http.FileServerFS(ui))
	do := func(pat string, needGame bool, fn func(r *http.Request) (any, error)) {
		m.HandleFunc(pat, func(w http.ResponseWriter, r *http.Request) {
			if r.Method != "GET" {
				r.Body = http.MaxBytesReader(w, r.Body, 1<<30)
			}
			a.mu.Lock()
			defer a.mu.Unlock()
			if needGame && !a.game.valid() {
				reply(w, nil, errors.New("find the game first, on the page \"Set up\""))
				return
			}
			v, err := fn(r)
			reply(w, v, err)
			if r.Method != "GET" {
				a.push("state", a.state())
			}
		})
	}
	body := func(r *http.Request, v any) error {
		if err := json.NewDecoder(r.Body).Decode(v); err != nil {
			return errors.New("the request can't be read")
		}
		return nil
	}
	do("GET /api/state", false, func(r *http.Request) (any, error) { return a.state(), nil })
	do("GET /api/catalog", false, func(r *http.Request) (any, error) {
		c, from := a.game.catalog()
		if from != "game" {
			return map[string]any{"from": from, "data": json.RawMessage(catalogJSON)}, nil
		}
		return map[string]any{"from": from, "data": c}, nil
	})
	m.HandleFunc("GET /api/reference", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Write(referenceJSON)
	})
	do("GET /api/helper", false, func(r *http.Request) (any, error) { return map[string]string{"lua": string(lotlLua)}, nil })
	do("GET /api/log", false, func(r *http.Request) (any, error) {
		d, _ := os.ReadFile(a.game.log())
		if len(d) > 400000 {
			d = d[len(d)-400000:]
			if i := bytes.IndexByte(d, '\n'); i >= 0 {
				d = d[i+1:]
			}
		}
		return parseLog(string(d)), nil
	})
	// setting up
	do("POST /api/setup/game", false, func(r *http.Request) (any, error) {
		var q struct{ Path string }
		if err := body(r, &q); err != nil {
			return nil, err
		}
		g, ok := asGame(q.Path)
		if !ok {
			return nil, errors.New("Lay of the Land is not in that folder. In Steam, right-click the game, then Manage, then Browse local files, and copy the folder's address")
		}
		a.game, a.conf.Game = g, g.Root
		a.save()
		return nil, nil
	})
	do("POST /api/setup/fix", true, func(r *http.Request) (any, error) { return nil, a.game.installFix() })
	do("POST /api/setup/helper", true, func(r *http.Request) (any, error) {
		if err := a.game.installHelper(); err != nil {
			return nil, err
		}
		if a.game.build() != knownBuild {
			return nil, a.game.askCatalog()
		}
		return nil, nil
	})
	do("POST /api/setup/off", true, func(r *http.Request) (any, error) {
		var q struct{ Off bool }
		if err := body(r, &q); err != nil {
			return nil, err
		}
		return nil, a.game.setModsOff(q.Off)
	})
	do("POST /api/setup/list", true, func(r *http.Request) (any, error) { return nil, a.game.askCatalog() })
	// mods
	do("POST /api/mods", true, func(r *http.Request) (any, error) {
		var q struct{ Name, Author, Template, Key string }
		if err := body(r, &q); err != nil {
			return nil, err
		}
		if !isDir(a.game.mods()) {
			return nil, errors.New("install the mod loader first, on the page \"Set up\"")
		}
		id, err := a.game.create(q.Name, q.Author, q.Template, q.Key)
		if err == nil {
			a.conf.Author = strings.TrimSpace(q.Author)
			a.save()
		}
		return map[string]any{"id": id}, err
	})
	do("GET /api/mods/{id}", true, func(r *http.Request) (any, error) {
		id := r.PathValue("id")
		p, err := a.game.mod(id)
		if err != nil {
			return nil, err
		}
		fs, err := a.game.files(id)
		i, e2 := readInfo(p)
		if e2 != nil {
			i = nil
		}
		return map[string]any{"id": id, "info": i, "files": fs}, err
	})
	do("PUT /api/mods/{id}/info", true, func(r *http.Request) (any, error) {
		var q Info
		if err := body(r, &q); err != nil {
			return nil, err
		}
		p, err := a.game.mod(r.PathValue("id"))
		if err != nil {
			return nil, err
		}
		i, err := readInfo(p)
		if err != nil {
			return nil, errors.New("this mod was not made with the Mod Kit")
		}
		if n := strings.Join(strings.Fields(q.Name), " "); n != "" && len(n) <= 60 {
			i.Name = n
		}
		i.Author, i.Version, i.About = clip(q.Author, 60), clip(q.Version, 20), clip(q.About, 2000)
		return nil, writeInfo(p, i)
	})
	do("PUT /api/mods/{id}/changes", true, func(r *http.Request) (any, error) {
		var q []Change
		if err := body(r, &q); err != nil {
			return nil, err
		}
		p, err := a.game.mod(r.PathValue("id"))
		if err != nil {
			return nil, err
		}
		i, err := readInfo(p)
		if err != nil || i.Kind != "tweaks" {
			return nil, errors.New("this mod has no list of changes")
		}
		i.Changes = q
		return nil, a.game.saveChanges(p, i)
	})
	do("POST /api/mods/{id}/on", true, func(r *http.Request) (any, error) {
		var q struct{ On bool }
		if err := body(r, &q); err != nil {
			return nil, err
		}
		return nil, a.game.setOn(r.PathValue("id"), q.On)
	})
	do("POST /api/mods/{id}/helper", true, func(r *http.Request) (any, error) { return nil, a.game.updateHelper(r.PathValue("id")) })
	do("POST /api/mods/{id}/remove", true, func(r *http.Request) (any, error) {
		to, err := a.game.retire(r.PathValue("id"))
		return map[string]any{"to": to}, err
	})
	do("POST /api/mods/{id}/folder", true, func(r *http.Request) (any, error) {
		p, err := a.game.mod(r.PathValue("id"))
		if err != nil {
			return nil, err
		}
		return nil, openFolder(p)
	})
	do("POST /api/mods/{id}/reload", true, func(r *http.Request) (any, error) {
		id := r.PathValue("id")
		if _, err := a.game.mod(id); err != nil {
			return nil, err
		}
		if a.game.link()["on"] != true {
			return nil, errors.New("the game is not connected")
		}
		if !a.game.started()[id] {
			return nil, errors.New("the game started without this mod. Restart the game to load it")
		}
		return nil, writeFile(filepath.Join(a.game.io(), "reload.txt"), []byte(id))
	})
	do("GET /api/mods/{id}/file", true, func(r *http.Request) (any, error) {
		f, err := a.game.file(r.PathValue("id"), r.URL.Query().Get("path"))
		if err != nil {
			return nil, err
		}
		d, err := os.ReadFile(f)
		if err != nil {
			return nil, friendly(err)
		}
		return map[string]any{"text": string(d), "stamp": stamp(f)}, nil
	})
	do("PUT /api/mods/{id}/file", true, func(r *http.Request) (any, error) {
		var q struct{ Path, Text, Stamp string }
		if err := body(r, &q); err != nil {
			return nil, err
		}
		f, err := a.game.file(r.PathValue("id"), q.Path)
		if err != nil {
			return nil, err
		}
		if !strings.HasPrefix(q.Path, "Scripts/") || !strings.HasSuffix(q.Path, ".lua") {
			return nil, errors.New("only scripts can be changed here")
		}
		if s := stamp(f); s != q.Stamp {
			return nil, problem{http.StatusConflict, "another program changed this file since you opened it"}
		}
		if err := writeFile(f, []byte(q.Text)); err != nil {
			return nil, err
		}
		return map[string]any{"stamp": stamp(f)}, nil
	})
	do("GET /api/paks", true, func(r *http.Request) (any, error) { return a.game.pakList(), nil })
	do("POST /api/paks/on", true, func(r *http.Request) (any, error) {
		var q struct {
			ID string
			On bool
		}
		if err := body(r, &q); err != nil {
			return nil, err
		}
		return nil, a.game.setPak(q.ID, q.On)
	})
	m.HandleFunc("GET /api/mods/{id}/zip", func(w http.ResponseWriter, r *http.Request) {
		a.mu.Lock()
		d, n, err := a.game.export(r.PathValue("id"))
		a.mu.Unlock()
		if err != nil {
			reply(w, nil, err)
			return
		}
		w.Header().Set("Content-Type", "application/zip")
		w.Header().Set("Content-Disposition", `attachment; filename="`+n+`"`)
		w.Write(d)
	})
	do("POST /api/zip", true, func(r *http.Request) (any, error) {
		d, err := io.ReadAll(r.Body)
		if err != nil {
			return nil, errors.New("this file is too large")
		}
		p, err := a.game.plan(d, r.URL.Query().Get("name"))
		if err != nil {
			return nil, err
		}
		id := random()
		a.plans = map[string]*Plan{id: p} // only the last one can be installed
		return map[string]any{"id": id, "plan": p}, nil
	})
	do("POST /api/zip/{id}", true, func(r *http.Request) (any, error) {
		p := a.plans[r.PathValue("id")]
		if p == nil {
			return nil, errors.New("choose the file again")
		}
		a.plans = map[string]*Plan{}
		return nil, a.game.install(p)
	})
	// the running game
	m.HandleFunc("POST /api/live", func(w http.ResponseWriter, r *http.Request) {
		var q struct{ Code string }
		if err := body(r, &q); err != nil {
			reply(w, nil, err)
			return
		}
		v, err := a.run(q.Code)
		reply(w, v, err)
	})
	do("POST /api/link", false, func(r *http.Request) (any, error) {
		var q struct{ URL string }
		if err := body(r, &q); err != nil {
			return nil, err
		}
		if q.URL != loaderURL && q.URL != "https://docs.ue4ss.com/" && !strings.HasPrefix(q.URL, "https://github.com/csdave420/Lay-OF-Land-SERVER") {
			return nil, errors.New("unknown page")
		}
		return nil, openLink(q.URL)
	})
	m.HandleFunc("GET /api/events", a.events)
	return a.guard(m)
}

func clip(s string, n int) string {
	s = strings.TrimSpace(s)
	if r := []rune(s); len(r) > n {
		s = string(r[:n])
	}
	return s
}
func stamp(f string) string {
	s, err := os.Stat(f)
	if err != nil {
		return "new"
	}
	return fmt.Sprintf("%d-%d", s.ModTime().UnixNano(), s.Size())
}

// run hands Lua code to the helper in the game and waits for its answer.
func (a *App) run(code string) (any, error) {
	a.mu.Lock()
	g := a.game
	a.mu.Unlock()
	if !g.valid() || g.link()["on"] != true {
		return nil, errors.New("the game is not connected. Start it, and check on the page \"Set up\" that the helper is installed")
	}
	if len(code) > 100000 {
		return nil, errors.New("that is too long")
	}
	a.liveMu.Lock()
	defer a.liveMu.Unlock()
	id := random()
	out := filepath.Join(g.io(), "out_"+id+".txt")
	in := filepath.Join(g.io(), "run.lua")
	for i := 0; isFile(in) && i < 40; i++ { // the one before is still waiting
		time.Sleep(50 * time.Millisecond)
	}
	if err := writeFile(in, []byte("-- "+id+"\n"+code)); err != nil {
		return nil, err
	}
	for i := 0; i < 120; i++ {
		time.Sleep(50 * time.Millisecond)
		if d, err := os.ReadFile(out); err == nil {
			os.Remove(out)
			st, text, _ := strings.Cut(string(d), "\n")
			return map[string]any{"ok": st == "ok", "text": text}, nil
		}
	}
	os.Remove(in)
	return nil, errors.New("the game did not answer. It may be paused, loading, or out of focus")
}

func (a *App) state() map[string]any {
	g := a.game
	s := map[string]any{"version": version, "author": a.conf.Author, "game": map[string]any{"found": g.valid(), "path": g.Root}}
	if !g.valid() {
		return s
	}
	b := g.build()
	run := gameRunning()
	link := g.link()
	if link["on"] == true {
		run = true
	}
	_, from := g.catalog()
	s["game"] = map[string]any{"found": true, "path": g.Root, "known": b == knownBuild, "knownName": knownName, "list": from}
	l := g.loaderInfo()
	s["loader"] = l
	have, _ := os.ReadFile(g.fix())
	s["fix"] = map[string]any{"installed": bytes.Equal(bytes.ReplaceAll(have, []byte("\r\n"), []byte("\n")), bytes.ReplaceAll(fixFile, []byte("\r\n"), []byte("\n"))), "fits": g.fixFits()}
	s["helper"] = g.helperInfo()
	s["running"], s["link"] = run, link
	s["mods"] = g.list(run)
	s["paks"] = g.pakList()
	return s
}

// ---- the log

type Line struct {
	T    string `json:"t"`
	Mod  string `json:"mod"`
	Text string `json:"text"`
	Bad  bool   `json:"bad"`
}

var logLine = regexp.MustCompile(`^\[\d{4}-\d\d-\d\d (\d\d:\d\d:\d\d)[.\d]*\] ?(.*)$`)
var logMod = regexp.MustCompile(`^\[Lua\] \[([^\]]{1,60})\] ?(.*)$`)
var logBad = regexp.MustCompile(`(?i)\berror\b|\bproblems?:|stack traceback`)

func parseLog(s string) []Line {
	out := []Line{}
	for _, l := range strings.Split(strings.ReplaceAll(s, "\r", ""), "\n") {
		if l == "" {
			continue
		}
		if m := logLine.FindStringSubmatch(l); m != nil {
			x := Line{T: m[1], Text: m[2]}
			if n := logMod.FindStringSubmatch(m[2]); n != nil {
				x.Mod, x.Text = n[1], n[2]
			}
			x.Bad = logBad.MatchString(x.Text) && (x.Mod != "" || strings.HasPrefix(x.Text, "Error") || strings.Contains(x.Text, "[Lua]"))
			out = append(out, x)
		} else if n := len(out); n > 0 && len(out[n-1].Text) < 4000 {
			out[n-1].Text += "\n" + l
		}
	}
	return out
}

// ---- keeping the window up to date

func (a *App) push(kind string, v any) {
	d, err := json.Marshal(v)
	if err != nil {
		return
	}
	msg := []byte("event: " + kind + "\ndata: " + string(d) + "\n\n")
	a.subMu.Lock()
	defer a.subMu.Unlock()
	for c := range a.subs {
		select {
		case c <- msg:
		default:
		}
	}
}
func (a *App) events(w http.ResponseWriter, r *http.Request) {
	f, ok := w.(http.Flusher)
	if !ok {
		return
	}
	w.Header().Set("Content-Type", "text/event-stream")
	c := make(chan []byte, 64)
	a.subMu.Lock()
	a.subs[c] = true
	a.subMu.Unlock()
	a.viewed.Store(true)
	defer func() { a.subMu.Lock(); delete(a.subs, c); a.subMu.Unlock() }()
	io.WriteString(w, ": hello\n\n")
	f.Flush()
	t := time.NewTicker(10 * time.Second)
	defer t.Stop()
	for {
		select {
		case <-r.Context().Done():
			return
		case <-a.quit:
			return
		case m := <-c:
			if _, err := w.Write(m); err != nil {
				return
			}
		case <-t.C:
			if _, err := io.WriteString(w, ": still here\n\n"); err != nil {
				return
			}
		}
		f.Flush()
	}
}

// watch notices what the game and other programs change, and ends the Mod Kit when its window is closed.
func (a *App) watch() {
	var last []byte
	var at int64
	logPath, alone := "", 0
	for {
		time.Sleep(700 * time.Millisecond)
		a.subMu.Lock()
		n := len(a.subs)
		a.subMu.Unlock()
		if n == 0 {
			if alone++; a.viewed.Load() && alone > 14 {
				close(a.quit)
				return
			}
			continue
		}
		alone = 0
		a.mu.Lock()
		s := a.state()
		p := a.game.log()
		a.mu.Unlock()
		if d, err := json.Marshal(s); err == nil && !bytes.Equal(d, last) {
			last = d
			a.push("state", s)
		}
		st, err := os.Stat(p)
		if err != nil {
			continue
		}
		if p != logPath {
			logPath, at = p, st.Size()
			continue
		}
		if st.Size() < at { // the game started again
			at = 0
			a.push("newlog", true)
		}
		if st.Size() > at {
			if f, err := os.Open(p); err == nil {
				b := make([]byte, min(st.Size()-at, 200000))
				k, _ := f.ReadAt(b, at)
				f.Close()
				b = b[:k]
				if i := bytes.LastIndexByte(b, '\n'); i >= 0 {
					at += int64(i + 1)
					a.push("log", parseLog(string(b[:i+1])))
				}
			}
		}
	}
}
