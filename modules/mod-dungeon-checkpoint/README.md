# mod-dungeon-checkpoint

Dungeon checkpoint respawn: dying in a 5-man dungeon after a checkpoint has been reached
resurrects you in place at that checkpoint instead of sending you through the normal
graveyard release / ghost-walk / corpse-run flow.

- At the start of a (configured) dungeon, the checkpoint is the entrance.
- Killing a boss that has a checkpoint configured advances it. Trash deaths are unaffected.
- Dungeons with no rows in `dungeon_checkpoint_location` are completely unaffected - the
  feature is opt-in per dungeon.
- Checkpoint progress is tied to the instance save, and survives a worldserver restart.

## Configuration

See `conf/mod_dungeon_checkpoint.conf.dist` (`DungeonCheckpoint.Enable`).

## Adding checkpoints for a dungeon

Insert rows into `dungeon_checkpoint_location` (world DB): `map_id` + `creature_entry` (the
boss's **normal** `creature_template.entry` - `Creature::GetEntry()` never returns the heroic
`difficulty_entry_*` one, so heroics are covered by the same row) + `checkpoint_order` (higher
wins when multiple bosses are dead) + the resurrect position. Only creatures that carry kill
credit in `instance_encounters` count as bosses. `creature_entry = 0` is the special "entrance"
checkpoint, active as soon as a player first enters a fresh instance - no boss kill required.
See `data/sql/db-world/b_dungeon_checkpoint_location.sql` for a worked example (Utgarde Keep).

Rows that share a `map_id` + `checkpoint_order` are alternative spots for one checkpoint
(distinguished by `location_index`); a player respawns at the one nearest where they died.
That is how split dungeons work: Scarlet Monastery has one entrance row per wing, so a death
in the Cathedral respawns you at the Cathedral entrance, not the Graveyard's.
On a map listed in `DungeonCheckpoint.SameFloorMaps` (default `109`, Sunken Temple, whose ring, main level and
statue level stack above each other) the spots within `DungeonCheckpoint.SameFloorHeight` (18 yd) of the death
point's height win first, so a death never respawns on another floor while a reached spot on its own floor exists;
with none on that floor the plain nearest spot is used. The pick is `src/dungeon_checkpoint_pick.h`.

`data/sql/db-world/u_dungeon_checkpoint_2026_10_11_01.sql` gives every other dungeon and raid
an entrance checkpoint at its `areatrigger_teleport` target (one per wing entrance for Scarlet
Monastery, Stratholme and Dire Maul). Not covered, so it keeps the normal graveyard flow: the
Eye of Eternity (its platform is destroyed in phase 3).

### "Reached only" spots

An entrance-type row (`creature_entry = 0`) can be made opt-in with `dungeon_checkpoint_location.reach_radius`
(yards, default 0 = no effect). A row with `reach_radius > 0` is only a respawn candidate once a living member of the
instance has been within that distance (3D) of it; until then the nearest-spot pick skips it. The check runs from the
map update hook, once a second, and only on maps that have such a row; the reached set is per instance and persists in
`dungeon_checkpoint_reached` (characters DB), pruned and reset with the instance. Used by Blackrock Depths, whose three
Dungeon Finder section starts would otherwise catch a wipe in a different section: a Finder group is teleported onto its
start, so it counts as reached at once. Keep the dungeon's main entrance row at 0 so a candidate always exists.
Upper Blackrock Spire's Finder start (map 229, `location_index` 1) is reached-only too (25 yd, user 2026-11-17): a
Lower Spire wipe no longer respawns the group there. Caveat: Lower and Upper Spire share one instance, so a Lower Spire
group that walks past the Upper Spire start marks it reached, and later Lower Spire deaths near it may respawn there.

#### Reached spots that advance the checkpoint

`dungeon_checkpoint_location.reach_advances` (0 or 1, default 0; `u_dungeon_checkpoint_2026_11_27_01.sql`) makes a
reached-only row (`reach_radius > 0`) advance the instance's checkpoint to its `checkpoint_order` the first time a
living member comes within `reach_radius`, the way a boss kill does for a boss row: never back to a lower order, and a
later boss kill of a lower order does not move it back. Use it where the checkpoint the design wants has no kill
credit the module can see. Every row with 0 behaves exactly as before (a respawn candidate only). The flag without a
`reach_radius` is ignored with an error at load.

Used by Uldaman's two stand-ins for the "Altar of the Keepers" checkpoint (map 70; the Stone Keepers carry a spell
credit): the top of the Keepers' hall inside the West Temple Door (`location_index` 4, order 3, user 2026-11-27
decision 5 A), so a wipe on the Keepers respawns in the hall's doorway, and the top of the descent past the Keepers'
east door (`location_index` 3, order 4), reachable once their trial is DONE, so a death at Archaedas respawns there.
Neither is Galgann's cave mouth, where a full clear respawned before. Uldaman's orders: 0 the entrance and the two
reached-only Finder starts (the back door, `location_index` 1, and the West Temple Door, 2), 1 Ironaya's kill (the
Keystone hall), 2 Galgann's kill (his cave's mouth), 3 the Keepers' hall (advances), 4 the descent (advances). Known
cost: the West Temple Door is open from the load, so a group that walks into the hall before killing Grimlok moves to
order 3, and a later Grimlok wipe respawns in the hall's doorway (about 257 yd away) instead of at Galgann's cave mouth
(about 130 yd). The checkpoint never moves back. Accepted (RF-2 n-1); a playtest note.

#### Reached spots that wait for a boss

`DungeonCheckpoint.ReachAfterBoss` (`map:order:slot`, default `409:9:8`) keeps the reached spots of one checkpoint order
from counting until the instance script's boss slot is DONE. Molten Core's spot near Ragnaros (order 9) waits for
Majordomo Executus (slot 8): a player who walks down to the ring early does not move the raid's checkpoint there.
Someone standing on the spot when the boss is done counts within a second.

### Raids where a release waits for the fight's end

On a raid listed in `DungeonCheckpoint.GhostDuringFightMaps` (default `409`, Molten Core; user ruling 2026-12-23) a
release while a boss encounter is in progress moves the player to the checkpoint but leaves them a ghost. Their body
turns to bones, so there is nothing to reclaim. Once no encounter is in progress every ghost on the map is raised at the
active checkpoint, within about a second; after a kill that is the dead boss's spot. A release outside a fight raises at
once. Dungeons, Zul'Gurub and every other raid not listed keep the plain rule: a release raises at the checkpoint, also
during a fight.

- A ghost that leaves the raid is raised where it arrives, at half health.
- A ghost that logs out has no body, so the core loads it alive at half health: outside the raid while the fight runs
  (nobody enters a raid with an encounter in progress), and also when the fight is over by then.
- Combat resurrections still work on a released player and put them back in the fight: Rebirth, a soulstone,
  Reincarnation, and any resurrection offered before the release. Bot druids cast Rebirth on ghosts too.

Threads: the reached check runs from `AllMapScript::OnMapUpdate` and reads the manager's per-instance maps without a
lock. That is safe only with `MapUpdate.Threads = 1` (the live setting); with more map threads, guard the manager's
maps (a `std::shared_mutex`) first.

Deploy: the worldserver does not run database updates in this Docker setup. The image sets
`AC_UPDATES_ENABLE_DATABASES=0` (`apps/docker/Dockerfile`), which overrides `Updates.EnableDatabases` in
`worldserver.conf`, and the `ac-db-import` image only sees the `modules/` tree it was built with (the override mounts
`./data` alone). So module SQL is applied by hand, before the new worldserver boots: pipe each file through the mysql
CLI (`DELIMITER` in world `_01` is a client command, so never paste it through another runner), in this order, world
`_00`, world `_01`, characters `_01`:

    cd modules/mod-dungeon-checkpoint/data/sql
    docker exec -i ac-database mysql -uroot -p<pw> acore_world < db-world/u_dungeon_checkpoint_2026_11_17_00.sql
    docker exec -i ac-database mysql -uroot -p<pw> acore_world < db-world/u_dungeon_checkpoint_2026_11_17_01.sql
    docker exec -i ac-database mysql -uroot -p<pw> acore_characters \
        < db-characters/u_dungeon_checkpoint_2026_11_17_01.sql

then record each in that database's `updates` table: `name` = the file name, `hash` = the file's exact `sha1sum` in
upper case, `state` = `MODULE` (like the `_2026_11_07_00` and `_2026_11_15_00` rows). The rows matter: a later
db-import image that bakes this tree must not replay `_00` alone (DELETE + INSERT without the column resets
`reach_radius` to 0). The files are safe to run twice (a column added only when missing, `CREATE TABLE IF NOT
EXISTS`). Without the column the boot aborts: the loader selects `reach_radius`, MySQL answers `ER_BAD_FIELD_ERROR`
(and `ER_NO_SUCH_TABLE` without `dungeon_checkpoint_reached`), which the core treats as an outdated schema and
`ABORT()`s, so the worldserver crash-loops. The alternative is rebuilding the `ac-db-import` image so it bakes the new
`modules/` tree, then running it.

The same holds for `reach_advances`: world `u_dungeon_checkpoint_2026_11_27_01.sql` (same `DELIMITER` procedure
pattern) goes in by hand before the worldserver that selects the column boots, after world `_2026_11_27_00` (Uldaman's
rows: its DELETE + INSERT does not name `reach_advances`, so re-running `_00` needs `_01` re-run after it), with its
`updates` row.
