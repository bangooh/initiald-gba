// Package bundle handles the fan port's own sealed build. The user's GD
// image is opaque input. This code never opens its filesystem or boots it.
package bundle

import (
	"bytes"
	"crypto/aes"
	"crypto/cipher"
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
)

const (
	FileName  = "InitialD-080.tour"
	ROMName   = "InitialD-GBA-Tour-v0.8.0.gba"
	ROMHash   = "d3658cc01eb6baaf254b0c62a611e7043784cc9708e3b6a08ee5a6e532393350"
	DiscHash  = "9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e"
	magic     = "IDGT080\x01"
	saltEnd   = len(magic) + 32
	headerLen = saltEnd + 12
	tagLen    = 16
)

type release struct {
	discLen, romLen   int64
	discHash, romHash string
}

var tour = release{236940011, 32 << 20, DiscHash, ROMHash}

// Pack is used by the maintainer on a private machine.
func Pack(disc, rom, out string) error {
	return tour.pack(disc, rom, out)
}

// Restore verifies the exact release and writes a new file only.
func Restore(disc, pkg, out string) error {
	if !strings.EqualFold(filepath.Ext(out), ".gba") {
		return errors.New("Choose a filename ending in .gba.")
	}
	return tour.restore(disc, pkg, out)
}

func exact(path string, size int64) (*os.File, error) {
	s, err := os.Stat(path)
	if err != nil {
		return nil, err
	}
	if !s.Mode().IsRegular() || s.Size() != size {
		return nil, fmt.Errorf("%s must be a regular file of exactly %d bytes", filepath.Base(path), size)
	}
	return os.Open(path)
}

func readExact(path string, size int64) ([]byte, error) {
	f, err := exact(path, size)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	data := make([]byte, size)
	if _, err := io.ReadFull(f, data); err != nil {
		return nil, err
	}
	var extra [1]byte
	if n, err := f.Read(extra[:]); n != 0 || err != io.EOF {
		return nil, errors.New("File changed during verification. Try again.")
	}
	return data, nil
}

// Stream the entire image once. The public checksum is only a verifier.
// HKDF-SHA256 extract with a fresh salt, then one 32-byte expansion block.
func (r release) aead(path string, header []byte) (cipher.AEAD, error) {
	f, err := exact(path, r.discLen)
	if err != nil {
		return nil, fmt.Errorf("Select the original gds-0033.chd. %w", err)
	}
	defer f.Close()
	digest := sha256.New()
	extract := hmac.New(sha256.New, header[len(magic):saltEnd])
	n, err := io.Copy(io.MultiWriter(digest, extract), io.LimitReader(f, r.discLen+1))
	if err != nil {
		return nil, err
	}
	if n != r.discLen || fmt.Sprintf("%x", digest.Sum(nil)) != r.discHash {
		return nil, errors.New("The GD image does not match the original gds-0033.chd. Check its SHA-256.")
	}
	expand := hmac.New(sha256.New, extract.Sum(nil))
	expand.Write([]byte("Initial D GBA Tour / 0.8.0 / ROM package\x01"))
	block, err := aes.NewCipher(expand.Sum(nil))
	if err != nil {
		return nil, err
	}
	return cipher.NewGCM(block)
}

func (r release) pack(disc, rom, out string) error {
	data, err := readExact(rom, r.romLen)
	if err != nil {
		return err
	}
	if fmt.Sprintf("%x", sha256.Sum256(data)) != r.romHash {
		return errors.New("Unexpected ROM build. Check the release SHA-256.")
	}
	header := make([]byte, headerLen)
	copy(header, magic)
	if _, err := rand.Read(header[len(magic):]); err != nil {
		return err
	}
	a, err := r.aead(disc, header)
	if err != nil {
		return err
	}
	sealed := a.Seal(nil, header[saltEnd:], data, header)
	return writeNew(out, append(header, sealed...))
}

func (r release) restore(disc, pkg, out string) error {
	data, err := readExact(pkg, int64(headerLen+tagLen)+r.romLen)
	if err != nil {
		return fmt.Errorf("Check %s in the extracted folder. %w", FileName, err)
	}
	if string(data[:len(magic)]) != magic {
		return errors.New("This package is not for Initial D GBA Tour 0.8.0.")
	}
	header := data[:headerLen]
	a, err := r.aead(disc, header)
	if err != nil {
		return err
	}
	rom, err := a.Open(nil, header[saltEnd:], data[headerLen:], header)
	if err != nil {
		return errors.New("The package failed authentication. Extract a fresh copy.")
	}
	if fmt.Sprintf("%x", sha256.Sum256(rom)) != r.romHash {
		return errors.New("The reconstructed ROM failed the release SHA-256 check.")
	}
	return writeNew(out, rom)
}

// Never truncate an existing file, including a symlink or an input selected
// by mistake. Remove only our own partial output if a write or readback fails.
func writeNew(path string, data []byte) (err error) {
	f, err := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_RDWR, 0600)
	if errors.Is(err, os.ErrExist) {
		return fmt.Errorf("%s already exists. Choose another name", filepath.Base(path))
	}
	if err != nil {
		return err
	}
	created, statErr := f.Stat()
	defer func() {
		if closeErr := f.Close(); err == nil {
			err = closeErr
		}
		if err != nil && created != nil {
			if cur, e := os.Lstat(path); e == nil && os.SameFile(created, cur) {
				os.Remove(path)
			}
		}
	}()
	if statErr != nil {
		return statErr
	}
	if _, err = f.Write(data); err != nil {
		return err
	}
	if err = f.Sync(); err != nil {
		return err
	}
	if _, err = f.Seek(0, io.SeekStart); err != nil {
		return err
	}
	h := sha256.New()
	n, err := io.Copy(h, f)
	if err != nil {
		return err
	}
	want := sha256.Sum256(data)
	if n != int64(len(data)) || !bytes.Equal(h.Sum(nil), want[:]) {
		return errors.New("Readback failed. Check free space and choose another location.")
	}
	return nil
}
