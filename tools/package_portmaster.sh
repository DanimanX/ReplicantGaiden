#!/usr/bin/env bash
# Package an aarch64 build as a PortMaster-style folder + zip (no ROM inside; the user adds dariusg.zip).
#   tools/package_portmaster.sh path/to/aarch64/replicantgaiden [out_dir]
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
bin="${1:?usage: package_portmaster.sh path/to/aarch64/replicantgaiden [out_dir]}"; out="${2:-$here/dist}"
if command -v file >/dev/null; then file "$bin" | grep -qi 'aarch64' || echo "warning: $bin does not look like an aarch64 binary" >&2; fi
rm -rf "$out/ReplicantGaiden"; mkdir -p "$out/ReplicantGaiden/replicantgaiden/conf"
cp "$here/ports/portmaster/ReplicantGaiden.sh" "$out/ReplicantGaiden/"
cp "$here/ports/portmaster/replicantgaiden.gptk" "$here/ports/portmaster/gamecontrollerdb.txt" "$bin" "$out/ReplicantGaiden/replicantgaiden/"
cp "$here/THIRD_PARTY_LICENSES.md" "$here/README.md" "$out/ReplicantGaiden/replicantgaiden/"
printf 'Put your own dariusg.zip (MAME romset) in this folder.\n' > "$out/ReplicantGaiden/replicantgaiden/PUT_dariusg.zip_HERE.txt"
# PortMaster zips have the launcher script and the game folder at the archive root (extracted into ports/).
(cd "$out/ReplicantGaiden" && rm -f ../ReplicantGaiden-portmaster.zip && { command -v zip >/dev/null && zip -qr ../ReplicantGaiden-portmaster.zip . || cmake -E tar cf ../ReplicantGaiden-portmaster.zip --format=zip ReplicantGaiden.sh replicantgaiden; })
echo "$out/ReplicantGaiden-portmaster.zip"
