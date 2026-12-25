#!/bin/sh
# Builds LOTLModKit.exe on Linux, macOS or in Git Bash on Windows. Needs Go 1.27 and Node.js.
set -e
cd "$(dirname "$0")"
(cd ui && npm ci --silent && sh build.sh)
rm -rf app/lua && cp -r lua app/lua
cd app && go test . && CGO_ENABLED=0 GOOS=windows GOARCH=amd64 go build -trimpath -buildvcs=false -ldflags "-s -w -H windowsgui" -o ../LOTLModKit.exe .
