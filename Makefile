# Builds NoctWadePC against the Qt 6 of this system: make, then sudo make install.
# The installation guide lists the packages each distribution needs, under "Build from source".

PREFIX ?= /usr/local
JOBS ?= $(shell nproc 2>/dev/null || echo 2)
# RULESETS=0 leaves out the rule-sets of the route presets, which NoctWadePC then downloads on first use.
RULESETS ?= 1
CMAKE_FLAGS ?=

BUILD := $(CURDIR)/build
LIBDIR := $(PREFIX)/lib/noctwade

# Distributions set GOTOOLCHAIN=local; auto lets an older go download the version core/go.mod asks for.
export GOTOOLCHAIN ?= auto

.PHONY: all check gui core install uninstall clean

all: gui core $(if $(filter 1,$(RULESETS)),$(BUILD)/rule-sets)

check:
	@[ "$$(uname -s)" = Linux ] || { echo "This Makefile builds NoctWadePC for Linux" >&2; exit 1; }
	@for tool in cmake go protoc sha256sum; do \
		command -v $$tool >/dev/null || { echo "$$tool not found: install the packages the installation guide lists" >&2; exit 1; }; \
	done
	@v=$$(GOTOOLCHAIN=local go env GOVERSION | sed 's/^go//'); \
	[ "$$(printf '%s\n' 1.21 "$$v" | sort -V | head -n1)" = 1.21 ] || { echo "Go $$v is too old: Go 1.21 or newer is needed" >&2; exit 1; }

gui: check
	cmake -S . -B "$(BUILD)" -DCMAKE_BUILD_TYPE=Release -DNKR_PACKAGE=ON -DINPUT_VERSION="$$(tr -d '\r\n' < script/noctwade-version.txt)" $(CMAKE_FLAGS)
	cmake --build "$(BUILD)" --parallel $(JOBS)

# script/build_go.sh is the release builds' recipe. CRONET_PUREGO loads NaiveProxy's libcronet.so from next to the core.
core: check
	cd core && GOBIN="$(BUILD)/gobin" go install google.golang.org/protobuf/cmd/protoc-gen-go && \
		GOBIN="$(BUILD)/gobin" GOTOOLCHAIN=$$(go env GOVERSION) go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.6.2
	PATH="$(BUILD)/gobin:$$PATH" GOOS=linux GOARCH=$$(go env GOARCH) DEST="$(BUILD)/core" CRONET_PUREGO=1 \
		bash script/build_go.sh

$(BUILD)/rule-sets: res/rule-sets.sha256 $(wildcard res/rule-sets/*.srs)
	bash script/fetch_rulesets.sh "$@"

install:
	@[ -x "$(BUILD)/NoctWadePC" ] && [ -x "$(BUILD)/core/NoctWadePCCore" ] || { echo "Nothing to install: run make first" >&2; exit 1; }
	install -Dm755 "$(BUILD)/NoctWadePC" "$(DESTDIR)$(LIBDIR)/NoctWadePC"
	install -Dm755 "$(BUILD)/core/NoctWadePCCore" "$(DESTDIR)$(LIBDIR)/NoctWadePCCore"
	install -Dm644 "$(BUILD)/core/libcronet.so" "$(DESTDIR)$(LIBDIR)/libcronet.so"
	[ ! -d "$(BUILD)/rule-sets" ] || install -Dm644 -t "$(DESTDIR)$(LIBDIR)/rule-sets" "$(BUILD)"/rule-sets/*.srs
	install -d "$(DESTDIR)$(PREFIX)/bin" "$(DESTDIR)$(PREFIX)/share/applications"
	ln -sf "$(LIBDIR)/NoctWadePC" "$(DESTDIR)$(PREFIX)/bin/noctwade"
	install -Dm644 res/noctwade/NoctWadePC.png "$(DESTDIR)$(PREFIX)/share/icons/hicolor/512x512/apps/noctwade.png"
	printf '%s\n' '[Desktop Entry]' 'Type=Application' 'Name=NoctWadePC' \
		'Comment=Qt based cross-platform GUI proxy configuration manager (backend: sing-box)' \
		'Exec=$(LIBDIR)/NoctWadePC' 'Icon=noctwade' 'Terminal=false' 'Categories=Network;' 'StartupWMClass=NoctWadePC' \
		>"$(DESTDIR)$(PREFIX)/share/applications/NoctWadePC.desktop"

uninstall:
	rm -f "$(DESTDIR)$(PREFIX)/bin/noctwade" "$(DESTDIR)$(PREFIX)/share/applications/NoctWadePC.desktop" \
		"$(DESTDIR)$(PREFIX)/share/icons/hicolor/512x512/apps/noctwade.png"
	rm -rf "$(DESTDIR)$(LIBDIR)"

clean:
	rm -rf "$(BUILD)"
