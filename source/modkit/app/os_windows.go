package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"syscall"
	"unsafe"
)

func regString(root syscall.Handle, key, name string) string {
	k, err := syscall.UTF16PtrFromString(key)
	if err != nil {
		return ""
	}
	var h syscall.Handle
	if syscall.RegOpenKeyEx(root, k, 0, syscall.KEY_READ, &h) != nil {
		return ""
	}
	defer syscall.RegCloseKey(h)
	n, _ := syscall.UTF16PtrFromString(name)
	var typ, size uint32
	if syscall.RegQueryValueEx(h, n, nil, &typ, nil, &size) != nil || size == 0 || size > 65536 {
		return ""
	}
	b := make([]uint16, size/2+1)
	if syscall.RegQueryValueEx(h, n, nil, &typ, (*byte)(unsafe.Pointer(&b[0])), &size) != nil {
		return ""
	}
	return syscall.UTF16ToString(b)
}

func steamFolders() []string {
	r := []string{}
	for _, q := range []struct {
		h    syscall.Handle
		k, n string
	}{{syscall.HKEY_CURRENT_USER, `Software\Valve\Steam`, "SteamPath"}, {syscall.HKEY_LOCAL_MACHINE, `SOFTWARE\WOW6432Node\Valve\Steam`, "InstallPath"}} {
		if s := regString(q.h, q.k, q.n); s != "" {
			r = append(r, filepath.FromSlash(s))
		}
	}
	return r
}

func gameRunning() bool {
	h, err := syscall.CreateToolhelp32Snapshot(syscall.TH32CS_SNAPPROCESS, 0)
	if err != nil {
		return false
	}
	defer syscall.CloseHandle(h)
	var e syscall.ProcessEntry32
	e.Size = uint32(unsafe.Sizeof(e))
	for err = syscall.Process32First(h, &e); err == nil; err = syscall.Process32Next(h, &e) {
		if strings.EqualFold(syscall.UTF16ToString(e.ExeFile[:]), exeName) {
			return true
		}
	}
	return false
}

// openWindow shows the Mod Kit in a window of its own: Edge is part of Windows, and Chrome works the same way.
func openWindow(url string) error {
	pf, pf86, la := os.Getenv("ProgramFiles"), os.Getenv("ProgramFiles(x86)"), os.Getenv("LOCALAPPDATA")
	for _, p := range []string{
		filepath.Join(pf86, `Microsoft\Edge\Application\msedge.exe`), filepath.Join(pf, `Microsoft\Edge\Application\msedge.exe`),
		filepath.Join(pf, `Google\Chrome\Application\chrome.exe`), filepath.Join(pf86, `Google\Chrome\Application\chrome.exe`), filepath.Join(la, `Google\Chrome\Application\chrome.exe`)} {
		if isFile(p) {
			c := exec.Command(p, "--app="+url, "--user-data-dir="+filepath.Join(la, "LOTLModKit", "window"), "--window-size=1320,880", "--no-first-run", "--no-default-browser-check", "--disable-sync")
			if c.Start() == nil {
				go c.Wait()
				return nil
			}
		}
	}
	return openLink(url)
}

var shellExecute = syscall.NewLazyDLL("shell32.dll").NewProc("ShellExecuteW")

func open(what string) error {
	v, _ := syscall.UTF16PtrFromString("open")
	p, err := syscall.UTF16PtrFromString(what)
	if err != nil {
		return err
	}
	if r, _, e := shellExecute.Call(0, uintptr(unsafe.Pointer(v)), uintptr(unsafe.Pointer(p)), 0, 0, 1); r <= 32 {
		return e
	}
	return nil
}
func openFolder(p string) error {
	if !isDir(p) {
		return syscall.ENOENT
	}
	return open(p)
}
func openLink(url string) error { return open(url) }

func alert(s string) {
	t, _ := syscall.UTF16PtrFromString("LOTL Mod Kit")
	m, _ := syscall.UTF16PtrFromString(s)
	syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(m)), uintptr(unsafe.Pointer(t)), 0x10)
}
