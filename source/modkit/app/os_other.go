//go:build !windows

package main

import (
	"fmt"
	"os"
)

func steamFolders() []string      { return nil }
func gameRunning() bool           { return false }
func openWindow(url string) error { fmt.Println(url); return nil }
func openFolder(p string) error   { fmt.Fprintln(os.Stderr, "folder", p); return nil }
func openLink(url string) error   { fmt.Fprintln(os.Stderr, "link", url); return nil }
func alert(s string)              { fmt.Fprintln(os.Stderr, s) }
