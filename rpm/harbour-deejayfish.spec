Name: harbour-deejayfish
Summary: Unofficial Deezer client for Sailfish OS
Version: 1.1.23
Release: 1
Group: Qt/Qt
License: AGPL-3.0-only AND MIT AND GPL-3.0-or-later
ExclusiveArch: aarch64
URL: https://github.com/newuser124531/deejayfish
Source0: %{name}-%{version}.tar.gz
BuildRequires: pkgconfig(sailfishapp)
BuildRequires: pkgconfig(qt5embedwidget)
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(Qt5Gui)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5Multimedia)
BuildRequires: pkgconfig(Qt5DBus)
BuildRequires: pkgconfig(Qt5Concurrent)
BuildRequires: pkgconfig(Qt5Network)
BuildRequires: pkgconfig(alsa)
BuildRequires: pkgconfig(libresource-glib)
BuildRequires: desktop-file-utils
BuildRequires: gcc-c++
BuildRequires: git
BuildRequires: curl
Requires: sailfishsilica-qt5
Requires: sailfish-components-webview-qt5
Requires: qt5-qtmultimedia
Requires: systemd-user-session-targets
Requires(posttrans): desktop-file-utils
Requires(posttrans): %{_bindir}/systemd-run
Requires(preun): %{_bindir}/systemd-run
Requires(postun): desktop-file-utils
Requires(postun): %{_bindir}/systemd-run
Conflicts: harbour-opendeezer

%description
Unofficial Deezer client for Sailfish OS. Browse and play music, use native
media controls, and save music for offline listening. Podcasts and radio are
available where supported. DeejayFish uses the OpenDeezer engine.

%pre
# Refuse updates while the executable is active; never kill the process.
for link in /proc/[0-9]*/exe; do
    target=$(readlink "$link" 2>/dev/null) || continue
    case "$target" in
        /usr/bin/harbour-deejayfish|/usr/bin/harbour-deejayfish\ \(deleted\))
            echo 'Close DeejayFish before installing.' >&2
            exit 1;;
    esac
done
exit 0

%prep
%autosetup -n %{name}-%{version}
# An archive or checkout can be ahead of the builder clock. qmake's Makefile
# target keeps regenerating while any of its prerequisites is in the future.
TZ=UTC0 find . -type f -exec touch -t 200001010000 {} +

%build
# Exercise the real SDK URL parser before building the application.
g++ -std=c++11 -fPIC $(pkg-config --cflags Qt5Core) tests/link_routing.cpp -o link-routing-test $(pkg-config --libs Qt5Core)
./link-routing-test
g++ -std=c++11 -fPIC $(pkg-config --cflags Qt5Core) tests/offline_storage.cpp src/offlinestorage.cpp -o offline-storage-test $(pkg-config --libs Qt5Core)
./offline-storage-test
g++ -std=c++11 -O2 -Wall -Wextra -Werror -fPIE -pie -pthread -fstack-protector-strong \
    -D_FORTIFY_SOURCE=2 packaging/finish-legacy-cleanup.cpp -o finish-legacy-cleanup
sh tools/build-core.sh
# Check the pages handed to a Sailplay car screen with the SDK's own validators.
mkdir -p sailplay-bridge-test
(cd sailplay-bridge-test && %qmake5 ../tests/sailplay/sailplay_bridge_test.pro && make %{?_smp_mflags} && ./sailplay-bridge-test)
cp sailplay-sdk/LICENSE build/core/sailplay-sdk-LICENSE
%qmake5
%make_build

%install
%qmake5_install
desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}.desktop
install -D -m 0644 build/core/upstream-revision.txt %{buildroot}%{_datadir}/%{name}/upstream-revision.txt
install -d %{buildroot}%{_datadir}/%{name}/build-provenance
install -m 0644 SOURCE-SHA256SUMS %{buildroot}%{_datadir}/%{name}/build-provenance/source-sha256sums.txt
install -m 0644 build/core/go-modules.json build/core/go.mod build/core/go.sum build/core/go-version.txt build/core/builder-packages.tsv build/core/security-scan-status.txt %{buildroot}%{_datadir}/%{name}/build-provenance/

if [ -f build/core/govulncheck-passed.txt ]; then
    install -m 0644 build/core/govulncheck.txt build/core/govulncheck-passed.txt %{buildroot}%{_datadir}/%{name}/build-provenance/
fi

install -d %{buildroot}%{_datadir}/%{name}/documentation
install -m 0644 README.md START-HERE.md PRIVACY.md SECURITY.md THIRD-PARTY-NOTICES.md RELEASE-NOTES.md RELEASE-CHECKLIST.md CHANGELOG.md CONTRIBUTING.md %{buildroot}%{_datadir}/%{name}/documentation/
install -d %{buildroot}%{_datadir}/%{name}/documentation/docs %{buildroot}%{_datadir}/%{name}/documentation/tests %{buildroot}%{_datadir}/%{name}/documentation/icons/128x128 %{buildroot}%{_datadir}/%{name}/documentation/icons/172x172
install -m 0644 docs/*.md %{buildroot}%{_datadir}/%{name}/documentation/docs/
install -m 0644 tests/DEVICE-TESTS.md %{buildroot}%{_datadir}/%{name}/documentation/tests/
install -m 0644 icons/128x128/harbour-deejayfish.png %{buildroot}%{_datadir}/%{name}/documentation/icons/128x128/
install -m 0644 icons/172x172/harbour-deejayfish.png %{buildroot}%{_datadir}/%{name}/documentation/icons/172x172/

install -D -m 0644 tools/repair-link-chooser.sh %{buildroot}%{_datadir}/%{name}/tools/repair-link-chooser.sh
install -D -m 0644 tools/refresh-link-chooser.sh %{buildroot}%{_datadir}/%{name}/tools/refresh-link-chooser.sh
install -D -m 0755 finish-legacy-cleanup %{buildroot}%{_libexecdir}/%{name}/finish-legacy-cleanup
install -D -m 0644 packaging/%{name}-links.service %{buildroot}%{_prefix}/lib/systemd/user/%{name}-links.service
install -d %{buildroot}%{_prefix}/lib/systemd/user/user-session.target.wants
ln -s ../%{name}-links.service %{buildroot}%{_prefix}/lib/systemd/user/user-session.target.wants/%{name}-links.service

%posttrans
# Run the cache and chooser work outside the RPM transaction.
%{_bindir}/systemd-run --quiet --no-block --service-type=oneshot \
    --property=TimeoutStartSec=30s --property=TimeoutStopSec=3s \
    /bin/sh %{_datadir}/%{name}/tools/refresh-link-chooser.sh register ||
    echo 'DeejayFish: chooser registration will retry at the next Sailfish login.' >&2

%preun
if [ "$1" -eq 0 ]; then
    # The user unit's ExecStop helper must still be present during removal.
    %{_bindir}/systemd-run --quiet --wait --service-type=oneshot \
        --property=TimeoutStartSec=20s --property=TimeoutStopSec=3s \
        /bin/sh %{_datadir}/%{name}/tools/refresh-link-chooser.sh unregister ||
        echo 'DeejayFish: could not remove the active session chooser registration.' >&2
fi

%postun
if [ "$1" -eq 0 ]; then
    %{_bindir}/systemd-run --quiet --no-block --service-type=oneshot \
        --property=TimeoutStartSec=10s --property=TimeoutStopSec=3s \
        %{_bindir}/update-desktop-database %{_datadir}/applications ||
        echo 'DeejayFish: application MIME cache refresh could not be queued.' >&2
fi

%triggerun -- %{name} = 1.1.11
# RPM runs this after installing our files and before the outgoing 1.1.11 hooks.
# Bind the independent service to this particular RPM process and its lifetime.
rpm_pid=$PPID
rpm_start=$(awk '$2 == "(rpm)" { print $22 }' /proc/"$rpm_pid"/stat 2>/dev/null) || exit 0
[ -n "$rpm_start" ] || exit 0
%{_bindir}/systemd-run --quiet --no-block --service-type=oneshot \
    --property=TimeoutStartSec=40s --property=TimeoutStopSec=3s \
    %{_libexecdir}/%{name}/finish-legacy-cleanup "$rpm_pid" "$rpm_start" ||
    echo 'DeejayFish: could not start the 1.1.11 upgrade helper.' >&2

%files
%license LICENSE LICENSE.bootstrap build/core/upstream-LICENSE build/core/sailplay-sdk-LICENSE
%{_bindir}/%{name}
%{_libexecdir}/%{name}/finish-legacy-cleanup
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_prefix}/lib/systemd/user/%{name}-links.service
%{_prefix}/lib/systemd/user/user-session.target.wants/%{name}-links.service
%config(noreplace) %{_sysconfdir}/sailjail/permissions/%{name}.profile
%{_datadir}/icons/hicolor/*/apps/%{name}.png
