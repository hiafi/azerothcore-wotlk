# launcher-api

Account API for the player launcher. Node 22 + TypeScript, Fastify, `mysql2` (no ORM). It

- creates and authenticates game accounts in AzerothCore's SRP6 format (`acore_auth.account`), gated by one-time
  **invite codes**;
- issues **bearer-token sessions** (32 random bytes, stored SHA-256 hashed, 30-day sliding expiry);
- answers Caddy's `forward_auth` check for patch files (`/api/auth/check`);
- serves realm up/down, online count and news for the launcher home screen (`/api/status`).

It keeps its own schema `acore_launcher` (`invite_code`, `session`, `schema_version`), created and migrated by the API
at startup. It is deliberately not part of `data/sql/updates`, so the core DB updater never sees it.

## SRP6 in AzerothCore's format

Derived from `src/common/Cryptography/Authentication/SRP6.cpp` and `AccountMgr::CreateAccount/ChangePassword`:

- username and password are upper-cased with `Utf8ToUpperOnlyLatin` (only `a-z`); limits 17 / 16 characters;
- `salt` = 32 random bytes; `x = SHA1(salt || SHA1(USER ":" PASS))`, the 20-byte digest read as a **little-endian**
  integer; `v = 7^x mod N` with the WoW prime; `verifier` = `v` written **little-endian**, zero padded at the **end**
  to 32 bytes;
- register mirrors `LOGIN_INS_ACCOUNT` (+ one `realmcharacters` row per realm, the effect of
  `LOGIN_INS_REALM_CHARACTERS_INIT`); change password mirrors `LOGIN_UPD_LOGON` (fresh salt, verifier from the stored
  username).

`auth-probe` (below) logs in against a real authserver to prove the bytes are right.

## Configuration (environment, see `.env.example`)

| Variable | Default | Meaning |
|---|---|---|
| `PORT`, `HOST` | `8080`, `0.0.0.0` | listen address |
| `DB_HOST`, `DB_PORT` | `ac-database`, `3306` | MySQL |
| `DB_USER`, `DB_PASSWORD` | `launcher`, (required) | the least-privilege user from `sql/grants.sql`, never root |
| `DB_ALLOW_PUBLIC_KEY_RETRIEVAL` | `false` | needed on a plain-TCP connection to MySQL 8.4 (`caching_sha2_password`); set `true` on the private docker network |
| `DB_SSL` | `false` | TLS to MySQL (no certificate verification) |
| `AUTH_DB`, `LAUNCHER_DB` | `acore_auth`, `acore_launcher` | schema names |
| `CHAR_DB` | `acore_characters` | comma list, one characters DB per realm; online counts are summed |
| `BOT_ACCOUNT_PREFIX` | `RNDBOT` | accounts excluded from the online count; registration rejects the prefix and login refuses it |
| `AUTH_HOST`, `AUTH_PORT` | `ac-authserver`, `3724` | TCP probe for `/api/status` |
| `WORLD_HOST` | `ac-worldserver` | default probe host for realms (port from `realmlist`) |
| `REALM_PROBE_MAP` | empty | per-realm override: `1=ac-worldserver:8085,2=ac-worldserver-freepick` |
| `PROBE_TIMEOUT_MS`, `STATUS_CACHE_MS` | `1500`, `10000` | probe timeout; `/api/status` result cache |
| `NEWS_FILE` | `/data/news.json` | hand-edited, re-read on every uncached status call |
| `TRUSTED_PROXIES` | empty | CIDRs/IPs of the reverse proxy; only they may set `X-Forwarded-For` |
| `EXPANSION` | `2` | `account.expansion` for new accounts (the live core default) |
| `SESSION_DAYS` | `30` | sliding session lifetime (written back at most once an hour) |
| `IP_LIMIT_MAX`, `IP_LIMIT_WINDOW_SEC` | `10`, `60` | per-IP limit, separate buckets for login, register and password |
| `LOCKOUT_MAX`, `LOCKOUT_MINUTES` | `5`, `15` | per-username failed-login lockout (in memory, per process) |
| `AUTH_CHECK_CACHE_MS` | `15000` | `/api/auth/check` verdict cache per token |
| `LOG_LEVEL` | `info` | pino level; the `Authorization` header is redacted |

## Endpoints

All JSON. Errors are `{error: <message>, code: <machine code>, ...extras}`; `429` carries `Retry-After`. Every response
has `Cache-Control: no-store`. Authenticated calls send `Authorization: Bearer <token>`.

| Call | Success | Errors |
|---|---|---|
| `GET /api/health` | `200 {ok, schema}` | `503 db_unavailable` |
| `POST /api/register {inviteCode, username, password, email?}` | `200 {token, account}` | `400 invalid_request`, `400 reserved_username` (RNDBOT...), `403 invalid_invite` (unknown, used or revoked), `409 username_taken`, `429 rate_limited` |
| `POST /api/login {username, password}` | `200 {token, account}` | `401 invalid_credentials` (wrong password and unknown name alike), `403 banned {reason, unbanDate\|null}`, `429 locked_out`, `429 rate_limited` |
| `POST /api/logout` | `200 {ok:true}` (idempotent) | |
| `GET /api/me` | `200 {username, joindate, last_login, banned?}` | `401 unauthorized` |
| `POST /api/password {currentPassword, newPassword}` | `200 {ok:true}`; other sessions revoked | `403 wrong_password`, `400 invalid_request`, `403 banned`, `429`, `401` |
| `GET /api/status` (no auth) | `{authserver:{up}, realms:[{id,name,port,up,population}], online, news:[...], updatedAt}` | |
| `GET /api/auth/check` | `200 {ok:true}` | `401` |

- `account` = the `/api/me` shape: `username` upper-cased, `joindate` / `last_login` ISO-8601 (`last_login` may be
  null), `banned: {reason, unbanDate}` only while banned (`unbanDate` null = permanent).
- Usernames: 2-17 letters/digits, case-insensitive, unique. Passwords: 6-16 characters, case-insensitive (the game
  upper-cases them). Invite codes: `XXXX-XXXX-XXXX`, case and separators ignored.
- `banned` is only revealed after the password is proven. `account.locked` is AzerothCore's IP lock (enforced by the authserver at game login), so the launcher ignores it. Playerbot accounts (`BOT_ACCOUNT_PREFIX`) cannot log in (generic `401`), and an existing session of one is dead (`/api/me`, `/api/password` and `/api/auth/check` give `401`).
- `/api/auth/check` returns 401 for banned or deleted accounts too. Verdicts are cached 15 s per token, so a ban or
  revocation (CLI, logout from another process, password change elsewhere) takes up to 15 s to reach patch downloads.
- Ban rows count when `active = 1` and (`unbandate = bandate` (permanent) or `unbandate` in the future), the same
  rule the core's expiry job applies.
- `/api/status` news: `NEWS_FILE` may be a bare array or `{news:[...]}`; missing or malformed gives `[]`.

## Admin CLI

Run inside the container (it reads the same environment):

```bash
docker exec launcher-api node dist/cli.js invite create --count 3 --note "for Bob"   # codes, one per line
docker exec launcher-api node dist/cli.js invite list [--unused]
docker exec launcher-api node dist/cli.js invite revoke ABCD-EFGH-JKMN
docker exec launcher-api node dist/cli.js session revoke --user SOMEONE
```

### auth-probe (SRP6 check against a real authserver)

```bash
docker exec -e AUTH_PROBE_PASSWORD='<pw>' launcher-api node dist/auth-probe.js \
  --host ac-authserver --port 3724 --user NAME
# OK [done] login accepted; server proof verified   (exit 0)   or   FAIL [proof] ...  (exit 1)
```

A minimal 3.3.5 client (challenge, proof, server proof M2). It needs the authserver's `StrictVersionCheck` off. A
successful probe updates the account's `session_key`, `last_ip` and `last_login`: only use accounts made for testing.

## Development

```bash
npm ci
npm test            # vitest; docker required
npm run typecheck
npm run build
npm run cli -- invite list         # tsx, needs DB_* env
npm run dev                        # tsx watch, needs DB_* env
```

`npm test` starts one throwaway `mysql:8.4` container (`launcher-test-db-<pid>`, label
`launcher-api-test=1`; see `test/global-setup.ts`), loads `test/fixtures/schema.sql` (the four `acore_auth` tables copied from
`data/sql/base/db_auth/`, plus minimal `characters` tables) and the real `sql/grants.sql`, and runs the suite as the
`launcher` user, so the grants are tested too. The container is removed afterwards. On the shared host run it through
`.agents/skills-private/dungeon-build/scripts/lock.sh light npm test` (start-up takes about a minute).

Tests: `srp6` (Python-generated vectors, PHP/gmp-style re-implementation), `probe` + `api` (a fake authserver that is
a port of the C++ handshake, fed only from the stored salt and verifier), `cli`, and unit tests.

## Docker

```bash
docker build -t launcher-api:local .                               # heavy: take the host lock
docker compose -f docker-compose.launcher-api.yml up -d --build    # needs .env and ./data/news.json
```

The image runs as uid 1000 (`node`) with a read-only root filesystem, all capabilities dropped, and no published port.
The compose service joins two existing networks: `patch-service_default` (so `patch-caddy` reaches `launcher-api:8080`)
and `azerothcore-wotlk_ac-network` (database, authserver, worldserver). It does not start unless both exist.

## Deployment (stage L2, operator-run, outward-facing)

1. Grants (edit the password first; one `GRANT SELECT (account, online) ...characters` line per realm DB).
   `<subnet>` is the `azerothcore-wotlk_ac-network` subnet as a MySQL host pattern, e.g. `172.20.%`
   (`docker network inspect azerothcore-wotlk_ac-network --format '{{(index .IPAM.Config 0).Subnet}}'`):
   `sed -e "s/CHANGE_ME/<password>/" -e "s/CHANGE_HOST/<subnet>/" sql/grants.sql | docker exec -i ac-database sh -c 'mysql -uroot -p"$MYSQL_ROOT_PASSWORD"'`
2. `cp .env.example .env`, set `DB_PASSWORD`, `CHAR_DB`, `REALM_PROBE_MAP`, `TRUSTED_PROXIES` (the `patch-service_default`
   subnet); `mkdir -p data && cp news.example.json data/news.json`; `docker compose -f docker-compose.launcher-api.yml up -d --build`.
3. Caddy (`apps/patch-service/Caddyfile`, gitignored): `handle /api/* { reverse_proxy launcher-api:8080 }`,
   `handle /launcher/* { ...static... }`, and in the patch-file handler
   `forward_auth launcher-api:8080 { uri /api/auth/check }` while keeping the legacy `basic_auth` path for requests
   that carry `Authorization: Basic`.
4. Mint a code, register, then prove the real authserver accepts the account (`auth-probe`, then change the password
   and probe again).
