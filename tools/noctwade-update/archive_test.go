package main

import (
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Optional integration test against the actual Windows PowerShell archive.
func TestPackage(t *testing.T) {
	zip := os.Getenv("NOCTWADE_TEST_ZIP")
	if zip == "" {
		t.Skip("no package")
	}
	root := t.TempDir()
	dir := filepath.Join(root, ".nw-update-test")
	if e := os.Mkdir(dir, 0700); e != nil {
		t.Fatal(e)
	}
	data, e := os.ReadFile(zip)
	if e != nil {
		t.Fatal(e)
	}
	sum, e := os.ReadFile(zip + ".sha256")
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
