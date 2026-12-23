package main

/*
#cgo LDFLAGS: -framework AppKit
#include <stdlib.h>
char *tourChoose(int mode, const char *label);
void tourNotice(const char *text, int failed);
*/
import "C"

import (
	"errors"
	"os"
	"path/filepath"
	"strings"
	"unsafe"

	"github.com/bangooh/initiald-gba/builder/internal/bundle"
)

func macNotice(s string, failed C.int) {
	p := C.CString(s)
	defer C.free(unsafe.Pointer(p))
	C.tourNotice(p, failed)
}

func showError(err error) { macNotice(err.Error(), 1) }

func selectPath(mode C.int, text string) (string, error) {
	label := C.CString(text)
	defer C.free(unsafe.Pointer(label))
	path := C.tourChoose(mode, label)
	if path == nil {
		return "", nil
	}
	defer C.free(unsafe.Pointer(path))
	s := C.GoString(path)
	if s == "" {
		return "", errors.New("Cannot read the selected path.")
	}
	return s, nil
}

func choosePackage(dir string) (string, error) {
	// Contents/MacOS -> folder containing the app. App Translocation may
	// isolate a downloaded app. Let the user locate the package in that case.
	for _, rel := range []string{"../../..", "../Resources", "."} {
		path := filepath.Join(dir, rel, bundle.FileName)
		if present(path) {
			return path, nil
		}
	}
	return selectPath(0, "Select "+bundle.FileName+" from the extracted ZIP.")
}

func runGUI() error {
	input, err := selectPath(0, "Select your original gds-0033.chd.")
	if err != nil || input == "" {
		return err
	}
	for {
		output, err := selectPath(1, outputName)
		if err != nil || output == "" {
			return err
		}
		if !strings.EqualFold(filepath.Ext(output), ".gba") {
			showError(errors.New("Choose a filename ending in .gba."))
			continue
		}
		if _, err := os.Lstat(output); err == nil {
			showError(errors.New("That file already exists. Choose a new name."))
			continue
		} else if !os.IsNotExist(err) {
			return err
		}
		built, err := restore(input, output)
		if err != nil {
			return err
		}
		if built {
			macNotice(output, 0)
		}
		return nil
	}
}
