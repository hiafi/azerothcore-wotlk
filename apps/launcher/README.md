# Launcher

Player launcher for the server: invite-code signup, login, change password, patching, Play. Plan and stage notes live
in the private docs repo (`docs/plans/launcher/`).

```
apps/launcher/
  api/   account API (Node 22 + TypeScript, Docker, MySQL)   <- section below
  app/   Electron app
```

## api/ (account API)

Fastify service that creates and authenticates game accounts in AzerothCore's SRP6 format, gated by one-time invite
codes, and hands out bearer-token sessions that Caddy checks (`forward_auth`) before serving patch files. It keeps its
own schema `acore_launcher` (invite codes, sessions), created and migrated by the API itself at startup.

Full documentation (config, endpoints, CLI, dev, deployment): [api/README.md](api/README.md).

```bash
cd api
npm ci
npm test            # needs docker: starts a throwaway mysql:8.4 container and removes it afterwards
npm run typecheck && npm run build
```

Nothing here touches the live stack by itself: deploying the API, its DB grants and the Caddy routes is a separate,
operator-run step (see "Deployment" in api/README.md).

## app/ (Electron player launcher)

Login or register with an invite code, check and patch the WoW folder against the server's `manifest.txt`, and start
the game. Ships as ONE portable Windows exe (`Launcher.exe`, electron-builder `portable` target: no installer, no
electron-updater) that updates itself. Electron + electron-vite + React + TypeScript; main process does all file,
network and process work, the renderer only talks to a typed preload bridge (`window.launcher`).

```bash
cd app
npm ci
npm run dev          # electron-vite dev server; set LAUNCHER_SERVER (and LAUNCHER_WOW_DIR) to point it at a mock
npm test             # vitest unit and integration tests (local fake servers, no network)
npm run typecheck && npm run lint
npm run build        # electron-vite build into out/
npm run mock         # local fake API + patch server + update feed on http://127.0.0.1:8099
npm run smoke        # drives the BUILT app against the mock over DevTools (needs `npm run build` first)
npm run dist:win     # dist/Launcher.exe + dist/version.json (portable exe), see below
```

Build-time constants (env at `npm run build` / `dist:win`): `LAUNCHER_SERVER` (default `https://leetserver.ddns.net`;
a packaged exe refuses a non-https URL and ignores every runtime override), `LAUNCHER_NAME` (default `Launcher`),
`LAUNCHER_REALMLIST` (default: the server's hostname, written to `Data/<locale>/realmlist.wtf`).
Dev-only runtime overrides (ignored by a packaged exe): `LAUNCHER_SERVER`, `LAUNCHER_REALMLIST`, `LAUNCHER_WOW_DIR`,
`LAUNCHER_DEV_PORTABLE_FILE` (stand-in for `PORTABLE_EXECUTABLE_FILE` to exercise the self-update), `LAUNCHER_WOW_WRAPPER`.

Behavior worth knowing:

- **WoW folder**: the folder holding the exe if it has `Wow.exe`, otherwise a folder picker. Players keep `Launcher.exe`
  in their WoW folder. Settings and the encrypted session token live in `%APPDATA%/<name>/`.
- **Patching**: the whole manifest (addons included) is checked. Downloads resume (`.part` + sidecar, HTTP Range), are
  verified by SHA-256 and renamed atomically; a hash cache keyed by mtime+size keeps re-checks fast ("Verify files"
  in Settings ignores it). Manifest paths are sanitised; entries under `launcher/` are ignored.
- **Every launch**: `Data/<locale>/realmlist.wtf` rewritten, `SET realmlist` removed from `WTF/Config.wtf`, and the
  `Cache/` folder deleted (server-side item and NPC changes go stale in the WDB cache without any patch file changing),
  then `Wow.exe` is started. Patching and launching are refused while `Wow.exe` runs.
- **Self-update**: on start the exe fetches `<server>/launcher/version.json` (`{version, sha256, size}`, no auth). If
  it is newer, `Launcher.exe` is downloaded to `<real exe>.new` beside the real exe, verified (size + SHA-256), and the
  player gets a "Restart to update" button: the running exe is renamed to `.old`, `.new` moved into place, the new exe
  started with `--after-update`; `.old` is deleted on the next start. Skipped when unpackaged or when the folder is not
  writable (the player is told); a wrong size or hash discards the download.

### Building and publishing the portable exe

`npm run dist:win` builds on Linux in the `electronuserland/builder:wine` Docker image (about 4.7 GB, pulled once;
the container is removed after the build). On a shared host run it through the host lock, one docker job at a time:
`<repo>/.agents/skills-private/dungeon-build/scripts/lock.sh heavy npm run dist:win`.

Output: `app/dist/Launcher.exe` and `app/dist/version.json`. To release, bump `version` in `app/package.json` first
(players on a lower version get offered the update), build, then copy `Launcher.exe` first and `version.json` LAST into the directory Caddy serves as
`/launcher/` (static, no auth; see the plan's Caddy section). The other order briefly advertises a version whose exe is
not there yet (players see a harmless hash-mismatch banner). `launcher/` entries in `manifest.txt` are ignored by the
client, so that directory can live inside `patch-root`. The exe is unsigned: Windows SmartScreen asks once
("More info", then "Run anyway").

### Accepted risk: whoever controls the server controls the players' PCs

The launcher trusts the patch server completely. The self-update hash in `version.json` comes from the same server
as `Launcher.exe`, and the patcher installs whatever the manifest lists, including `Wow.exe`, `d3d9.dll` and other
`*.dll` files that run on the player's PC. So anyone who gets control of the server (or of the Caddy static folders)
can run code on every player's machine through either channel. Signing only `version.json` would not close this,
because the manifest path is just as strong. Real protection needs a manifest and update feed signed offline, with
the public key baked into the exe; that does not fit `manifest_gen.py` running on the server. Accepted for now
(about two regular players, who trust the operator). Keep the server hardened, and do not widen the set of files
the manifest may carry without thinking about this. (Review R1, nit N7.)
