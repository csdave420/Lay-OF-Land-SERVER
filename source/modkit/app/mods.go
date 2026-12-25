package main

import (
	"archive/zip"
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"math"
	"os"
	"path"
	"path/filepath"
	"regexp"
	"sort"
	"strconv"
	"strings"
	"time"
)

// Info is modkit.json, the file that makes a mod folder one of ours.
type Info struct {
	Name    string   `json:"name"`
	Author  string   `json:"author"`
	Version string   `json:"version"`
	About   string   `json:"about"`
	Kind    string   `json:"kind"` // "tweaks" or "script"
	Kit     string   `json:"kit"`
	Changes []Change `json:"changes,omitempty"`
}

// Change is one item, recipe, creature and so on with new values.
type Change struct {
	Kind        string           `json:"kind"`
	Key         string           `json:"key"`
	Path        string           `json:"path"`
	Label       string           `json:"label"`
	Set         map[string]any   `json:"set,omitempty"`
	Ingredients []Ingredient     `json:"ingredients,omitempty"`
	Drops       map[string]*Drop `json:"drops,omitempty"` // by item ID; null takes the item out
}
type Ingredient struct {
	Items []int `json:"items"`
	N     int   `json:"n"`
	Use   bool  `json:"use"`
}
type Drop struct {
	Chance float64 `json:"chance"`
	Min    int     `json:"min"`
	Max    int     `json:"max"`
}

var builtin = map[string]bool{"BPML_GenericFunctions": true, "BPModLoaderMod": true, "CheatManagerEnablerMod": true, "ConsoleCommandsMod": true, "ConsoleEnablerMod": true, "Keybinds": true, "LineTraceMod": true, "SplitScreenMod": true, "shared": true}
var goodID = regexp.MustCompile(`^[A-Za-z0-9][A-Za-z0-9_\-]{0,48}$`)

func (g Game) mod(id string) (string, error) {
	if !goodID.MatchString(id) || id == "shared" {
		return "", errors.New("there is no mod with that name")
	}
	p := filepath.Join(g.mods(), id)
	if !isDir(p) {
		return "", errors.New("there is no mod called " + id)
	}
	return p, nil
}

func readInfo(dir string) (*Info, error) {
	d, err := os.ReadFile(filepath.Join(dir, "modkit.json"))
	if err != nil {
		return nil, err
	}
	var i Info
	if err := json.Unmarshal(d, &i); err != nil {
		return nil, fmt.Errorf("modkit.json can't be read: %w", err)
	}
	return &i, nil
}
func writeInfo(dir string, i *Info) error {
	i.Kit = version
	d, err := json.MarshalIndent(i, "", "  ")
	if err != nil {
		return err
	}
	return writeFile(filepath.Join(dir, "modkit.json"), append(d, '\n'))
}

// ---- which mods are on. UE4SS starts a mod when mods.txt says ": 1" or when it has an enabled.txt.

var modLine = regexp.MustCompile(`(?m)^([ \t]*)([^;:\r\n]+?)([ \t]*:[ \t]*)([01])([ \t]*\r?)$`)

func (g Game) listed() map[string]bool {
	r := map[string]bool{}
	d, _ := os.ReadFile(filepath.Join(g.mods(), "mods.txt"))
	for _, m := range modLine.FindAllSubmatch(bytes.TrimPrefix(d, []byte("\xef\xbb\xbf")), -1) {
		r[string(m[2])] = string(m[4]) == "1"
	}
	return r
}
func (g Game) setOn(id string, on bool) error {
	p, err := g.mod(id)
	if err != nil {
		return err
	}
	en := filepath.Join(p, "enabled.txt")
	if l, ok := g.listed()[id]; ok && l != on {
		f := filepath.Join(g.mods(), "mods.txt")
		d, err := os.ReadFile(f)
		if err != nil {
			return friendly(err)
		}
		v := "0"
		if on {
			v = "1"
		}
		d = modLine.ReplaceAllFunc(d, func(b []byte) []byte {
			m := modLine.FindSubmatch(b)
			if string(bytes.TrimPrefix(m[2], []byte("\xef\xbb\xbf"))) != id {
				return b
			}
			return bytes.Join([][]byte{m[1], m[2], m[3], []byte(v), m[5]}, nil)
		})
		if err := writeFile(f, d); err != nil {
			return err
		}
	}
	if on {
		if g.listed()[id] {
			return nil
		}
		return writeFile(en, []byte{})
	}
	if err := os.Remove(en); err != nil && !errors.Is(err, os.ErrNotExist) {
		return friendly(err)
	}
	return nil
}

var keyUse = regexp.MustCompile(`\bKey\.([A-Z0-9_]+)`)
var keyLotl = regexp.MustCompile(`lotl\.key\(\s*["']([^"']+)["']`)
var comment = regexp.MustCompile(`(?m)--[^\n]*$`)

func keysOf(dir string) []string {
	seen, out := map[string]bool{}, []string{}
	fs, _ := filepath.Glob(filepath.Join(dir, "Scripts", "*.lua"))
	for _, f := range fs {
		if filepath.Base(f) == "lotl.lua" || filepath.Base(f) == "tweaks.lua" {
			continue
		}
		d, _ := os.ReadFile(f)
		d = comment.ReplaceAll(d, nil)
		for _, r := range []*regexp.Regexp{keyLotl, keyUse} {
			for _, m := range r.FindAllSubmatch(d, -1) {
				if k := strings.ToUpper(string(m[1])); !seen[k] {
					seen[k] = true
					out = append(out, k)
				}
			}
		}
	}
	return out
}

func (g Game) started() map[string]bool { // the mods the loader started, from its log
	r := map[string]bool{}
	d, _ := os.ReadFile(g.log())
	for _, m := range regexp.MustCompile(`(?:Mod '([^']+)' has enabled\.txt, starting mod|Starting (?:Lua|C\+\+) mod '([^']+)')`).FindAllSubmatch(d, -1) {
		r[string(m[1])+string(m[2])] = true
	}
	return r
}

func (g Game) list(running bool) []map[string]any {
	out := []map[string]any{}
	es, _ := os.ReadDir(g.mods())
	listed := g.listed()
	var started map[string]bool
	if running {
		started = g.started()
	}
	for _, e := range es {
		id := e.Name()
		p := filepath.Join(g.mods(), id)
		if !e.IsDir() || id == "shared" || id == helperName {
			continue
		}
		dll, _ := filepath.Glob(filepath.Join(p, "*.dll"))
		dlls := isDir(filepath.Join(p, "dlls")) || len(dll) > 0
		if !dlls && !isFile(filepath.Join(p, "Scripts", "main.lua")) {
			continue
		}
		on := listed[id] || isFile(filepath.Join(p, "enabled.txt"))
		m := map[string]any{"id": id, "name": id, "kind": "script", "on": on, "builtin": builtin[id], "program": dlls, "keys": keysOf(p), "ours": false}
		if i, err := readInfo(p); err == nil {
			m["name"], m["kind"], m["ours"], m["author"], m["version"], m["about"] = i.Name, i.Kind, true, i.Author, i.Version, i.About
			n := 0
			for range i.Changes {
				n++
			}
			m["changes"] = n
			if l, err := os.ReadFile(filepath.Join(p, "Scripts", "lotl.lua")); err == nil {
				m["old"] = !bytes.Equal(l, lotlLua)
			}
		} else if !errors.Is(err, os.ErrNotExist) {
			m["problem"] = err.Error()
		}
		if running {
			m["restart"] = on && !started[id]
			if m["kind"] == "tweaks" && started[id] {
				m["applied"] = g.applied(p)
			}
		}
		out = append(out, m)
	}
	sort.SliceStable(out, func(a, b int) bool {
		return strings.ToLower(out[a]["name"].(string)) < strings.ToLower(out[b]["name"].(string))
	})
	return out
}

// applied reads what the running mod says about its changes.
func (g Game) applied(dir string) map[string]any {
	d, err := os.ReadFile(filepath.Join(dir, "tweaks_state.txt"))
	if err != nil {
		return nil
	}
	l := strings.Split(strings.TrimRight(string(d), "\n"), "\n")
	r := map[string]any{"note": "", "problems": []string{}}
	r["n"], _ = strconv.Atoi(l[0])
	if len(l) > 1 {
		r["note"] = l[1]
	}
	if len(l) > 2 {
		r["problems"] = l[2:]
	}
	return r
}

// ---- making mods

func folderName(name string) string {
	b := strings.Builder{}
	up := false
	for _, c := range name {
		switch {
		case c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9':
			if up && c >= 'a' && c <= 'z' {
				c -= 32
			}
			b.WriteRune(c)
			up = false
		default:
			up = true
		}
	}
	s := b.String()
	if len(s) > 40 {
		s = s[:40]
	}
	return s
}

func (g Game) create(name, author, tpl, key string) (string, error) {
	name = strings.Join(strings.Fields(name), " ")
	id := folderName(name)
	if id == "" || len(name) > 60 {
		return "", errors.New("give the mod a name with letters or numbers, up to 60 characters")
	}
	if builtin[id] || strings.EqualFold(id, helperName) {
		return "", errors.New("that name is taken. Pick another one")
	}
	dir := filepath.Join(g.mods(), id)
	es, _ := os.ReadDir(g.mods())
	for _, e := range es { // Windows sees no difference between upper and lower case
		if strings.EqualFold(e.Name(), id) {
			return "", errors.New("there already is a mod called " + e.Name() + ". Pick another name")
		}
	}
	src, ok := templates[tpl]
	if !ok {
		return "", errors.New("unknown kind of mod")
	}
	if key != "" && !regexp.MustCompile(`^[A-Z0-9_]{1,20}$`).MatchString(key) {
		return "", errors.New("unknown key")
	}
	if key == "" {
		key = "F5"
	}
	i := &Info{Name: name, Author: strings.TrimSpace(author), Version: "1.0", Kind: "script"}
	if tpl == "tweaks" {
		i.Kind = "tweaks"
	}
	safe := strings.NewReplacer(`"`, "'", `\`, "/", "\n", " ", "%", "%%").Replace(name)
	main := strings.NewReplacer("{{NAME}}", safe, "{{KEY}}", key).Replace(src)
	if err := writeFile(filepath.Join(dir, "Scripts", "main.lua"), []byte(main)); err != nil {
		return "", err
	}
	if err := writeFile(filepath.Join(dir, "Scripts", "lotl.lua"), lotlLua); err != nil {
		return "", err
	}
	if i.Kind == "tweaks" {
		if err := g.saveChanges(dir, i); err != nil {
			return "", err
		}
	} else if err := writeInfo(dir, i); err != nil {
		return "", err
	}
	return id, writeFile(filepath.Join(dir, "enabled.txt"), []byte{})
}

func (g Game) saveChanges(dir string, i *Info) error {
	src, err := toLua(i)
	if err != nil {
		return err
	}
	if err := writeInfo(dir, i); err != nil {
		return err
	}
	return writeFile(filepath.Join(dir, "Scripts", "tweaks.lua"), src)
}

func luaString(s string) string {
	b := strings.Builder{}
	b.WriteByte('"')
	for _, c := range []byte(s) {
		if c < 32 || c == '"' || c == '\\' || c == 127 {
			fmt.Fprintf(&b, `\%03d`, c)
		} else {
			b.WriteByte(c)
		}
	}
	b.WriteByte('"')
	return b.String()
}

var goodField = regexp.MustCompile(`^[A-Za-z][A-Za-z0-9]*$`)
var goodPath = regexp.MustCompile(`^/(Game|Script)/[A-Za-z0-9_/\-]+(\.[A-Za-z0-9_\-]+)?$`)

// toLua writes tweaks.lua. Every value is checked against the field list, because the game would take a wrong one as it is.
func toLua(i *Info) ([]byte, error) {
	b := &strings.Builder{}
	b.WriteString("-- Written by LOTL Mod Kit from modkit.json. Change the values in the Mod Kit, not here.\nreturn {\n")
	for _, c := range i.Changes {
		set := map[string]map[string]Field{"item": nil, "recipe": fields["RECIPE"], "spell": fields["SPELL"], "creature": fields["CREATURE"], "player": fields["PLAYER"], "world": fields["WORLD"], "loot": {}}
		fs, ok := set[c.Kind]
		if !ok {
			return nil, errors.New("unknown kind of change: " + c.Kind)
		}
		if c.Kind == "item" {
			fs = itemFields
		}
		if c.Kind != "world" && !goodPath.MatchString(c.Path) {
			return nil, errors.New(c.Label + " has no place in the game")
		}
		if len(c.Set) == 0 && len(c.Ingredients) == 0 && len(c.Drops) == 0 {
			continue
		}
		fmt.Fprintf(b, "  { kind = %s, key = %s, path = %s, label = %s", luaString(c.Kind), luaString(c.Key), luaString(c.Path), luaString(c.Label))
		if len(c.Set) > 0 {
			ks := make([]string, 0, len(c.Set))
			for k := range c.Set {
				ks = append(ks, k)
			}
			sort.Strings(ks)
			b.WriteString(",\n    set = { ")
			for n, k := range ks {
				f, ok := fs[k]
				if !ok || !goodField.MatchString(k) {
					return nil, fmt.Errorf("%s has no value called %s", c.Label, k)
				}
				v, err := f.lua(c.Set[k])
				if err != nil {
					return nil, fmt.Errorf("%s, %s: %w", c.Label, strings.ToLower(f.Label), err)
				}
				if n > 0 {
					b.WriteString(", ")
				}
				b.WriteString(k + " = " + v)
			}
			b.WriteString(" }")
		}
		if len(c.Ingredients) > 0 {
			if c.Kind != "recipe" {
				return nil, errors.New("only recipes have ingredients")
			}
			b.WriteString(",\n    ingredients = {")
			for _, g := range c.Ingredients {
				if len(g.Items) == 0 || g.N < 1 || g.N > 10000000 {
					return nil, errors.New(c.Label + ": every ingredient needs an item and an amount")
				}
				ids := append([]int{}, g.Items...)
				sort.Ints(ids)
				s := []string{}
				for _, id := range ids {
					if id < 1 || id > 100000 {
						return nil, errors.New(c.Label + ": unknown item")
					}
					s = append(s, strconv.Itoa(id))
				}
				fmt.Fprintf(b, " { items = { %s }, n = %d, use = %v },", strings.Join(s, ", "), g.N, g.Use)
			}
			b.WriteString(" }")
		}
		if len(c.Drops) > 0 {
			if c.Kind != "loot" {
				return nil, errors.New("only loot has drops")
			}
			ids := []int{}
			for k := range c.Drops {
				id, err := strconv.Atoi(k)
				if err != nil || id < 1 || id > 100000 {
					return nil, errors.New(c.Label + ": unknown item")
				}
				ids = append(ids, id)
			}
			sort.Ints(ids)
			b.WriteString(",\n    drops = {")
			for _, id := range ids {
				d := c.Drops[strconv.Itoa(id)]
				if d == nil {
					fmt.Fprintf(b, " [%d] = false,", id)
					continue
				}
				if !(d.Chance >= 0 && d.Chance <= 1) || d.Min < 0 || d.Max < d.Min || d.Max > 10000000 {
					return nil, errors.New(c.Label + ": the chance goes from 0 to 100 percent, and the most can't be lower than the least")
				}
				fmt.Fprintf(b, " [%d] = { chance = %s, min = %d, max = %d },", id, luaFloat(d.Chance), d.Min, d.Max)
			}
			b.WriteString(" }")
		}
		b.WriteString(" },\n")
	}
	b.WriteString("}\n")
	return []byte(b.String()), nil
}

func luaFloat(v float64) string {
	s := strconv.FormatFloat(v, 'f', -1, 64)
	if !strings.Contains(s, ".") {
		s += ".0"
	}
	return s
}

func (f Field) lua(v any) (string, error) {
	if f.Kind == "bool" {
		b, ok := v.(bool)
		if !ok {
			return "", errors.New("needs yes or no")
		}
		return strconv.FormatBool(b), nil
	}
	n, ok := v.(float64)
	if !ok || math.IsNaN(n) || math.IsInf(n, 0) {
		return "", errors.New("needs a number")
	}
	if f.Min != nil && n < *f.Min || f.Max != nil && n > *f.Max {
		return "", fmt.Errorf("goes from %v to %v", *f.Min, *f.Max)
	}
	if f.Kind == "float" {
		return luaFloat(n), nil
	}
	if n != math.Trunc(n) || n < 0 || n > 2e9 {
		return "", errors.New("needs a whole number")
	}
	return strconv.FormatInt(int64(n), 10), nil
}

// updateHelpers gives our own mods the newest lotl.lua.
func (g Game) updateHelper(id string) error {
	p, err := g.mod(id)
	if err != nil {
		return err
	}
	if _, err := readInfo(p); err != nil {
		return errors.New("this mod was not made with the Mod Kit")
	}
	return writeFile(filepath.Join(p, "Scripts", "lotl.lua"), lotlLua)
}

// retire moves a mod folder out of the way instead of deleting it.
func (g Game) retire(id string) (string, error) {
	p, err := g.mod(id)
	if err != nil {
		return "", err
	}
	if builtin[id] {
		return "", errors.New("this one belongs to the mod loader. Turn it off instead")
	}
	to := filepath.Join(g.backups(), id+"-"+time.Now().Format("20060102-150405"))
	if err := os.MkdirAll(g.backups(), 0o755); err != nil {
		return "", friendly(err)
	}
	if err := os.Rename(p, to); err != nil {
		return "", friendly(err)
	}
	os.Remove(filepath.Join(to, "enabled.txt"))
	return to, nil
}

// ---- files of a mod

func (g Game) file(id, rel string) (string, error) {
	p, err := g.mod(id)
	if err != nil {
		return "", err
	}
	rel = filepath.ToSlash(rel)
	ext := strings.ToLower(path.Ext(rel))
	if rel != path.Clean(rel) || strings.HasPrefix(rel, "/") || strings.HasPrefix(rel, "..") || strings.ContainsAny(rel, `:\*?"<>|`) || (ext != ".lua" && ext != ".txt" && ext != ".md" && ext != ".ini" && ext != ".json") {
		return "", errors.New("that file can't be opened here")
	}
	f := filepath.Join(p, filepath.FromSlash(rel))
	if r, err := filepath.EvalSymlinks(filepath.Dir(f)); err == nil {
		if base, err := filepath.EvalSymlinks(p); err != nil || (r != base && !strings.HasPrefix(r, base+string(filepath.Separator))) {
			return "", errors.New("that file is outside the mod")
		}
	}
	return f, nil
}

func (g Game) files(id string) ([]string, error) {
	p, err := g.mod(id)
	if err != nil {
		return nil, err
	}
	out := []string{}
	filepath.WalkDir(filepath.Join(p, "Scripts"), func(f string, e os.DirEntry, err error) error {
		if err == nil && !e.IsDir() && strings.EqualFold(filepath.Ext(f), ".lua") {
			r, _ := filepath.Rel(p, f)
			out = append(out, filepath.ToSlash(r))
		}
		return nil
	})
	sort.SliceStable(out, func(a, b int) bool { return rank(out[a]) < rank(out[b]) })
	return out, nil
}
func rank(f string) int {
	switch path.Base(f) {
	case "main.lua":
		return 0
	case "lotl.lua":
		return 2
	}
	return 1
}

// ---- sharing

const readme = `%s%s
%s
A mod for Lay of the Land, made with LOTL Mod Kit.

INSTALL
1. Get UE4SS v4.0.0: UE4SS_v4.0.0.zip (not the zDEV one) from
   github.com/UE4SS-RE/RE-UE4SS/releases
   Extract it into:  Lay of the Land\LayOfTheLand\Binaries\Win64
   (dwmapi.dll must end up next to LayOfTheLand-Win64-Shipping.exe)
2. Extract this zip into the same Win64 folder and let Windows merge the
   "ue4ss" folders. That also adds a small file without which UE4SS v4.0.0
   crashes this game at the main menu.
Or open this zip in LOTL Mod Kit, on the page "My mods".

REMOVE
Delete the folder ue4ss\Mods\%s
`

func (g Game) export(id string) ([]byte, string, error) {
	p, err := g.mod(id)
	if err != nil {
		return nil, "", err
	}
	if builtin[id] || id == helperName {
		return nil, "", errors.New("this mod can't be shared from here")
	}
	i, err := readInfo(p)
	if err != nil {
		return nil, "", errors.New("only mods made with the Mod Kit can be packed. Share other mods the way their maker does")
	}
	var b bytes.Buffer
	z := zip.NewWriter(&b)
	add := func(n string, d []byte) error {
		w, err := z.CreateHeader(&zip.FileHeader{Name: n, Method: zip.Deflate, Modified: time.Now()})
		if err == nil {
			_, err = w.Write(d)
		}
		return err
	}
	base := "ue4ss/Mods/" + id + "/"
	err = filepath.WalkDir(p, func(f string, e os.DirEntry, err error) error {
		if err != nil || e.IsDir() {
			return err
		}
		r, _ := filepath.Rel(p, f)
		r = filepath.ToSlash(r)
		// only what belongs to the mod: no notes it made while you played, like the worlds you visited
		ext := strings.ToLower(path.Ext(r))
		if !(strings.HasPrefix(r, "Scripts/") && (ext == ".lua" || ext == ".json")) && r != "modkit.json" {
			return nil
		}
		d, err := os.ReadFile(f)
		if err != nil {
			return err
		}
		return add(base+r, d)
	})
	by, about := "", ""
	if i.Author != "" {
		by = " by " + i.Author
	}
	if i.About != "" {
		about = "\n" + i.About + "\n"
	}
	if err == nil {
		err = add(base+"enabled.txt", nil)
	}
	if err == nil {
		err = add(base+"README.txt", []byte(strings.ReplaceAll(fmt.Sprintf(readme, i.Name, by, about, id), "\n", "\r\n")))
	}
	if err == nil {
		err = add("ue4ss/UE4SS_Signatures/"+fixName, fixFile)
	}
	if err == nil {
		err = z.Close()
	}
	v := regexp.MustCompile(`[^0-9A-Za-z.]`).ReplaceAllString(i.Version, "")
	if v != "" {
		v = "-" + v
	}
	return b.Bytes(), id + v + ".zip", friendly(err)
}

// ---- installing a zip

type Plan struct {
	Mods    []PlanMod         `json:"mods"`
	Paks    []string          `json:"paks"`
	Loader  bool              `json:"loader"`
	Skipped int               `json:"skipped"`
	files   map[string]string // where each entry goes, below Win64 or below Paks
	data    []byte
}
type PlanMod struct {
	ID      string `json:"id"`
	Exists  bool   `json:"exists"`
	Program bool   `json:"program"`
	Files   int    `json:"files"`
}

func (g Game) plan(data []byte, zipName string) (*Plan, error) {
	z, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
	if err != nil {
		return nil, errors.New("this is not a zip file, or it is damaged. Other kinds like .rar and .7z have to be unpacked first")
	}
	names, total := map[string]bool{}, uint64(0)
	for _, f := range z.File {
		n := strings.ReplaceAll(f.Name, `\`, "/")
		if strings.HasSuffix(n, "/") {
			continue
		}
		if n != path.Clean(n) || strings.HasPrefix(n, "/") || strings.HasPrefix(n, "..") || strings.ContainsAny(n, ":*?\"<>|\x00") || !f.Mode().IsRegular() {
			return nil, errors.New("this zip holds files with unsafe names, so it was not opened: " + f.Name)
		}
		names[n] = true
		total += f.UncompressedSize64
	}
	if total > 4<<30 || len(names) > 20000 {
		return nil, errors.New("this zip is too large")
	}
	p := &Plan{Mods: []PlanMod{}, Paks: []string{}, files: map[string]string{}, data: data}
	mods := map[string]*PlanMod{}
	put := func(n, id, rest string) {
		m := mods[id]
		if m == nil {
			m = &PlanMod{ID: id, Exists: isDir(filepath.Join(g.mods(), id))}
			mods[id] = m
		}
		m.Files++
		m.Program = m.Program || strings.EqualFold(path.Ext(rest), ".dll") || strings.EqualFold(path.Ext(rest), ".exe")
		p.files[n] = "ue4ss/Mods/" + id + "/" + rest
	}
	has := func(end string) string {
		for n := range names {
			if strings.EqualFold(n, end) || strings.HasSuffix(strings.ToLower(n), "/"+strings.ToLower(end)) {
				return n
			}
		}
		return ""
	}
	if l := has("ue4ss/UE4SS.dll"); l != "" && has("dwmapi.dll") != "" { // the mod loader itself
		base := l[:len(l)-len("ue4ss/UE4SS.dll")]
		p.Loader = true
		for n := range names {
			if r, ok := strings.CutPrefix(n, base); ok && (strings.HasPrefix(strings.ToLower(r), "ue4ss/") || strings.EqualFold(r, "dwmapi.dll")) {
				if (strings.EqualFold(r, "ue4ss/Mods/mods.txt") || strings.EqualFold(r, "ue4ss/UE4SS-settings.ini")) && isFile(filepath.Join(g.bin(), filepath.FromSlash(r))) {
					p.Skipped++ // keep the player's own settings
					continue
				}
				p.files[n] = r
			} else {
				p.Skipped++
			}
		}
		return p, nil
	}
	for n := range names {
		parts := strings.Split(n, "/")
		done := false
		for k, s := range parts { // .../Mods/<id>/...
			if strings.EqualFold(s, "Mods") && k+2 < len(parts) && goodID.MatchString(parts[k+1]) && !strings.EqualFold(parts[k+1], "shared") {
				put(n, parts[k+1], strings.Join(parts[k+2:], "/"))
				done = true
				break
			}
		}
		if done {
			continue
		}
		switch ext := strings.ToLower(path.Ext(n)); {
		case ext == ".pak" || ext == ".ucas" || ext == ".utoc":
			sub := "~mods"
			if strings.Contains(strings.ToLower(n), "logicmods/") {
				sub = "LogicMods"
			}
			p.files[n] = "paks/" + sub + "/" + path.Base(n)
			p.Paks = append(p.Paks, path.Base(n))
			continue
		}
		for k, s := range parts { // <id>/Scripts/main.lua or Scripts/main.lua at the top
			_ = s
			root := strings.Join(parts[:k], "/")
			if root != "" {
				root += "/"
			}
			main := false
			for _, t := range []string{"Scripts/main.lua", "scripts/main.lua", "dlls/main.dll"} {
				main = main || names[root+t]
			}
			if main {
				id := folderName(strings.TrimSuffix(path.Base(zipName), path.Ext(zipName)))
				if k > 0 && goodID.MatchString(parts[k-1]) {
					id = parts[k-1]
				}
				if id != "" {
					put(n, id, strings.Join(parts[k:], "/"))
					done = true
				}
				break
			}
		}
		if !done {
			if strings.HasSuffix(strings.ToLower(n), "ue4ss_signatures/"+strings.ToLower(fixName)) {
				continue // we have our own copy
			}
			p.Skipped++
		}
	}
	for _, m := range mods {
		if builtin[m.ID] || m.ID == helperName {
			return nil, errors.New("this zip would replace " + m.ID + ", which belongs to the mod loader or the Mod Kit")
		}
		p.Mods = append(p.Mods, *m)
	}
	sort.Slice(p.Mods, func(a, b int) bool { return p.Mods[a].ID < p.Mods[b].ID })
	sort.Strings(p.Paks)
	if len(p.Mods) == 0 && len(p.Paks) == 0 {
		return nil, errors.New("there is no Lay of the Land mod in this zip")
	}
	return p, nil
}

func (g Game) install(p *Plan) error {
	if !p.Loader && len(p.Mods) > 0 && !isDir(g.mods()) {
		return errors.New("install the mod loader first")
	}
	for _, m := range p.Mods {
		if isDir(filepath.Join(g.mods(), m.ID)) {
			if _, err := g.retire(m.ID); err != nil {
				return err
			}
		}
	}
	z, err := zip.NewReader(bytes.NewReader(p.data), int64(len(p.data)))
	if err != nil {
		return err
	}
	for _, f := range z.File {
		to, ok := p.files[strings.ReplaceAll(f.Name, `\`, "/")]
		if !ok {
			continue
		}
		dst := filepath.Join(g.bin(), filepath.FromSlash(to))
		if r, ok := strings.CutPrefix(to, "paks/"); ok {
			dst = filepath.Join(g.paks(), filepath.FromSlash(r))
		}
		r, err := f.Open()
		if err != nil {
			return errors.New("the zip is damaged: " + err.Error())
		}
		d, err := io.ReadAll(io.LimitReader(r, 4<<30))
		r.Close()
		if err != nil {
			return errors.New("the zip is damaged: " + err.Error())
		}
		if err := writeFile(dst, d); err != nil {
			return err
		}
	}
	for _, m := range p.Mods {
		if err := g.setOn(m.ID, true); err != nil {
			return err
		}
	}
	return g.installFix()
}

// ---- asset mods: .pak files that replace or add game assets

var pakSub = []string{"~mods", "LogicMods"}

func (g Game) pakList() []map[string]any {
	out := []map[string]any{}
	for _, s := range pakSub {
		es, _ := os.ReadDir(filepath.Join(g.paks(), s))
		for _, e := range es {
			n := e.Name()
			on := strings.HasSuffix(n, ".pak")
			if !on && !strings.HasSuffix(n, ".pak.off") {
				continue
			}
			out = append(out, map[string]any{"id": s + "/" + strings.TrimSuffix(strings.TrimSuffix(n, ".off"), ".pak"), "name": strings.TrimSuffix(strings.TrimSuffix(n, ".off"), ".pak"), "on": on, "folder": s})
		}
	}
	return out
}
func (g Game) setPak(id string, on bool) error {
	s, n, ok := strings.Cut(id, "/")
	if !ok || (s != pakSub[0] && s != pakSub[1]) || n != filepath.Base(n) || n == "" || strings.ContainsAny(n, `/\:`) {
		return errors.New("there is no asset mod with that name")
	}
	for _, ext := range []string{".utoc", ".ucas", ".pak"} {
		a, b := filepath.Join(g.paks(), s, n+ext+".off"), filepath.Join(g.paks(), s, n+ext)
		if !on {
			a, b = b, a
		}
		if isFile(a) {
			if err := os.Rename(a, b); err != nil {
				return friendly(err)
			}
		}
	}
	return nil
}
