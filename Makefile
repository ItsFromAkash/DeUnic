.PHONY: build build-linux linux build-android android test-core

build: build-linux

build-linux:
	./scripts/build_linux.sh --build-only

linux:
	@test -x build/linux/deunic || { echo "Run 'make build-linux' first." >&2; exit 1; }
	@test -f build/linux/ui/index.html || { echo "Linux UI bundle is missing; run 'make build-linux'." >&2; exit 1; }
	@test -d "$${DEUNIC_CEF_TMPDIR:-/tmp}" -a -w "$${DEUNIC_CEF_TMPDIR:-/tmp}" || { echo "CEF temporary directory is not writable." >&2; exit 1; }
	env TMPDIR="$${DEUNIC_CEF_TMPDIR:-/tmp}" ./build/linux/deunic

build-android:
	./scripts/build_android.sh

android: build-android

test-core:
	cmake -S . -B build/core -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
	cmake --build build/core --parallel
	ctest --test-dir build/core --output-on-failure
