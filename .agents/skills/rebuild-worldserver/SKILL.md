---
name: rebuild-worldserver
description: Rebuild the ac-worldserver (or ac-authserver) docker image from current source, stop the running containers first (both realms' worldservers share the image), bring them back up, and monitor the boot for readiness/errors. Use when the user asks to rebuild the server, restart worldserver with new code, redeploy a C++ change, or says "rebuild and test"/"rebuild and monitor".
metadata:
  version: "1.0"
---

# Rebuild worldserver

Rebuilds the `ac-worldserver` docker image from the current working tree (C++ changes take effect
only after this — `AGENTS.md`: don't run this unless the user asked, but once asked, follow this
skill rather than ad hoc commands). `args`: `authserver` to target `ac-authserver` instead; default
is `ac-worldserver`. Everywhere below, substitute the chosen service/container name.

**Two realms, one image.** Classic (realm 1) runs in `ac-worldserver`; Classless (realm 2, Classless Hero HC9) runs
in `ac-worldserver-classless` from the **same image**. Classless mounts the same `env/dist/etc` as Classic; its
differences are `AC_*` environment overrides in `docker-compose.override.yml` (`AC_REALM_ID=2`,
`AC_CUSTOM_REALM_CLASSLESS=1`, `AC_PLAYERBOTS_RANDOM_BOT_ACCOUNT_PREFIX=rndcl`, its characters and playerbots
databases), and its logs go to `env/classless/logs`. So an `env/dist/etc` edit changes both realms. Building
`ac-worldserver` replaces the image under both, so both containers stop before the build and both start after it.

Realm 2's services sit in the compose profile `classless`, so every compose command that names them carries
`--profile classless`. The Bash tool starts a fresh shell for every call, so each block below is self-contained:
it spells out both container names and sets no variable a later block needs.

With `args` = `authserver`: one authserver serves both realms. Step 2 is then
`docker compose stop ac-authserver && docker compose build ac-authserver`, Step 4 is
`docker compose up -d ac-authserver`, and Steps 4-5 check `ac-authserver` only.

DPS sims and bot dungeon clears run against Classic only.

If this rebuild is part of a content pipeline (dbc-tools `generate.py` output, a new/edited
`pending_db_world` migration), use the `dbc-deploy` skill instead — it wraps this skill with the
generate + migrate steps in the right order.

## Step 0 — Sanity check before spending a build

A full worldserver rebuild on a loaded host regularly takes **30+ minutes**, so it's worth a few
seconds up front to avoid burning that on something broken or pointless:

- `git status --short -- src/` (or the specific files you changed) — confirm your edits are still
  actually on disk. If you added temporary debug logging earlier in this session and it's now
  missing, something reverted it (another concurrent session, a cleanup pass, a stash) — re-add it
  and verify with `grep` before building, not after; discovering this only once the 30-minute build
  finishes is exactly the mistake this note exists to prevent.
- If the change is script/AuraScript code, skim it once for obvious scope errors — the most common
  one hit in practice: calling `GetEffIndex()` (or anything else that's only a member of
  `AuraEffect`) from inside an `AuraScript` hook like `CheckProc` that isn't handed an `AuraEffect*`
  — it compiles fine as a name lookup failure (`fatal error: use of undeclared identifier`), so
  nothing catches it before the build does.

## Step 1 — Stop the running containers first, inside the lock

Always stop both worldservers (`ac-worldserver`, `ac-worldserver-classless`) before starting the build, even though
the build itself doesn't strictly require it — a stale running server is easy to mistake for the new one once the
build finishes, and this project's convention (confirmed by the user) is to stop it explicitly. On this host the stop
runs inside the shared host lock, right before the build (Step 2), so a refused build never leaves the server down.
Check first:

```bash
/home/plex/wow_server/azerothcore-wotlk/.agents/skills-private/dungeon-build/scripts/lock.sh status
```

If it shows `hold: ON` or `image build: running`, wait and check again before going on.

## Step 2 — Stop and build, with output you can actually read

```bash
/home/plex/wow_server/azerothcore-wotlk/.agents/skills-private/dungeon-build/scripts/lock.sh heavy sh -c \
    'docker compose --profile classless stop ac-worldserver ac-worldserver-classless &&
     docker compose --profile classless build ac-worldserver' \
    > /tmp/<scratch>/build.log 2>&1
```

Only `ac-worldserver` is built: the Classless service has no build of its own and runs the image this tags.

The command goes through the shared host lock's heavy level (`lock.sh`, a private skill script): it waits for any
other heavy job (compiles, full test suites, another image build), lets running light jobs finish and holds new ones
off until the build ends, and only then stops the server and builds. It refuses with exit 75 (`REFUSED: ...` in the
log) on an orchestrator hold, another image build or low memory, before anything was stopped. On 75 the old container
is still running: leave it up (if one is down for another reason, Step 4's `up -d`), wait and
retry Step 2. Two parallel compiles exhausted the host's RAM and hung it twice on 2026-12-02. On a host without
`lock.sh`, run the same `stop` and then the bare `build` without the lock.

Run this **in the background** (`run_in_background: true` on the Bash tool, or equivalent) — it's
long. **Redirect straight to a file with `>`, never pipe through `| tail -N`.** `tail` buffers its
entire input and only prints once the upstream command's output stream closes, so a `| tail -100`
pipeline shows **nothing** until the build finishes or fails — indistinguishable from a hang. A
plain `>` redirect lets you `tail -f`/re-`Read` the log file at any time to see live progress.

While it runs, you can confirm it's actually making progress (as opposed to stuck) without reading
the log: `docker stats --no-stream <buildkit-container-name>` a couple of times a few seconds apart
— CPU usage should be bursty-but-nonzero across samples, especially on a busy shared host where
`make`/`ninja` jobs briefly spike well above 100%.

## Step 3 — Wait for it, then check the result

Do **not** `sleep N` in a loop to poll a background build — either let the harness's background-task
notification tell you when it's done, or if you must poll, use a bounded `until` loop
(`until grep -q ... ; do sleep 5; done`), never a chain of bare `sleep`s (blocked in this harness for
exactly this reason).

When it finishes, check both the exit status and the log for the actual failure text — a failed
`docker compose build` still exits the *shell wrapper* with whatever status, but the useful signal
is in the log:

```bash
grep -n "error:" /tmp/<scratch>/build.log   # compiler errors (clang/g++), with file:line
grep -n "FAILED:" /tmp/<scratch>/build.log  # ninja's own failure marker
tail -20 /tmp/<scratch>/build.log           # final lines either way
```

If it failed: report the exact `file:line: error: ...` text, fix it, and re-run Step 2 — ccache
makes the retry much faster than the first build since everything up to the broken file is cached.
Do **not** proceed to Step 4 on a failed build; the old image is still what's tagged, and starting
the container back up just re-runs the pre-fix binary, which is a common source of "I rebuilt but
nothing changed" confusion.

If it succeeded, the log ends with `<service> Built` (or `naming to ... done` from a plain
`docker build`).

## Step 4 — Bring them back up and confirm each is actually ready

```bash
docker compose --profile classless up -d ac-worldserver ac-worldserver-classless; echo rc=$?
docker inspect -f '{{.Name}} exit={{.State.ExitCode}}' ac-db-import ac-db-import-classless
```

Both worldservers `depends_on` both imports (`service_completed_successfully`), so this first re-runs `ac-db-import`
(auth, world, Classic characters) and `ac-db-import-classless` (Classless characters only), then starts both. Every
pending SQL file on disk applies (memory: db-import applies uncommitted SQL). Both imports must show `exit=0`; a failed
import keeps its worldserver from starting, and `rc` alone is not proof (a one-shot's failure can still leave
`docker compose up` at 0).

Then wait for boot completion of each with a bounded loop, reading only the log of the current start (`docker logs`
keeps every earlier run of the container, and a stop + start without a recreate keeps the old `ready...` line):

```bash
for c in ac-worldserver ac-worldserver-classless; do
    since=$(docker inspect -f '{{.State.StartedAt}}' $c)
    timeout 300 bash -c "until docker logs --since '$since' $c 2>&1 | grep -q 'ready\.\.\.'; do sleep 2; done" \
        && echo "$c ready" || echo "$c NOT ready"
done
```

Then confirm each **stays** up: note the RestartCount of each, and check again 1-2 minutes later that both are still
running with the same count (a crash loop can print "ready..." first):

```bash
docker inspect -f '{{.Name}} {{.State.Status}} restarts={{.RestartCount}} started={{.State.StartedAt}}' \
    ac-worldserver ac-worldserver-classless
```

## Step 5 — Look past "ready" for silent problems

A clean "ready..." line does not mean every script bound correctly. Check the boot log for
validation errors that print but don't stop the boot — these mean a script you just changed (or one
elsewhere it collided with) silently isn't running in-game:

```bash
for c in ac-worldserver ac-worldserver-classless; do
    echo "== $c"
    docker logs --since "$(docker inspect -f '{{.State.StartedAt}}' $c)" $c 2>&1 \
        | grep -iE "did not match dbc effect data|error|warn"
done
```

Both realms read the same world DB and DBCs, so a validation error shows in both logs; one that shows in only one
points at that realm's environment overrides or characters DB.

The most common one: `Spell <id> Effect Index: EFFECT_n ... of script <name> did not match dbc
effect data - handler bound to hook <hook> of SpellScript won't be executed` — the script's C++
`Register()` call references an effect index/type the spell's actual DBC data doesn't have at that
index. Fix by correcting either the DBC row (`apps/dbc-tools`) or the `Register()` call, not by
ignoring it.

## Step 6 — Report

State plainly: build duration, pass/fail, each container's current status and RestartCount, and whether each boot
log was clean or had validation errors (quote them). If the user is about to retest something in-game,
remind them the servers just restarted — any character that was online on either realm is now logged out.
