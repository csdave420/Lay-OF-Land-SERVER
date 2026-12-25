package main

import (
	"archive/zip"
	"bytes"
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func fake(t *testing.T) Game {
	g := Game{filepath.Join(t.TempDir(), "steamapps", "common", "Lay of the Land")}
	for p, d := range map[string]string{"dwmapi.dll": "x", "ue4ss/UE4SS.dll": "x", exeName: "MZ", "ue4ss/Mods/mods.txt": "ConsoleEnablerMod : 1\r\nOther : 1\r\n; Built-in keybinds, do not move up!\r\nKeybinds : 1\r\n", "ue4ss/Mods/Other/Scripts/main.lua": "-- x\nRegisterKeyBind(Key.F3, { ModifierKey.CONTROL }, f)", "ue4ss/Mods/ConsoleEnablerMod/Scripts/main.lua": ""} {
		f := filepath.Join(g.bin(), filepath.FromSlash(p))
		os.MkdirAll(filepath.Dir(f), 0o755)
		if err := os.WriteFile(f, []byte(d), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	return g
}
func mkzip(t *testing.T, files map[string]string) []byte {
	var b bytes.Buffer
	z := zip.NewWriter(&b)
	for n, d := range files {
		w, err := z.Create(n)
		if err != nil {
			t.Fatal(err)
		}
		io.WriteString(w, d)
	}
	z.Close()
	return b.Bytes()
}
func read(p string) string { d, _ := os.ReadFile(p); return string(d) }

func TestZipsThatTryToEscape(t *testing.T) {
	g := fake(t)
	for _, n := range []string{"../evil.lua", "ue4ss/Mods/X/../../../../evil.lua", "/etc/evil", `..\evil.lua`, `C:\evil.lua`, "Mods/X/Scripts/a:b.lua", "Mods/X/Scripts/./main.lua"} {
		if _, err := g.plan(mkzip(t, map[string]string{n: "x", "Mods/X/Scripts/main.lua": "x"}), "a.zip"); err == nil {
			t.Error("accepted", n)
		}
	}
	for _, n := range []string{"ue4ss/Mods/Keybinds/Scripts/main.lua", "Mods/LOTLModKit/Scripts/main.lua"} {
		if _, err := g.plan(mkzip(t, map[string]string{n: "x"}), "a.zip"); err == nil {
			t.Error("would replace", n)
		}
	}
	if _, err := g.plan([]byte("Rar!"), "a.rar"); err == nil {
		t.Error("not a zip")
	}
	if _, err := g.plan(mkzip(t, map[string]string{"holiday.jpg": "x"}), "a.zip"); err == nil {
		t.Error("no mod in it")
	}
}

func TestZipLayouts(t *testing.T) {
	for name, c := range map[string]struct {
		files map[string]string
		want  string
	}{
		"like ours":        {map[string]string{"ue4ss/Mods/A/Scripts/main.lua": "1", "ue4ss/Mods/A/enabled.txt": ""}, "ue4ss/Mods/A/Scripts/main.lua"},
		"inside the game":  {map[string]string{"LayOfTheLand/Binaries/Win64/ue4ss/Mods/A/Scripts/main.lua": "1"}, "ue4ss/Mods/A/Scripts/main.lua"},
		"only its folder":  {map[string]string{"A/Scripts/main.lua": "1", "A/Scripts/more/x.lua": "2"}, "ue4ss/Mods/A/Scripts/main.lua"},
		"no folder at all": {map[string]string{"Scripts/main.lua": "1"}, "ue4ss/Mods/A/Scripts/main.lua"},
		"backslashes":      {map[string]string{`Mods\A\Scripts\main.lua`: "1"}, "ue4ss/Mods/A/Scripts/main.lua"},
	} {
		g := fake(t)
		p, err := g.plan(mkzip(t, c.files), "A.zip")
		if err != nil {
			t.Error(name, err)
			continue
		}
		if err := g.install(p); err != nil {
			t.Error(name, err)
		}
		if read(filepath.Join(g.bin(), c.want)) != "1" || !isFile(filepath.Join(g.mods(), "A", "enabled.txt")) || !isFile(g.fix()) {
			t.Error(name, "not installed", p.files)
		}
	}
	g := fake(t)
	p, err := g.plan(mkzip(t, map[string]string{"Cool_P.pak": "1", "Cool_P.utoc": "1", "Cool_P.ucas": "1", "x/LogicMods/B.pak": "2", "readme.txt": "hi"}), "A.zip")
	if err != nil || g.install(p) != nil || !isFile(filepath.Join(g.paks(), "~mods", "Cool_P.utoc")) || !isFile(filepath.Join(g.paks(), "LogicMods", "B.pak")) || p.Skipped != 1 {
		t.Fatal("asset files", err, p)
	}
	if err := g.setPak("~mods/Cool_P", false); err != nil || !isFile(filepath.Join(g.paks(), "~mods", "Cool_P.ucas.off")) || g.pakList()[0]["on"] != false {
		t.Error("asset off", err, g.pakList())
	}
	if err := g.setPak("~mods/../../x", false); err == nil {
		t.Error("asset name escapes")
	}
}

func TestLoaderZipKeepsSettings(t *testing.T) {
	g := fake(t)
	os.WriteFile(filepath.Join(g.loader(), "UE4SS-settings.ini"), []byte("mine"), 0o644)
	p, err := g.plan(mkzip(t, map[string]string{"dwmapi.dll": "new", "ue4ss/UE4SS.dll": "new", "ue4ss/UE4SS-settings.ini": "theirs", "ue4ss/Mods/mods.txt": "theirs", "ue4ss/Mods/Keybinds/Scripts/main.lua": "new"}), "UE4SS_v4.0.0.zip")
	if err != nil || !p.Loader || g.install(p) != nil {
		t.Fatal(err)
	}
	if read(filepath.Join(g.loader(), "UE4SS-settings.ini")) != "mine" || !strings.HasPrefix(read(filepath.Join(g.mods(), "mods.txt")), "Console") || read(filepath.Join(g.bin(), "dwmapi.dll")) != "new" || !isFile(g.fix()) {
		t.Error("settings lost or loader not installed")
	}
}

func TestReplacingKeepsTheOldOne(t *testing.T) {
	g := fake(t)
	os.WriteFile(filepath.Join(g.mods(), "Other", "save.txt"), []byte("precious"), 0o644)
	p, _ := g.plan(mkzip(t, map[string]string{"Mods/Other/Scripts/main.lua": "new"}), "a.zip")
	if !p.Mods[0].Exists || g.install(p) != nil {
		t.Fatal("install")
	}
	m, _ := filepath.Glob(filepath.Join(g.backups(), "Other-*", "save.txt"))
	if len(m) != 1 || read(m[0]) != "precious" {
		t.Error("the old version is gone")
	}
}

func TestOnAndOff(t *testing.T) {
	g := fake(t)
	if err := g.setOn("Other", false); err != nil {
		t.Fatal(err)
	}
	if s := read(filepath.Join(g.mods(), "mods.txt")); s != "ConsoleEnablerMod : 1\r\nOther : 0\r\n; Built-in keybinds, do not move up!\r\nKeybinds : 1\r\n" {
		t.Errorf("%q", s)
	}
	g.setOn("Other", true)
	if !g.listed()["Other"] {
		t.Error("not on")
	}
	id, err := g.create("My  first mod!", "me", "blank", "F5")
	if err != nil || id != "MyFirstMod" {
		t.Fatal(id, err)
	}
	if err := g.setOn(id, false); err != nil || isFile(filepath.Join(g.mods(), id, "enabled.txt")) {
		t.Error("off", err)
	}
	if err := g.setOn("../../x", true); err == nil {
		t.Error("escapes")
	}
	for _, n := range []string{"", "!!!", "Keybinds", "my first mod", strings.Repeat("x", 61)} {
		if _, err := g.create(n, "", "blank", ""); err == nil {
			t.Error("accepted name", n)
		}
	}
	for _, m := range g.list(false) {
		if m["id"] == "Other" && strings.Join(m["keys"].([]string), ",") != "F3" {
			t.Error("keys", m["keys"])
		}
	}
}

func TestValuesAreChecked(t *testing.T) {
	ok := func(c Change) error { _, err := toLua(&Info{Changes: []Change{c}}); return err }
	path := "/Game/A/DA_X.DA_X"
	if err := ok(Change{Kind: "item", Path: path, Label: "X", Set: map[string]any{"AttackDamage": 5.0, "AttackSpeed": 0.2, "CanBeRepaired": true}}); err != nil {
		t.Error(err)
	}
	for n, c := range map[string]Change{
		"fraction":       {Kind: "item", Path: path, Set: map[string]any{"AttackDamage": 5.5}},
		"text":           {Kind: "item", Path: path, Set: map[string]any{"AttackDamage": "5"}},
		"range":          {Kind: "item", Path: path, Set: map[string]any{"MaxItemStack": 0.0}},
		"unknown value":  {Kind: "item", Path: path, Set: map[string]any{"Nope": 1.0}},
		"code as a name": {Kind: "item", Path: path, Set: map[string]any{"a = os.exit() --": 1.0}},
		"bad path":       {Kind: "item", Path: `/Game/x" .. evil`, Set: map[string]any{"AttackDamage": 5.0}},
		"bad kind":       {Kind: "file", Path: path},
		"chance":         {Kind: "loot", Path: path, Drops: map[string]*Drop{"5": {Chance: 2, Min: 1, Max: 1}}},
		"amount":         {Kind: "loot", Path: path, Drops: map[string]*Drop{"5": {Chance: 1, Min: 3, Max: 1}}},
		"no item":        {Kind: "recipe", Path: path, Ingredients: []Ingredient{{N: 1}}},
	} {
		if ok(c) == nil {
			t.Error("accepted:", n)
		}
	}
	s, _ := toLua(&Info{Changes: []Change{{Kind: "item", Path: path, Label: "a\" }, os.exit() --\n\\", Set: map[string]any{"AttackDamage": 5.0}}}})
	if !strings.Contains(string(s), `label = "a\034 }, os.exit() --\010\092"`) {
		t.Error(string(s))
	}
}

func TestOnlyOurWindow(t *testing.T) {
	g := fake(t)
	a := &App{game: g, plans: map[string]*Plan{}, subs: map[chan []byte]bool{}, quit: make(chan struct{}), token: "secret", host: "127.0.0.1:5"}
	h := a.routes()
	do := func(method, path, host, origin, kit, cookie string) int {
		r := httptest.NewRequest(method, path, strings.NewReader("{}"))
		r.Host = host
		if origin != "" {
			r.Header.Set("Origin", origin)
		}
		if kit != "" {
			r.Header.Set("X-Kit", kit)
		}
		if cookie != "" {
			r.AddCookie(&http.Cookie{Name: "kit", Value: cookie})
		}
		w := httptest.NewRecorder()
		h.ServeHTTP(w, r)
		return w.Code
	}
	us := "http://127.0.0.1:5"
	for n, c := range map[string]struct{ got, want int }{
		"own window":       {do("GET", "/api/state", a.host, "", "", "secret"), 200},
		"no cookie":        {do("GET", "/api/state", a.host, "", "", ""), 403},
		"wrong cookie":     {do("GET", "/api/state", a.host, "", "", "guess"), 403},
		"other host name":  {do("GET", "/api/state", "evil.example", "", "", "secret"), 421},
		"other site posts": {do("POST", "/api/setup/fix", a.host, "https://evil.example", "1", "secret"), 403},
		"plain form post":  {do("POST", "/api/setup/fix", a.host, us, "", "secret"), 403},
		"no origin":        {do("POST", "/api/setup/fix", a.host, "", "1", "secret"), 403},
		"own post":         {do("POST", "/api/setup/fix", a.host, us, "1", "secret"), 200},
		"file outside":     {do("GET", "/api/mods/Other/file?path=../mods.txt", a.host, "", "", "secret"), 400},
		"file outside 2":   {do("GET", "/api/mods/Other/file?path=Scripts/../../mods.txt", a.host, "", "", "secret"), 400},
		"mod outside":      {do("GET", "/api/mods/..%2f..%2fx", a.host, "", "", "secret"), 400},
		"program file":     {do("GET", "/api/mods/Other/file?path=lotl_net.dll", a.host, "", "", "secret"), 400},
		"any web page":     {do("POST", "/api/link", a.host, us, "1", "secret"), 400},
	} {
		if c.got != c.want {
			t.Error(n, c.got, "not", c.want)
		}
	}
}

func TestEveryBuiltInValueIsAllowed(t *testing.T) { // the game's own numbers must pass our own limits
	for kind, set := range map[string]string{"items": "", "recipes": "RECIPE", "spells": "SPELL", "creatures": "CREATURE"} {
		for _, x := range builtinCat[kind].([]any) {
			m := x.(map[string]any)
			for k, v := range m["f"].(map[string]any) {
				f, ok := itemFields[k]
				if set != "" {
					f, ok = fields[set][k]
				}
				if !ok {
					t.Fatal(kind, k)
				}
				if _, err := f.lua(v); err != nil {
					t.Error(kind, m["key"], k, v, err)
				}
			}
			if !goodPath.MatchString(m["path"].(string)) {
				t.Error("path", m["path"])
			}
		}
	}
	for _, k := range []string{"player", "world"} {
		for n, v := range builtinCat[k].(map[string]any)["f"].(map[string]any) {
			if _, err := fields[strings.ToUpper(k)][n].lua(v); err != nil {
				t.Error(k, n, v, err)
			}
		}
	}
	var c map[string]any
	json.Unmarshal(catalogJSON, &c)
	for _, x := range c["loot"].([]any) {
		if !goodPath.MatchString(x.(map[string]any)["path"].(string)) {
			t.Error("loot path", x)
		}
	}
}
