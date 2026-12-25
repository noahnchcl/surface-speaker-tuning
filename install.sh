#!/bin/bash
# SPDX-License-Identifier: MIT
# Installs for the current user only, no root needed.
set -euo pipefail; cd "$(dirname "$0")"
usage(){ cat <<'U'
usage: ./install.sh [--sink NAME] [--id 1284] [SOURCE]
SOURCE: Surface driver package (.msi), mounted Windows partition, or a SurfaceAPO_*.json.
        Without SOURCE all mounted Windows partitions are searched.
U
exit "${1:-0}"; }
die(){ echo "error: $*" >&2; exit 1; }
SINK= ID= SRC=
while [ $# -gt 0 ]; do case "$1" in --sink) SINK=${2:?}; shift 2;; --id) ID=${2:?}; shift 2;; -h|--help) usage;; -*) usage 2 >&2;; *) SRC=$1; shift;; esac; done
[ "$(id -u)" != 0 ] || die "run this as your normal user, not with sudo"
for c in gcc python3 pipewire pw-dump wpctl systemctl; do command -v $c >/dev/null || die "$c is missing (Ubuntu/Debian: sudo apt install build-essential python3 pipewire wireplumber)"; done
[ -n "$SINK" ] || SINK=$(pw-dump | python3 -c '
import json,sys
s=[p for o in json.JSONDecoder().raw_decode(sys.stdin.read())[0] for p in [(o.get("info") or {}).get("props") or {}]
   if p.get("media.class")=="Audio/Sink" and p.get("device.api")=="alsa" and "10ec" in p.get("alsa.components","").lower()
   and "hdmi" not in p["node.name"].lower() and "headphone" not in p["node.name"].lower()]
print(s[0]["node.name"] if len(s)==1 else "")')
[ -n "$SINK" ] || die "could not identify the built-in speakers, pass --sink NAME (see: pw-cli ls Node | grep alsa_output)"
[[ "$SINK" =~ ^[A-Za-z0-9._:-]+$ ]] || die "unexpected sink name"
if [ -z "$SRC" ]; then
  while IFS= read -r m; do [ -d "$m/Windows/System32/DriverStore/FileRepository" ] && SRC=$m; done < <(findmnt -rno TARGET | while IFS= read -r l; do printf '%b\n' "$l"; done)
  [ -n "$SRC" ] || die "no mounted Windows partition found. Download the driver package for your model (see README) and run: ./install.sh FILE.msi"
fi
T=$(mktemp -d); trap 'rm -rf "${T:?}"' EXIT
case "${SRC,,}" in *.msi)
  command -v 7z >/dev/null || die "7z is missing (Ubuntu/Debian: sudo apt install 7zip)"
  python3 tools/unpack_msi.py "$SRC" "$T/pkg"; SRC=$T/pkg;; esac
python3 tools/extract_tuning.py ${ID:+--id "$ID"} "$SRC" "$T/tuning.h"
gcc -O2 -shared -fPIC -I"$T" -o "$T/surface_tuning.so" src/surface_tuning.c -lm
L=$HOME/.local/lib/surface-sound; mkdir -p "$L" ~/.local/bin ~/.config/systemd/user
[[ "$L" != *[\|\&\"\\]* ]] || die "unsupported characters in home directory path"
systemctl --user -q is-active surface-sound.service && { ~/.local/bin/surface-sound off; }
install -m644 "$T/surface_tuning.so" "$L/"; printf 'HW=%q\n' "$SINK" > "$L/device.conf"
sed -e "s|@ID@|surface_sound|g;s|@SINK@|$SINK|g;s|@SO@|$L/surface_tuning.so|g;s|@PRIO@|1009|g" files/surface-sound.conf.in > "$L/surface-sound.conf"
install -m755 files/surface-sound ~/.local/bin/; install -m644 files/surface-sound.service ~/.config/systemd/user/
# Rank the raw speaker output just below the tuned one, Bluetooth (1010) stays above both. Used from the next login on.
if wireplumber --version | grep -q 'libwireplumber 0\.4'; then
  mkdir -p ~/.config/wireplumber/main.lua.d
  printf 'table.insert(alsa_monitor.rules, {\n  matches = { { { "node.name", "equals", "%s" } } },\n  apply_properties = { ["priority.session"] = 1008 },\n})\n' "$SINK" > ~/.config/wireplumber/main.lua.d/51-surface-sound.lua
else
  mkdir -p ~/.config/wireplumber/wireplumber.conf.d
  printf 'monitor.alsa.rules = [\n  { matches = [ { node.name = "%s" } ]\n    actions = { update-props = { priority.session = 1008 } } }\n]\n' "$SINK" > ~/.config/wireplumber/wireplumber.conf.d/51-surface-sound.conf
fi
systemctl --user daemon-reload
echo "Installed for $SINK. Turn the volume down a little, then run: ~/.local/bin/surface-sound on"
