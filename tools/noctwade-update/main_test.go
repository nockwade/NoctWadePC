package main

import (
	"archive/zip"
	"crypto/sha256"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestReleases(t *testing.T) {
	var r release
	if err := json.Unmarshal([]byte(`{"prerelease":true,"tag_name":"v1.4.7-beta.16","assets":[{"name":"NoctWadePC-1.4.7-beta.16-win64.zip","size":20,"digest":"sha256:`+strings.Repeat("a", 64)+`"}]}`), &r); err != nil {
		t.Fatal(err)
	}
	for _, current := range []string{"1.4.7-beta.9", "1.4.7-beta.15", "1.4.7-beta.16", "1.4.7-beta.20", "1.5.0-beta.1"} {
		o, e := selectOffer("a/b", current, r)
		if e != nil || o.Newer != (strings.HasSuffix(current, ".9") || strings.HasSuffix(current, ".15")) {
			t.Fatal(current, o, e)
		}
	}
	r.Assets[0].Digest = ""
	if _, e := selectOffer("a/b", "1.4.7-beta.15", r); e == nil {
		t.Fatal("missing digest")
	}
	for _, s := range []string{"1.4.8-alpha.1", "1.4.7-beta.16/..", "v1.4.7-beta1"} {
		if version(s) != nil {
			t.Fatal(s)
		}
	}
}
func TestInstall(t *testing.T) {
	root := t.TempDir()
	dir := t.TempDir()
	os.Mkdir(filepath.Join(root, "config"), 0700)
	for _, name := range append(managed[:4:4], "config/data", "updates.txt") {
		if e := os.WriteFile(filepath.Join(root, name), []byte("old"), 0600); e != nil {
			t.Fatal(e)
		}
	}
	f, _ := os.Create(filepath.Join(dir, "release.zip"))
	z := zip.NewWriter(f)
	for _, name := range append(managed[:4:4], "config/data", "updates.txt", "../../bad") {
		w, _ := z.Create(`NoctWadePC\` + name)
		fmt.Fprint(w, "new")
	}
	z.Close()
	f.Close()
	b, _ := os.ReadFile(f.Name())
	d := fmt.Sprintf("sha256:%x", sha256.Sum256(b))
	if unpack(dir, "wrong") == nil {
		t.Fatal("digest")
	}
	if e := unpack(dir, d); e != nil {
		t.Fatal(e)
	}
	for _, fail := range []bool{true, false} {
		err := replace(root, dir, func() error {
			if fail {
				return errors.New("test")
			}
			return nil
		})
		if fail != (err != nil) {
			t.Fatal(err)
		}
		for _, name := range append(managed[:4:4], "config/data", "updates.txt") {
			v, _ := os.ReadFile(filepath.Join(root, name))
			if (string(v) == "new") != (!fail && name != "config/data" && name != "updates.txt") {
				t.Fatal(name, string(v))
			}
		}
	}
}

func TestChannels(t *testing.T) {
	all := []release{{Tag: "1.4.7-beta.11", Prerelease: true}, {Tag: "1.4.7-beta.2", Prerelease: true}, {Tag: "1.4.8", Draft: true}, {Tag: "1.4.6"}}
	for current, want := range map[string]string{"1.4.7-beta.1": "1.4.7-beta.11", "1.4.6": "1.4.6"} {
		got, e := newest(current, all)
		if e != nil || got.Tag != want {
			t.Fatal(got, e)
		}
	}
	r, e := newest("1.4.7-beta.11", append(all, release{Tag: "1.4.7"}))
	if e != nil || r.Tag != "1.4.7" {
		t.Fatal(r, e)
	}
}
