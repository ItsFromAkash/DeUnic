PREFIX ?= /usr/local
JOBS ?= 2

.PHONY: all build build-linux linux run ui lint check test test-core build-core \
	build-android android apk install-linux uninstall-linux clean help

all: build-linux

build: build-linux

## Build the Linux desktop app (UI bundle, CEF, icons) into build/linux/
build-linux:
	./scripts/build_linux.sh --build-only

## Build only the web UI into ui/dist/
ui:
	@test -d ui/node_modules || npm --prefix ui ci
	npm --prefix ui run build

## Run the Linux desktop app from build/linux/ (make build-linux first)
linux:
	@test -x build/linux/deunic || { echo "Run 'make build-linux' first." >&2; exit 1; }
	@test -f build/linux/ui/index.html || { echo "Linux UI bundle is missing; run 'make build-linux'." >&2; exit 1; }
	@test -f build/linux/unic.png || echo "Warning: build/linux/unic.png (window icon) is missing; rebuild with 'make build-linux'." >&2
	@test -d "$${DEUNIC_CEF_TMPDIR:-/tmp}" -a -w "$${DEUNIC_CEF_TMPDIR:-/tmp}" || { echo "CEF temporary directory is not writable." >&2; exit 1; }
	env TMPDIR="$${DEUNIC_CEF_TMPDIR:-/tmp}" ./build/linux/deunic

run: linux

## Lint the web UI
lint:
	npm --prefix ui run lint

## Configure and build the C++ core + tests into build/core/
build-core:
	cmake -S . -B build/core -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
	cmake --build build/core --parallel $(JOBS)

## Run the C++ core test suite
test-core: build-core
	ctest --test-dir build/core --output-on-failure

## Lint the UI and run the core tests
test: lint test-core

check: test

## Build the Android debug APK only (no device required)
build-android:
	./scripts/build_android.sh --build-only

apk: build-android
	@echo "APK: mobile/android/app/build/outputs/apk/debug/app-debug.apk"

## Build, install and launch the Android app on $$ANDROID_DEVICE (default 192.168.43.1:5555)
android:
	./scripts/build_android.sh

## Install the Linux app to $(PREFIX) (honors DESTDIR)
install-linux:
	@test -f build/linux/deunic || { echo "Run 'make build-linux' first." >&2; exit 1; }
	cmake --install build/linux --prefix "$(PREFIX)"
	@if [ -z "$${DESTDIR:-}" ]; then \
		command -v gtk-update-icon-cache >/dev/null 2>&1 && \
			gtk-update-icon-cache -q -t "$(PREFIX)/share/icons/hicolor" || true; \
		command -v update-desktop-database >/dev/null 2>&1 && \
			update-desktop-database -q "$(PREFIX)/share/applications" || true; \
	fi

## Remove files installed by 'make install-linux' (uses CMake install manifest)
uninstall-linux:
	@test -f build/linux/install_manifest.txt || { echo "No install manifest found; run 'make install-linux' first." >&2; exit 1; }
	xargs -a build/linux/install_manifest.txt rm -f
	@echo "Removed installed files listed in build/linux/install_manifest.txt"

## Remove build outputs (build/ and ui/dist/); keeps third_party/cef and node_modules
clean:
	rm -rf build ui/dist

## Show this help
help:
	@grep -E '^## ' $(MAKEFILE_LIST) | sed 's/^## /  /'
	@echo "Targets: build-linux, linux, ui, lint, test-core, test, build-android, android, install-linux, uninstall-linux, clean"
	@echo "Variables: PREFIX=$(PREFIX) JOBS=$(JOBS) (e.g. make install-linux PREFIX=/usr)"
