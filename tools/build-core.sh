#!/bin/sh
# Executed INSIDE the ARM64 RPM builder after BuildRequires resolution.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
cd "$ROOT"
[ "$(uname -m)" = aarch64 ]
mkdir -p build/core build/dependencies
rm -f build/core/govulncheck-passed.txt build/core/govulncheck.txt build/core/security-scan-status.txt
DEPS="$ROOT/build/dependencies"
GO_VERSION=1.27.5
GO_SHA=6646f0fca41f88090aef3ebbfc2b93a80b33c329f16f8a140302809eea0ebbdb
UPSTREAM_TAG=v3.2.1
printf '%s\n' '=== Fetch verified ARM64 Go compiler ==='
curl --fail --location --retry 2 --connect-timeout 20 --max-time 300 "https://go.dev/dl/go${GO_VERSION}.linux-arm64.tar.gz" -o "$DEPS/go.tar.gz"
printf '%s  %s\n' "$GO_SHA" "$DEPS/go.tar.gz" | sha256sum -c -
tar -C "$DEPS" -xzf "$DEPS/go.tar.gz"
export PATH="$DEPS/go/bin:$PATH"
export GOTOOLCHAIN=local GOOS=linux GOARCH=arm64 CGO_ENABLED=1 GOFLAGS=-mod=readonly
export GOPATH="$DEPS/gopath" GOCACHE="$DEPS/gocache" GOMODCACHE="$DEPS/gopath/pkg/mod"
export GOPROXY=https://proxy.golang.org GOSUMDB=sum.golang.org
export GOPRIVATE= GONOSUMDB= GONOPROXY= GOINSECURE= GOENV=off GOWORK=off
[ "$(go version)" = "go version go${GO_VERSION} linux/arm64" ] || { echo 'Unexpected Go toolchain; refusing build' >&2; exit 1; }
printf '%s\n' '=== Fetch upstream release ==='
GIT_TERMINAL_PROMPT=0 git -c credential.helper= clone --depth 1 --branch "$UPSTREAM_TAG" --single-branch https://github.com/Cycl0o0/OpenDeezer.git "$DEPS/upstream"
cd "$DEPS/upstream"
REV=$(git rev-parse HEAD)
[ "$REV" = a32bef06b86b0eb7b62f69ca60b2574b3c402e73 ] || { echo 'Unexpected v3.2.1 commit; refusing build' >&2; exit 1; }
printf '%s %s\n' "$UPSTREAM_TAG" "$REV" > "$ROOT/build/core/upstream-revision.txt"
cp LICENSE "$ROOT/build/core/upstream-LICENSE"
cp "$ROOT/engine-extension/sailfish.go" corelib/sailfish_extension.go
cp "$ROOT/engine-extension/offline_start.go" corelib/sailfish_offline_start.go
cp "$ROOT/engine-extension/offline_start_test.go" corelib/sailfish_offline_start_test.go
cp "$ROOT/engine-extension/download_control.go" corelib/sailfish_download_control.go
cp "$ROOT/engine-extension/cast_control.go" corelib/sailfish_cast_control.go
mkdir -p internal/sfcast
cp "$ROOT/engine-extension/sfcast/"*.go internal/sfcast/
mkdir -p internal/sfdownload
cp "$ROOT/engine-extension/sfdownload/"*.go internal/sfdownload/
cp "$ROOT/engine-extension/artwork.go" corelib/sailfish_artwork.go
cp "$ROOT/engine-extension/profile_library.go" internal/deezer/sailfish_library.go
cp "$ROOT/engine-extension/profile_library_test.go" internal/deezer/sailfish_library_test.go
cp "$ROOT/engine-extension/library_actions.go" internal/deezer/sailfish_actions.go
cp "$ROOT/engine-extension/pipe_features.go" internal/deezer/sailfish_pipe.go
cp "$ROOT/engine-extension/family_profiles.go" internal/deezer/sailfish_family.go
cp "$ROOT/engine-extension/profile_context.go" internal/deezer/sailfish_profile_context.go
cp "$ROOT/engine-extension/profile_context_test.go" internal/deezer/sailfish_profile_context_test.go
cp "$ROOT/engine-extension/profile_playback_test.go" internal/deezer/sailfish_profile_playback_test.go
sha256sum -c "$ROOT/tools/profile-client-preimages.sha256"
git apply --check "$ROOT/tools/profile-client.patch"
git apply "$ROOT/tools/profile-client.patch"
sha256sum -c "$ROOT/tools/album-identity-preimages.sha256"
git apply --check "$ROOT/tools/album-identity.patch"
git apply "$ROOT/tools/album-identity.patch"
sha256sum -c "$ROOT/tools/no-file-export-preimages.sha256"
git apply --check "$ROOT/tools/no-file-export.patch"
git apply "$ROOT/tools/no-file-export.patch"
sha256sum -c "$ROOT/tools/playback-transition-preimages.sha256"
git apply --check "$ROOT/tools/playback-transition.patch"
git apply "$ROOT/tools/playback-transition.patch"
sha256sum -c "$ROOT/tools/offline-replacement-preimages.sha256"
git apply --check "$ROOT/tools/offline-replacement.patch"
git apply "$ROOT/tools/offline-replacement.patch"
cp "$ROOT/engine-extension/offline_audio_test.go" internal/audio/sailfish_offline_audio_test.go
sha256sum -c "$ROOT/tools/idle-output-preimages.sha256"
git apply --check "$ROOT/tools/idle-output.patch"
git apply "$ROOT/tools/idle-output.patch"
sha256sum -c "$ROOT/tools/queue-handoff-preimages.sha256"
git apply --check "$ROOT/tools/queue-handoff.patch"
git apply "$ROOT/tools/queue-handoff.patch"
sha256sum -c "$ROOT/tools/playlist-queue-preimages.sha256"
git apply --check "$ROOT/tools/playlist-queue.patch"
git apply "$ROOT/tools/playlist-queue.patch"
sha256sum -c "$ROOT/tools/queue-edit-preimages.sha256"
git apply --check "$ROOT/tools/queue-edit.patch"
git apply "$ROOT/tools/queue-edit.patch"
cp "$ROOT/engine-extension/playlist_queue.go" corelib/sailfish_playlist_queue.go
cp "$ROOT/engine-extension/playlist_queue_test.go" corelib/sailfish_playlist_queue_test.go
cp "$ROOT/engine-extension/idle_output.go" internal/audio/sailfish_idle_output.go
cp "$ROOT/engine-extension/idle_output_test.go" internal/audio/sailfish_idle_output_test.go
cp "$ROOT/engine-extension/idle_output_malgo.go" internal/audio/sailfish_idle_output_malgo.go
cp "$ROOT/engine-extension/album_catalog.go" internal/deezer/sailfish_album_catalog.go
cp "$ROOT/engine-extension/album_catalog_test.go" internal/deezer/sailfish_album_catalog_test.go
cp "$ROOT/engine-extension/family_profiles_test.go" internal/deezer/sailfish_family_test.go
cp "$ROOT/engine-extension/editorial.go" internal/deezer/sailfish_editorial.go
cp "$ROOT/engine-extension/editorial_test.go" internal/deezer/sailfish_editorial_test.go
cp "$ROOT/engine-extension/next_features.go" internal/deezer/sailfish_next.go
cp "$ROOT/engine-extension/next_features_test.go" internal/deezer/sailfish_next_test.go
cp "$ROOT/engine-extension/pipe_features_test.go" internal/deezer/sailfish_pipe_test.go
cp "$ROOT/engine-extension/library_actions_test.go" internal/deezer/sailfish_actions_test.go
cp "$ROOT/engine-extension/cache_actions.go" internal/mediacache/sailfish_actions.go
cp "$ROOT/engine-extension/cache_actions_test.go" internal/mediacache/sailfish_actions_test.go
sh "$ROOT/tools/patch-cache.sh"
sha256sum -c "$ROOT/tools/offline-storage-preimages.sha256"
git apply --check "$ROOT/tools/offline-storage.patch"
git apply "$ROOT/tools/offline-storage.patch"
gofmt -w internal/mediacache/cache.go
printf '%s\n' '=== Verify pinned security dependencies ==='
sh "$ROOT/tools/verify-go-deps.sh"
printf '%s\n' '=== Build native engine ==='
go version
go mod download
go mod verify
go list -m -json all > "$ROOT/build/core/go-modules.json"
cp go.mod go.sum "$ROOT/build/core/"
go version > "$ROOT/build/core/go-version.txt"
# Inventory, not proof of RPM signature trust.
LC_ALL=C rpm -qa --qf '%{NAME}\t%{VERSION}-%{RELEASE}\t%{ARCH}\n' | LC_ALL=C sort > "$ROOT/build/core/builder-packages.tsv"
test -s "$ROOT/build/core/builder-packages.tsv"
go test -p 2 ./internal/deezer -run '^(TestSF|TestPrepareStream)' -count=1
go test -p 2 ./internal/mediacache -run "^TestSF" -count=1
go test -p 2 ./internal/sfdownload ./internal/sfcast -count=1
go test -p 2 ./internal/queue -count=1
go test -p 2 ./internal/audio ./corelib -run '^(TestSF|TestGapless|TestEngineQueueAutoAdvance|TestEnginePlaySkipping|TestRepeatShuffleToggleClearsArmedPreload)' -count=1
printf '%s\n' '=== Security analysis (exact patched source) ==='
go vet ./corelib ./internal/deezer ./internal/mediacache ./internal/sfdownload ./internal/sfcast ./internal/audio ./internal/queue
printf '%s\n' 'go vet: passed' > "$ROOT/build/core/security-scan-status.txt"
if [ "${OD_SECURITY_SCAN:-1}" = 1 ]; then
    # Scanner uses a separate tool module; scan the actual patched corelib.
    if go run golang.org/x/vuln/cmd/govulncheck@v1.10.0 -show verbose ./corelib > "$ROOT/build/core/govulncheck.txt" 2>&1; then
        cat "$ROOT/build/core/govulncheck.txt"
        printf '%s\n' 'govulncheck v1.10.0: passed' >> "$ROOT/build/core/security-scan-status.txt"
        printf '%s\n' 'Successful source-mode Go vulnerability scan' > "$ROOT/build/core/govulncheck-passed.txt"
    else
        cat "$ROOT/build/core/govulncheck.txt" >&2
        echo 'Vulnerability scan found a problem or could not complete; refusing audited build.' >&2
        exit 1
    fi
else
    printf '%s\n' 'govulncheck: not requested' >> "$ROOT/build/core/security-scan-status.txt"
fi
go build -p 2 -trimpath -buildvcs=false -buildmode=c-archive -o "$ROOT/build/core/libdeezercore.a" ./corelib
test -s "$ROOT/build/core/libdeezercore.a"
test -s "$ROOT/build/core/libdeezercore.h"
if grep -Eq "(DZDownloadTrack|DZDownloadAlbum|DZDownloadPlaylist|DZDownloadDir|DZSetDownloadDir|DZSwitchProfile|DZProfilesJSON)[[:space:]]*[(]" "$ROOT/build/core/libdeezercore.h"; then
    echo "Unexpected file export or in-process profile API; refusing build" >&2; exit 1
fi
# Compile the C++ frontend against the actual generated ABI, not a guessed header.
printf '%s\n' '=== Native engine archive ready ==='
