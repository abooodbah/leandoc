#!/usr/bin/env bash
# L-05: the AppImage in a clean container that never had LeanDoc. Supports
# ubuntu, fedora and arch images. As root it:
#   1. runs the AppImage before GTK 4 and WebKitGTK 6.0 are installed and
#      checks the message that names the missing libraries and the packages,
#      on standard error and through a desktop dialog tool;
#      then, with a stand-in getconf that reports glibc 2.31, checks the
#      message that names the glibc floor;
#   2. installs the distribution's GTK 4 and WebKitGTK 6.0 packages;
#   3. runs --smoke-test on a fixture given by a relative path, once through
#      a FUSE mount and once with APPIMAGE_EXTRACT_AND_RUN=1, and checks that
#      it exits 0 and leaves no mount or process behind;
#   4. puts a broken /usr/share/leandoc/assets/reader.html in place, as an
#      installed .deb of another version would, and checks that the AppImage
#      still renders with its own assets;
#   5. times the first page with --trace-timing --exit-after-render.
# CI runs it in a fresh container started with --privileged (WebKit's bwrap
# sandbox needs user namespaces, and the FUSE mount needs /dev/fuse):
#   docker run --rm --privileged -v "$PWD:/w" -w /w fedora:45 \
#     bash tests/hosts/Test-AppImageLifecycle.sh release/LeanDoc-v0.5.0-linux-x86_64.AppImage
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "Usage: Test-AppImageLifecycle.sh <LeanDoc.AppImage>" >&2
  exit 2
fi
appimage_source=$(realpath -- "$1")
fixture=$(realpath -- tests/hosts/fixtures/smoke.docx)
runs=${LEANDOC_TIMING_RUNS:-10}
fail() { echo "$*" >&2; exit 1; }

# shellcheck disable=SC1091
. /etc/os-release
case "$ID" in
  ubuntu|debian)
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    install() { apt-get install -y --no-install-recommends "$@"; }
    tools=(xvfb xauth dbus-x11 fuse3 procps)
    libraries=(libgtk-4-1 libwebkitgtk-6.0-4)
    install_hint="sudo apt install libgtk-4-1 libwebkitgtk-6.0-4"
    ;;
  fedora)
    install() { dnf -y install --setopt=install_weak_deps=False "$@"; }
    tools=(xorg-x11-server-Xvfb xorg-x11-xauth dbus-daemon dbus-tools fuse3 procps-ng which)
    libraries=(gtk4 webkitgtk6.0)
    install_hint="sudo dnf install gtk4 webkitgtk6.0"
    ;;
  arch)
    # A full upgrade, so the packages installed below match the synced
    # repositories even after they move past the pinned image.
    pacman -Syu --noconfirm >/dev/null
    install() { pacman -S --noconfirm --needed "$@"; }
    tools=(xorg-server-xvfb xorg-xauth dbus fuse3 procps-ng which)
    libraries=(gtk4 webkitgtk-6.0)
    install_hint="sudo pacman -S gtk4 webkitgtk-6.0"
    ;;
  *)
    fail "Unsupported distribution: $ID"
    ;;
esac

echo "== $PRETTY_NAME, $(ldd --version | head -1)"
if command -v leandoc >/dev/null 2>&1 || [[ -e /usr/share/leandoc ]]; then
  fail "This container already has LeanDoc; the test needs one that never had it."
fi
install "${tools[@]}" >/tmp/tools.log 2>&1 || { tail -20 /tmp/tools.log; fail "Test tools did not install."; }

# A copy outside the bind mount, executable, as a user's download would be.
appimage=/opt/LeanDoc.AppImage
cp -- "$appimage_source" "$appimage"
chmod 0755 "$appimage"
echo "$(stat -c %s "$appimage") bytes: $(basename -- "$appimage_source")"
documents=$(mktemp -d)
cp -- "$fixture" "$documents/smoke.docx"
cd "$documents"

echo "== 1. without GTK 4 and WebKitGTK 6.0"
if ls /usr/lib*/libwebkitgtk-6.0.so.* /usr/lib/*/libwebkitgtk-6.0.so.* >/dev/null 2>&1; then
  fail "WebKitGTK 6.0 is already installed, so the missing-library case cannot run."
fi
# A stand-in for zenity records what a desktop launch would have shown.
fake_bin=$(mktemp -d)
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > %s/zenity.args\n' "$fake_bin" >"$fake_bin/zenity"
chmod 0755 "$fake_bin/zenity"
status=0
DISPLAY=:404 PATH="$fake_bin:$PATH" "$appimage" --smoke-test smoke.docx >/tmp/missing.out 2>/tmp/missing.err || status=$?
cat /tmp/missing.err
[[ $status -eq 127 ]] || fail "Expected exit 127 without the libraries, got $status."
grep -q 'libwebkitgtk-6.0.so.4' /tmp/missing.err || fail "The message does not name libwebkitgtk-6.0.so.4."
grep -qF "$install_hint" /tmp/missing.err || fail "The message does not give: $install_hint"
[[ -f "$fake_bin/zenity.args" ]] || fail "No desktop dialog was shown for a launch with a display."
grep -q 'libwebkitgtk-6.0.so.4' "$fake_bin/zenity.args" || fail "The dialog does not name the missing library."
rm -rf "$fake_bin"

echo "== 1b. a C library older than the one LeanDoc was built against"
# Every image here has glibc 2.39 or newer, so a stand-in getconf reports 2.31.
fake_bin=$(mktemp -d)
printf '#!/bin/sh\necho "glibc 2.31"\n' >"$fake_bin/getconf"
chmod 0755 "$fake_bin/getconf"
status=0
PATH="$fake_bin:$PATH" "$appimage" --smoke-test smoke.docx >/dev/null 2>/tmp/glibc.err || status=$?
cat /tmp/glibc.err
[[ $status -eq 127 ]] || fail "Expected exit 127 with glibc 2.31, got $status."
grep -qE 'needs the GNU C library [0-9]+\.[0-9]+ or newer; this system has 2\.31\.' /tmp/glibc.err ||
  fail "The message does not name the glibc floor and the system's glibc."
rm -rf "$fake_bin"

echo "== 2. install the distribution's GTK 4 and WebKitGTK 6.0"
install "${libraries[@]}" >/tmp/libraries.log 2>&1 || { tail -20 /tmp/libraries.log; fail "The libraries did not install."; }
for package in "${libraries[@]}"; do echo "installed $package"; done

export WEBKIT_DISABLE_COMPOSITING_MODE=1 GTK_A11Y=none
smoke() { # label, then any environment assignments for the run
  local label=$1 output status=0
  shift
  output=$(env "$@" timeout 90 dbus-run-session -- xvfb-run -a "$appimage" --smoke-test smoke.docx 2>&1) || status=$?
  if [[ $status -ne 0 ]] || ! grep -q 'LeanDoc Linux smoke: PASS' <<<"$output"; then
    tail -30 <<<"$output"
    fail "The AppImage failed its smoke test ($label, exit $status)."
  fi
  echo "$label: LeanDoc Linux smoke: PASS, exit 0"
  # The runtime unmounts and WebKit's helpers exit just after LeanDoc does,
  # so allow them up to 3 seconds.
  local wait
  for ((wait = 0; wait < 30; wait++)); do
    grep -qs ' /tmp/.mount_' /proc/mounts ||
      pgrep -f 'usr/bin/leandoc|WebKitWebProcess|WebKitNetworkProcess' >/dev/null || break
    sleep 0.1
  done
  if grep -qs ' /tmp/.mount_' /proc/mounts; then
    fail "The AppImage left its mount behind ($label)."
  fi
  if pgrep -f 'usr/bin/leandoc|WebKitWebProcess|WebKitNetworkProcess' >/dev/null; then
    pgrep -af 'usr/bin/leandoc|WebKitWebProcess|WebKitNetworkProcess' >&2
    fail "LeanDoc processes are still running ($label)."
  fi
}

echo "== 3. smoke test with a relative document path"
smoke "FUSE mount"
smoke "extract and run" APPIMAGE_EXTRACT_AND_RUN=1

echo "== 4. a different reader.html in /usr/share/leandoc/assets"
mkdir -p /usr/share/leandoc/assets
printf '<!doctype html><title>not this one</title>\n' >/usr/share/leandoc/assets/reader.html
smoke "beside another version's assets"
rm -rf /usr/share/leandoc

echo "== 5. first page, $runs runs"
# "rendered" counts from the start of the leandoc process; the wall time also
# holds the AppImage runtime's mount, Xvfb and D-Bus start-up, and the exit.
median() { sort -n | awk '{a[NR]=$1} END {print (NR % 2) ? a[(NR + 1) / 2] : int((a[NR / 2] + a[NR / 2 + 1]) / 2)}'; }
rendered=()
walls=()
for ((run = 1; run <= runs; run++)); do
  start=$(date +%s%N)
  line=$(timeout 90 dbus-run-session -- xvfb-run -a "$appimage" --trace-timing --exit-after-render=0 -- smoke.docx 2>/dev/null |
    grep -m1 '^LEANDOC_TIMING rendered ' || true)
  walls+=($(( ($(date +%s%N) - start) / 1000000 )))
  [[ -n $line ]] || fail "Run $run printed no rendered event."
  rendered+=("$(awk '{print $3}' <<<"$line")")
done
echo "AppImage first page: rendered median $(printf '%s\n' "${rendered[@]}" | median) ms" \
  "(runs: $(printf '%s ' "${rendered[@]}")), wall median $(printf '%s\n' "${walls[@]}" | median) ms" \
  "(runs: $(printf '%s ' "${walls[@]}"))"
echo "LeanDoc AppImage lifecycle check passed on $PRETTY_NAME."
