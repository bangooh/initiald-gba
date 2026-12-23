//go:build !windows && !darwin

package main

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"

	"github.com/bangooh/initiald-gba/builder/internal/bundle"
)

func choosePackage(dir string) (string, error) { return filepath.Join(dir, bundle.FileName), nil }
func showError(err error)                     { fmt.Fprintln(os.Stderr, err) }
func runGUI() error {
	return errors.New("Usage: builder --restore gds-0033.chd InitialD-080.tour output.gba")
}
