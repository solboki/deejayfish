#!/bin/sh
set -eu
IMAGE='sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008'
[ "$#" -eq 1 ]
[ -f "$1" ]
DIR=$(cd "$(dirname "$1")" && pwd -P)
FILE="/rpms/$(basename "$1")"
query() {
    docker run --rm --pull=never --platform linux/arm64 --network none --read-only --cap-drop ALL --security-opt no-new-privileges -v "$DIR:/rpms:ro" --entrypoint /usr/bin/rpm "$IMAGE" "$@" "$FILE"
}
header=$(query -qp --qf '%{NAME} %{VERSION} %{ARCH} %{LICENSE}')
[ "$header" = 'harbour-deejayfish 1.1.20 aarch64 AGPL-3.0-only AND MIT AND GPL-3.0-or-later' ] || { printf 'Unexpected RPM header: %s\n' "$header" >&2; exit 1; }
printf '%s\n' "$header"
release=$(query -qp --qf '%{RELEASE}')
case "$release" in 1|1.*) ;; *) echo 'Unexpected RPM release; expected 1.1.20 release 1' >&2; exit 1;; esac
printf 'Release: %s\n' "$release"
printf '\nRequirements:\n'
requirements=$(query -qpR)
printf '%s\n' "$requirements"
if printf '%s\n' "$requirements" | grep -Ei '(^python3([[:space:]]|$)|/usr/bin/python3([[:space:]]|$))' >/dev/null; then echo 'Unexpected phone-side Python requirement' >&2; exit 1; fi
printf '\nPayload:\n'
payload=$(query -qpl)
printf '%s\n' "$payload"
# Exactly one app desktop file: only host-specific Deezer registration.
for member in /usr/share/applications/harbour-deejayfish.desktop \
              /etc/sailjail/permissions/harbour-deejayfish.profile \
              /usr/share/harbour-deejayfish/tools/repair-link-chooser.sh \
              /usr/share/harbour-deejayfish/tools/refresh-link-chooser.sh \
              /usr/lib/systemd/user/harbour-deejayfish-links.service \
              /usr/lib/systemd/user/user-session.target.wants/harbour-deejayfish-links.service; do
    printf '%s\n' "$payload" | grep -Fx "$member" >/dev/null || { echo "Missing expected link handler file: $member" >&2; exit 1; }
done
printf '%s\n' "$payload" | grep -Eq '^/usr/lib(exec)?(64)?/harbour-deejayfish/finish-legacy-cleanup$' ||
    { echo 'Missing 1.1.11 upgrade helper.' >&2; exit 1; }
printf '\nUpgrade trigger:\n'
triggers=$(query -qp --triggers)
printf '%s\n' "$triggers"
printf '%s\n' "$triggers" | grep -Eq '^[[:space:]]*triggerun.*harbour-deejayfish = 1\.1\.11[[:space:]]*$' &&
    printf '%s\n' "$triggers" | grep -Fq '/harbour-deejayfish/finish-legacy-cleanup' ||
    { echo 'Missing versioned 1.1.11 removal trigger.' >&2; exit 1; }
if printf '%s\n' "$payload" | grep -E '/harbour-deejayfish-(shared-)?links\.(desktop|profile)$' >/dev/null; then
    echo 'Obsolete generic browser chooser in RPM' >&2; exit 1
fi
if [ "${OD_SECURITY_SCAN:-1}" = 1 ]; then
    printf '%s\n' "$payload" | grep -Fx /usr/share/harbour-deejayfish/build-provenance/govulncheck-passed.txt >/dev/null || { echo 'Audited scan receipt missing; refusing deployment' >&2; exit 1; }
fi
printf '\nScriptlets:\n'
scriptlets=$(query -qp --scripts)
printf '%s\n' "$scriptlets"
if ! printf '%s\n' "$scriptlets" | awk '
    /systemd-run --quiet --no-block --service-type=oneshot/ { queued++ }
    /systemd-run --quiet --wait --service-type=oneshot/ { waited++ }
    /run_bounded\(\)/ { old_watchdog++ }
    END { exit queued != 2 || waited != 1 || old_watchdog }
'; then
    echo 'Expected systemd jobs are missing from the RPM scriptlets.' >&2
    exit 1
fi
