package main

import (
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

// The built-in list fits one version of the game. For any other version the helper reads the list from the running game.

func (g Game) catalogFile() string { return filepath.Join(g.io(), "catalog.json") }

func (g Game) catalog() (map[string]any, string) {
	b := g.build()
	if !g.valid() || b == knownBuild {
		return builtinCat, "built-in"
	}
	d, err := os.ReadFile(g.catalogFile())
	if err != nil {
		return builtinCat, "old"
	}
	var c map[string]any
	if json.Unmarshal(d, &c) != nil || c["build"] != b {
		return builtinCat, "old"
	}
	return g.complete(c), "game"
}

// askCatalog leaves the request for the helper. It is answered once a world is loading.
func (g Game) askCatalog() error {
	if !isDir(g.io()) {
		return errors.New("install the helper first")
	}
	b := &strings.Builder{}
	b.WriteString("return { build = " + luaString(g.build()) + ", player = " + luaString(builtinCat["player"].(map[string]any)["path"].(string)) + ", classes = {\n")
	put := func(n string, ks []string) {
		b.WriteString("  " + n + " = {")
		for _, k := range ks {
			b.WriteString(" " + luaString(k) + ",")
		}
		b.WriteString(" },\n")
	}
	for c, l := range builtinCat["classes"].(map[string]any) {
		ks := []string{}
		for _, k := range l.([]any) {
			ks = append(ks, k.(string))
		}
		put(c, ks)
	}
	for _, n := range []string{"SPELL", "CREATURE", "PLAYER", "WORLD"} {
		put(n, keysSorted(fields[n]))
	}
	put("CraftingRecipe", []string{"ProducedItem", "ProducedItemAmount"})
	put("PlaceableRecipe", []string{"ProducedItem", "ProducedItemAmount", "CookTime"})
	b.WriteString("} }\n")
	return writeFile(filepath.Join(g.io(), "catalog_request.lua"), []byte(b.String()))
}
func keysSorted(m map[string]Field) []string {
	r := []string{}
	for k := range m {
		r = append(r, k)
	}
	sort.Strings(r)
	return r
}

// complete gives a list read from the game the parts only we know: groups, field names and friendly names.
func (g Game) complete(c map[string]any) map[string]any {
	c["fields"], c["classes"] = rawFields, rawClasses
	itemGroups := []string{"Items", "Building", "Furniture", "Placeables", "Plants", "Weapons", "Magic", "Artifacts", "Food"}
	recipeGroups := []string{"General", "Weapons", "Useful things", "Building", "Decorations", "Furniture", "Metalworking", "Armour", "Magic", "Food"}
	pick := func(l []string, v any) string {
		if n, ok := v.(float64); ok && n >= 0 && int(n) < len(l) {
			return l[int(n)]
		}
		return "Other"
	}
	old := func(kind string) map[string]map[string]any {
		r := map[string]map[string]any{}
		for _, x := range builtinCat[kind].([]any) {
			m := x.(map[string]any)
			r[m["key"].(string)] = m
		}
		return r
	}
	each := func(kind string, fn func(m map[string]any, o map[string]any)) {
		was := old(kind)
		l, _ := c[kind].([]any)
		if l == nil {
			c[kind] = []any{}
		}
		for _, x := range l {
			if m, ok := x.(map[string]any); ok {
				k, _ := m["key"].(string)
				if _, ok := m["f"].(map[string]any); !ok {
					m["f"] = map[string]any{}
				}
				fn(m, was[k])
			}
		}
	}
	each("items", func(m, o map[string]any) { m["group"] = pick(itemGroups, m["cat"]) })
	each("recipes", func(m, o map[string]any) {
		m["group"] = pick(recipeGroups, m["cat"])
		if m["cls"] == "PlaceableRecipe" {
			m["group"] = "Cooking and smelting"
		}
	})
	each("spells", func(m, o map[string]any) {})
	each("creatures", func(m, o map[string]any) {
		m["name"], m["group"] = m["key"], "Other"
		p, _ := m["path"].(string)
		for _, s := range []string{"Animals", "Monsters", "Bosses"} {
			if strings.Contains(p, "/"+s+"/") {
				m["group"] = s
			}
		}
		if o != nil {
			m["name"] = o["name"]
		}
	})
	each("loot", func(m, o map[string]any) {
		who := []string{}
		if w, ok := m["who"].([]any); ok {
			for _, x := range w {
				if s, ok := x.(string); ok {
					who = append(who, s)
				}
			}
		}
		m["group"], m["name"] = "Chests and other places", strings.TrimSuffix(strings.TrimPrefix(m["key"].(string), "DA_"), "LootTable")
		if len(who) > 0 {
			m["group"], m["name"] = "Creature drops", strings.Join(who, ", ")
		}
		if o != nil {
			m["group"], m["name"] = o["group"], o["name"]
		}
	})
	for _, k := range []string{"player", "world"} {
		if _, ok := c[k].(map[string]any); !ok {
			c[k] = builtinCat[k]
		}
	}
	return c
}
