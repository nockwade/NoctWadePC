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
	for _, name := range append(managed[:5:5], "config/data", "updates.txt") {
		if e := os.WriteFile(filepath.Join(root, name), []byte("old"), 0600); e != nil {
			t.Fatal(e)
		}
	}
	f, _ := os.Create(filepath.Join(dir, "release.zip"))
	z := zip.NewWriter(f)
	for _, name := range append(managed[:5:5], "config/data", "updates.txt", "../../bad") {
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
	if err := os.WriteFile(filepath.Join(dir, managed[0]), []byte("changed"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := prepareInstall(dir, d); err != nil {
		t.Fatal(err)
	}
	if got, err := os.ReadFile(filepath.Join(dir, managed[0])); err != nil || string(got) != "new" {
		t.Fatal("unexpected staged executable")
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
		for _, name := range append(managed[:5:5], "config/data", "updates.txt") {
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

func TestOfficialChannel(t *testing.T) {
	path := filepath.Join(t.TempDir(), "updates.txt")
	for _, v := range []string{"missing", "", "\ufeffnockwade/NoctWadePC\r\n", "nockwade/noctwadepc", "other/repo"} {
		if v != "missing" {
			if err := os.WriteFile(path, []byte(v), 0600); err != nil {
				t.Fatal(err)
			}
		}
		repo, err := channel(path)
		if v == "other/repo" {
			if err == nil {
				t.Fatal("wrong repo accepted")
			}
			continue
		}
		if err != nil || repo != "nockwade/NoctWadePC" {
			t.Fatal(v, repo, err)
		}
	}
}

func TestReleaseFeed(t *testing.T) {
	feed := `<feed xmlns="http://www.w3.org/2005/Atom"><entry><link href="https://github.com/nockwade/NoctWadePC/releases/tag/1.4.7-beta.1"/></entry><entry><link href="https://github.com/other/example/releases/tag/9.9.9"/></entry><entry><link href="https://github.com/nockwade/NoctWadePC/releases/tag/v1.4.6"/></entry></feed>`
	for _, current := range []string{"1.4.7-beta.1", "1.4.7-beta.0", "1.4.6"} {
		o, e := feedVersion(strings.NewReader(feed), current)
		if e != nil || o.Newer != (current == "1.4.7-beta.0") || o.url != "" || o.Digest != "" {
			t.Fatal(o, e)
		}
	}
	for _, bad := range []string{"<html/>", "<feed>", `<feed xmlns="http://www.w3.org/2005/Atom"/>`} {
		if _, e := feedVersion(strings.NewReader(bad), "1.4.6"); e == nil {
			t.Fatal("bad feed accepted")
		}
	}
}
