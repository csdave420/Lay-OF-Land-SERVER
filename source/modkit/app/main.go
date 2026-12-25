// LOTL Mod Kit: makes, tests and shares mods for Lay of the Land.
package main

import (
	"flag"
	"fmt"
	"net"
	"net/http"
	"os"
	"time"
)

func main() {
	headless := flag.Bool("headless", false, "print the address and open no window")
	game := flag.String("game", "", "the game's folder")
	flag.Parse()
	a := newApp()
	if *game != "" {
		if g, ok := asGame(*game); ok {
			a.game = g
		}
	}
	l, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		alert("The Mod Kit could not start: " + err.Error())
		os.Exit(1)
	}
	a.host = l.Addr().String()
	url := "http://" + a.host + "/?t=" + a.token
	srv := &http.Server{Handler: a.routes(), ReadHeaderTimeout: 10 * time.Second}
	go srv.Serve(l)
	go a.watch()
	if *headless {
		fmt.Println(url)
	} else if err := openWindow(url); err != nil {
		alert("The Mod Kit could not open its window: " + err.Error())
		os.Exit(1)
	}
	<-a.quit
	srv.Close()
}
