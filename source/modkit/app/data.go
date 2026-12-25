package main

import (
	"embed"
	"encoding/json"
	"strings"
)

const version = "1.0"

//go:embed data/catalog.json
var catalogJSON []byte

//go:embed data/reference.json
var referenceJSON []byte

//go:embed lua
var luaFS embed.FS

//go:embed all:ui
var uiFS embed.FS

type Field struct {
	Label string   `json:"label"`
	Kind  string   `json:"kind"`
	Min   *float64 `json:"min"`
	Max   *float64 `json:"max"`
}

var (
	fields     map[string]map[string]Field
	itemFields = map[string]Field{}
	lotlLua    = lua("lua/lotl.lua")
	helperLua  = lua("lua/helper/main.lua")
	fixFile    = lua("lua/ProcessLocalScriptFunction.lua")
	templates  = map[string]string{}
	builtinCat map[string]any
	rawFields  json.RawMessage // keeps the order the fields are listed in, which a Go map would lose
	rawClasses json.RawMessage
)

func lua(p string) []byte {
	d, err := luaFS.ReadFile(p)
	if err != nil {
		panic(err)
	}
	return d
}

func init() {
	var c struct {
		Fields map[string]map[string]Field `json:"fields"`
	}
	var raw struct {
		Fields  json.RawMessage `json:"fields"`
		Classes json.RawMessage `json:"classes"`
	}
	if err := json.Unmarshal(catalogJSON, &c); err != nil {
		panic(err)
	}
	if err := json.Unmarshal(catalogJSON, &raw); err != nil {
		panic(err)
	}
	rawFields, rawClasses = raw.Fields, raw.Classes
	if err := json.Unmarshal(catalogJSON, &builtinCat); err != nil {
		panic(err)
	}
	fields = c.Fields
	for k, m := range fields {
		if k != strings.ToUpper(k) { // item classes; the rest are RECIPE, SPELL and so on
			for n, f := range m {
				itemFields[n] = f
			}
		}
	}
	es, _ := luaFS.ReadDir("lua/templates")
	for _, e := range es {
		templates[strings.TrimSuffix(e.Name(), ".lua")] = string(lua("lua/templates/" + e.Name()))
	}
}
