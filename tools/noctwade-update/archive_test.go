package main

import (
	"archive/zip"
	"bytes"
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Optional integration test against the actual Windows PowerShell archive.
func TestPackage(t *testing.T) {
	archivePath := os.Getenv("NOCTWADE_TEST_ZIP")
	if archivePath == "" {
		t.Skip("no package")
	}
	root := t.TempDir()
	dir := filepath.Join(root, ".nw-update-test")
	if e := os.Mkdir(dir, 0700); e != nil {
		t.Fatal(e)
	}
	data, e := os.ReadFile(archivePath)
	if e != nil {
		t.Fatal(e)
	}
	sum, e := os.ReadFile(archivePath + ".sha256")
	if e != nil {
		t.Fatal(e)
	}
	digest := strings.Fields(string(sum))[0]
	if fmt.Sprintf("%x", sha256.Sum256(data)) != digest {
		t.Fatal("checksum")
	}
	if e = os.WriteFile(filepath.Join(dir, "release.zip"), data, 0600); e != nil {
		t.Fatal(e)
	}
	if e = unpack(dir, "sha256:"+digest); e != nil {
		t.Fatal(e)
	}
	for _, name := range managed {
		if e = os.WriteFile(filepath.Join(root, name), []byte("old"), 0600); e != nil {
			t.Fatal(e)
		}
	}
	// License and notice are also updated on existing installations.
	notice, err := os.ReadFile(filepath.Join(dir, "NOTICE.txt"))
	if err != nil {
		t.Fatal(err)
	}
	ofl, err := os.ReadFile(filepath.Join("..", "..", "res", "noctwade", "onest-OFL.txt"))
	if err != nil {
		t.Fatal(err)
	}
	lf := func(s []byte) []byte { return bytes.ReplaceAll(s, []byte("\r\n"), []byte("\n")) }
	if !bytes.Contains(lf(notice), bytes.TrimSpace(lf(ofl))) {
		t.Fatal("missing Onest copyright or license in NOTICE.txt")
	}
	archive, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
	if err != nil {
		t.Fatal(err)
	}
	for _, entry := range archive.File {
		switch filepath.Base(entry.Name) {
		case "updates.txt", "onest-OFL.txt":
			t.Errorf("unexpected standalone file: %s", entry.Name)
		}
	}
	if e = replace(root, dir, func() error { return nil }); e != nil {
		t.Fatal(e)
	}
	for _, name := range managed {
		st, err := os.Stat(filepath.Join(root, name))
		if err != nil || st.Size() <= 3 {
			t.Fatal(name, err)
		}
	}
}
