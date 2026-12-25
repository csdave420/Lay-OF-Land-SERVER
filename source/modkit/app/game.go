package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"sync"
	"time"
)

// Where things are inside the game's folder.
const (
	exeName    = "LayOfTheLand-Win64-Shipping.exe"
	knownBuild = "44ab9737-a5f5000" // the version the built-in item list was made from
	knownName  = "22 December 2026"
	helperName = "LOTLModKit"
	fixName    = "ProcessLocalScriptFunction.lua"
	loaderURL  = "https://github.com/UE4SS-RE/RE-UE4SS/releases/tag/v4.0.0"
)

type Game struct{ Root string } // ...\steamapps\common\Lay of the Land

func (g Game) bin() string     { return filepath.Join(g.Root, "LayOfTheLand", "Binaries", "Win64") }
func (g Game) exe() string     { return filepath.Join(g.bin(), exeName) }
func (g Game) loader() string  { return filepath.Join(g.bin(), "ue4ss") }
func (g Game) mods() string    { return filepath.Join(g.loader(), "Mods") }
func (g Game) paks() string    { return filepath.Join(g.Root, "LayOfTheLand", "Content", "Paks") }
func (g Game) log() string     { return filepath.Join(g.loader(), "UE4SS.log") }
func (g Game) fix() string     { return filepath.Join(g.loader(), "UE4SS_Signatures", fixName) }
func (g Game) io() string      { return filepath.Join(g.mods(), helperName, "io") }
func (g Game) backups() string { return filepath.Join(g.loader(), "ModKitBackups") }
func (g Game) valid() bool     { return g.Root != "" && isFile(g.exe()) }

func isFile(p string) bool { s, e := os.Stat(p); return e == nil && s.Mode().IsRegular() }
func isDir(p string) bool  { s, e := os.Stat(p); return e == nil && s.IsDir() }

// asGame accepts any folder inside or above the game and finds the game's own folder.
func asGame(p string) (Game, bool) {
	p = filepath.Clean(strings.Trim(strings.TrimSpace(p), `"`))
	if p == "." || p == "" {
		return Game{}, false
	}
	for q := p; ; q = filepath.Dir(q) {
		if g := (Game{q}); g.valid() {
			return g, true
		}
		if g := (Game{filepath.Join(q, "steamapps", "common", "Lay of the Land")}); g.valid() {
			return g, true
		}
		if filepath.Dir(q) == q {
			return Game{}, false
		}
	}
}

var libPath = regexp.MustCompile(`"path"\s+"([^"]+)"`)

func findGame(saved string) (Game, bool) {
	try := []string{saved}
	if e, err := os.Executable(); err == nil {
		try = append(try, filepath.Dir(e))
	}
	steam := append(steamFolders(), `C:\Program Files (x86)\Steam`)
	for _, s := range steam {
		try = append(try, s)
		if d, err := os.ReadFile(filepath.Join(s, "steamapps", "libraryfolders.vdf")); err == nil {
			for _, m := range libPath.FindAllSubmatch(d, -1) {
				try = append(try, strings.ReplaceAll(string(m[1]), `\\`, `\`))
			}
		}
	}
	for _, p := range try {
		if p != "" {
			if g, ok := asGame(p); ok {
				return g, true
			}
		}
	}
	return Game{}, false
}

// build tells game versions apart by the stamp the compiler leaves in the exe.
func (g Game) build() string {
	f, err := os.Open(g.exe())
	if err != nil {
		return ""
	}
	defer f.Close()
	h := make([]byte, 4096)
	if n, _ := f.ReadAt(h, 0); n < 1024 {
		return ""
	}
	pe := int(binary.LittleEndian.Uint32(h[0x3c:]))
	if pe < 0 || pe > 3900 || string(h[pe:pe+4]) != "PE\x00\x00" {
		return ""
	}
	return fmt.Sprintf("%08x-%x", binary.LittleEndian.Uint32(h[pe+8:]), binary.LittleEndian.Uint32(h[pe+24+56:]))
}

// fixFits looks for the byte pattern of the crash fix in the game. It has to be there exactly once.
var fitMu sync.Mutex
var fitCache = map[string]bool{}

func (g Game) fixFits() bool {
	st, err := os.Stat(g.exe())
	if err != nil {
		return false
	}
	key := fmt.Sprint(g.exe(), st.Size(), st.ModTime().UnixNano())
	fitMu.Lock()
	defer fitMu.Unlock()
	if v, ok := fitCache[key]; ok {
		return v
	}
	d, err := os.ReadFile(g.exe())
	if err != nil {
		return false
	}
	m := regexp.MustCompile(`return "([0-9A-F? ]+)"`).FindSubmatch(fixFile)
	n := 0
	if m != nil {
		var pat []int
		for _, s := range strings.Fields(string(m[1])) {
			v := -1
			if s != "??" {
				fmt.Sscanf(s, "%X", &v)
			}
			pat = append(pat, v)
		}
		head := []byte{}
		for _, v := range pat {
			if v < 0 {
				break
			}
			head = append(head, byte(v))
		}
		for i := 0; ; i++ {
			j := bytes.Index(d[i:], head)
			if j < 0 {
				break
			}
			i += j
			hit := i+len(pat) <= len(d)
			for k := len(head); hit && k < len(pat); k++ {
				hit = pat[k] < 0 || int(d[i+k]) == pat[k]
			}
			if hit {
				n++
			}
		}
	}
	fitCache[key] = n == 1
	return n == 1
}

var loaderVersion = regexp.MustCompile(`UE4SS - (v[0-9][^\s]*)`)

func (g Game) loaderInfo() map[string]any {
	dll, off := isFile(filepath.Join(g.bin(), "dwmapi.dll")), isFile(filepath.Join(g.bin(), "dwmapi.dll.off"))
	core := isFile(filepath.Join(g.loader(), "UE4SS.dll"))
	v := ""
	if f, err := os.Open(g.log()); err == nil {
		h := make([]byte, 2048)
		n, _ := f.Read(h)
		f.Close()
		if m := loaderVersion.FindSubmatch(h[:n]); m != nil {
			v = string(m[1])
		}
	}
	return map[string]any{"installed": core && (dll || off), "off": core && off && !dll, "version": v, "url": loaderURL}
}

func (g Game) setModsOff(off bool) error {
	a, b := filepath.Join(g.bin(), "dwmapi.dll"), filepath.Join(g.bin(), "dwmapi.dll.off")
	if !off {
		a, b = b, a
	}
	if !isFile(a) {
		if isFile(b) {
			return nil
		}
		return errors.New("the mod loader is not installed")
	}
	if isFile(b) { // both there: keep the one in use
		os.Remove(b)
	}
	return friendly(os.Rename(a, b))
}

func (g Game) installFix() error {
	if !isDir(g.loader()) {
		return errors.New("install the mod loader first")
	}
	return writeFile(g.fix(), fixFile)
}

func (g Game) installHelper() error {
	if !isDir(g.mods()) {
		return errors.New("install the mod loader first")
	}
	d := filepath.Join(g.mods(), helperName)
	if err := os.MkdirAll(g.io(), 0o755); err != nil {
		return friendly(err)
	}
	for _, f := range []struct {
		p string
		d []byte
	}{{"Scripts/main.lua", helperLua}, {"Scripts/lotl.lua", lotlLua}, {"io/about.txt", []byte("The Mod Kit and the game leave messages for each other here.\r\n")}, {"enabled.txt", []byte{}}} {
		if err := writeFile(filepath.Join(d, filepath.FromSlash(f.p)), f.d); err != nil {
			return err
		}
	}
	return nil
}

func (g Game) helperInfo() map[string]any {
	d := filepath.Join(g.mods(), helperName)
	a, e1 := os.ReadFile(filepath.Join(d, "Scripts", "main.lua"))
	b, _ := os.ReadFile(filepath.Join(d, "Scripts", "lotl.lua"))
	return map[string]any{"installed": e1 == nil && isFile(filepath.Join(d, "enabled.txt")), "current": bytes.Equal(a, helperLua) && bytes.Equal(b, lotlLua)}
}

// link says whether the helper inside the game is answering.
func (g Game) link() map[string]any {
	r := map[string]any{"on": false}
	p := filepath.Join(g.io(), "status.txt")
	st, err := os.Stat(p)
	if err != nil || time.Since(st.ModTime()) > 6*time.Second || time.Since(st.ModTime()) < -time.Minute {
		return r
	}
	d, err := os.ReadFile(p)
	if err != nil {
		return r
	}
	r["on"] = true
	for _, l := range strings.Split(string(d), "\n") {
		if k, v, ok := strings.Cut(strings.TrimRight(l, "\r"), "="); ok && k != "beat" {
			r[k] = v
		}
	}
	return r
}

// ---- files

// writeFile replaces a file in one step, so the game never reads half of one.
func writeFile(p string, d []byte) error {
	if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
		return friendly(err)
	}
	if old, err := os.ReadFile(p); err == nil && bytes.Equal(old, d) {
		return nil
	}
	t := p + ".tmp"
	if err := os.WriteFile(t, d, 0o644); err != nil {
		os.Remove(t)
		return friendly(err)
	}
	var err error
	for i := 0; i < 20; i++ { // the game may be reading the old one right now
		if err = os.Rename(t, p); err == nil {
			return nil
		}
		time.Sleep(25 * time.Millisecond)
	}
	os.Remove(t)
	return friendly(err)
}

func friendly(err error) error {
	switch {
	case err == nil:
		return nil
	case errors.Is(err, os.ErrPermission):
		return errors.New("Windows didn't allow this. If the game is running, close it and try again. If that doesn't help, start the Mod Kit as administrator once")
	case errors.Is(err, os.ErrNotExist):
		return errors.New("a file or folder is missing: " + err.Error())
	}
	return err
}
