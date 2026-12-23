package bundle

import (
	"bytes"
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"
	"sync"
	"testing"
)

func put(t *testing.T, path string, data []byte) {
	t.Helper()
	if err := os.WriteFile(path, data, 0600); err != nil {
		t.Fatal(err)
	}
}

func get(t *testing.T, path string) []byte {
	t.Helper()
	b, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	return b
}

func unchanged(t *testing.T, path string, data []byte) {
	t.Helper()
	if !bytes.Equal(get(t, path), data) {
		t.Fatalf("unexpected change to %s", path)
	}
}

func reject(t *testing.T, path string, err error) {
	t.Helper()
	if err == nil {
		t.Fatal("unexpected success")
	}
	if _, statErr := os.Lstat(path); !os.IsNotExist(statErr) {
		t.Fatal("an invalid input left a file at", path)
	}
}

func TestRoundTripAndRejection(t *testing.T) {
	dir := t.TempDir()
	disc := filepath.Join(dir, "나의 GD.chd")
	rom := filepath.Join(dir, "input.gba")
	pkg := filepath.Join(dir, FileName)
	out := filepath.Join(dir, ROMName)
	gd := bytes.Repeat([]byte("synthetic disc data"), 4109)
	image := bytes.Repeat([]byte("placeholder"), 6553)
	hash := func(b []byte) string { return fmt.Sprintf("%x", sha256.Sum256(b)) }
	r := release{int64(len(gd)), int64(len(image)), hash(gd), hash(image)}
	put(t, disc, gd)
	put(t, rom, image)
	if err := r.pack(disc, rom, pkg); err != nil {
		t.Fatal(err)
	}
	saved := get(t, pkg)
	if bytes.Contains(saved, image) || bytes.Contains(saved, gd) {
		t.Fatal("raw fixture in package")
	}
	if err := r.restore(disc, pkg, out); err != nil {
		t.Fatal(err)
	}
	unchanged(t, out, image)
	unchanged(t, disc, gd)
	unchanged(t, rom, image)
	unchanged(t, pkg, saved)
	if r.restore(disc, pkg, out) == nil || r.pack(disc, rom, pkg) == nil {
		t.Fatal("existing file was overwritten")
	}
	unchanged(t, out, image)
	unchanged(t, pkg, saved)
	out = filepath.Join(dir, "new.gba")
	bad := filepath.Join(dir, "corrupt.tour")
	other := filepath.Join(dir, "other.tour")
	if err := r.pack(disc, rom, other); err != nil {
		t.Fatal(err)
	}
	if bytes.Equal(saved, get(t, other)) {
		t.Fatal("repeated sealing produced the same package")
	}
	for _, i := range []int{0, len(magic), saltEnd, headerLen, len(saved) - 1} {
		data := bytes.Clone(saved)
		data[i] ^= 1
		put(t, bad, data)
		reject(t, out, r.restore(disc, bad, out))
	}
	for _, data := range [][]byte{nil, saved[:len(saved)-1], append(bytes.Clone(saved), 0)} {
		put(t, bad, data)
		reject(t, out, r.restore(disc, bad, out))
	}
	wrong := bytes.Clone(gd)
	wrong[len(wrong)-1] ^= 1
	put(t, disc, wrong)
	reject(t, out, r.restore(disc, pkg, out))
	// Even with a matching public checksum field the wrong actual bytes fail.
	wrongDisc := r
	wrongDisc.discHash = hash(wrong)
	reject(t, out, wrongDisc.restore(disc, pkg, out))
	put(t, disc, gd[:len(gd)-1])
	reject(t, out, r.restore(disc, pkg, out))
	put(t, disc, gd)
	wrongBuild := r
	wrongBuild.romHash = hash(nil)
	reject(t, out, wrongBuild.restore(disc, pkg, out))
	reject(t, out, wrongBuild.pack(disc, rom, out))
	reject(t, out, r.restore(disc, dir, out))
	reject(t, out+".sav", Restore(disc, pkg, out+".sav"))
	reject(t, out, Restore(disc, pkg, out))
	if err := os.Symlink(rom, out); err == nil {
		if r.restore(disc, pkg, out) == nil {
			t.Fatal("wrote through a symbolic link")
		}
		unchanged(t, rom, image)
	}
}

func TestExclusiveOutput(t *testing.T) {
	path := filepath.Join(t.TempDir(), "test.gba")
	var wg sync.WaitGroup
	results := make(chan error, 2)
	data := bytes.Repeat([]byte{0x5a}, 8192)
	for i := 0; i < 2; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			results <- writeNew(path, data)
		}()
	}
	wg.Wait()
	if (<-results == nil) == (<-results == nil) {
		t.Fatal("exactly one simultaneous creation should succeed")
	}
	unchanged(t, path, data)
}
