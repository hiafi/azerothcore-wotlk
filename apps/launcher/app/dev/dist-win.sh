#!/usr/bin/env bash
# Builds the portable Windows exe: dist/Launcher.exe + dist/version.json.
# The Windows packaging step runs in the electronuserland/builder:wine image (wine edits the exe's icon and version
# resources). On a shared host run it through the host lock, one docker job at a time:
#   <repo>/.agents/skills-private/dungeon-build/scripts/lock.sh heavy npm run dist:win
# Env: LAUNCHER_SERVER (default https://leetserver.ddns.net), LAUNCHER_NAME (default Launcher), LAUNCHER_REALMLIST.
set -euo pipefail
cd "$(dirname "$0")/.."

[ -d node_modules ] || npm ci --no-audit --no-fund
rm -rf out dist
npm run build

CACHE=${LAUNCHER_BUILD_CACHE:-$HOME/.cache}
mkdir -p "$CACHE/electron" "$CACHE/electron-builder"
NAME=launcher-dist-win-$$
trap 'docker rm -f "$NAME" >/dev/null 2>&1 || true' EXIT

docker run --rm --name "$NAME" -u "$(id -u):$(id -g)" \
  -e HOME=/tmp/home -e ELECTRON_CACHE=/cache/electron -e ELECTRON_BUILDER_CACHE=/cache/electron-builder \
  -e LAUNCHER_NAME \
  -v "$PWD":/project -v "$CACHE/electron":/cache/electron -v "$CACHE/electron-builder":/cache/electron-builder \
  -w /project electronuserland/builder:wine \
  bash -c 'mkdir -p "$HOME" && npx --no-install electron-builder --win portable --x64 --config electron-builder.config.cjs --publish never'

node build/write-version.mjs
ls -l dist/Launcher.exe dist/version.json
sha256sum dist/Launcher.exe
