#!/usr/bin/env bash
# Install this checkout's local hand fix for host WiVRn/Monado.
# Usage: scripts/install-custom-driver.sh [--dry-run | --restore]
# STEAMVR_DIR overrides SteamVR discovery. Build output stays unstripped.
# Updates an existing overlay too: it also runs the session's update check.
set -euo pipefail

usage() {
  echo "Usage: $0 [--dry-run] [--restore]"
  echo "Installs build-local's driver and any existing overlay/checker."
  echo "--restore reinstates their pre-custom copies."
  echo "Set STEAMVR_DIR if SteamVR is installed outside the standard Steam folders."
}

action=install
dry_run=0
for arg in "$@"; do
  case "$arg" in
    --restore) action=restore ;;
    --dry-run) dry_run=1 ;;
    --help|-h) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
  esac
done

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
steamvr=${STEAMVR_DIR:-}
if [[ -z "$steamvr" ]]; then
  for candidate in \
    "$HOME/.local/share/Steam/steamapps/common/SteamVR" \
    "$HOME/.steam/steam/steamapps/common/SteamVR" \
    "$HOME/.steam/root/steamapps/common/SteamVR"; do
    if [[ -d "$candidate/drivers/lighthouse/bin/linux64" ]]; then
      steamvr=$candidate
      break
    fi
  done
fi
if [[ -z "$steamvr" ]]; then
  echo "SteamVR not found. Set STEAMVR_DIR to its installation folder." >&2
  exit 1
fi

directory="$steamvr/drivers/lighthouse/bin/linux64"
target="$directory/driver_lighthouse.so"
stock="$target.stock"
backup="$target.openhouse-before-custom"
source="$repo/build-local/openvr/lighthouse/bin/linux64/driver_lighthouse.so"
if [[ "$action" == restore ]]; then source=$backup; fi
overlay="${XDG_DATA_HOME:-$HOME/.local/share}/openhouse/openhouse-overlay"
overlay_backup="$overlay.openhouse-before-custom"
overlay_source=
if [[ "$action" == restore ]]; then
  if [[ -f "$overlay_backup" ]]; then overlay_source=$overlay_backup; fi
elif [[ -f "$overlay" ]]; then
  overlay_source="$repo/build-local/openhouse-overlay"
fi
build_command="cmake --build \"$repo/build-local\" --target driver_lighthouse openhouse-overlay"

if [[ ! -f "$target" ]]; then
  echo "No installed lighthouse driver at $target" >&2
  exit 1
fi
if [[ ! -f "$source" ]]; then
  echo "Driver file missing: $source" >&2
  if [[ "$action" == install ]]; then
    echo "Build it with: $build_command" >&2
  fi
  exit 1
fi
if [[ ! -w "$directory" ]]; then
  echo "The SteamVR driver directory is not writable: $directory" >&2
  exit 1
fi
if [[ -n "$overlay_source" ]]; then
  if [[ ! -f "$overlay_source" ]]; then
    echo "Overlay/checker file missing: $overlay_source" >&2
    echo "Build it with: $build_command" >&2
    exit 1
  fi
  if [[ ! -w "${overlay%/*}" ]]; then
    echo "The overlay directory is not writable: ${overlay%/*}" >&2
    exit 1
  fi
fi

if [[ "$action" == install ]]; then
  for tool in strip ldd; do
    command -v "$tool" >/dev/null || { echo "Required command missing: $tool" >&2; exit 1; }
  done
  # This is a local host build: resolve against installed system libraries.
  if ! dependencies=$(ldd "$source" 2>&1) || [[ "$dependencies" == *"not found"* ]]; then
    printf 'Custom driver dependencies could not be resolved:\n%s\n' "$dependencies" >&2
    exit 1
  fi
  if [[ -n "$overlay_source" ]]; then
    version=$(<"$repo/build-local/VERSION.txt")
    if [[ -z "$version" ]] || ! grep -aFq -- "openhouse-version:$version;" "$source" ||
       ! grep -aFq -- "$version" "$overlay_source"; then
      echo "The driver and overlay/checker builds do not match. Build both with: $build_command" >&2
      exit 1
    fi
    if ! dependencies=$(ldd "$overlay_source" 2>&1) || [[ "$dependencies" == *"not found"* ]]; then
      printf 'Overlay/checker dependencies could not be resolved:\n%s\n' "$dependencies" >&2
      exit 1
    fi
  fi
  if grep -aFq "liblh session started" "$target" && [[ ! -f "$stock" ]]; then
    echo "Openhouse is installed but the Valve driver backup is missing: $stock" >&2
    exit 1
  fi
fi

printf '%s\n' "Source: $source" "Target: $target" "Pre-custom backup: $backup"
if [[ -n "$overlay_source" ]]; then
  printf '%s\n' "Overlay/checker source: $overlay_source" "Overlay/checker target: $overlay" "Overlay/checker backup: $overlay_backup"
fi
if (( dry_run )); then
  echo "Dry run: no files changed."
  exit 0
fi

command -v pgrep >/dev/null || { echo "Required command missing: pgrep" >&2; exit 1; }
running=()
for name in vrserver vrmonitor vrcompositor vrdashboard vrwebhelper vrstartup monado-service wivrn-server; do
  if pgrep -x "$name" >/dev/null; then running+=("$name"); fi
done
if (( ${#running[@]} )); then
  printf 'Close these runtimes, then run this again: %s\n' "${running[*]}" >&2
  exit 1
fi

# Rename a new file into place so existing mappings are never truncated.
staged=
trap 'if [[ -n ${staged:-} ]]; then rm -f -- "$staged"; fi' EXIT
atomic_copy() {
  local from=$1 to=$2 trim=${3:-no}
  staged=$(mktemp "${to%/*}/.openhouse-custom.XXXXXX")
  cp -p -- "$from" "$staged"
  if [[ "$trim" == yes ]]; then
    strip --strip-unneeded "$staged"
    chmod 755 "$staged"
  fi
  mv -fT -- "$staged" "$to"
  staged=
}

if [[ "$action" == restore ]]; then
  atomic_copy "$backup" "$target"
  if [[ -n "$overlay_source" ]]; then atomic_copy "$overlay_source" "$overlay"; fi
  echo "Restored the pre-custom driver. Restart WiVRn/Monado to use it."
else
  if [[ ! -e "$backup" ]]; then atomic_copy "$target" "$backup"; fi
  if ! grep -aFq "liblh session started" "$target"; then atomic_copy "$target" "$stock"; fi
  atomic_copy "$source" "$target" yes
  if [[ -n "$overlay_source" ]]; then
    if [[ ! -e "$overlay_backup" ]]; then atomic_copy "$overlay" "$overlay_backup"; fi
    atomic_copy "$overlay_source" "$overlay" yes
    echo "Updated the overlay and update checker."
  fi
  echo "Installed the custom driver. Restart WiVRn/Monado to use it."
  printf 'Restore with: %q --restore\n' "$0"
fi
