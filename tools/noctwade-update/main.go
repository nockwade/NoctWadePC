package main

import (
	"archive/zip"
	"crypto/sha256"
	"encoding/json"
	"encoding/xml"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"slices"
	"strconv"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

const limit = 256 << 20
const officialRepo = "nockwade/NoctWadePC"

// Previously shipped local builds had an empty channel file. Resolve them to
// the official project; do not allow a stray file to redirect executable updates.
func channel(path string) (string, error) {
	data, err := os.ReadFile(path)
	if err != nil && !os.IsNotExist(err) {
		return "", err
	}
	value := strings.TrimSpace(strings.TrimPrefix(string(data), "\ufeff"))
	if value != "" && !strings.EqualFold(value, officialRepo) {
		return "", fmt.Errorf("Неизвестный канал обновлений. Ожидается %s в updates.txt", officialRepo)
	}
	return officialRepo, nil
}

var versionRE = regexp.MustCompile(`^v?([0-9]{1,6})\.([0-9]{1,6})\.([0-9]{1,6})(?:-beta\.([0-9]{1,6}))?$`)

func version(s string) []int {
	m := versionRE.FindStringSubmatch(s)
	if m == nil {
		return nil
	}
	v := make([]int, 4)
	for i := range v {
		v[i], _ = strconv.Atoi(m[i+1])
	}
	if m[4] == "" {
		v[3] = 1000000
	}
	return v
}

type release struct {
	Tag        string `json:"tag_name"`
	Draft      bool
	Prerelease bool
	Body       string
	Assets     []struct {
		Name, Digest string
		Size         int64
	}
}
type offer struct {
	Repo   string `json:"repo"`
	Tag    string `json:"tag"`
	Notes  string `json:"notes"`
	Newer  bool   `json:"newer"`
	Digest string `json:"digest"`
	Size   int64  `json:"size"`
	url    string
}

func selectOffer(repo, current string, r release) (offer, error) {
	o := offer{Repo: repo, Tag: r.Tag, Notes: r.Body}
	a, b := version(current), version(r.Tag)
	if a == nil || b == nil || r.Draft || r.Prerelease != strings.Contains(r.Tag, "-beta.") || (r.Prerelease && !strings.Contains(current, "-beta.")) {
		return o, errors.New("Неизвестный формат релиза NoctWadePC")
	}
	if slices.Compare(b, a) <= 0 {
		return o, nil
	}
	o.Newer = true
	name := "NoctWadePC-" + strings.TrimPrefix(r.Tag, "v") + "-win64.zip"
	for _, asset := range r.Assets {
		if asset.Name == name && asset.Size > 0 && asset.Size <= limit && regexp.MustCompile(`^sha256:[a-f0-9]{64}$`).MatchString(asset.Digest) {
			o.Digest = asset.Digest
			o.Size = asset.Size
			o.url = "https://github.com/" + repo + "/releases/download/" + r.Tag + "/" + name
			return o, nil
		}
	}
	return o, fmt.Errorf("Нет подходящего архива %s с SHA-256", name)
}

type quotaError struct{ message string }

func (e *quotaError) Error() string { return e.message }

// The public Atom feed can identify a version but never authorizes a download.
func feedVersion(body io.Reader, current string) (offer, error) {
	var feed struct {
		XMLName xml.Name `xml:"http://www.w3.org/2005/Atom feed"`
		Entries []struct {
			Links []struct {
				Href string `xml:"href,attr"`
			} `xml:"link"`
		} `xml:"entry"`
	}
	if err := xml.NewDecoder(io.LimitReader(body, 4<<20)).Decode(&feed); err != nil {
		return offer{}, err
	}
	if version(current) == nil {
		return offer{}, errors.New("Неизвестная версия клиента")
	}
	var list []release
	for _, entry := range feed.Entries {
		for _, link := range entry.Links {
			tag, ok := strings.CutPrefix(link.Href, "https://github.com/"+officialRepo+"/releases/tag/")
			if ok && version(tag) != nil {
				list = append(list, release{Tag: tag, Prerelease: strings.Contains(tag, "-beta.")})
			}
		}
	}
	best, err := newest(current, list)
	if err != nil {
		return offer{}, err
	}
	return offer{Repo: officialRepo, Tag: best.Tag, Newer: slices.Compare(version(best.Tag), version(current)) > 0}, nil
}

func checkFeed(current string, quota error) error {
	body, err := get("https://github.com/"+officialRepo+"/releases.atom", 12*time.Second)
	if err != nil {
		return quota
	}
	defer body.Close()
	o, err := feedVersion(body, current)
	if err != nil {
		return quota
	}
	if o.Newer {
		return fmt.Errorf("Доступна версия %s. Для проверки архива и установки нужен доступ к GitHub API. %w", o.Tag, quota)
	}
	emit(o)
	return nil
}
func get(url string, timeout time.Duration) (io.ReadCloser, error) {
	c := http.Client{Timeout: timeout, CheckRedirect: func(req *http.Request, via []*http.Request) error {
		if len(via) > 5 || req.URL.Scheme != "https" || !slices.Contains([]string{"release-assets.githubusercontent.com", "objects.githubusercontent.com"}, req.URL.Host) {
			return errors.New("redirect")
		}
		return nil
	}}
	req, err := http.NewRequest(http.MethodGet, url, nil)
	if err != nil {
		return nil, err
	}
	req.Header.Set("User-Agent", "NoctWadePC-Updater")
	if req.URL.Host == "api.github.com" {
		req.Header.Set("Accept", "application/vnd.github+json")
	}
	res, err := c.Do(req)
	if err != nil {
		return nil, errors.New("Не удалось подключиться к GitHub. Проверьте сеть и адрес репозитория.")
	}
	if res.StatusCode != 200 {
		res.Body.Close()
		if res.StatusCode == http.StatusTooManyRequests || (res.StatusCode == http.StatusForbidden && res.Header.Get("X-RateLimit-Remaining") == "0") {
			if reset, err := strconv.ParseInt(res.Header.Get("X-RateLimit-Reset"), 10, 64); err == nil && reset > time.Now().Unix() {
				return nil, &quotaError{fmt.Sprintf("Общий лимит GitHub API для внешнего IP исчерпан. Повторите после %s (местное время).", time.Unix(reset, 0).Format("15:04:05"))}
			}
			return nil, &quotaError{"Общий лимит GitHub API исчерпан. Повторите проверку позже."}
		}
		if res.StatusCode == http.StatusNotFound {
			return nil, errors.New("Репозиторий или файл релиза недоступен. Повторите проверку позже.")
		}
		return nil, fmt.Errorf("GitHub: %s. Проверьте доступ и наличие опубликованного релиза.", res.Status)
	}
	return res.Body, nil
}
func emit(v any) { json.NewEncoder(os.Stdout).Encode(v) }
func newest(current string, all []release) (release, error) {
	var best release
	for _, r := range all {
		v := version(r.Tag)
		if v == nil || r.Draft || r.Prerelease != strings.Contains(r.Tag, "-beta.") || (r.Prerelease && !strings.Contains(current, "-beta.")) {
			continue
		}
		if slices.Compare(v, version(best.Tag)) > 0 {
			best = r
		}
	}
	if best.Tag == "" {
		return best, errors.New("Нет опубликованных версий для этого канала")
	}
	return best, nil
}
func query(args []string) error {
	repo, err := channel("updates.txt")
	if err != nil {
		return err
	}
	body, err := get("https://api.github.com/repos/"+repo+"/releases?per_page=30", 25*time.Second)
	if err != nil {
		var quota *quotaError
		if args[0] == "check" && errors.As(err, &quota) {
			return checkFeed(args[1], quota)
		}
		return err
	}
	defer body.Close()
	var releases []release
	if err = json.NewDecoder(io.LimitReader(body, 8<<20)).Decode(&releases); err != nil {
		return err
	}
	r, err := newest(args[1], releases)
	if err != nil {
		return err
	}
	o, err := selectOffer(repo, args[1], r)
	if err != nil {
		return err
	}
	if args[0] == "check" {
		emit(o)
		return nil
	}
	if !o.Newer || o.Digest != args[2] || o.Tag != args[3] {
		return errors.New("Релиз изменился. Проверьте обновления заново.")
	}
	stream, err := get(o.url, 10*time.Minute)
	if err != nil {
		return err
	}
	defer stream.Close()
	name := filepath.Join(args[4], "release.zip")
	f, err := os.OpenFile(name, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if err != nil {
		return err
	}
	defer f.Close()
	h := sha256.New()
	w := io.MultiWriter(h, f)
	for i := int64(1); i <= 100; i++ {
		if _, err = io.CopyN(w, stream, o.Size*i/100-o.Size*(i-1)/100); err != nil {
			return err
		}
		if i < 100 {
			emit(map[string]int64{"progress": i})
		}
	}
	if _, err = io.CopyN(io.Discard, stream, 1); err != io.EOF {
		return errors.New("Размер архива не совпадает с данными релиза.")
	}
	if fmt.Sprintf("sha256:%x", h.Sum(nil)) != o.Digest {
		return errors.New("SHA-256 не совпадает. Установка отменена.")
	}
	if err = f.Close(); err != nil {
		return err
	}
	// Verify that the checked archive is installable before asking the app to exit.
	if err = unpack(args[4], o.Digest); err != nil {
		return err
	}
	emit(o)
	return nil
}

var managed = []string{"NoctWadePC.exe", "NoctWadePCCore.exe", "libcronet.dll", "NoctWadePCUpdate.exe", "wintun.dll", "LICENSE", "NOTICE.txt"}

func unpack(dir, digest string) error {
	f, err := os.Open(filepath.Join(dir, "release.zip"))
	if err != nil {
		return err
	}
	defer f.Close()
	h := sha256.New()
	n, err := io.Copy(h, io.LimitReader(f, limit+1))
	if err != nil || n > limit || fmt.Sprintf("sha256:%x", h.Sum(nil)) != digest {
		return errors.New("Повреждён архив")
	}
	z, err := zip.NewReader(f, n)
	if err != nil {
		return err
	}
	left := int64(512 << 20)
	seen := map[string]bool{}
	for _, e := range z.File {
		path := strings.ReplaceAll(e.Name, `\`, "/")
		name, ok := strings.CutPrefix(path, "NoctWadePC/")
		if !ok || !slices.Contains(managed, name) {
			continue
		}
		if seen[name] || !e.Mode().IsRegular() || e.UncompressedSize64 > uint64(left) || e.UncompressedSize64 == 0 {
			return errors.New("Некорректный файл в архиве")
		}
		seen[name] = true
		in, err := e.Open()
		if err != nil {
			return err
		}
		out, err := os.OpenFile(filepath.Join(dir, name), os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
		if err != nil {
			in.Close()
			return err
		}
		size, err := io.Copy(out, io.LimitReader(in, left+1))
		in.Close()
		ce := out.Close()
		if err != nil {
			return err
		}
		if ce != nil {
			return ce
		}
		left -= size
		if left < 0 {
			return errors.New("Слишком большой архив")
		}
	}
	for _, name := range managed[:5] {
		if !seen[name] {
			return fmt.Errorf("В архиве отсутствует %s", name)
		}
	}
	return nil
}
func replace(root, dir string, start func() error) (err error) {
	var undo []func() error
	defer func() {
		if err != nil {
			for i := len(undo) - 1; i >= 0; i-- {
				err = errors.Join(err, undo[i]())
			}
		}
	}()
	for _, name := range managed {
		src, dst := filepath.Join(dir, name), filepath.Join(root, name)
		backup := src + ".old"
		if _, e := os.Stat(src); os.IsNotExist(e) {
			continue
		}
		if fi, e := os.Lstat(dst); e == nil {
			if !fi.Mode().IsRegular() {
				return fmt.Errorf("Невозможно заменить %s", name)
			}
			if err = os.Rename(dst, backup); err != nil {
				return err
			}
			undo = append(undo, func() error { return os.Rename(backup, dst) })
		} else if !os.IsNotExist(e) {
			return e
		}
		if err = os.Rename(src, dst); err != nil {
			return err
		}
		undo = append(undo, func() error { return os.Rename(dst, src) })
	}
	return start()
}

// Verify the archive again and extract a fresh set for the actual swap. Never
// install files left in the staging area after the client exits.
func prepareInstall(dir, digest string) error {
	for _, name := range managed {
		if err := os.Remove(filepath.Join(dir, name)); err != nil && !os.IsNotExist(err) {
			return err
		}
	}
	return unpack(dir, digest)
}
func install(args []string) error {
	exe, err := os.Executable()
	if err != nil {
		return err
	}
	dir := filepath.Dir(exe)
	root := filepath.Dir(dir)
	if !strings.HasPrefix(filepath.Base(dir), ".nw-update-") {
		return errors.New("Неверная папка")
	}
	pid, err := strconv.ParseUint(args[1], 10, 32)
	if err != nil {
		return err
	}
	handle, err := syscall.OpenProcess(syscall.SYNCHRONIZE, false, uint32(pid))
	if err == nil {
		defer syscall.CloseHandle(handle)
		state, e := syscall.WaitForSingleObject(handle, 90000)
		if e != nil || state != 0 {
			return errors.New("Клиент не завершил работу")
		}
	} else if err != syscall.Errno(87) {
		return err
	}

	cmd := exec.Command(filepath.Join(root, "NoctWadePC.exe"), args[3:]...)
	cmd.Dir = root
	if err = prepareInstall(dir, args[2]); err == nil {
		err = replace(root, dir, cmd.Start)
	}
	if err != nil {
		previous := exec.Command(filepath.Join(root, "NoctWadePC.exe"), args[3:]...)
		previous.Dir = root
		return errors.Join(err, previous.Start())
	}
	for _, name := range managed {
		os.Remove(filepath.Join(dir, name+".old"))
	}
	os.Remove(filepath.Join(dir, "release.zip"))
	return nil
}
func main() {
	a := os.Args[1:]
	if len(a) >= 3 && a[0] == "install" {
		if err := install(a); err != nil {
			text, _ := syscall.UTF16PtrFromString(err.Error())
			title, _ := syscall.UTF16PtrFromString("NoctWadePC — ошибка установки")
			syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(text)), uintptr(unsafe.Pointer(title)), 16)
			os.Exit(1)
		}
		return
	}
	if len(a) == 2 && a[0] == "check" || len(a) == 5 && a[0] == "fetch" {
		if err := query(a); err != nil {
			emit(map[string]string{"error": err.Error()})
			os.Exit(1)
		}
		return
	}
	os.Exit(2)
}
