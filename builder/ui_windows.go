package main

import (
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"unicode/utf16"
	"unsafe"

	"github.com/bangooh/initiald-gba/builder/internal/bundle"
)

const windowTitle = "Initial D GBA Tour 0.8.0 • ROM Builder"

var (
	system32 = filepath.Join(os.Getenv("SystemRoot"), "System32")
	dialogs  = syscall.NewLazyDLL(filepath.Join(system32, "comdlg32.dll"))
	message  = syscall.NewLazyDLL(filepath.Join(system32, "user32.dll")).NewProc("MessageBoxW")
)

type openFileNameW struct {
	size                      uint32
	owner, instance           uintptr
	filter, custom            *uint16
	maxCustom, index          uint32
	file                      *uint16
	maxFile                   uint32
	fileTitle                 *uint16
	maxTitle                  uint32
	initialDir, title         *uint16
	flags                     uint32
	offset, extension         uint16
	defaultExt                *uint16
	data, hook, template, res uintptr
	reserved, flagsEx         uint32
}

func wide(s string) *uint16 {
	p, _ := syscall.UTF16PtrFromString(strings.ReplaceAll(s, "\x00", ""))
	return p
}

func notifyWin(s string, icon uintptr) {
	message.Call(0, uintptr(unsafe.Pointer(wide(s))), uintptr(unsafe.Pointer(wide(windowTitle))), icon)
}

func showError(err error) { notifyWin(err.Error(), 0x10) }

func chooseFile(kind string) (string, error) {
	name := make([]uint16, 32768)
	proc := dialogs.NewProc("GetOpenFileNameW")
	filter := "GD image (*.chd)\x00*.chd\x00\x00"
	d := openFileNameW{file: &name[0], maxFile: uint32(len(name)), index: 1}
	d.size = uint32(unsafe.Sizeof(d))
	d.flags = 0x80000 | 0x800 | 0x8 | 0x4 // Explorer, valid path, preserve cwd, hide read-only
	if kind == "save" {
		proc = dialogs.NewProc("GetSaveFileNameW")
		filter = "Game Boy Advance ROM (*.gba)\x00*.gba\x00\x00"
		d.title = wide("Choose a new GBA ROM filename")
		d.defaultExt = wide("gba")
		d.flags |= 0x10000 // Do not create a test file
		copy(name, utf16.Encode([]rune(outputName)))
	} else {
		d.title = wide("Select your original gds-0033.chd")
		d.flags |= 0x1000 // File must exist
		if kind == "package" {
			filter = "Tour package (*.tour)\x00*.tour\x00\x00"
			d.title = wide("Locate " + bundle.FileName + " from the extracted ZIP")
		}
	}
	d.filter = &utf16.Encode([]rune(filter))[0]
	ok, _, _ := proc.Call(uintptr(unsafe.Pointer(&d)))
	runtime.KeepAlive(&d)
	if ok == 0 {
		code, _, _ := dialogs.NewProc("CommDlgExtendedError").Call()
		if code != 0 {
			return "", fmt.Errorf("Windows file dialog failed (0x%X)", code)
		}
		return "", nil
	}
	return syscall.UTF16ToString(name), nil
}

func choosePackage(dir string) (string, error) {
	pkg := filepath.Join(dir, bundle.FileName)
	if present(pkg) {
		return pkg, nil
	}
	return chooseFile("package")
}

func runGUI() error {
	input, err := chooseFile("input")
	if err != nil || input == "" {
		return err
	}
	for {
		output, err := chooseFile("save")
		if err != nil || output == "" {
			return err
		}
		if !strings.EqualFold(filepath.Ext(output), ".gba") {
			notifyWin("Choose a filename ending in .gba.", 0x30)
			continue
		}
		if _, err := os.Lstat(output); err == nil {
			notifyWin("That file already exists. Choose another filename.", 0x30)
			continue
		} else if !os.IsNotExist(err) {
			return err
		}
		built, err := restore(input, output)
		if err != nil {
			return err
		}
		if built {
			notifyWin("ROM created and verified.\n\n"+output, 0x40)
		}
		return nil
	}
}
