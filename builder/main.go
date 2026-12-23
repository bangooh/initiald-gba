package main

import (
	"fmt"
	"os"
	"path/filepath"
	"runtime"

	"github.com/bangooh/initiald-gba/builder/internal/bundle"
)

const outputName = bundle.ROMName

// Populated by the desktop build. Used for offline release checks only.
var sourceID = "development"

func init() {
	runtime.LockOSThread()
}

func main() {
	if len(os.Args) == 3 && os.Args[1] == "--check-build" {
		if sourceID == "development" || sourceID != os.Args[2] {
			os.Exit(2)
		}
		return
	}
	if len(os.Args) == 5 && os.Args[1] == "--restore" {
		if err := bundle.Restore(os.Args[2], os.Args[3], os.Args[4]); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
		return
	}
	if err := runGUI(); err != nil {
		showError(err)
		os.Exit(1)
	}
}

func restore(input, output string) (bool, error) {
	exe, err := os.Executable()
	if err != nil {
		return false, err
	}
	pkg, err := choosePackage(filepath.Dir(exe))
	if err != nil || pkg == "" {
		return false, err
	}
	err = bundle.Restore(input, pkg, output)
	return err == nil, err
}

func present(path string) bool {
	info, err := os.Stat(path)
	return err == nil && info.Mode().IsRegular()
}
