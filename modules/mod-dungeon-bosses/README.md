# mod-dungeon-bosses

Reworked dungeon bosses for this realm: boss, add, gameobject and instance scripts built on mod-boss-mechanics'
registry (telegraphs, hitboxes, bot data). The first dungeon is the Deadmines (the Deadmines Pilot,
`.agents/plans/deadmines-pilot/`); Shadowfang Keep and Scholomance follow in their own `src/<Dungeon>/` folders.

The reworked scripts cannot live in `src/server/scripts/`: that target cannot see module headers, and the stock files
there are upstream-owned. This module is core-tracked (whitelisted in `.gitignore`, like mod-dpssim and
mod-content-gate) and ships in the same core PR as its data.

## Dependency

**mod-boss-mechanics is required.** Every boss script includes `BossMechanics.h` (through the `modules` target's
`PUBLIC_INCLUDES`). `mod-dungeon-bosses.cmake` stops the CMake configure with a clear message when mod-boss-mechanics is
missing or disabled; to build without it, disable this module too (`-DDISABLED_AC_MODULES="mod-dungeon-bosses"`).

**mod-dungeon-difficulties is required too** (Blackrock Spire WP-KT-B1). The kit's flex wrapper
(`src/Kit/DungeonKitFlex.cpp`) and `SummonWave` call its flex scaler (`FlexScale.h`, `DungeonDifficulties::Flex`); the
same `.cmake` stops the configure when `modules/mod-dungeon-difficulties/src/FlexScale.h` is missing or the module is
disabled. The scaler lands with hiafi/mod-dungeon-difficulties branch `feat/flex-blackrock-spire` (off main 8418cda):
merge that PR before (or with) the core PR that brings Blackrock Spire, and check the checkout before an image build.

## Binding: new script names, data does the rest

The stock scripts stay untouched and inert. Data rebinds the dungeon to this module's scripts under new names:

- `instance_template` map 36 -> `instance_deadmines_rework` (core pending SQL);
- each boss's `creature_template.ScriptName` -> `boss_<name>_rework`, `AIName` emptied (apps/dbc-tools
  `source/npcs/deadmines/`, one file per boss);
- the boss-kit creatures (300420-300449) and gameobjects (301000-301099) carry `npc_dm_*` / `go_dm_*`.

AI factories (`RegisterDeadminesReworkCreatureAI`) only build an AI inside an instance bound to
`instance_deadmines_rework`. The module ships no SQL of its own: every row goes through dbc-tools or core pending SQL,
so db-import and the dbc-tools replay see one history.

## Layout

| Path | What |
| --- | --- |
| `mod-dungeon-bosses.cmake` | Configure-time dependency check (included by `modules/CMakeLists.txt`) |
| `src/dungeon_bosses_loader.cpp` | `Addmod_dungeon_bossesScripts()`: calls every boss file's `AddSC_` |
| `src/Kit/DungeonKit*.h` (Math, State, Arena, Logic, Ids, Floor, Flow) | The shared kit's pure part (`DungeonKit`) |
| `src/Kit/DungeonKit.{h,cpp}` | Kit engine glue: AI factory, `RefFlat`, `ImpactThenLinger`, `JumpTo`, ... |
| `src/Kit/DungeonKitFloor.h` | Pure: `FloorPath`, floor spot picks, `PuddleSet` (union, merge rule, area, `Resize`) |
| `src/Kit/DungeonKitFlow.h` | Pure: `WeightedSplit`, `CappedWaveSize`, `CastQueue`, `HoldBook`, percent encoding |
| `src/Kit/DungeonKitFields.{h,cpp}` | Engine: `PuddleField` (with `Neighbors`, `Chain`, `Touching`, `Grow`), `RegistryHit`, `FollowThenLand`, `SummonWave`, ... |
| `src/Kit/DungeonKitSpells.cpp` | `spell_dungeon_refflat_damage` / `_periodic`: generic percent spells |
| `src/Kit/DungeonKitWallLogic.h` | Pure: walls, 5 yd placement, crossings, strike book, outright kill, dispensing |
| `src/Kit/DungeonKitWalls.{h,cpp}` | Engine: `LethalWall(s)`, `FinishLethalStrike`, `RelicDispenserAI`, `Dispense` |
| `src/Kit/DungeonKitFlexRules.h` | Pure: flex 5-10 rules: `Flex::TargetCount`, `HealthAt`, `LootRolls`, `TankSwapOn`, `LootBits` |
| `src/Kit/DungeonKitFlex.{h,cpp}` | Engine: DD's scaler for scripts: `Flex::Count`, `OnPull`, `SetFlexLoot`, `SetHealth` |
| `src/Kit/DungeonKitChaseLogic.h` | Pure: `ChaseClock`, `CrawlClock`, `FallCatchBook` |
| `src/Kit/DungeonKitChase.{h,cpp}` | Engine: `Chaser` (with the speed ramp, `ChaserSpec::ramp` / `SpeedRamp`, and `SetSpeed`: Maraudon KT-MAR F21; `tests/kit_chase_ramp_test.cpp`), `CrawlPickups` (pickups that crawl to a goal), `FallWatch` |
| `src/Kit/DungeonKitWaterLogic.h` | Pure: `WaterSheets` (water and ice sheets: freeze, thaw, grow, merge), `DiscFor` |
| `src/Kit/DungeonKitWater.{h,cpp}` | Engine: `WaterField` (water sheets as avoid Zones with disc looks; Discharge zones, freezes, thaws) |
| `src/Kit/DungeonKitArenaEdgeLogic.h` | Pure: `NextEdgeStep` and friends (a boss fighting at his arena's edge) |
| `src/Kit/DungeonKitArenaEdge.{h,cpp}` | Engine: `DungeonKit::EdgeFight` (`SelfLeash`, `ReachLeash`, `ArenaEdge`; promoted from Ragefire, which keeps its copy) |
| `src/Kit/DungeonKitSoakLogic.h` | Pure: `SoakAt` (the dwell clock of a held Soak), `SoakRankAt`, `SoakPriorityOrder`, `SoakRegisterMask` |
| `src/Kit/DungeonKitSoaks.{h,cpp}` | Engine: `DwellSoaks` (Soaks held for a dwell on any unit: onDone, onExpire, onLost; ranked with `rank`, `Reprioritize`, `SetRank`) |
| `src/Kit/DungeonKitFrontLogic.h` | Pure: rolling front plans: timing, ring slices, gaps off pools, carrier spots |
| `src/Kit/DungeonKitFronts.{h,cpp}` | Engine: `FrontDirector` (ring and wall sequences on BM's fronts; several gaps a wall, `gaps.count`, Blackfathom Deeps F41), `PoolsOf` |
| `src/Kit/DungeonKitRingLogic.h` | Pure: the ring wall (band, crossings, `RingWatch`, push-out plan, grace) |
| `src/Kit/DungeonKitRing.{h,cpp}` | Engine: `LethalRing(s)` (a lethal ring wall with a push-out), `RingInside` |
| `src/Kit/DungeonKitBodyLogic.h` | Pure: `DeathSpotBook` (death spots), `HeldBodyLatch`, `AllDown` |
| `src/Kit/DungeonKitBodies.{h,cpp}` | Engine: `DeathSpots`, `HeldBody` (a fallen unit kept as a body) |
| `src/Kit/DungeonKitEdgeLogic.h` | Pure: pushes over a floor's edge (`PlanOverEdge`, `PlanKnockback`), `EdgeBand(s)` |
| `src/Kit/DungeonKitEdges.{h,cpp}` | Engine: `PushOverEdge`, `PushAlong`, `LethalBand(s)` (pushes over the edge) |
| `src/Kit/DungeonKitPoolLogic.h` | Pure: `HealthPool` (shared pool, cleave once per cast), `DamageTally` (window) |
| `src/Kit/DungeonKitPool.{h,cpp}` | Engine: `SharedHealthPool` (one pool on several creatures, all die in one tick) |
| `src/Kit/DungeonKitZoneLogic.h` | Pure: `GrowthPlan`, `NearestRung`, `BeamClock`, `BeamSegment` |
| `src/Kit/DungeonKitZones.{h,cpp}` | Engine: `GrowingZone(s)` (a zone that grows per step), `TurningBeams` (L43) |
| `src/Kit/DungeonKitLightLogic.h` | Pure: `LightClock` (turning lights: turn, reverse, hold, speed), `LightSector`, the per-player Spotted latch |
| `src/Kit/DungeonKitLights.{h,cpp}` | Engine: `TurningLights` (searchlight cones on a unit or a point, Spotted by script, the bots' look ahead; line lights, `widthYd`, Blackfathom Deeps F24) |
| `src/Kit/DungeonKitMineLogic.h` | Pure: `MineRings`, `InBlast`, `MineBook` (arm, life, detonations) |
| `src/Kit/DungeonKitMines.{h,cpp}` | Engine: `TwoRingMines` (a trigger ring and a blast ring per mine; `DetonateAll`; Move and Dig: Maraudon KT-MAR F80) |
| `src/Kit/DungeonKitComboLogic.h` | Pure: `ComboFrame`, `ComboShapeDef` (circle, donut, cone, rect, halves, lane), chain timing |
| `src/Kit/DungeonKitCombo.{h,cpp}` | Engine: `CalledCombination` (a called chain of shapes on a frame: call flashes, live markers, numerals, landed count) |
| `src/Kit/DungeonKitSwapLogic.h` | Pure: `SwapClock` (rotation order, call, due swap, spot handover) |
| `src/Kit/DungeonKitSwap.{h,cpp}` | Engine: `SwapRotation` (units taking turns at the front, out-back spots) and `HandOverThreat` (Uldaman KT-U) |
| `src/Kit/DungeonKitWingLogic.h` | Pure: `JudgeTraveler`, `ClearOfTriggers`, `SealClock`, `IsStraggler`, `CreditLatch`, `WardRule` |
| `src/Kit/DungeonKitWings.{h,cpp}` | Engine: `WingPortals`, `PortalTravel`, `WingPortalAI`, `SealedArena`, `CreditEncounterBySpell` |
| `src/Kit/DungeonKitWard.{h,cpp}` | Engine: `WardOfTheLiving` (L38: less damage per living add) |
| `src/Kit/DungeonKitLedger.{h,cpp}` | Engine: `DamageLedger` (damage per player over 10 s, pets to owners, `Top`) |
| `src/Kit/DungeonKitRaidCount.{h,cpp}` | The raid count: `Hold`, `Targets`, `LootItems`, `HealthFor`, `ApplyHealth`; `Read` (threat list, world bosses), `ReadMap` (non-GM players on the instance map, alive or dead) |
| `src/Kit/DungeonKitLoot.{h,cpp}` | Raid loot: `AddDistinctLoot`; `Draw`, `PickDraw`, `ChestRows`; `AddLoot` / `AddLootItems` (corpse), `LootChest` (a script-filled chest) |
| `src/Kit/DungeonKitRaidLogic.h` | Pure: `CountMapHeads`, `TestKnobs`, `FightBook`, `FightEnd`, `SpiritBook`, `CarryPath`, `RevealLatch`, `MeterTrack` |
| `src/Kit/DungeonKitRaid.{h,cpp}` | Engine: `RaidBossAI` (the instanced raid boss frame on `BossAI`), `RaidTest` (test knobs per instance, the live fight) |
| `src/Kit/DungeonKitSpirit.{h,cpp}` | Engine: `SpiritForm` (spirit form), `AddSC_dungeon_kit_raid` (its unit hook, the knobs' cleanup) |
| `src/Kit/DungeonKitRaidUnits.{h,cpp}` | Engine: `CarryVehicle` (moving vehicle), `SeenNear` (seen only near), `PowerMeter` (power-bar meter) |
| `src/Kit/DungeonKitTrailLogic.h` | Pure: `TrailLength`, `NearestOnTrail`, `NearTrail`, `PointAlong`, `TrailSpeedFor`, `TrailWalk` (straight legs) |
| `src/Kit/DungeonKitGuardLogic.h` | Pure: `GuardBook` (trio, Bound / Free / Dead, duel capacity), `DuelBook` (death timer, oldest duel), `PickDuelGuard`, `HitClock` |
| `src/Kit/DungeonKitGuards.{h,cpp}` | Engine: `GuardRoster` (friendly guards: factions 35 / 495, threat drop, spots, duels with a timer ring, oldest-duel condition) |
| `src/Kit/DungeonKitLanternLogic.h` | Pure: `LanternBook` (alive, darkened, light at a spot), `AssignLanterns` (tank nearest the boss, melee with him, no churn) |
| `src/Kit/DungeonKitLanterns.{h,cpp}` | Engine: `LanternAssigner` (one Stack per lantern for its players, glow aura, `LitCondition`, `ProtectEntries`) |
| `src/Kit/DungeonKitTurnedLogic.h` | Pure: `ReleaseLine`, `FloorDamage`, `ShouldRelease`, `FillTarget` (a mind-controlled player held until beaten to a health line; Dire Maul KT-DM) |
| `src/Kit/DungeonKitTurned.{h,cpp}` | Engine: `TurnedSet` (Turned: the charm, the top-up, the damage-taken cut, the release at the line with no overkill, the callbacks; generalizes Arugal's and Jin'do's charms) |
| `src/Kit/DungeonKitControlCountLogic.h` | Pure: `ControlKindId` (BM's `ControlKind` order), `ControlCountRule` (per kind: 100 / 50 / 0 percent and the longest duration), the verdicts |
| `src/Kit/DungeonKitControlCount.{h,cpp}` | Engine: `ControlCounter` (controls landed on a boss counted by kind from `SpellHit`, the aura cut to the verdict; Fengus's Shrug It Off) |
| `src/Kit/DungeonKitObjectJobLogic.h` | Pure: `JobUserStep`, `JobSoakWanted`, `PickJobTaker` (a job at a named object: humans use it, bots dwell) |
| `src/Kit/DungeonKitObjectJobs.{h,cpp}` | Engine: `ObjectJobs`, `JobObjectAI` (humans cast at the object, bots get a held Soak on an anchor while named; Immol'thar's Forge the Chain); optional `botCarriers`, `anchorPhaseMask`, `configure` (Wailing Caverns KT-WC) |
| `src/Kit/DungeonKitCrossingLogic.h`, `src/Kit/DungeonKitChain.{h,cpp}` | `LiveChain`: a burning chain between two moving units, one hit a crossing, a teleport or a leap of 12 yd in one poll is none; it can be put out and lit again with a warning (`SetLit`, `ChainLight`; Molten Core KT-MC); the pure rules are host-tested by `tests/mcore_kit_test.cpp` |
| `src/Kit/DungeonKitFlightLogic.h`, `src/Kit/DungeonKitFlight.{h,cpp}` | `StraightFlights`: a fear that runs its victim in one straight line (aura script `spell_dungeon_straight_flight`; Molten Core KT-MC); the pure half is host-tested by `tests/mcore_kit_test.cpp` |
| `src/Kit/DungeonKitLink.{h,cpp}` | `LinkPull`: whoever of a group is pulled first brings the others in (Molten Core KT-MC) |
| `src/Kit/DungeonKitDreamLogic.h` | Pure: the release steps, the hold, the dream sides, the portal's bot order, the crossing plan, the carried unit's rules (Wailing Caverns KT-WC; host-tested by `tests/kit_dream_test.cpp`) |
| `src/Kit/DungeonKitDream.{h,cpp}` | Engine: `DreamWorld` (phase 2 in and out, the release paths, the hold), `DreamPortal`, `DreamJobSpec`, `ClickJobs`, `DreamCrossing`, `CarriedUnit` (AI `npc_dungeon_kit_carried_unit`), `DreamFight`, `ApplySide`, the login / logout / map change / death sweeps (`AddSC_dungeon_kit_dream`) |
| `src/Kit/DungeonKitDreamWake.{h,cpp}` | Engine: `DreamStandIns` (F50, waking by touch: a sleeping stand-in follows each dreamer in the awake world; an awake human's touch wakes him through `DreamWorld::Wake`; `StandInSpec`); the pure rules (`StandInMayTouch`, `StandInShouldSnap`, `StandInKeeps`) and the two-world "side" and "present" rules (`SideOf`, `Present`, `SideTakes`, `HealCrosses`, `SideCount`, `NobodyAwake`, `BothWorldsReach`) are in `DungeonKitDreamLogic.h`; `HitBothWorlds` (F49, moved from Wailing Caverns, which re-exports it), `IsPresent` and `CountSides` in `DungeonKitDream.h` (Sunken Temple KT-ST; not in `DungeonKit.h`; `tests/kit_dream_worlds_test.cpp`) |
| `src/Kit/DungeonKitStatic.h` | Pure: `StaticMeter` (the Static meter: rules, charge, drain), a copy of Gnomeregan's (parity in `tests/kit_dream_test.cpp`) |
| `src/Kit/DungeonKitFieldsLogic.h` | Pure: the patch network behind `PuddleField`: `PatchShape` / `PatchPose` (BM's `Shape` / `Geo::Pose` without the engine), `ShapeTouchesDisk`, `PuddleNeighbors`, `PuddleChain`, `PuddlesTouching`, `PuddleGrownRadius` (Razorfen Kraul KT-RFK H1; host-tested by `tests/kit_fields_test.cpp`, BM parity in its `BM_SRC` job) |
| `src/Kit/DungeonKitBarLatch.{h,cpp}` | `BarLatch`: the one cast-bar latch (Start with the school-lockout wait, Check per tick, Busy on the live spell, OnSpellCast / OnSpellFailed results Landed, Kicked, Interrupted, Lost, Died, Cancel); pure half host-tested and the engine half pinned by `tests/kit_bar_latch_test.cpp` (Razorfen Kraul KT-RFK H6, rule 86) |
| `src/Kit/DungeonKitLaneLogic.h`, `src/Kit/DungeonKitLanes.{h,cpp}` | `LaneCharge` (a lane at an aim: room clip, navmesh raycast, the floor at its end, the drawn z band; swim mode: the lane on the pool floor, F62), `Walker`, `CleanSpot`, `SummonSet`: promoted from Razorfen Kraul (RK S0, INT, F-1a) by Blackfathom Deeps KT-BFD (F80); not in `DungeonKit.h`; host-tested by `tests/kit_lanes_test.cpp` and RK's `razorfen_kraul_kit_test.cpp` |
| `src/Kit/DungeonKitTouchLogic.h`, `src/Kit/DungeonKitTouch.{h,cpp}` | `MovingTouch` (touches on moving units, `DreamTouchSpec` for dreamers only), `WakeAsAdd` (a dream unit wakes as an add), `OccupancyTwin` (a dream twin lit while an awake spot is occupied): Blackfathom Deeps KT-BFD F52, F55; host-tested by `tests/kit_touch_test.cpp` |
| `src/Kit/DungeonKitRoamerLogic.h`, `src/Kit/DungeonKitWallRayLogic.h`, `src/Kit/DungeonKitRoamers.{h,cpp}` | Roamers (roaming hazard units: random clean legs in a polygon arena, wall-to-wall legs, paths; a storm's chase then drift or end; a staggered glow clock whose glow registers each unit's circle), the two-way wall ray (`WallRay`, `WallRayAcross`: a chord through a point to the mesh edge both ways, a polygon clip): Razorfen Downs KT-RFD F29, F57, F69; not in `DungeonKit.h`; host-tested by `tests/kit_roamers_test.cpp` |
| `src/Kit/DungeonKitFeastLogic.h`, `src/Kit/DungeonKitFeast.{h,cpp}` | Feast (the boss eats a unit for a heal and a stack: `PickFood`, `BossWalks` / `FoodPulled`, the meal clock, capped or open stacks); promoted from Razorfen Downs P6 by Maraudon KT-MAR (RFD re-exports it); not in `DungeonKit.h`; `tests/kit_feast_test.cpp` |
| `src/Kit/DungeonKitKillOrderLogic.h`, `src/Kit/DungeonKitKillOrder.{h,cpp}` | `KillOrderBook` (a kill order re-ranked by a score, gated by a count, published as `TargetEntry::ForUnit` ranks on a change): Maraudon KT-MAR F23, F31; not in `DungeonKit.h`; `tests/kit_kill_order_test.cpp` |
| `src/Kit/DungeonKitMineField.{h,cpp}` | `MineField` (a mine field with no cap as ONE ZoneSet: polled triggers, chains one ring per update, digging mines): Maraudon KT-MAR F80, section 7 #8 A; `tests/kit_mines_test.cpp` |
| `src/Kit/DungeonKitWallSegmentLogic.h` | The wall-clipped segment (a stretch of the wall ray's line, cut at the walls and other segments; `GrowSegment`): Maraudon KT-MAR F28; `tests/kit_roamers_test.cpp` |
| `src/Kit/ArenaGuard.{h,cpp}` | The arena guard (grips, hold, leash), `LeashPreset`, cell `Confinement`; the pause (`Pause` / `Resume` by reason bits; Razorfen Downs F67), host-tested by `tests/kit_arena_pause_test.cpp` |
| `src/Kit/DungeonTestCommand.{h,cpp}` | The generic `.<x>test` GM command shell, one per dungeon |
| `src/Deadmines/DeadminesRework.h` | Pure: entries, boss states, data ids, text groups, spell slices, measured frames |
| `src/Deadmines/DeadminesKitMath.h` | Pure: `DeadminesKit` = the kit's names, plus Johnson's roll and the save string |
| `src/Deadmines/DeadminesKit.{h,cpp}` | Engine glue: the kit's names, `DeckFrame()`, the factory macros |
| `src/Deadmines/DeadminesTestCommand.{h,cpp}` | The `.dmtest` shell (the kit's, for map 36) and its per-boss hook |
| `src/Deadmines/instance_deadmines_rework.cpp` | Instance script: boss states, doors, VanCleef, Johnson's roll |
| `src/Deadmines/boss_<name>_rework.cpp` | One file per boss work package (boss, its adds, its `.dmtest` subcommands) |
| `src/Deadmines/<Boss>Logic.h` | Pure, host-testable part of one boss (spell ids, tuning, timers, picks, geometry) |
| `src/Deadmines/hard_mode_items.cpp` | VanCleef hard mode item effects: Powder Keg Fuse, Blackguard's Signet, Lantern |
| `src/Deadmines/HardModeItemsLogic.h` | Pure: their spell and creature ids (205400-205409, 300430) |
| `src/Scholomance/ScholomanceRework.h` | Pure: Scholomance entries, states, data ids, rooms, points, arenas, save |
| `src/Scholomance/instance_scholomance_rework.cpp` | Instance (stock name, replaced at load; Kirtonos kept) |
| `src/Scholomance/ScholomanceKit.{h,cpp}` | Scholomance glue: the grip-less leash, Gandling's reveal, Passing Grades |
| `src/Scholomance/SoloLesson{.h,.cpp,Logic.h}` | Detention's solo lesson interface and per-room factories |
| `src/Scholomance/ScholomanceTestCommand.{h,cpp}` | The `.dbtest scholo` shell and its `instance` table |
| `src/Scholomance/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One pair per Scholomance boss WP; S12/S13 hard modes |
| `src/Scholomance/RasFight.h` | Ras's hard mode hooks into his fight (S4 -> S12) |
| `src/Scholomance/MaliciaFight.h` | Malicia's examiner hooks for the Graduate Exam (S5 -> S13) |
| `src/Scholomance/GandlingFight.h` | Gandling's fight engine for the Graduate Exam: modes, region (S11 -> S13) |
| `src/Scholomance/ras_hard_mode.cpp`, `RasHardModeLogic.h` | Ras's hard mode, the Torn Keepsake (S12) |
| `src/Scholomance/graduate_exam.cpp`, `GraduateExamLogic.h` | Gandling's hard mode, the Graduate Exam (S13) |
| `src/Scholomance/GraduateExam.h` | The Graduate Exam's driver as the instance owns it: grade auras, the gauntlet |
| `src/Scholomance/scholomance_items.cpp` | Scholomance item scripts: Phylactery, Bonechill, Papers, Portal Rod |
| `src/Scholomance/ScholomanceItemsLogic.h` | Pure: Scholomance item effect ids (205620-205642), tally, swap rules |
| `src/ShadowfangKeep/sfk_hard_mode_items.cpp` | Arugal hard mode item scripts: the Shadow Tome's Voidwalker |
| `src/ShadowfangKeep/SfkHardModeItemsLogic.h` | Pure: Shadowfang Keep item effect ids (205600-205604, 300460) |
| `src/ShadowfangKeep/ShadowfangKeepRework.h` | Pure: SFK entries, states, data ids, texts, slices, points, arenas |
| `src/ShadowfangKeep/instance_shadowfang_keep_rework.cpp` | Instance (stock name, replaced at load; Hummel kept) |
| `src/ShadowfangKeep/ShadowfangKeepTestCommand.{h,cpp}` | The `.sfktest` shell, its `instance` and `cells` tables |
| `src/ShadowfangKeep/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One pair per SFK boss WP; S10 `face_him_alone.cpp` |
| `src/ShadowfangKeep/MeatHook.{h,cpp}` | Meat Hook (Razorclaw RC1, Silverlaine's Echo of Razorclaw) |
| `src/ShadowfangKeep/Hunt.{h,cpp}`, `HuntLogic.h` | The Hunt chase (Odo OD1, Silverlaine's Echo of Odo) |
| `src/ShadowfangKeep/SoulDrain.h` | Soul Drain (Rethilgore, Silverlaine's Echo of Rethilgore) |
| `src/ShadowfangKeep/LairPrisoner.h` | The lair prisoner's gossip hooks (Arugal S9, Face Him Alone S10) |
| `src/Stratholme/StratholmeRework.h` | Pure: entries, 17 states, data ids, texts, slices, points, arenas, save |
| `src/Stratholme/instance_stratholme_rework.cpp` | Instance (stock name, replaced at load; Jarien, Sothos on 2, 3) |
| `src/Stratholme/StratholmeKit.{h,cpp}` | Stratholme glue: the leash options (the kit's `LeashPreset`) |
| `src/Stratholme/StratholmeTestCommand.{h,cpp}` | The `.dbtest strat` shell and its `instance` table |
| `src/Stratholme/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One pair per Stratholme boss WP; S8/S15 hard modes |
| `src/Stratholme/DathrohanFight.h` | Balnazzar's hard mode hooks (S7 to S8, the `BaronFight.h` pattern) |
| `src/Stratholme/hard_mode_items.cpp` | Balnazzar and Baron hard mode item scripts, the Condemned damage hook |
| `src/Stratholme/StratholmeHardModeItemsLogic.h` | Pure: Stratholme item effect ids (205660-205672), shares, picks |
| `src/BlackrockSpire/BlackrockSpireRework.h` | Pure: entries, 28 states, data ids, slices, points, arenas, save |
| `src/BlackrockSpire/instance_blackrock_spire_rework.cpp` | Instance (stock name, replaced at load; stock slots kept) |
| `src/BlackrockSpire/BlackrockSpireKit.{h,cpp}` | Glue: leash options, `OnBossPull` (flex count, pull line) |
| `src/BlackrockSpire/BlackrockSpireTestCommand.{h,cpp}` | The `.dbtest brs` shell and its `instance` table |
| `src/BlackrockSpire/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One pair per boss WP; B9/B15 hard modes |
| `src/BlackrockSpire/WyrmthalakFight.h` | B8's hooks for the war horn: the per-pull `WyrmthalakHardMode` object, its factory |
| `src/BlackrockSpire/wyrmthalak_hard_mode.cpp`, `WyrmthalakHardModeLogic.h` | B9 war horn on B8's hooks; `.dbtest brs warhorn` |
| `src/BlackrockSpire/drakkisath_hard_mode.cpp`, `DrakkisathHardModeLogic.h` | B15 General's Army; `.dbtest brs army` |
| `src/BlackrockSpire/UrokShards.h` | B5's Stolen Magic shard and Stolen Power, shared by Urok and the war horn (WT10) |
| `src/BlackrockSpire/hard_mode_items.cpp` | Wyrmthalak and Drakkisath hard mode item scripts: the Ward's stacks, the Champion's Mark |
| `src/BlackrockSpire/BlackrockSpireHardModeItemsLogic.h` | Pure: Blackrock Spire item effect ids (206800-206811), stack and award rules |
| `src/BlackrockDepths/hard_mode_items.cpp` | Encore, Incendius, Argelmach, Emperor hard mode item scripts, Theldren's damage hook |
| `src/BlackrockDepths/BlackrockDepthsHardModeItemsLogic.h` | Pure: Blackrock Depths item effect ids (206830-206853), shares, picks, beam |
| `src/BlackrockDepths/BlackrockDepthsRework.h` | Pure: entries, states, data ids, slices, arenas, sections, save |
| `src/BlackrockDepths/instance_blackrock_depths_rework.cpp` | Instance (stock name, replaced at load; stock ids kept) |
| `src/BlackrockDepths/BlackrockDepthsKit.{h,cpp}` | Glue: leash options, `OnBossPull` (the pull line; not flex) |
| `src/BlackrockDepths/BlackrockDepthsTestCommand.{h,cpp}` | The `.dbtest brd` shell, `instance` and `section` |
| `src/BlackrockDepths/<boss files>.cpp`, `<Boss>Logic.h` | One set per boss (D1-D24); D6/D12/D16/D24 hard modes |
| `src/ScarletMonastery/hard_mode_items.cpp` | Thalnos, Doan, Herod, Whitemane hard mode item scripts: the Rallying Standard, one roll per cast, the Verdict, the Rosary |
| `src/ScarletMonastery/ScarletMonasteryHardModeItemsLogic.h` | Pure: Scarlet Monastery item effect ids (212000-212023, 300880), lockout, Verdict, Rosary rules, item spell test |
| `src/ScarletMonastery/ScarletMonasteryRework.h` | Pure: entries, states, data ids (stock 1-10 kept), slices, wings, sections, portals, arenas, save |
| `src/ScarletMonastery/instance_scarlet_monastery_rework.cpp` | Instance (stock name, replaced at load; Horseman and Ashbringer kept), Chapel Door and portal GO AIs |
| `src/ScarletMonastery/ScarletMonasteryKit.{h,cpp}` | Glue: leash options, `OnBossPull` (the pull line; not flex), `UseWingPortal` |
| `src/ScarletMonastery/ScarletMonasteryTestCommand.{h,cpp}` | The `.dbtest sm` shell, `instance`, `section` and `portal` |
| `src/ScarletMonastery/<boss files>.cpp`, `<Boss>Logic.h` | One set per boss (D1-D14); D4H/D8H/D11H/D14H hard modes |
| `src/ScarletMonastery/ThalnosFight.h` | Thalnos's hard mode hooks for the Desecration (D4 -> D4H): per-pull object, factory |
| `src/ScarletMonastery/DoanFight.h` | Doan's hard mode hooks for the Heresy (D8 -> D8H): per-pull object, idle look, detonation |
| `src/ScarletMonastery/HerodFight.h` | Herod's hard mode hooks for Call to Arms (D11 -> D11H): per-pull object, trigger, idle aura |
| `src/ScarletMonastery/MograineFight.h` | Mograine's risen state for Whitemane's fight (D13 -> D14): fallen, vigil, rising hooks |
| `src/ScarletMonastery/WhitemaneFight.h` | Whitemane's hard mode hooks for The Truth (D14 -> D14H): Torch trigger, vigil, phases |
| `src/RagefireChasm/hard_mode_items.cpp` | Taragaman, Starving hard mode item scripts: the Fang's leap and bite, the Heart's Bloodward, one roll per cast |
| `src/RagefireChasm/RagefireChasmHardModeItemsLogic.h` | Pure: Ragefire Chasm item effect ids (213500-213507), landing watch, bite heal, health check, Bloodward, item spell test |
| `src/RagefireChasm/RagefireChasmRework.h` | Pure: entries, 5 states, data ids, gate and hard mode rules, slices, points, polygons, every boss's tuning table, save |
| `src/RagefireChasm/instance_ragefire_chasm_rework.cpp` | Instance (stock name, replaced at load): the gate derived from slots 0-2, the hard mode flag, kill slot and loot bit |
| `src/RagefireChasm/RagefireChasmKit.{h,cpp}` | Glue: leash options, `ArenaEdge` (a boss at his arena's edge), `OnBossPull`, `<Boss>FloorBounds`, `ApplyTaragamanGate` |
| `src/RagefireChasm/RagefireChasmTestCommand.{h,cpp}` | The `.dbtest rfc` shell, `gate`, `section` and `instance` |
| `src/RagefireChasm/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One pair per boss (D1-D4) |
| `src/RagefireChasm/TaragamanFight.h` | Taragaman's hard mode hooks for Starving (D4 -> D4H): per-pull object, factory, idle hook, action hook, Felstorm spot |
| `src/RagefireChasm/taragaman_hard_mode.cpp`, `TaragamanHardModeLogic.h` | D4H Starving: shrine and pour GOs, Blood Globules; `.dbtest rfc starving` |
| `src/ZulFarrak/ZulFarrakRework.h` | Pure: entries, 9 states, data ids, crew modes and mask, the Pyramid's stage machine, paths, the Test, the End Door, the hard mode rules, slices, points, wave tables, room polygons, health, the "ZFR" save with the stock "Z F" reader |
| `src/ZulFarrak/instance_zulfarrak_rework.cpp` | Instance (stock name, replaced at load): the stage machine with snapshots and restores, slots 5 and 6, the crew's modes and restore, the End Door, Gahz'rilla's summon, the hard mode; `go_zf_troll_cage` |
| `src/ZulFarrak/ZulFarrakKit.{h,cpp}` | Glue: `ZulFarrak::NoAssist`, leash options, `OnBossPull`, `<Room>FloorBounds`, the crew's mode helpers, the Pyramid's stage directors (`RegisterPyramidStage`) |
| `src/ZulFarrak/ZulFarrakTestCommand.{h,cpp}` | The `.dbtest zf` shell, `stage`, `crew`, `door`, `test`, `section` and `instance` |
| `src/ZulFarrak/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One pair per boss WP (D1-D3, D4a, D4b's Sezz'ziz and Nekrum, D6, D7) |
| `src/ZulFarrak/pyramid_stair_rework.cpp`, `StairLogic.h`, `PyramidFight.h` | D4b the Stair and the Altar (stages 2 and 3); D4a's shared Pyramid pieces |
| `src/ZulFarrak/BlyCrew.{h,cpp}`, `BlyCrewLogic.h` | CR: Sergeant Bly's crew, the five members' AI by mode (the interface every later WP uses) |
| `src/ZulFarrak/bly_crew_fight_rework.cpp`, `CrewFightLogic.h` | D5: the crew's fight on CR's crew; `.dbtest zf blyfight` |
| `src/ZulFarrak/PoolFight.h`, `gahzrilla_crew_hard_mode.cpp`, `gahzrilla_deluge.cpp` | D7's hooks for the hard mode; D7Ha The Crew at the Pool, D7Hb the Deluge, each with its Logic header |
| `src/ZulFarrak/hard_mode_items.cpp` | Crew at the Pool hard mode item scripts: the Scale's charge and discharge, the Fang's charge and arc, the Whistle's copied heals and crew |
| `src/ZulFarrak/ZulFarrakHardModeItemsLogic.h` | Pure: Zul'Farrak item effect ids (213800-213807, 301000-301004), charge and discharge events, one action per cast, single target heal test, crew table |
| `src/ZulFarrak/sulthraze_join.cpp` | Call of Sul'thraze (213808), the Use on every tier of Jang'thraze: joins it with a Sang'thraze of the same tier into that tier's Sul'thraze, refuses mixed tiers; loads the tiers from `item_budget_variant` at startup |
| `src/ZulFarrak/SulthrazeJoinLogic.h` | Pure: the Sul'thraze join's base entries, tier table and tier rule |
| `src/Gnomeregan/GnomereganRework.h` | Pure: entries, 7 states (slot = encounter bit, slot 6 the hard mode kill), data ids, slices, points, the Workshop Door's states, Crowd Pummeler's chest, the End NPCs, the console and the hard mode's verdict, the Finder sections, room polygons, health, the "GNR" save with the stock "G N O" reader |
| `src/Gnomeregan/instance_gnomeregan_rework.cpp` | Instance (stock name, replaced at load; `npc_kernobee` keeps working): the Workshop Door (sealed, unlocked, open), the Final Chamber held open, the End NPCs, the chest, the hard mode flag, verdict, slot 6 and loot bit, the Finder section; `go_gnomer_workshop_door` |
| `src/Gnomeregan/GnomereganKit.{h,cpp}` | Glue: `GnomereganRework::NoAssist`, leash options, `OnBossPull`, `<Room>FloorBounds`, instance helpers |
| `src/Gnomeregan/GnomereganMachines.h` | The machines contract (section 3.2 item 7): `Duplicator`, `DoseField`, `VoltageMeter`, `LightsMachine`, `ComboMachine`, each built by its boss WP in `<Boss>Machine.{h,cpp}` (over the kit's `TurningLights` and `CalledCombination`) and called by the boss and the hard mode |
| `src/Gnomeregan/GnomereganTestCommand.{h,cpp}` | The `.dbtest gnomer` shell, `section`, `door`, `hardmode`, `chest`, `endnpc`, `go`, `where` and `boss` |
| `src/Gnomeregan/boss_<name>_rework.cpp`, `<Boss>Logic.h`, `<Boss>Machine.{h,cpp}` | One set per boss WP (D1-D5; D6 has no machine) |
| `src/Gnomeregan/ThermapluggFight.h`, `thermaplugg_hard_mode.cpp`, `thermaplugg_hard_mode_machines.cpp` | D6's hooks for the Whole Workshop; D6Ha (the console, Techbot, Fallout, the Leak) and D6Hb (Electrocutioner, the Alert System, Pummeler's fist), each with its Logic header |
| `src/Gnomeregan/hard_mode_items.cpp` | Whole Workshop hard mode item scripts: Meltdown's pulse filter, the Walking Bomb Launcher's roll, mark and bomb, the blast filter, the Master Punch Card's punches and Clearance |
| `src/Gnomeregan/GnomereganHardModeItemsLogic.h` | Pure: Gnomeregan item effect ids (214240-214247, 301100), item spell test, one roll per cast, bomb steps, punch rule and card memory |
| `src/Uldaman/UldamanRework.h` | Pure: entries, 10 states (slot = encounter bit, slot 9 the hard mode kill), data ids (stock 0-2 kept), slices, points, the door rules and Ironaya's release, the Stone Keepers' trial frame, the Keepers' chest, the End NPC, the Conduit latch and the hard mode's commit and verdict, the Finder sections, floors (`SameFloor`), rooms, health, the "ULD" save with the stock "U D" reader |
| `src/Uldaman/instance_uldaman_rework.cpp` | Instance (stock name, replaced at load; the three stock spell scripts stay): the doors latched by rule, the Seal and Ironaya restored after a reload, the trial controller summon, the credit, the chest and the End NPC, the Conduit latch, the hard mode flag, verdict, slot 9 and loot bit, the stale-altar guard, the Finder section |
| `src/Uldaman/UldamanKit.{h,cpp}` | Glue: `UldamanRework::NoAssist`, leash options, `OnBossPull`, `<Room>FloorBounds`, `SameFloor`, instance helpers |
| `src/Uldaman/MakersLights.{h,cpp}`, `MakersLightsLogic.h` | The Makers' Lights contract (section 3.2 item 7): `InfusionFrame` and `MakersHammer`, built by D3 (Ironaya) and called by D9H with Archaedas as the owner |
| `src/Uldaman/UldamanTestCommand.{h,cpp}` | The `.dbtest uldaman` shell, `section`, `release`, `hardmode`, `trial`, `chest`, `endnpc`, `doors`, `go`, `where` and `boss` |
| `src/Uldaman/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (D1-D9; the Lost Dwarves' file holds all three, Ironaya's also `npc_uldaman_keepers_conduit`, the Sentinel's `npc_uldaman_obsidian_shard` (7209) and `npc_uldaman_reforging_shard` (301225), Grimlok's `npc_uldaman_grimloks_basilisk` and `npc_uldaman_grimlok_totem`, the Stone Keepers' the four Keepers, the trial controller and the pedestal stalker, Archaedas's `npc_uldaman_earthen_walker` and the lane stalker). Every boss is bound (`kBound` true: each script registers once its dbc-tools file binds the entry) |
| `src/Uldaman/ArchaedasFight.h`, `archaedas_hard_mode.cpp`, `ArchaedasHardModeLogic.h` | D9's hooks for The Makers' Lights (implemented), D9H consumes them: the hard mode package (colors, hammers, colored marchers, the Wall of Stone) |
| `src/Uldaman/hard_mode_items.cpp` | The Makers' Lights hard mode item scripts: the Waking Stone's march and trample, the trample's knockback rule, the Lightbound Choker's schools and Two Lights, the Fragment of the Disks' recording and replay |
| `src/Uldaman/UldamanHardModeItemsLogic.h` | Pure: Uldaman item effect ids (214680-214686, 301200), item spell test, march path and steps, knockback rule, Choker school memory, Disk record and replay split |
| `src/ZulGurub/hard_mode_items.cpp` | Zul'Gurub hard mode item scripts (`spell_zg_item_*`): Wings of Vengeance, the Censer of Serenity and Blessed Ground, the Broodmother's Silk Leggings and Spiderling Bite, Bethekk's Shroud, the Mark of Arlokk and its panther, Heartspike and Corrupted Blood, the Bulwark of the Five Loa and the loa aids, the Scepter of the Soulflayer, and the shared one-roll-per-cast and wound-on-hit procs; `AddSC_zg_hard_mode_items()` |
| `src/ZulGurub/ZulGurubHardModeItemsLogic.h` | Pure, host-tested by `tests/zul_gurub_hard_mode_items_test.cpp`: Zul'Gurub item effect and creature ids and slices (216420-216499, 301340-301349), the once-per-cast stamp, payout victim rule, Censer heal pick, spiderling and panther stay rules, enemy eligibility, Corrupted Blood jump and spread rules, the loa picker and the Scepter's rolls |
| `src/Stockade/stockade_items.cpp` | Stormwind Stockade item scripts (`spell_stockade_item_*`): Token of the Reprieve, Thandol Span Charge and its fuse and blast, the Smoke Bomb and its smoke, Prison Shank, the Guard's Lantern, the Riot Leader's Whistle and its guards (Riot Strike), Blade Left in the Dark; `AddSC_stockade_items()` |
| `src/Stockade/StockadeItemsLogic.h` | Pure, host-tested by `tests/stockade_items_test.cpp`: ids (216500-216539, 301350-301354), `BaseOf` / `IsItemSpell`, one roll per cast, payout filter, heal threshold, fuse and mark ends, boss rule, holdable rule, guard picker, holds (a dead guard holds nothing), Riot Strike rate and guard health, Lantern gate |
| `src/Stockade/StockadeRework.h` | Pure: entries, 7 states (slot = encounter bit for 0-4; 5 Bruegal, no DBC row; 6 the hard mode kill), data ids, guid keys, slices (216540-217039) and creatures (301520-301619) per WP, points (spawns, the twelve hostage spots, the chain anchors, Bazil's door, the roster spots, the hallway, the dialogue guard), the rescued mask (bit = trio x 3 + guard) and its commit, the trio rules, the Bazil gate, the door roster, Bruegal's roll, the hard mode's offer, verdict and loot bit, rooms (Bazil's leash is Hamhock's hall, s10 #20), props, health, the "STK" save |
| `src/Stockade/instance_the_stockade_rework.cpp` | Instance (stock name `instance_the_stockade`, replaced at load; the stock one is empty): the respawn veto, the hostages summoned bound and rebuilt at a boss's wipe, the commit at his DONE, Bruegal's saved roll, Bazil's party at Hamhock's DONE and after a restart, the door roster, the hard mode flag (the dialogue guard's gossip), verdict, slot 6 and loot bit; the guards' AIs `npc_stockade_captured_guard`, `npc_stockade_rescued_guard`, `npc_stockade_dialogue_guard` |
| `src/Stockade/StockadeKit.{h,cpp}` | Glue: `StockadeRework::NoAssist`, leash options, `OnBossPull`, `<Room>FloorBounds`, instance helpers, the hostage helpers (`TrioGuards`, `LivingTrioGuards`, `RescuedGuard`, `ReportHostageLost`, `ReleaseShackles`, `BindHostage`) |
| `src/Stockade/HostageTricks.h`, `HostageTrick{Execution,Gnaw,KegSpark,Toss}.cpp` | The hostage tricks contract (s3.2 item 10): the Execution (D1), the raise and Gnaw (D3), the keg and spark (D4), the toss (D5), owner-parameterized so the hard mode's lieutenants (D6H) run the bosses' code |
| `src/Stockade/StockadeTestCommand.{h,cpp}` | The `.dbtest stockade` shell (shell 13 of `kMaxShells` 16), `hostages`, `spawn`, `gate`, `hardmode`, `roster`, `go`, `where`, `slot` and `reset` |
| `src/Stockade/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (D1-D6), each bound by S0's dbc-tools file |
| `src/Stockade/BazilFight.h`, `bazil_hard_mode.cpp`, `BazilHardModeLogic.h` | D6's hooks for Storm the Room; D6H consumes them |
| `src/ZulGurub/ZulGurubRework.h` | Pure: entries, 19 states (slots 0-12 the stock data ids, encounter order kept per slot, not bit; 13-18 the hard mode kills of the five priests and Hakkar), data ids (offerings, pull latches, aspects, ladder, summons, GM), DT-RH's encounter pairing, slices and creature ranges per WP, the gameobject block, the loa and the altars, the altar verdicts and texts, `PullArmed`, the aspects, the summon rules, the wave switch `kWave2Bound`, places, the "ZR1" save with the stock "Z G" reader |
| `src/ZulGurub/instance_zulgurub_rework.cpp` | Instance (stock name, replaced at load; the stock creature, gameobject and spell scripts stay): every stock data id and GetGuidData key (plus the Vilebranch Speaker, Df-18), Arlokk's forcefield, the offerings (heroic, held through wipes, ended by the priest's death or a clean), the pull latch and the hard mode kill slots, Hakkar's aspects and the GM override, the Edge's spell credit at its DONE (Df-17), the one summon path for the Edge and Gahz'ranka with the bodies restored after a reload (Df-16), Hakkar Power retired (ruling 9) |
| `src/ZulGurub/ZulGurubKit.{h,cpp}` | Glue: `ZgInstance`, `SlotState`, `IsHardModePull`, `AspectMask`, `IsBotPlayer`, `UseAltar`, `SummonEncounter`, `GrantGodslayer`; `go_zg_altar` (the five altars: offer and clean, bots refused, lit while armed) and `spell_zg_blood_offering` (never lethal) |
| `src/ZulGurub/ZulGurubTestCommand.{h,cpp}` | The `.dbtest zg` shell (shell 12 of `kMaxShells` 16), `health`, `count`, `pull`, `summon`, `hardmode`, `aspects`, `lockout`, `wave`, `go` and `boss` |
| `src/ZulGurub/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (D1-D10) on the raid boss frame (`DungeonKit::RaidBossAI`); wave 1 (the five priests) registers always, wave 2 only while `kWave2Bound` |
| `src/ZulGurub/<boss>_hard_mode.cpp`, `<Boss>HardModeLogic.h` | The six hard modes (D1H-D5H, D10H); each fights on its boss's AI through the `<Boss>Fight.h` hooks its boss WP writes |
| `src/ZulGurub/boss_edge_of_madness_rework.cpp`, `EdgeOfMadnessLogic.h` | The Edge of Madness (D8): the frame, the heroic bodies, the Illusions, the brazier and the Chain Burn |
| `src/DireMaul/dire_maul_items.cpp` | Dire Maul list item scripts (`spell_dmaul_item_*`): Pimgib's Collar and its imp, Mindtap Talisman's mana check, Last Call's charges; `AddSC_dire_maul_items()` |
| `src/DireMaul/DireMaulItemsLogic.h` | Pure, host-tested by `tests/dire_maul_items_test.cpp`: ids (217040-217069, 301355), BaseOf / IsItemSpell, one roll per cast, payout filter, imp target pick and stay, mana check, Last Call charge rule |
| `src/DireMaul/dire_maul_hard_mode_items.cpp` | Dire Maul hard mode item scripts (`spell_dmaul_item_*`): the Fel-ripe Seed and its bloom, Wildshaper's Hide and its wolf look, the Felvine Scythe and the vine's jump, Link of the Binding Chain and the spread, the Eye of Immol'thar's growing gaze, the Summoner's Severed Cuffs' HoT copy, Cho'Rush's Gavel's interrupt hooks (an AllSpellScript: a stopped cast's stamp, the wearer's interrupt credit), Chain of Da Court's fifth-hit strike, Kingslayer's Pauldrons' 30% guard and lockout; `AddSC_dire_maul_hard_mode_items()` |
| `src/DireMaul/DireMaulHardModeItemsLogic.h` | Pure, host-tested by `tests/dire_maul_hard_mode_items_test.cpp`: Dire Maul hard mode item ids and slices (217090-217139, 301355-301359), the once-per-cast stamp, payout and jump target rules, heal picks, the seed's bloom ticks, the wolf look rule, the spread arithmetic, the gaze growth, the Cuffs' cast rule and cooldown, the Gavel's interrupt stamp and credit, the chain counter, the Pauldrons' crossing |
| `src/DireMaul/DireMaulRework.h` | Pure: entries (bosses, halves, stock adds, the build's creatures and gameobjects), 18 slot states (15 boss slots by encounter, 3 hard mode kill slots), the three sections and their Finder ids (34/36/38, heroic 329-331), the West and East data words, the favors and yields (North), the hard mode flags and arm checks, the chests (`kChestEntries`, `ChestEntry` with the heroic yield chests 301520-301524), id slices per WP, rooms and spots, the respawn hold, the "DMR" save with the stock "DML" reader |
| `src/DireMaul/instance_dire_maul_rework.cpp` | Instance (stock name, replaced at load): the slots and words, the respawn hold, the section of a run, the favors and the yield commit, the hard mode flags, the Fel-ripe Pods and the Arcane Limiter, the chests (placed at the event, placed again after a reload until emptied; heroic yield chests on heroic), the credits (Immol'thar ends West, Cho'Rush's row) |
| `src/DireMaul/DireMaulKit.{h,cpp}`, `DireMaulKitLogic.h` | Glue: `DireMaulRework::NoAssist`, leash options, `OnBossPull`, `FloorBounds`, instance helpers, the henchman move registry; KT-DM's kit units: `Yield`, `TurnedTemplate`, `ShrugItOff`, `ForgeJob`, `go_dm_dwell_object` (pure half host-tested by `tests/dire_maul_kit_test.cpp`) |
| `src/DireMaul/DireMaulTestCommand.{h,cpp}` | The `.dbtest diremaul` shell (map 429): `section`, `hardmode`, `east pods`, `west gate\|limiter`, `north favors\|yield`, `chests`, `go`, `where`, `boss`, and each boss WP's key (below) |
| `src/DireMaul/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (D1-D15): Zevrim Thornhoof, Hydrospawn, Lethtendris (with Pimgib), Alzzin, Tendris Warpwood, Illyanna Ravenoak (with Ferra), Magister Kalendris, Prince Tortheldrin, Immol'thar, Guard Mol'dar, Stomper Kreeg, Guard Fengus, Guard Slip'kik, Captain Kromcrush, King Gordok (with Cho'Rush); each bound by its dbc-tools file in `source/npcs/dire_maul/` |
| `src/DireMaul/AlzzinFight.h`, `alzzin_hard_mode.cpp`, `AlzzinHardModeLogic.h` | D4's hooks for The Nightmare Grove; D4H consumes them (the Turned mind control, Corruption, the Dream seats) |
| `src/DireMaul/ImmoltharFight.h`, `immolthar_hard_mode.cpp`, `ImmoltharHardModeLogic.h` | D9's hooks for Chain Him Yourselves; D9H consumes them (Forge the Chain at the pylons, No One Left) |
| `src/DireMaul/GordokFight.h`, `gordok_hard_mode.cpp`, `GordokHardModeLogic.h` | D15's hooks for Da Court; D15H consumes them (the rounds, the stand-in knights, sudden death) |
| `src/DireMaul/HenchmanMoves.h`, `kreeg_court_move.cpp`, `slipkik_court_move.cpp`, `kromcrush_court_move.cpp` | The henchmen's Da Court moves (owner-parameterized; D10 Mol'dar's lane and door and D12 Fengus's chase and whirlwind live in their boss files), run by D15H |
| `src/WailingCaverns/WailingCavernsRework.h` | Pure: entries, 10 slots (0-7 the DBC encounter bits, 8 the rare, 9 the hard mode kill), the two Finder sections (`kFinderSections`: 1 / 333 end Cobrahn, 332 / 334 end Verdan), the stock data ids 0-4 as aliases, data ids from 100, id slices per WP, the awakening states, the Fragments, the hard mode flag and arm checks, the rare's roll, rooms with z bands, the ledge boxes, the dream plans per lord, health, the "WCR" save with the stock reader; host-tested by `tests/wailing_caverns_test.cpp` |
| `src/WailingCaverns/instance_wailing_caverns_rework.cpp` | Instance (stock name `instance_wailing_caverns`, replaced at load): the slots and respawn (DONE stays DONE), Serpentis's line and the Disciple's flight at the fourth fang lord, the awakening, the Fragments and their marker, the hard mode flag, verdict, loot bit and slot 9, the rare's roll, the ledge helper (the jump up, the Slow Fall down) |
| `src/WailingCaverns/WailingCavernsKit.{h,cpp}` | Glue: `WailingCavernsRework::NoAssist`, leash options, `OnBossPull`, `BoundsOf` / `FloorBounds`, `WailingInstance`, `SlotState`, `RandomPlayer`, `IsBotPlayer`, `go_wc_dwell_object`; `AddSC_wailing_caverns_kit()` also loads the dream kit (`AddSC_dungeon_kit_dream`) |
| `src/WailingCaverns/FangLordDream.h` | The Shared Dream contract: the dream plan by difficulty, the dream look, the Fragment API (`FragmentSpot`, `ReportFragment`); KT-WC's wiring (`KitDreamSpells`, `LordDreamFight`, `DreamJob`, `SootheJob`, `CobrahnCrossing`, `ApplyDreamSide`) |
| `src/WailingCaverns/NaralexAwakening.h`, `MutanusFight.h` | The awakening's state helpers and D9's rules; Mutanus's hooks for Wake Him All at Once (D9 fills, D9H consumes) |
| `src/WailingCaverns/WailingCavernsTestCommand.{h,cpp}` | The `.dbtest wailing` shell (shell 15 of `kMaxShells` 24): `section`, `dream look\|enter\|wake`, `fragments`, `awaken`, `hardmode`, `ledge`, `spawn dragon`, `go`, `where`, `boss`, `reset` |
| `src/WailingCaverns/npc_naralex_awakening_rework.cpp` | The awakening scene (D9): the Disciple's "Wake him." gossip (and the heroic hard mode and stand-down options, never shown to bots), the 10 s ritual, Mutanus beside the bed, the wipe and kill paths, the awake Naralex |
| `src/WailingCaverns/mutanus_hard_mode.cpp` | Wake Him All at Once (D9H), Mutanus's heroic hard mode: the echoes of the four fang lords at 80 / 60 / 40 / 20, Swallowed Whole at 20% (the shrinking safe ring, the burn, out of time heals him to 40% and stacks Gorged), the stand-down after a wipe lives in D9's Disciple menu (the Fragments stay spent; never shown to bots), `.dbtest wailing wakeall`; `AddSC_mutanus_hard_mode()` |
| `src/WailingCaverns/MutanusHardModeLogic.h` | Pure (D9H): the echo thresholds and the stagger planner, the swallow's ring steps and burn, the stand-down rule; host-tested by `tests/wailing_caverns_mutanus_hard_mode_test.cpp` |
| `src/WailingCaverns/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP: Lady Anacondra (D1, `AnacondraLogic.h`), Kresh (D2, `KreshLogic.h`), Lord Cobrahn with the Dream Serpent `npc_wc_dream_serpent` (D3, `CobrahnLogic.h`), Lord Pythas (D4, `PythasLogic.h`), Skum (D5, `SkumLogic.h`), the Deviate Faerie Dragon (D6, the rare, `DeviateFaerieDragonLogic.h`), Lord Serpentis with the Stable `npc_wc_serpentis_pet` (D7, `SerpentisLogic.h`), Verdan the Everliving with the Living Vine (D8, `VerdanLogic.h`), Mutanus the Devourer with the Nightmare Ectoplasm and Nightmare Thorn (D9, `MutanusLogic.h`; `MutanusFight.h` holds the hard mode's hooks); the Logic headers are pure, host-tested by `tests/wailing_caverns_<boss>_test.cpp`; each bound by its dbc-tools file in `source/npcs/wailing_caverns/` |
| `src/WailingCaverns/wailing_caverns_items.cpp` | Wailing Caverns list item scripts (`spell_wc_item_*`): one roll per cast and the target rules for Pythas's Lightning Rod, Stinging Viper, Venomstrike and Naralex's Dreamcatcher; Ripclaw's Collar's refusal, Ripclaw's leap and the deferred pounce; `AddSC_wailing_caverns_items()` |
| `src/WailingCaverns/WailingCavernsItemsLogic.h` | Pure, host-tested by `tests/wailing_caverns_items_test.cpp`: ids (218560-218589, 301360), BaseOf / IsItemSpell, one roll per cast, payout filter, damage and heal cast checks, the Collar's refusal, Ripclaw's leap and strike timing and strike rule |
| `src/WailingCaverns/wailing_caverns_hard_mode_items.cpp` | Wailing Caverns hard mode item scripts (`spell_wc_item_*`): Fragment of Nightmare (one roll per damaging cast, the fragment's ground look and the queued burst at the kept spot, the burst's in-combat and spot-sight filter), The Devourer's Maw (one roll per melee cast, Devour and a stack of Fed); Waking Light is data only; `AddSC_wailing_caverns_hard_mode_items()` |
| `src/WailingCaverns/WailingCavernsHardModeItemsLogic.h` | Pure, host-tested by `tests/wailing_caverns_hard_mode_items_test.cpp`: Wailing Caverns hard mode item ids and slices (218605-218634 of 218560-218659), the once-per-cast stamp, the payout rule, the burst picker and its sight gate, the fragment's fuse and wait, the Maw's roll gate, Fed's stacking and percent |
| `src/RazorfenKraul/RazorfenKraulRework.h` | Pure: entries, 10 slots (0-5 the DBC encounter bits, 6-7 the rares, 8 the Tainted Blood, 9 the hard mode kill), data ids from 100, id slices per WP, the rares' rolls, the hard mode's arm / pull / loot rules, Agathelos's walk, Willix's defense, the end goblin, DONE stays DONE, rooms with z bands, spots, health and `HealthModifier`, the "RFKR" save and the completed-mask seed; host-tested by `tests/razorfen_kraul_test.cpp` |
| `src/RazorfenKraul/instance_razorfen_kraul_rework.cpp` | Instance (stock name `instance_razorfen_kraul`, replaced at load): the slots and respawn veto (bosses, Spearhides, the Tainted Blood), the rares' saved rolls and holds, the hard mode flag (the vial arms it), the pull verdict and the loot bit, slot 9 inside slot 4's DONE, Agathelos's saved walk and placement, Willix's saved state, the end goblin (normal, `DoAction` sync), the GM hooks |
| `src/RazorfenKraul/RazorfenKraulKit.{h,cpp}`, `RazorfenKraulKitLogic.h` | Glue: `RazorfenKraulRework::NoAssist`, leash options, `OnBossPull`, `BoundsOf` / `FloorBounds`, `KraulInstance`, `SlotState`, `RandomPlayer`, `IsBotPlayer`; the shared patterns `RazorfenKraulKit::LaneCharge` (H2: raycast-checked lane, `LineStrike`, `MoveCharge` with IGNORE_PATHFINDING), `Walker` (H3), `CleanSpot` (W23), `SummonSet` (W15): LaneCharge, Walker, SummonSet and CleanSpot's filter live in the kit (`DungeonKitLanes.h`, Blackfathom Deeps KT-BFD), RK keeps using-declarations; the pure half host-tested by `tests/razorfen_kraul_kit_test.cpp` |
| `src/RazorfenKraul/RazorfenKraulTestCommand.{h,cpp}` | The `.dbtest kraul` shell (shell 16 of `kMaxShells` 24): `spawn`, `hardmode`, `door`, `willix`, `body`, `go`, `where`, `slot`, `reset`; each boss file registers its own key |
| `src/RazorfenKraul/CharlgaFight.h` | Charlga's hooks for Our New Allies (D8 fills, D8H consumes): the stage, pools and stains, the fall and rise, Swollen, the pool spot picker; the registry lives in `boss_charlga_razorflank_rework.cpp` |
| `src/RazorfenKraul/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (S0 stubs: a melee boss with the slot, the leash, the pull line and `info`): Roogug (D1, `RoogugLogic.h`), Death Speaker Jargba (D2, `JargbaLogic.h`), Aggem Thorncurse with `npc_rfk_boar_spirit_rework` (D3, `AggemLogic.h`), Overlord Ramtusk with `npc_rfk_spearhide_rework` (D4, `RamtuskLogic.h`), Earthcaller Halmgar (D5, the rare, `HalmgarLogic.h`), Agathelos the Raging and his walk (D6, `AgathelosLogic.h`), the Blind Hunter (D7, the rare, `BlindHunterLogic.h`), Charlga Razorflank (D8, `CharlgaLogic.h`), The Tainted Blood (D9, `TaintedBloodLogic.h`) |
| `src/RazorfenKraul/charlga_hard_mode.cpp`, `CharlgaHardModeLogic.h` | Our New Allies (D8H, heroic hard mode): S0 stub (`.dbtest kraul allies info`); the package, the vial's SpellScript and the adds are D8H's |
| `src/RazorfenKraul/npc_willix_defense_rework.cpp` | Willix's defense (Q): S0 stub, not registered until Q binds 4508 |
| `src/RazorfenKraul/razorfen_kraul_items.cpp` | Razorfen Kraul list item scripts (`spell_rfk_item_*`): one roll per cast and the target rules for the Volatile Flask, one roll per cast for Ramtusk's Broken Tusk, the Draught of the Boar God's burn queued one update after the healing buff lands; `AddSC_razorfen_kraul_items()` |
| `src/RazorfenKraul/RazorfenKraulItemsLogic.h` | Pure, host-tested by `tests/razorfen_kraul_items_test.cpp`: ids (218660-218689 of 218660-218759), BaseOf / IsItemSpell, one roll per cast, the payout filter, the wearer's-own-cast rule, the burn's landing and tick |
| `src/RazorfenKraul/razorfen_kraul_hard_mode_items.cpp` | Razorfen Kraul hard mode item scripts (`spell_rfk_item_*`): Jawbone of the Risen Crone (one roll per damaging cast, the one-well rule, the Tainted Well at the kept spot and its in-combat and well-sight filter), Vial of Tainted Blood (the burn queued one update after the buff lands); the Bulwark of the Boar God is data only; `AddSC_razorfen_kraul_hard_mode_items()` |
| `src/RazorfenKraul/RazorfenKraulHardModeItemsLogic.h` | Pure, host-tested by `tests/razorfen_kraul_hard_mode_items_test.cpp`: Razorfen Kraul hard mode item ids and slices (218690-218719 of 218660-218759), the once-per-cast stamp, the payout rule, the well filter and its sight gate, the one-well rule, Swollen's refresh, the burn's landing and tick |
| `src/BlackfathomDeeps/blackfathom_deeps_items.cpp` | Blackfathom Deeps list item scripts (`spell_bfd_item_*`): Geyser Stone (one roll per helpful cast, the geyser's ally burst on the most injured), the Darkwater Talwar, Bite of Serra'kis, Strike of the Hydra and Fang of Aku'mai melee procs (one script class registered under four names, one roll per cast), the Puffer Bladder's refusal rules and its two second fuse queued on the wearer, Corrode's stack rule; `AddSC_blackfathom_deeps_items()` |
| `src/BlackfathomDeeps/BlackfathomDeepsItemsCommon.h`, `BlackfathomDeepsItemsLogic.h` | Pure, host-tested by `tests/blackfathom_deeps_items_test.cpp`: ids (218760-218799 list slice of the 218760-218859 reservation), BaseOf / IsItemSpell, the once-per-cast stamp and `TakeRoll`, the enemy payout and ally filters, the wearer's-own-cast rule, the helpful-cast rule, the Geyser's pick of the most injured (5 targets), the melee proc, Corrode's stacks, the Pufferfish fuse and its 5 target cap; the Common header is shared with the hard mode items |
| `src/BlackfathomDeeps/blackfathom_deeps_hard_mode_items.cpp` | Blackfathom Deeps hard mode item scripts (`spell_bfd_item_*`): the Void-touched Fang (one roll per damaging cast, Shadow Seep's stacks on the target), the Cloak of Dark Protection (the 35% health check after the damage, the 2 min lockout), the Vial of Clean Water's Cleansing Pool (the player-ally filter in sight and the tick's one wash per ally); `AddSC_blackfathom_deeps_hard_mode_items()` |
| `src/BlackfathomDeeps/BlackfathomDeepsHardModeItemsLogic.h` | Pure, host-tested by `tests/blackfathom_deeps_hard_mode_items_test.cpp`: hard mode item ids (218800-218829 of 218760-218859), the Seep filter and stack rule, the below-35% check and lockout, the pool's ally filter and the one-wash pick, the Vial Use's positivity |
| `src/RazorfenDowns/razorfen_downs_items.cpp` | Razorfen Downs list item scripts (`spell_rfd_item_*`): the Cinder of the Quenched Idol, Glutton's Cleaver, Coldrage Dagger and Hand of the Coldbringer's charges (one script class registered under four names, one roll per cast), Second Helping (the below 50% health check after the damage, the 2 min lockout); `AddSC_razorfen_downs_items()` |
| `src/RazorfenDowns/RazorfenDownsItemsCommon.h`, `RazorfenDownsItemsLogic.h`, `RazorfenDownsItemsEngine.h` | Pure, host-tested by `tests/razorfen_downs_items_test.cpp`: ids (218860-218889 list slice of the 218860-218939 reservation), the once-per-cast stamp and `TakeRoll`, the enemy payout, area and ally filters, the wearer's-own-cast and helpful-cast rules, the health check, the hit proc rolls and the meal's rule; the Common header is shared with the hard mode items; the Engine header is the inline game glue both .cpp files include |
| `src/RazorfenDowns/razorfen_downs_hard_mode_items.cpp` | Razorfen Downs hard mode item scripts (`spell_rfd_item_*`): Longclimb Greaves (every slow on the wearer 30% weaker: the cut on apply, stack and refresh through the `RazorfenDownsLongclimbHook` unit hook, a 0.5 sec re-cut sweep, the restore from the event queue; shared area slows untouched), the Rimeblade of the Coldbringer (one nova per spell crit, the in-combat splash in sight of the struck enemy), the Shroud of the Frost Spectre (one roll per helpful cast on a group ally) and Rime Coat's spell power part; `AddSC_razorfen_downs_hard_mode_items()` |
| `src/RazorfenDowns/RazorfenDownsHardModeItemsLogic.h` | Pure, host-tested by `tests/razorfen_downs_hard_mode_items_test.cpp`: hard mode item ids (218890-218914 of 218860-218939), the Greaves's slow cut and its Held / Scaled / Fresh reading and restore, the Rimeblade's crit rule and splash filter, the Shroud's helpful-spell and ally rule, the coat's absorb |
| `src/Maraudon/maraudon_items.cpp` | Maraudon list item scripts (`spell_mara_item_*`): Satyr's Lash, Claw of Celebras, Gatorbite Axe, Princess Theradras' Scepter and the Dud Detonator (one hit proc class registered under five names, one roll per cast), the Dud Detonator's mine (drop, 1 sec fuse from the wearer's event queue, the blast's sight-from-the-spot filter and nearest-5 cap), Keeper's Lucid Charm's ally filter, Shardling Core's dodge-or-parry check, Fist of Stone's helpful-spell roll; `AddSC_maraudon_items()` |
| `src/Maraudon/MaraudonItemsCommon.h`, `MaraudonItemsLogic.h`, `MaraudonItemsEngine.h` | Pure, host-tested by `tests/maraudon_items_test.cpp`: ids (218940-218969 list slice of the 218940-218999 reservation, mine 301380), the once-per-cast stamp and `TakeRoll`, the enemy payout, area and ally filters, the wearer's-own-cast and helpful-cast rules, the dodge-or-parry check, the fuse and place check; the Common header is shared with the hard mode items; the Engine header is the inline game glue both .cpp files include |
| `src/Maraudon/maraudon_hard_mode_items.cpp` | Maraudon hard mode item scripts (`spell_mara_item_*`): Blade of Eternal Darkness and Chain of the First Khans (one roll per cast on an enemy a payout may reach), the Khan's pathed charge with its hit from the wearer's event queue, Bond of Stone's hit counter (cap 10) and its deferred burst, Zaetar's Last Breath (one bloom per wearer, the tick's ally filter in sight of the spot), Mother's Grief (one stack per cast); `AddSC_maraudon_hard_mode_items()` |
| `src/Maraudon/MaraudonHardModeItemsLogic.h` | Pure, host-tested by `tests/maraudon_hard_mode_items_test.cpp`: hard mode item ids (218970-218982 of 218940-218999, creatures 301381-301382), `IsItemSpell` (the Haunting Mark skip), the enemy-hit and helpful-spell rolls, the Khan's path and arrival, the Bond counter and burst, the bloom's plot and tick |
| `src/SunkenTemple/sunken_temple_items.cpp` | Sunken Temple list item scripts (`spell_sunk_item_*`): the five melee hit procs (Smoldering Claw, Firebreather, Drakefang Butcher, Blade of the Wretched, Fist of the Damned) share one class registered under five names, Vial of Corrupted Blood's one jump within 5 yd of the enemy hit, and Dragon's Call's whelp clock (summon, 5 breaths at the wearer's target); `AddSC_sunken_temple_items()` |
| `src/SunkenTemple/SunkenTempleItemsCommon.h`, `SunkenTempleItemsLogic.h` | Pure and host-tested by `tests/sunken_temple_items_test.cpp`: the ids (223100-223139 list slice of the 223100-223199 reservation, whelp 301385), the once-per-cast stamp and `TakeRoll`, the payout, ally and helpful rules, the jump pick and the helper clock; the Common header is shared with the hard mode items |
| `src/SunkenTemple/SunkenTempleItemsEngine.h` | Engine glue shared with the hard mode items (`StateOf`, `JumpTarget`, the helper summon and strike); includes game headers, not host-tested |
| `src/SunkenTemple/sunken_temple_hard_mode_items.cpp` | Sunken Temple hard mode item scripts (`spell_sunk_item_*`): The Dreamer's Lid's wake from the event queue, Waking Nightmare's whelp on the shared helper engine, the Shroud's and the Band's below-a-third check with their own lockouts (one class, two names), the Seal's lash raised by its steps, Jailer's Torc's helpful-spell and ally rule and the ward's spell power, Bloodletter's Fetish's crit check; `AddSC_sunken_temple_hard_mode_items()` |
| `src/SunkenTemple/SunkenTempleHardModeItemsLogic.h` | Pure, host-tested by `tests/sunken_temple_hard_mode_items_test.cpp`: hard mode item ids (223140-223158 of 223100-223199, creature 301386), `IsItemSpell` (the Haunting Mark skip), the enemy-hit, helpful-spell and crit rolls, the Lid's wake, the below-a-third check, the Seal's steps, the ward's absorb |
| `src/MoltenCore/list_items.cpp` | Molten Core list item scripts (`spell_mc_item_*`): Lucifron's Lifted Doom (one charge per heal cast, then a curse-then-magic dispel on the healed unit), Earthshaker's stun area pick (5 targets) and Thunderstrike's Chain Lightning jumps (3 targets), engaged enemies only with the enemy hit first; the other 13 list effects are data; `AddSC_molten_core_list_items()` |
| `src/MoltenCore/MoltenCoreItemsCommon.h`, `MoltenCoreListItemsLogic.h` | Pure and host-tested by `tests/molten_core_list_items_test.cpp`: the ids (224600-224679 list slice of the 224600-224799 reservation), the once-per-cast stamp and `TakeRoll`, the payout, ally and helpful rules, `PickArea`, `UnderWearerCap`, the Lifted Doom charge and dispel pick; the Common header is shared with the hard mode items |
| `src/MoltenCore/MoltenCoreItemsEngine.h` | Engine glue shared with the hard mode items (`StateOf`, `FilterArea`, `EnemiesNear`, `TierSpell`); includes game headers, not host-tested |
| `src/MoltenCore/hard_mode_items.cpp` | Molten Core hard mode item scripts (`spell_mc_item_*`): the enemy-hit rule on Splitting Blow, Living Meteor and Wrath of the Firelord and their area pick around the enemy hit, the Brand's rune per own cast, the heal rule on the Heart, the Rising Tide (and its second heal on the lowest nearby ally) and the Cauterizing Ember (ally below 35% before the heal), the Signet's base cooldown rule, the Bracers' threshold and lockout, the one-hit shields (Quenched Ember, Cauterize with its spell power part); `AddSC_molten_core_hard_mode_items()` |
| `src/MoltenCore/MoltenCoreHardModeItemsLogic.h` | Pure, host-tested by `tests/molten_core_hard_mode_items_test.cpp`: hard mode item ids (224680-224712 of the 224680-224759 slice), the enemy-hit, rune, heal, Signet and Cauterize rolls, the health checks, the ward's absorb, the tide's pick |
| `src/BlackfathomDeeps/BlackfathomDeepsRework.h` | Pure: entries, 8 slots in DungeonEncounter bit order (Baron Aquanis bit 4, encounter 1170), the stock data ids 0-6 kept (the shrine, the four fires, the Aku'mai event, Aku'mai dead) and the build's from 100 (The Void's flag, the Reliquary, the wave count), id slices and drill tag blocks per WP, the waves' entries, the portal rule, the shrine and altar rules, The Void's Reliquary / arm / pull / loot rules, DONE stays DONE, rooms, spots (the user's `.gps` Reliquary and Aku'mai pools), health and `HealthModifier`, the "BFDR" save that also reads the stock "BFD" one, the completed-mask seed; host-tested by `tests/blackfathom_deeps_test.cpp` |
| `src/BlackfathomDeeps/instance_blackfathom_deeps_rework.cpp` | Instance (stock name `instance_blackfathom_deeps`, replaced at load; the stock behavior carried by hand): the slots and respawn veto, the fires' data (each fire once, the S0 rev's conditions), the waves' units tracked by guid and the portal opened when all four fires are lit and none is left (rebuilt on load), the shrine and altar flags, the Reliquary's selectable flag, The Void's flag, pull verdict and loot bit, the GM hooks |
| `src/BlackfathomDeeps/BlackfathomDeepsShared.{h,cpp}`, `BlackfathomDeepsSharedLogic.h` | Glue: `BlackfathomDeepsRework::NoAssist`, leash options, `OnBossPull`, `LogFiring`, `BoundsOf` / `FloorBounds`, `BfdInstance`, `SlotState`, `RandomPlayer`, `IsBotPlayer`; the shared patterns P2 (`WaterBox`, `DwellClock`, `WaterBoxWatch`, `PickDrySpot`, `Fling` with the pet) and P5 (`AgeLadder`, `PublishAgeLadder` into the descriptor), the kit's `CleanSpot` (with the slot's room) and `SummonSet`; the pure half host-tested by `tests/blackfathom_deeps_shared_test.cpp` |
| `src/BlackfathomDeeps/BlackfathomDeepsTestCommand.{h,cpp}` | The `.dbtest bfd` shell: `spawn baron`, `fires`, `hardmode`, `go`, `where`, `slot`, `reset`; each boss file registers its own key |
| `src/BlackfathomDeeps/AkumaiFight.h` | Aku'mai's hooks for The Void (D8 fills the fight half, D8H the package half); the registry lives in `boss_akumai_rework.cpp` |
| `src/BlackfathomDeeps/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (S0 stubs: a melee boss with the slot, the leash, the pull and death lines and `info`): Baron Aquanis (D1, `BaronAquanisLogic.h`), Ghamoo-ra (D2, `GhamooraLogic.h`), Lady Sarevess (D3, `LadySarevessLogic.h`), Gelihast (D4, `GelihastLogic.h`), Lorgus Jett (D5, `LorgusJettLogic.h`), Twilight Lord Kelris (D6, `KelrisLogic.h`), Old Serra'kis (D7, `OldSerrakisLogic.h`), Aku'mai (D8, `AkumaiLogic.h`) |
| `src/BlackfathomDeeps/akumai_hard_mode.cpp`, `go_twilight_reliquary.cpp`, `TheVoidLogic.h` | The Void (D8H, heroic hard mode): S0 stubs (`.dbtest bfd void info` and `state`, `.dbtest bfd reliquary info`; the Reliquary refuses bots and writes the flag through the instance's rules); the package is D8H's |
| `src/RazorfenDowns/RazorfenDownsRework.h` | Pure: entries, 5 slots in DungeonEncounter bit order (the Idol bit 4, encounter 1179; Ragglesnout has no slot), the stock data ids 148917 (the gong) and 152097 (the idol fires) kept and the build's from 100 (The Long Cold's flag, the rare roll and kill, the Phylactery), id slices and drill tag blocks per WP, the gong's one ring, the fires and brazier rule, the rare, the end NPC, the Phylactery / arm / pull / loot rules, DONE stays DONE, rooms, spots (the user's `.gps` landings and end NPC spot), health and `HealthModifier`, the "RFDR" save that also reads the stock "RFD" one, the completed-mask seed; host-tested by `tests/razorfen_downs_test.cpp` |
| `src/RazorfenDowns/instance_razorfen_downs_rework.cpp` | Instance (stock name `instance_razorfen_downs`, replaced at load; the stock behavior carried by hand): the slots and respawn veto, the gong's phase (Tuten'kash's summon rings it, his DONE ends it), the fires deleted and the brazier summoned with no despawn at the Idol's DONE (again after a reload), the rare's saved roll and hold, the end NPC at Amnennar's DONE, the Phylactery's selectable flag, The Long Cold's flag, pull verdict and loot bit, the GM hooks |
| `src/RazorfenDowns/RazorfenDownsShared.{h,cpp}` | Glue (F76): `RazorfenDownsRework::NoAssist`, leash options, `OnBossPull`, `LogFiring`, `BoundsOf` / `FloorBounds`, `RfdInstance`, `SlotState`, `RandomPlayer`, `IsBotPlayer`; the kit's `CleanSpot` (with the slot's room), `SummonSet`, `Walker`, `LaneCharge` |
| `src/RazorfenDowns/RazorfenDownsKit.{h,cpp}`, `RazorfenDownsKitLogic.h` | The shared patterns: P3 `CarriedDrop` (a carried circle with `DropSpotRule` presets: `AvoidUnits`, `AvoidPoints`, `PreferPoints`, `Edge`, `Away`), P6 `Feast` (the boss eats for stacks: `PickFood`, `FeastClock`, `FeastStacks`, `HealAmount`; the kit's since Maraudon KT-MAR, re-exported here), P8 `PreHeal` / `ClearPreHeal` (a `HealUntilEntry` on an emote aura); re-exports KT-RFD's `Climb` (`RazorfenDownsClimb.h`); the pure half host-tested by `tests/razorfen_downs_shared_test.cpp` |
| `src/RazorfenDowns/RazorfenDownsTestCommand.{h,cpp}` | The `.dbtest rfd` shell: `spawn ragglesnout`, `gong`, `fires`, `rare`, `hardmode`, `go`, `where`, `slot`, `reset`; each boss file registers its own key |
| `src/RazorfenDowns/AmnennarFight.h` | Amnennar's hooks for The Long Cold (D6 fills the fight half, D6H the package half; `Guard()` hands the climb the arena guard); the registry lives in `boss_amnennar_the_coldbringer_rework.cpp` |
| `src/RazorfenDowns/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (S0 stubs: a melee boss with the slot, the leash, the pull and death lines and `info`): The Idol (D1, `boss_the_idol_rework.cpp`: `npc_belnistrasz_rework`, the controller, and `boss_plaguemaw_rework`; `IdolLogic.h`), Tuten'kash (D2, `TutenkashLogic.h`), Mordresh Fire Eye (D3, `MordreshLogic.h`), Glutton (D4, `GluttonLogic.h`), Ragglesnout (D5, the rare, no slot; `RagglesnoutLogic.h`), Amnennar the Coldbringer (D6, `AmnennarLogic.h`); the adds' scripts beside their boss: `npc_rfd_idol_wave_rework` and `npc_rfd_idol_mouth_rework` (D1), `npc_tomb_fiend_rework` and `npc_tomb_reaver_rework` (D2), `npc_rfd_faithful_skeleton_rework` and `npc_rfd_flaming_skeleton_rework` (D3), `npc_rfd_frost_spectre_rework` (D6, the Frost Spectre 8585) |
| `src/RazorfenDowns/amnennar_hard_mode.cpp`, `go_coldbringers_phylactery.cpp`, `TheLongColdLogic.h` | The Long Cold (D6H, heroic hard mode): the Coldbringer's Phylactery (refuses bots, the dead, players in combat and any hostile within 12 yd of a landing; writes the flag through the instance's rules; its glow stalker 301995), the package (two timed climbs on the kit `Climb`, the Cast Downs, Deepening Cold, the ramp storms and spectres) |
| `src/RazorfenDowns/RazorfenDownsClimb{Logic.h,.h,.cpp}` | KT-RFD: the climb (`RazorfenDownsKit::Climb`: stations, the Cast Down, the arena guard paused while players climb), re-exported by `RazorfenDownsKit.h`; host-tested by `tests/razorfen_downs_climb_test.cpp` |
| `src/Maraudon/MaraudonRework.h` | Pure: entries, 8 slots in DungeonEncounter bit order (encounters 422-429; Meshlok has no slot), the three Finder sections (Orange 26, Purple 272, Pristine 273; each reads only its own slots), the build's data ids from 100 (the rare roll and kill, the hard mode flag, pull and open, the Spewer) and the Bound Spirit's `SetGuidData(110)`, id slices and drill tag blocks per WP, the Spewer, rare, end summon and hard mode rules (`HardModeArmCheck`, `PickAmuletHolder`), DONE stays DONE, rooms (capped boxes), spots (the user's `.gps` points), `SectionOf`, the floor filter's pure `SlideInward`, health and `HealthModifier`, the "MAR" save that also reads the stock "MA <n>" one, the completed-mask seed; host-tested by `tests/mara_test.cpp` |
| `src/Maraudon/instance_maraudon_rework.cpp` | Instance (stock name `instance_maraudon`, replaced at load; the stock behavior carried by hand): the slots and respawn veto, the Corruption Spewer opened at Noxxion's DONE, the rare's saved roll and hold, Celebras the Redeemed and Zaetar's Spirit at their bosses' DONE (the stock SmartAI's points, again after a reload), Q's Orange end dryad where Razorlash fell (normal only), Mother of the Centaur's flag, pull verdict, loot bit and the Amulet of Union taken at the kill, the GM hooks |
| `src/Maraudon/MaraudonShared.{h,cpp}` | Glue (P2, P10, P11): `MaraudonRework::NoAssist`, leash options, `OnBossPull`, `LogFiring`, `BoundsOf` / `FloorBounds`, `MaraInstance`, `SlotState`, `RandomPlayer`, `IsBotPlayer`, the floor filter (`FloorFilter`, `FloorFilterFor`, `FloorAt`, `SlideToFloor`, `FloorAtBearing`, `WadeDepth`: rule 133's room, z band, 1.5 yd wade and inward slide); the kit's `CleanSpot` (with the slot's room), `SummonSet`, `Walker`, `LaneCharge`; host-tested by `tests/mara_shared_test.cpp` |
| `src/Maraudon/MaraudonTestCommand.{h,cpp}` | The `.dbtest mara` shell: `status`, `rare`, `hardmode`, `boss`, `go`, `where`, `slot`, `spewer`, `reset`; each boss file registers its own key |
| `src/Maraudon/TheradrasFight.h` | Princess Theradras's hooks for Mother of the Centaur (D9 fills the fight half, D9H the package half); the registry lives in `boss_princess_theradras_rework.cpp` |
| `src/Maraudon/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (S0 stubs: a melee boss with the slot, the leash, the pull and death lines and `info`): Noxxion (D1, `NoxxionLogic.h`), Razorlash (D2, `RazorlashLogic.h`), Lord Vyletongue (D3, `boss_lord_vyletongue_rework.cpp`, `VyletongueLogic.h`), Meshlok the Harvester (D4, the rare, no slot; `MeshlokLogic.h`), Celebras the Cursed (D5, `boss_celebras_the_cursed_rework.cpp`, `CelebrasLogic.h`), Rotgrip (D6, `RotgripLogic.h`), Landslide (D7, `LandslideLogic.h`), Tinkerer Gizlock (D8, `boss_tinkerer_gizlock_rework.cpp`, `GizlockLogic.h`), Princess Theradras (D9, `boss_princess_theradras_rework.cpp`, `TheradrasLogic.h`); the adds' scripts beside their boss: `npc_noxxion_spawn` (D1, the stock 13456), `npc_razorlash_hedgeroot` (D2, 302038), `npc_vyle_image_rework` and `npc_smoke_stalker_rework` (D3, 302046, 302048), `npc_mara_bog_pod_rework` (D4, 302054), `npc_corrupt_force_rework`, `npc_spirit_of_celebras_rework` and `npc_shade_of_the_curse_rework` (D5, the stock 13743, 302060, 302061), `npc_young_rotjaw` (D6, 302071, heroic only), `npc_theradrim_shardling` and `npc_avalanche_boulder` (D7, 302076, 302077), `npc_mara_theradras_bond_rework` and `npc_mara_theradras_dust_devil_rework` (D9, 302092-302094, 302095; Zaetar's Remains GO 301600, guid 3016000); Gizlock's mines (302084) and blast stalker (302085) run in the kit's `MineField` with no script. Spell slices (declared in `apps/dbc-tools/source/npcs/maraudon/<boss>.py`): Noxxion 222300-222369, Razorlash 222370-222439, Vyletongue 222440-222509, Meshlok 222510-222549, Celebras 222550-222619, Rotgrip 222620-222689, Landslide 222690-222759, Gizlock 222760-222829, Theradras 222830-222909 |
| `src/Maraudon/theradras_hard_mode.cpp`, `npc_zaetar_bound_spirit.cpp`, `MotherOfTheCentaurLogic.h` | Mother of the Centaur (D9H, heroic hard mode): Zaetar's Bound Spirit (refuses bots; shows its line while the hard mode is open and the player carries an Amulet of Union; arms through the instance's rules), the package (the five fight Khans `npc_mara_mother_khan_rework` 302100-302104, the War Standard `npc_mara_war_standard_rework` 302105, Zaetar Freed `npc_mara_zaetar_freed_rework` 302106, the inside ghosts of Gelk, Kolk and Magra `npc_mara_khan_ghost_rework` 302108-302110, which also manifests the stock Khans 13740-13742 by `UpdateEntry`); spells 222910-223009 |
| `src/SunkenTemple/SunkenTempleRework.h` | Pure: entries, 17 slots (the 9 DungeonEncounter bits 485-493 with bit 4 unused, the six statue Defenders 9-14, the two hard mode kills 15-16), the two Finder sections (the ring 341, the main level 28; each reads only its own slots), the build's data ids from 100 (the statue step, the Defenders-dead mask, both hard mode flags and pulls, the Shade's gate, the Idol) with the font's `SetGuidData(110)` and the statues' `SetGuidData(120 + statue)`, id slices and drill tag blocks per WP, the statue puzzle (ring-once order 2, 5, 3, 1, 4, 6; `UseStatue`, `StepAfter`, `SanitizeStep`), both hard modes' checks (`AtalHardModeArmCheck`, `ShadeHardModeCheck`, the GM path, the pull, the loot bit), DONE stays DONE, rooms, spots, health and `HealthModifier`, the P3 / P4 / P7 pure halves (`ThrowLanding`, `BeatDueWithin`, `BuffedPct`), the "STRR" save that also reads the stock "STR" one, the completed-mask seed; host-tested by `tests/sunk_test.cpp` and `tests/sunk_shared_test.cpp` |
| `src/SunkenTemple/instance_sunken_temple_rework.cpp` | Instance (stock name `instance_sunken_temple`, replaced at load; the stock behavior carried by hand): the slots and respawn veto, encounter 488 credited by spell 224500 at Jammal'an and Ogom's DONE, the Shade kept unselectable until then, IMMUNE_TO_PC cleared on 5271, 5273, 5710, 5711, the statue puzzle (`go_sunk_atalai_statue`: the lights, the stock punishments, the sixth statue arming The Wardens Return on heroic), the Idol of Hakkar where Atal'alarion fell, both hard modes' flags, pull verdicts, loot bits and kill slots, the GM hooks; the stock spell scripts Hex of Jammal'an and Awaken the Soulflayer replaced by inert ones under their stock names |
| `src/SunkenTemple/SunkenTempleShared.{h,cpp}` | Glue: `SunkenTempleRework::NoAssist`, leash options, `OnBossPull`, `LogFiring`, `BoundsOf` / `FloorBounds`, `SunkInstance`, `SlotState`, `RandomPlayer`, `IsBotPlayer`, P3 `ThrowFrom` / `GripTo` / `FloorPolygon`, P4 `BeatClock` (a held kill's `HeldUntilWithin` condition); the kit's `CleanSpot`, `SummonSet`, `Walker`; host-tested by `tests/sunk_shared_test.cpp` |
| `src/SunkenTemple/SunkenTempleTestCommand.{h,cpp}` | The `.dbtest sunk` shell: `status`, `statues`, `boss`, `go`, `where`, `slot`, `reset`, and the `hardmode` handlers the Shade's and Atal'alarion's tables list; each boss file registers its own key |
| `src/SunkenTemple/ShadeFight.h`, `src/SunkenTemple/AtalalarionFight.h` | The hard mode hooks: the Shade of Eranikus for Wake the Dreamer (D6 / D6H) and Atal'alarion for The Wardens Return (D7 / D7H); each registry lives in its boss file |
| `src/SunkenTemple/SunkenTempleKit.{h,cpp}`, `SunkenTempleKitLogic.h` | P10 `DefenderPowers` (KT-ST): the six Defender powers (Rending Strikes, Frailty, Forked Lightning, Shield Wall, Volley, Healing Ward), their values and presets (`StatueDefenderKit`, `TakenDefenderKit`), the driver (`Arm`, `Take`, `Update`, `Stop`); no `AddSC_`; host-tested by `tests/sunk_kit_test.cpp` |
| `src/SunkenTemple/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP (S0 stubs: a melee boss with the slot, the leash, the pull and death lines and `info`): Dreamscythe (D1, `DreamscytheLogic.h`), Weaver (D2, `WeaverLogic.h`), Morphaz and Hazzas (D3, `boss_morphaz_hazzas_rework.cpp`, `MorphazHazzasLogic.h`), Jammal'an and Ogom (D4, `boss_jammalan_ogom_rework.cpp`, `JammalanOgomLogic.h`; DONE at the second death), the Avatar of Hakkar (D5, `AvatarOfHakkarLogic.h`), the Shade of Eranikus (D6, `ShadeOfEranikusLogic.h`), Atal'alarion (D7, `AtalalarionLogic.h`), the statue Defenders (D8, `defenders_sunken_temple.cpp`, `DefendersLogic.h`, one AI `boss_atalai_defender_rework` for 5712-5717). Spell slices (declared in `apps/dbc-tools/source/npcs/sunken_temple/<boss>.py`): Dreamscythe 223600-223679, Weaver 223680-223759, the pair 223760-223859, Jammal'an 223860-223959, the Avatar 223960-224059, the Shade 224060-224159, Atal'alarion 224240-224309, the Defenders 224310-224369 |
| `src/SunkenTemple/shade_of_eranikus_hard_mode.cpp`, `go_essence_font_wake.cpp`, `WakeTheDreamerLogic.h` | Wake the Dreamer (D6H, heroic hard mode): the Essence Font's gossip (`go_essence_font_wake`) and the package; spells 224160-224239 |
| `src/SunkenTemple/atalalarion_hard_mode.cpp`, `WardensReturnLogic.h` | The Wardens Return (D7H, heroic hard mode, armed by the sixth statue): the package; spells 224370-224449 |
| `src/MoltenCore/MoltenCoreRework.h` | Pure: the ten slots (stock order, the DungeonEncounter bits), entries, spawns, instance data ids from 100, the id slices and drill tag blocks per WP, the seven brands and their runes, rune states and douse rules, held, latched and cycle rules (kill order, position kept), embers, the brand chest's draw, health per player, rooms and places, the "RMC1" save that also reads the stock "MC" one, the `.dbtest mc` option parser; host-tested by `tests/mcore_test.cpp` |
| `src/MoltenCore/instance_molten_core_rework.cpp` | Instance (stock name `instance_molten_core`, replaced at load; the stock behavior carried by hand): boss states and Majordomo's arrival, the runes (`go_mcore_rune`: the click, heroic runes burning on until doused, bots refused), the saved doused mask, kill order, cycle position and Geddon's walk, the latch at Ragnaros's pull, the hard mode verdict and kill, the GM hooks |
| `src/MoltenCore/MoltenCoreShared.{h,cpp}` | Glue: `NoAssist`, leash options, the raid frame's spec, `LogFiring`, raid-wide emote and yell, `RandomPlayer(s)`, the brand accessors, `GrantEmbers`, `OpenBrandChest` |
| `src/MoltenCore/MoltenCoreTestCommand.{h,cpp}` | The `.dbtest mc` shell (its header comment lists the commands); each boss file registers its own key |
| `src/MoltenCore/RagnarosFight.h` | The hard mode hooks: Ragnaros (D10) for the seven runes (D10H); the registry lives in his boss file |
| `src/MoltenCore/MoltenCoreKit.{h,cpp}`, `MoltenCoreKitIds.h`, `MoltenCoreKitLogic.h` | The shared encounter kit (KT-MC): `McRaidBossAI`, `LavaPools`, `LivingBombs`, `FixatedRunner`, `FireswornMarch`, `Standards`, `HealingCurse`, `HoldAtOne`, `FarthestCharge`, `AddTaken`; the pure rules are host-tested by `tests/mcore_kit_test.cpp` |
| `src/MoltenCore/Brands.{h,cpp}`, `BrandsLogic.h` | The seven carried brands (KT-MC): one director a fight, the 30 s grid, the 5 s wait while a fight is busy; the only file that fires a brand. Pure rules host-tested by `tests/mcore_brands_test.cpp` |
| `src/MoltenCore/Trash.{h,cpp}`, `TrashLogic.h`, `TrashPacks.cpp` | The scripted trash frame (KT-MC: `McTrashAI`, the pack owner) and its pack table (T0: pull to spawn guid, 33 pulls); host-tested by `tests/mcore_trash_test.cpp` |
| `src/MoltenCore/PortalPairs.{h,cpp}`, `PortalPairsLogic.h` | Linked portals (D5, for Shazzrah): the click, the hold in transit, the way out; the pure half host-tested by `tests/mcore_shazzrah_test.cpp` |
| `src/MoltenCore/DrillMoltenCore.{h,cpp}`, `DrillMoltenCoreBosses.cpp`, `DrillMoltenCoreTrash.cpp` | The drill drivers (G0, G1) and the drill of the trash pulls (F-1: the real trash kinds under names of their own), registered in a mod-dpssim run only |
| `src/MoltenCore/SpawnedAdds.h`, `SpawnedAddsLogic.h` | Adds a boss owns by their database spawns (Garr, Gehennas): `RaiseSpawns` stands the dead ones up again between two pulls, `FindSpawn`; the pure rule `NeedOf` is host-tested by `tests/mcore_garr_test.cpp` |
| `src/MoltenCore/boss_<name>_rework.cpp`, `<Boss>Logic.h` | One set per boss WP, bound by its data: Lucifron (D1), Magmadar (D2), Gehennas (D3), Garr (D4), Shazzrah (D5), Baron Geddon (D6, `GeddonLogic.h`), Sulfuron Harbinger (D7), Golemagg (D8), Majordomo (D9), Ragnaros (D10). Spells in `apps/dbc-tools/source/npcs/molten_core/<boss>.py` |
| `src/MoltenCore/ragnaros_hard_mode.cpp`, `SevenRunesLogic.h` | The seven runes (D10H, heroic, all seven brands held at Ragnaros's pull): the package |
| `src/MoltenCore/TrashKits{A,B}.cpp`, `TrashKits{A,B}Logic.h` | The twelve trash kinds' scripts (T1, T2: `npc_mcore_<kind>`) |
| `src/WorldBosses/WorldBossesRework.h` | Pure: the T1 world bosses' contract: entries, maps, ScriptNames, spawn rows and paths, test spots A2 / K2, health per player, respawn 3 days, leash and lockout radii, `ACTION_PULL`, id slices, suggested lockout spells |
| `src/WorldBosses/WorldBossKitLogic.h` | Pure: `LockoutBook` (marked on release, a battle res escapes), `FightTable` (the live-fight registry), `FightEnd` and the evade reasons, `TestKnobs`, `PullLatch`, the ground rule (`PickRingSpot`, `PickAnnulusSpot`) |
| `src/WorldBosses/WorldBossKit.{h,cpp}` | Engine: `WorldBossKit::OpenWorldBossAI` (the open-world frame both bosses derive from: raid count, leash at the pull point, scope feed, lockout scan, loot, respawn, log lines), the lockout `PlayerScript`, `SummonBoss` (`.wbtest` and SIM-K), ground helpers, `InFight`, `AddSC_world_bosses_rework` (the one loader line) |
| `src/WorldBosses/WorldBossesTestCommand.{h,cpp}` | The `.wbtest` command (its own root: two continents); `WorldBossTest::RegisterMechanics` for `.wbtest mech <boss>` |
| `src/WorldBosses/boss_<name>_rework.cpp`, `<Boss>Logic.h` | Azuregos (W1; spell scripts `spell_azuregos_percent_hit`, `spell_azuregos_chill`) and Lord Kazzak (W2; `spell_kazzak_fight_only`, `spell_kazzak_twisted_reflection`, `spell_kazzak_mark_of_kazzak`, `spell_kazzak_void_bolt`); plain `RegisterCreatureAI` (no instance) |
| `src/DungeonSets/haunted_set_bonuses.cpp` | Haunted set bonus scripts (10 sets x 3 and 5 pieces) and their hooks |
| `src/DungeonSets/HauntedSetLogic.h` | Pure: Haunted set bonus ids (205700-205793), script numbers, rolls, picks |
| `src/DungeonSets/molten_set_bonuses.cpp` | Molten set bonus scripts (10 sets x 3 and 5 pieces): Heat, eruptions, cooldown hooks |
| `src/DungeonSets/MoltenSetLogic.h` | Pure: Molten set bonus ids (206900-206993), Heat counts and gains, the Cooldown Haste list mirror |
| `src/DungeonSets/zealot_set_bonuses.cpp` | Zealot's set bonus scripts (10 sets x 2 and 3 pieces): Fervor hooks, the 35% trigger, payouts |
| `src/DungeonSets/ZealotSetLogic.h` | Pure: Zealot's set bonus ids (212100-212201), trigger kinds, the Fervor slope, the 35% lines, heal ticks |
| `src/DungeonSets/dire_maul_set_bonuses.cpp` | Dire Maul jewelry set bonus scripts (4 sets x 2 pieces): Eye of the Demon's 35% shield and lockout, Emerald Tempest's mana, the once-per-cast guard of Elder Magus's Guile and Vigor of the Ogre King |
| `src/DungeonSets/DireMaulSetLogic.h` | Pure: Dire Maul jewelry set ids (217070-217087), the 35% lines, the shield percent, the cast guard |
| `src/DungeonSets/wailing_caverns_set_bonuses.cpp` | Embrace of the Viper (stock ItemSet 162 restated): Viper's Bite's once-per-cast guard, and the 5 piece haste granted on the Bite's application or reapplication |
| `src/DungeonSets/WailingCavernsSetLogic.h` | Pure: Embrace of the Viper ids (218590-218593), the 3 piece proc flags, the handle modes that grant the haste, its duration rule |
| `src/Generated/ItemSpellCopies.h` | Generated by dbc-tools (IV10): item effect spell copies per tier, `Resolve` |
| `tests/run.sh` | Host tests (g++ and clang++), no server build needed |
| `tests/dungeon_kit_test.cpp` | The shared kit's pure part, and the Deadmines aliases' parity with it |
| `tests/kit_flex_parity_test.cpp` | The kit's flex rules against DD's `FlexMath.h` (run when DD's source is found; `DD_SRC`) |
| `tests/kit_test.cpp`, `tests/<boss>_test.cpp` | Suites for the Deadmines kit and each boss's `<Boss>Logic.h` |
| `tests/stratholme_test.cpp`, `tests/strat_<boss>_test.cpp` | The Stratholme skeleton and each boss |
| `tests/blackrock_spire_test.cpp`, `tests/brs_<boss>_test.cpp` | The Blackrock Spire skeleton and each boss |
| `tests/blackrock_depths_test.cpp`, `tests/brd_<boss>_test.cpp` | The Blackrock Depths skeleton and each boss |
| `tests/scarlet_monastery_test.cpp`, `tests/sm_<boss>_test.cpp` | The Scarlet Monastery skeleton and each boss |
| `tests/ragefire_chasm_test.cpp`, `tests/rfc_<boss>_test.cpp` | The Ragefire Chasm skeleton and each boss |
| `tests/zul_farrak_test.cpp`, `tests/zf_<boss>_test.cpp` | The Zul'Farrak skeleton and each WP |
| `tests/gnomeregan_test.cpp`, `tests/gnomer_<boss>_test.cpp` | The Gnomeregan skeleton and each WP |
| `tests/uldaman_test.cpp`, `tests/uldaman_<boss>_test.cpp` | The Uldaman skeleton and each WP |
| `tests/zul_gurub_test.cpp`, `tests/zg_<boss>_test.cpp`, `tests/zg_<boss>_hard_mode_test.cpp` | The Zul'Gurub skeleton, each boss and each hard mode |
| `tests/stockade_test.cpp`, `tests/stockade_<boss>_test.cpp`, `tests/stockade_hard_mode_test.cpp` | The Stormwind Stockade skeleton, each boss and the hard mode |
| `tests/dire_maul_test.cpp`, `tests/dire_maul_kit_test.cpp`, `tests/dire_maul_<boss>_test.cpp`, `tests/dire_maul_<boss>_hard_mode_test.cpp` | The Dire Maul skeleton, the KT-DM kit, each boss and the three hard modes (`dire_maul_items_test.cpp` and `dire_maul_hard_mode_items_test.cpp` are the gear's) |
| `tests/wailing_caverns_test.cpp`, `tests/kit_dream_test.cpp`, `tests/wailing_caverns_<boss>_test.cpp` | The Wailing Caverns skeleton, the KT-WC dream kit (with `BM_SRC`, also the drill's portal order against the kit's) and each boss |
| `tests/wailing_caverns_items_test.cpp`, `tests/wailing_caverns_hard_mode_items_test.cpp`, `tests/wailing_caverns_set_bonuses_test.cpp` | The Wailing Caverns gear's pure logic: the list effects, the hard mode items and Embrace of the Viper |
| `tests/razorfen_kraul_items_test.cpp`, `tests/razorfen_kraul_hard_mode_items_test.cpp` | The Razorfen Kraul gear's pure logic: the list effects and the hard mode items |
| `tests/razorfen_kraul_test.cpp`, `tests/razorfen_kraul_kit_test.cpp`, `tests/razorfen_kraul_<boss>_test.cpp` | The Razorfen Kraul skeleton (every slot x reload, the saves, the hard mode, the rolls, the walk, Willix, rooms, health, the NoAssist and source pins), the shared patterns and each boss (`run.sh razorfen_kraul`) |
| `tests/kit_fields_test.cpp`, `tests/kit_bar_latch_test.cpp` | The Razorfen Kraul KT-RFK kit: the patch network (with `BM_SRC`, also BM geometry parity) and the bar latch (with source pins and the rule-86 no-copy check over `src/RazorfenKraul/`) |
| `tests/kit_lanes_test.cpp`, `tests/kit_touch_test.cpp` | The Blackfathom Deeps KT-BFD kit: lanes (swim band, RK alias identity, engine pins, no dungeon copy), touches and the occupancy latch |
| `tests/blackfathom_deeps_items_test.cpp`, `tests/blackfathom_deeps_hard_mode_items_test.cpp` | The Blackfathom Deeps gear's pure logic: the list effects and the hard mode items |
| `tests/razorfen_downs_items_test.cpp`, `tests/razorfen_downs_hard_mode_items_test.cpp` | The Razorfen Downs gear's pure logic: the list effects and the hard mode items (`run.sh razorfen_downs`) |
| `tests/maraudon_items_test.cpp`, `tests/maraudon_hard_mode_items_test.cpp` | The Maraudon gear's pure logic: the list effects and the hard mode items (`run.sh maraudon`) |
| `tests/sunken_temple_items_test.cpp`, `tests/sunken_temple_hard_mode_items_test.cpp` | The Sunken Temple gear's pure logic: the list effects and the hard mode items (`run.sh sunken_temple`) |
| `tests/molten_core_list_items_test.cpp`, `tests/molten_core_hard_mode_items_test.cpp` | The Molten Core gear's pure logic: the list effects and the hard mode items (`run.sh molten_core`) |
| `tests/blackfathom_deeps_test.cpp`, `tests/blackfathom_deeps_shared_test.cpp`, `tests/blackfathom_deeps_<boss>_test.cpp`, `tests/blackfathom_deeps_the_void_test.cpp` | The Blackfathom Deeps skeleton (both saves, every slot x reload, the fires and the portal, the shrine, altar and The Void rules, rooms, health, the NoAssist and source pins), the shared patterns P2 and P5 and each boss (`run.sh blackfathom_deeps`) |
| `tests/razorfen_downs_test.cpp`, `tests/razorfen_downs_shared_test.cpp`, `tests/razorfen_downs_<boss>_test.cpp`, `tests/razorfen_downs_the_long_cold_test.cpp` | The Razorfen Downs skeleton (both saves, every slot x reload, the gong, the fires and brazier, the rare, the end NPC and The Long Cold rules, rooms, health, the NoAssist and source pins), the shared pattern P6 and each boss (`run.sh razorfen_downs`, with KT-RFD's `kit_roamers_test`, `kit_arena_pause_test` and `razorfen_downs_climb_test`) |
| `tests/mara_test.cpp`, `tests/mara_shared_test.cpp`, `tests/mara_<boss>_test.cpp`, `tests/mara_mother_of_the_centaur_test.cpp` | The Maraudon skeleton (both saves, every slot x reload, the sections, the Spewer, the rare, the end summons and the Mother of the Centaur rules, rooms, health, the NoAssist and source pins), the floor filter (P2) and each boss (`run.sh mara`, with KT-MAR's `kit_feast_test`, `kit_kill_order_test` and `kit_chase_ramp_test`) |
| `tests/sunk_test.cpp`, `tests/sunk_shared_test.cpp`, `tests/sunk_<boss>_test.cpp`, `tests/sunk_wake_the_dreamer_test.cpp`, `tests/sunk_wardens_return_test.cpp`, `tests/sunk_kit_test.cpp` | The Sunken Temple skeleton (both saves, every slot x reload, the sections, the statue puzzle, both hard modes' rules, the Shade's gate and the Idol, rooms, health, the NoAssist and source pins), the shared patterns P3, P4 and P7, KT-ST's Defender powers and each boss (`run.sh sunk`, with KT-ST's `kit_dream_worlds_test` and the `kit_dream_test`, `kit_touch_test` and `kit_bar_latch_test` the build uses) |
| `tests/mcore_test.cpp`, `tests/mcore_{kit,brands,trash}_test.cpp`, `tests/mcore_<boss>_test.cpp`, `tests/mcore_seven_runes_test.cpp`, `tests/mcore_trash_{a,b}_test.cpp` | The Molten Core skeleton (both saves, the runes, the brand cycle and latch, embers and the brand chest, rooms, ids, the source pins), the kit, the brands and the trash frame, and one test per boss, hard mode and trash kit file (`run.sh mcore`; the gear is `run.sh molten_core`) |
| `tests/world_bosses_test.cpp`, `tests/world_bosses_<boss>_test.cpp` | The world bosses' frame and each boss |

## Adding a dungeon

1. `src/<Dungeon>/<Dungeon>Rework.h` (pure ids and frames), an instance script under a new name
   (`instance_<dungeon>_rework`), and one `boss_<name>_rework.cpp` + `<Boss>Logic.h` per boss, on the shared kit
   (`src/Kit/`): `RegisterDungeonReworkCreatureAI(ai, kInstanceScriptName)`, `DungeonKit::NH`, an `ArenaGuard` per
   boss, a `.<x>test` shell (`DungeonTest::RegisterDungeon`), `FormatStates` / `ParseStates` for the save. A helper a
   second dungeon needs moves into `src/Kit/` (generic name, a test in `tests/dungeon_kit_test.cpp`). dbc-tools: the
   builders and constants of `apps/dbc-tools/lib/dsl/dungeon_kit.py`.
2. Declare and call each `AddSC_` in `src/dungeon_bosses_loader.cpp`.
3. Add the test files to `tests/run.sh` (and an `-I` for the new folder).
4. Data: an `ids.yaml` reservation; dbc-tools declarations (spells, new creatures, `creature_template_columns` with the
   new `ScriptName` and `AIName ''`, heroic `extra=` / `overrides` in `source/world/dungeons/<name>.py`); core pending
   SQL for `instance_template`, gameobjects, `smart_scripts` removals, spawns and `creature_text`.

## Tests

```bash
modules/mod-dungeon-bosses/tests/run.sh        # every suite, g++ and clang++
CXX=clang++ modules/mod-dungeon-bosses/tests/run.sh
```

## Kit: the flex scaler and the wave 1 movers (Blackrock Spire WP-KT-B1)

Flex dungeons (DD `DungeonDifficulties.Flex.Maps`, Blackrock Spire first): the player count is read at each pull and
held for the fight, health x (1 + 0.25 x (N - 5)), target counts double at 6 or more, two loot rolls at 10, a taunt
swap only at 10, damage never scales. DD owns the count, the hold and the health; a boss calls the kit:

```cpp
void JustEngagedWith(Unit* who) override
{
    BossAI::JustEngagedWith(who);
    _n = DungeonKit::Flex::OnPull(me, _hardMode);   // holds the count, scales health, sets LootMode 4 (and 8) at 10
}
uint8 const targets = DungeonKit::Flex::TargetCount(_n, 1, 2);    // pure; Logic headers too
if (DungeonKit::Flex::TankSwapOn(_n)) { /* the taunt swap entry */ }
DungeonKit::Flex::SetHealth(me, kHardModeHealth, true);           // script-set health: the 5-player base
```

The flex loot bits are set at the pull, never in `JustDied` (the corpse loot is filled before it). Kit adds from
`SummonWave` take the encounter's count at their own pull; a `WaveSpec::health` on a flex map is their 5-player base.
Off a flex map the same calls give 5 players, unscaled health and no flex loot bits.

The movers (`DungeonKitChase.h`; each is owned by one AI: Update from `UpdateAI`, Stop / Clear / Disarm from
`Reset`, `JustDied` and `EnterEvadeMode`):

- `Chaser`: a unit runs at one target at a set speed (slows still apply), taunt immune and fixated; a toss or a stun
  stops it at least 1 s; a new pick when its target dies, or every N s in no-threat mode; `onArrive` ends the chase
  (or fires per contact with `endOnArrive = false`). Zigris's sheep, the Hatcher, the Hunt, whelps, Broodlings.
- `CrawlPickups`: walk-over pickups on a unit of their own: a telegraph-only Soak anchored on it (MissedSoak Never),
  taken on touch by an eligible player (`onPick`), crawling along the floor to a goal unit or point after a wait
  (`onReach`); `SetGoal` moves every live one to a new goal. `order` (optional) sets the Soak's claim order for the
  bots only: its `capStacks` stops bots claiming while `who` still lets anyone touch it. `onlyWhileCarriers` with
  `SetCarriers` (Zul'Farrak WP-KT) limits the takers to a set the owner names (the walkers): while it is empty the
  pickup is dormant (no Soak, no touch) and still crawls; `configure` adds registry options to every registration.
  Urok's shards, Wyrmthalak's Stolen Boulders, Zum'rah's souls.
- `FallWatch`: catches players and their pets and guardians (no totems, no charmed mobs) inside a region a set height
  under a deck before they land (`onCatch`; a caught player's fall start is reset, so the jump back deals no fall
  damage), once per grace. Omokk's Pit Drop.

## Kit: rolling fronts and the ring wall (Blackrock Spire WP-KT-B2)

The script side of mod-boss-mechanics' rolling fronts (BM README "Rolling fronts"; `Mechanic::ConeFront`,
`LineFront`, `FrontSafe`). BM registers and judges one front; `DungeonKit::FrontDirector` (`DungeonKitFronts.h`) runs
a sequence of them on a clock the AI drives (`Update` from `UpdateAI`, `Clear` from `Reset`, `JustDied`,
`EnterEvadeMode`: it cancels every registered front and safe slot and despawns the carriers):

- `StartRings(owner, apex, RingSequence)`: Emberseer's Furnace Pulse rings. The plan (`Fronts::PlanRings`) gives each
  ring its launch (first warn, then the spacing), its slice (turned clockwise per ring) and its registration (SP: a
  ring's slice shows as the ring before it launches; `revealAtPreviousLaunch = false` shows them all at once). Each
  ring gets a `FrontSafe` (the bot tank leads the boss into the slice) unless `safeSlot = false`.
  `Fronts::LastPassMs` / `FirstReachMs` time the posts (EM6: flare once the last ring passed 21 yd; the next pulse
  waits so its first ring cannot reach 15 yd first).
- `StartWalls(owner, start, WallSequence)`: Rend's Freezing Sweep. One gap per wall inside the usable span
  (`gaps.spanYd`: the arena's narrow strip), off every live pool (`pools`, read at each wall's registration;
  `PoolsOf(puddleField)`); a later wall's gap on the other side and within 20 yd of the previous one. When no lane is
  pool-free (several 6 yd pools across a 40 yd strip often cover it), the lane with the least floor under pools is
  taken and logged (`poolSqYd=`): the side and the distance rules outrank a pool-free lane.
- Damage, school, Weakened, rider and tag are the boss's (`decorate(ref, index)`); `within` gives each front the room's
  bounds (outside them every spot reads safe to the solver). Optional carriers (`FrontCarrierSpec`: an invisible
  entry with an aura) spawn at each launch along the band and move with it; `onLaunch` is for the cast visual.

The ring wall (`DungeonKitRing.h`), the circle form of `LethalWall` for Drakkisath's Champion's Challenge:
`LethalRing(owner, spec)` / `LethalRings::Add` closes a lethal band (registry `Donut`, `.Lethal()`) round
`spec.center`, pushes out everyone but `keepIn` at once (a knockback to 3 yd past the band, no damage; pets too,
never totems), arms after 1.5 s, and for its life (12 s) strikes whoever stands in the band or crosses it (an outright
kill, as the arena walls). A unit the kit pushed flies over the band under a grace; with `pushDuringLife` anyone not
kept in found inside the disc later is pushed out again. `RingInside(spec)` is the challenger bot's `Within` bounds.
`carrierEntry` / `carrierAura` spawn the ring's look (despawned by `LethalRings::Clear`). With `pets = false` (the
duel ring, by ruling) pets and guardians are never struck, and the ring declares `.SparesPets()`, so a bot that owns a
pet keeps no pet margin from it (Blackrock Spire F-3: with one, a pet owner found no spot inside the ring clear of the
Thunderclap). `LethalWall` with `pets = false` declares it the same way (none does today).

Tests: `tests/kit_fronts_test.cpp` (pure plans and the ring rules) and `tests/kit_fronts_parity_test.cpp` (the
mirrored BM rules, run when `BM_SRC` or `../mod-boss-mechanics/src` has `MechanicFront.h`).

## Blackrock Depths `.dbtest brd` subcommands

`.dbtest brd <boss> <subcommand>` (GM, map 230). Each boss file's header comment gives the arguments.

`heroic 1` on a normal map switches the script's timers, counts and radii only. The percents set by spell scripts
(`spell_dungeon_refflat_damage`, `spell_brd_flamelash_damage`) read the map's difficulty and stay at the normal values.

| Boss | Subcommands |
| --- | --- |
| `instance` | boss where ring favor banner burn vault vaultreset clock gallery rope cinder console avatar |
| `section` | `<1-4>`: the Finder section's start, end slot and doors |
| `gerstahn` | info state pain flay circle sear shield pool doubt clear |
| `roccor` | info state rampage tremor loosed boulders underfoot flameshock earthshock hurl |
| `grebmar` | info state sicem fetch heel horn finale pack clear heroic |
| `ring` | info state start favor jeer gift fire beast sig next win wipe |
| `champions` | gorosh grizzle eviscerator okthor anubshiah hedrum spawn |
| `encore` | info state banner burn spawn theldren korv lefty volida malgen |
| `loregrain` | info state tide wrath ward totem splash fury fireward blast |
| `stilgiss` | info verek state draw coffer eye bindings magma wand blood nova frostbolt curse enrage |
| `vault` | info state wake skip sweep draught safe |
| `fineous` | info state pillar holylight kick rope climb |
| `incendius` | info state firestorm fist surge curse burst shatter seal crumble throwoff |
| `lake` | info state toss pose fist sweep spawn breath crumble reach |
| `baelgar` | info state rockfall boulder furnace fissure splash melt clear heroic |
| `angerforge` | info state squad grenade blow cleave clear heroic |
| `argelmach` | info state wake bomb mist tether livewire orb overcharge chain |
| `prototype` | info arm clear state incinerate flame core |
| `hurley` | info state wake kegrun breath puddle ignite bottle clear heroic |
| `phalanx` | info state wake throw lastcall clap blow volley smash clear heroic |
| `flamelash` | info state portal spirit kindling trail stack blast clear heroic |
| `seven` | info state start step mood wipe heroic |
| `magmus` | info state stomp burst crossfire flamewall pool clear heroic |
| `emperor` | info state hand nemesis wave necrosis flamestrike enrage firestorm slam cage uncage clear heroic |
| `moira` | info state |
| `avatar` | info awaken state clap blast stone magma |

## Scarlet Monastery `.dbtest sm` subcommands

`.dbtest sm <boss> <subcommand>` (GM, map 189). Each boss file's header comment gives the arguments; the four end
bosses' tables have `hardmode` (arms their hard mode past the trigger).

| Boss | Subcommands |
| --- | --- |
| `instance` | boss where door laststand ashbringer horseman touch page taunt torch |
| `section` | `<1-4>`: the Finder section's start, end slot and doors |
| `portal` | `<1-4> [go]`: stand wing portal 1 P1, 2 P1h, 3 P2, 4 P3 and move onto it; `go` uses it |
| `vishas` | info state interrogation brand pain torment `phase <2\|3>` |
| `ironspine` | info state `rot [1\|0]` `shatter [1\|0]` `fist [1\|0]` `ribcage [1\|0]` `eye [1\|0]` glare `stacks <n>` |
| `council` | info azshir state shock exorcism wrath light execution seal judgement shield fall grief |
| `thalnos` | info state bolt spike boil nova brand `stacks <n>` hardmode |
| `desecration` | info `touch <1-4>` answer wrong state teleport `rise <1-4>` banner charge repent heal shield whirlwind |
| `loksey` | info state release mark heel fetch (heroic form only) correction pack clear `heroic [0\|1]` |
| `kell` | info state unseal wake cloud lines skeleton cane flask torrent curse |
| `hollis` | info state `open [1-6]` page rebuke close clear `heroic [0\|1]` |
| `doan` | info hardmode state bubble break detonate scorched explosion mark flamestrike seal |
| `heresy` | info state `page <1-4>` fissure risen icy |
| `crell` | info state order heat hammer quench temper blade plate strike cleave rivet tear recruit |
| `halden` | info state next charge spears javelins closeranks volley second |
| `herod` | info hardmode state spin blade throw cleave frenzy seal |
| `calltoarms` | info state taunt prayer squad zeal beams hall |
| `thorne` | info state prune sow seed bloom briar bramble holywater ground bless |
| `laststand` | info state start call descend hammer storm reserve fall chest clear `heroic [0\|1]` |
| `whitemane` | info state hardmode vigil rise lane penance heal shield smite flame hisfall herfall clear `heroic [0\|1]` `force [0\|1]` |
| `truth` | info state torch vigil truth light verdict curse shield heal |

## Ragefire Chasm `.dbtest rfc` subcommands

`.dbtest rfc <boss> <subcommand>` (GM, map 389). Each boss file's header comment gives the arguments.

| Boss | Subcommands |
| --- | --- |
| `gate` | `open`, `close`: slots 0 to 2 DONE / NOT_STARTED (the third DONE wakes Taragaman and plays line 0) |
| `section` | `<entrance\|den\|hall\|ridge\|plateau\|shrine\|pour\|checkpoint>`: teleport |
| `instance` | `boss <id> <state>`, `where` |
| `oggleflint` | info state hunt swing beating join |
| `jergosh` | info state immolate burn burnall conflagrate drain wisp `tithe <n>` curse |
| `bazzalan` | info state `points [n]` poison eviscerate rupture fan envenom shadowstep |
| `taragaman` | info state `hardmode [0\|1]` feast felstorm nova spot gorge uppercut `heroic [0\|1]` (all but info, state and hardmode need combat and `.gm off`) |
| `starving` | info state draw pour feast phase2 globules combo burst |

## Zul'Farrak `.dbtest zf` subcommands

`.dbtest zf <key> <subcommand>` (GM, map 209). Each file's header comment gives the arguments.

| Key | Subcommands |
| --- | --- |
| `stage` | `<0..4>`: the Pyramid's stage in play, idle (none, block, stair, altar, done) |
| `crew` | (none): the crew's state; `mask <0..31>`, `path <0\|1\|2>`, `mode <member> <mode>` |
| `door` | `open`, `close`: the End Door |
| `test` | `arm` (heroic: the Pyramid DONE with all five alive), `hardmode [0\|1]` |
| `section` | `<entrance\|courtyard\|den\|bowl\|top\|landing\|plaza\|mesa\|pool\|checkpoint>`: teleport |
| `instance` | `boss <id> <state>`, `where` |
| `theka` | info state swarm plague rise hunt stack lament |
| `antusul` | info state wake rise `calcify [n]` shatter petrify bolt shockwave heal |
| `zumrah` | info state rend endwalk `soul [n]` `bind [n]` freeall ward volley bolt echo wail graves |
| `block` | info state `block [member]` wound `bloodprice <n>` (heroic) |
| `stair` | info state barrel send offering scream adds gutchew sezzziz |
| `band` | info place `prisoner <member> take\|spare\|execute` start depart |
| `blyfight` | info state gangup bodyguard ambush gouge rain seed heal res stash |
| `ukorz` | info state `fury <side> <stacks>` `roar [side]` `storm [side]` stamp sink call lash creep `heroic [0\|1]` |
| `pool` | velratha gahzrilla state gong spill heal discharge call icicle freeze slam `puddle [radius]` `charged [n]` conductive thaw |
| `poolcrew` | info state spring charge chosen overcharge dispel twin `devour <member>` |
| `deluge` | info state start strike `floe [radius]` thaw |

## Gnomeregan `.dbtest gnomer` subcommands

`.dbtest gnomer <key> <subcommand>` (GM, map 90). Each file's header comment gives the arguments.

| Key | Subcommands |
| --- | --- |
| `section` | `<1\|2>`: teleport to the Finder section's start; its Finder ids, end boss and doors |
| `door` | `shut`, `unlock`, `open`: the Workshop Door |
| `hardmode` | `arm`, `clear`: the console's flag (heroic; never while Thermaplugg fights or is DONE) |
| `chest` | `[0\|1]`: place or remove Crowd Pummeler's chest; `0` holds it off (the instance does not place it again) until `chest 1` or a reload |
| `endnpc` | `<0\|1\|2>`: summon End NPC 1 or 2, or remove both |
| `go` | `<entrance\|techbot\|fallout\|electro\|depot\|hall\|pocket\|lower\|thermaplugg\|console\|punch-a>`: teleport |
| `where` | (none): the Gnomeregan arenas holding the GM's position |
| `boss` | `<slot> <state>`: set a slot's state |
| `techbot` | info state `lag` (Lag Spike / Rubber Band now) bug patch `net` (heroic) |
| `fallout` | info state (clocks, pools by kind, area, Saturated, carriers, the machine) volley ooze halflife `dose <n>` (the selected player or self) sickness leak `pool <volley\|slough\|ooze\|leak>` |
| `electro` | info state `justice` (the meter to the next threshold) megavolt chainbolt shock `voltage` (+1) `static` (heroic: every carrier one yard short) |
| `alert` | info state (clock, timers, adds, the machine) `sweep` (normal; at the selected player, else random) `spot` (the selected player, through the latch) patrol `response` (at the selected player) alarm `reverse` (heroic) `clock <s>` (heroic: the Self-destruct clock); all need him in combat |
| `pummeler` | info state (clocks, round, combinations, landed, the machine) `window` (the window's numbers, the GM's pocket and reach) `combo [length]` (0 or none: the fight's own) trample `round <2\|3>` (normal: the bell now) |
| `thermaplugg` | info state (clock, mode, faces, bombs, mines, plates, Stickies, next beats, counters, the packages) `face [1-6]` `shut <1-6>` override `bomb [1-6]` (at the selected player) mines sticky bigone detonator knock `heroic [0\|1]` |
| `workshop` | The Whole Workshop part a (D6Ha): info state (flag, verdict, kill, key, the package) `console` (the console's checks for the GM) `load <techbot\|fallout>` vent `dose <n>` (the selected player or self) `puddle` (at the GM) leak `alarm <0-4>` |
| `schematics` | The Whole Workshop part b (D6Hb): info state (schematics, factor, Spotted, faces, combinations, next fist, the machines) `load <electro\|alert\|pummeler\|all>` `voltage [n]` `justice` (the meter to the next Justice) `spot` (the selected player) `fist [1-6]`; all need an armed hard mode pull |

## Uldaman `.dbtest uldaman` subcommands

`.dbtest uldaman <key> <subcommand>` (GM, map 70). Each file's header comment gives the arguments.

| Key | Subcommands |
| --- | --- |
| `section` | `<1\|2\|3>`: teleport to the Finder section's start; its Finder ids, end boss and doors |
| `release` | (none): the Keystone's path now (the Keystone used, the Seal open, Ironaya attackable) |
| `hardmode` | `arm`, `clear`: the committed flag (heroic; never while Archaedas fights or is DONE) |
| `trial` | `[reset]`: the Stone Keepers' trial, its controller and the four Keepers; `reset` sends it dormant |
| `chest` | `[0\|1]`: place or remove the Keepers' chest; `0` holds it off until `chest 1` or a reload |
| `endnpc` | `<0\|1>`: summon the End NPC, or remove it |
| `doors` | (none): every managed door, its state and the rule's |
| `go` | `<entrance\|revelosh\|dwarves\|keystone\|ironaya\|backdoor\|sentinel\|stonekeeper\|galgann\|grimlok\|westdoor\|altar\|archaedas>`: teleport |
| `where` | (none): the Uldaman rooms holding the GM's position, and the floor |
| `boss` | `<slot> <state>`: set a slot's state |
| `revelosh` | `info` `state` `surge` (the next surge as the rules pick it) `blue` `gold` `red` `all` (a forced color) `command` `overcharge` (Overcharged now) `shaft` `bolt` `spark` (one spark of each color, any difficulty); all but `info` need him engaged |
| `dwarves` | `info` `state` `start` (Baelog's gossip start for the GM, out of GM mode, within 60 yd) `swap` (the next swap now) `volley` (from Baelog where he stands) `laps` (Eric out back) `turn` (Olaf's Guard now) `play` (the play of the pair out back now, any difficulty); all but `info`, `state` and `start` need the fight running |
| `ironaya` | `info` `state` `hammer` `judgment` `brand` `wrath` (heroic) `smash` `reshuffle`: each makes that beat due now; she must be in combat |
| `sentinel` | `info` `state` `next` `destruction` `preservation` `excavation` (switch the directive now and restart the cadence) `slam` `splinter` `lance` (fire that ability now under the directive in force, outside the slots); all but `info` need him engaged |
| `stonekeeper` | `info` `state` (clocks, the gale's sides and landings, live storms and devils, counters) `gale` (the next gale now, its side count by the rules) `gale2` `gale4` (a gale of two / four sides now, any difficulty) `storm` (one storm on a random player) `sands` (Scouring Sands now; not during a gale) `devil` (Dust Devil now, the count by the rules) `expire` (every live Dust Devil expires now: its storm rises) |
| `galgann` | `info` `state` (clocks, charges live / lit / blown, counters, smoke stacks) `fuse` (the next lighting now, its count by the rules) `fuse2` (two fuses now, any difficulty) `blow` (the next live charge with no head on it blows now) `bombs` (a volley now) `amplify` (Amplify Flames now) |
| `grimlok` | `info` `state` (clocks, bar, totems with ends, arcs, throws, counters) `plant` (the next plant now) `stoneskin` `windfury` `healing` (a plant of that field now) `magma` (normal: a Magma plant; heroic: a throw) `chain` `spikes` `bloodlust` `throw` (a thrown Magma totem, any difficulty) `break` (the oldest totem dies) `spine` (one Jade Spine) |
| `keepers` | `info` `state` `wake` `trample` `fault` `boulder` `shell` `restless` (heroic) `reset` (the trial back to dormant) |
| `archaedas` | `info` `state` `wake` `tremor` `harden` `guardians` `warders` `heroic [0\|1]` |
| `makers` | `state` `reshuffle` `hammer [holy\|arcane]` (the selected player, else a random one) `wall` (start the Wall of Stone, or one more wall) |

## Stormwind Stockade `.dbtest stockade` subcommands

`.dbtest stockade <key> <subcommand>` (GM, map 34). `StockadeTestCommand.cpp`'s header comment gives the arguments;
`state` adds the rescued mask, the trios, Bruegal's roll, the Bazil gate and the hard mode. A boss's mechanics are
`.dbtest stockade <boss key> <mechanic>` (the handoff's "`boss <boss> <mechanic>`").

| Key | Subcommands |
| --- | --- |
| `hostages` | (none): the mask, each trio and hostage; `mask <0-4095>`: set the committed mask; `kill <0-11>`: kill that bound hostage (counted lost) |
| `spawn` | `bruegal [present\|absent]`: the saved roll (present respawns him) |
| `gate` | `[summon\|clear]`: the Bazil gate (Bazil, his Insurgent and Convict, the dialogue guard); `summon` as at Hamhock's DONE |
| `hardmode` | `[arm\|clear]`: the armed flag (heroic only to arm; never while Bazil fights or is DONE; skips the 9-rescued check) |
| `roster` | (none): the door roster's Rescued Stockade Guards by bit |
| `go` | `<landing\|targorr\|bruegal\|westhall\|dextren\|kam\|hamhock\|door\|bazil\|hallway\|marlowe>`: teleport |
| `where` | (none): the Stockade rooms holding the GM's position, and the props |
| `slot` | `<slot> <state>`: set a slot's state |
| `reset` | (none): every slot NOT_STARTED, the mask and the flag 0 (the roll kept), the summons rebuilt, the dead bosses respawned |
| `targorr` | `info` `state` `chop` `execution` `frenzy` |
| `bruegal` | `info` `state` `cuff` `haymaker` `shank` `snap` (`spawn bruegal present` brings him up when the roll left him out) |
| `dextren` | `info` `state` `draught` `dust` (DW5 comes with the guards' deaths: `hostages kill 3`, 4, 5) |
| `kam` | `info` `state` `light` `lightall` `bombs` `trailbomb` `blow` `shield` `slam` |
| `hamhock` | `info` `state` `toss` `chain` `crush` `bloodlust` `static` `body` |
| `bazil` | `info` `state` `rally` `smoke` `dash` `marks` `flurry` `ambush` `cloud` (a cloud under the GM, in his fight) |
| `stormroom` | `state` `rioter` `lieutenant [headsman\|bottleman\|sapper\|brute]` (default: the next in order) `trick` `marzon` `stalk` `lightsout` `torch`; arm with `hardmode arm` on heroic, then pull Bazil |

## Dire Maul `.dbtest diremaul` subcommands

`.dbtest diremaul <key> <subcommand>` (GM, map 429). `DireMaulTestCommand.cpp`'s header comment gives S0's arguments;
each boss file's `<Boss>TestCommands()` table its own. `state` (no key) prints the 18 slot states, the words, the
section, the favors, the hard modes, the pods and the chests.

| Key | Subcommands |
| --- | --- |
| `section` | `<1\|2\|3>`: teleport to the Finder section's start; prints its Finder ids and end boss |
| `hardmode` | `<east\|west\|north> [arm\|clear]`: a section's hard mode flag (heroic only to arm; never while its end boss fights or is DONE) |
| `east` | `pods [repick\|place]`: the five Fel-ripe Pods |
| `west` | `gate`, `limiter`: the Prince, the force field, Immol'thar's flag, the Arcane Limiter |
| `north` | `favors [mask\|all\|none]`; `yield <moldar\|kreeg\|fengus\|slipkik\|kromcrush>`: the yield commit now |
| `chests` | `[place]`: every chest (entry for this difficulty), earned, reload spot; `place` places those due |
| `go` | `<place>`: east, west, north, a boss key, limiter, throne |
| `where` | (none): the section and the rooms of the GM's position |
| `boss` | `<slot> <state>`: set a slot's state, past the DONE-stays-DONE rule |
| `zevrim` | `info` `state` `sacrifice` `roots` `pain` `bark` |
| `hydrospawn` | `info` `state` `flood` `geyser` `riptide` `submersion` `bolt` `hydroling` |
| `lethtendris` | `info` `state` `bolt` `arc` `volley` `stack` `cut` `summon` `starved` |
| `alzzin` | `info` `state` `satyr` `wolf` `tree` `tendril` `wither` `enervate` `run` `root` `breach` `pulse` `shard` |
| `grove` | (D4H, The Nightmare Grove) `state` `corruption` `turn` `dream` `blades` `bonds` `meteor` `seep` `lash` `heir` |
| `tendris` | `info` `state` `bed` `trample` `vines` `entangle` `grow` |
| `illyanna` | `info` `state` `trap` `sicem` `volley` `multi` `fall` `ferrafall` `raise` |
| `kalendris` | `info` `state` `shape` `pain` `spread` `dispel` `blast` `mend` `flay` `split` `trade` |
| `prince` | `info` `state` `enchant` `sweep` `lance` `step` `draught` `counterspell` `borrowed` `overcharge` |
| `immolthar` | `info` `state` `snap` `eye` `bite` `portal` `trample` `grow` `pulse` |
| `chains` | (D9H, Chain Him Yourselves) `state` `forge` `name` `spend` |
| `moldar` | `info` `state` `charge` `bash` `pillar` `knee` `door` `break` `pillars` |
| `kreeg` | `info` `state` `round` `spit` `whirlwind` `stagger` `contest` `grog` `stout` `rum` `firewater` `evermurky` |
| `fengus` | `info` `state` `mark` `charge` `winded` `yield` `whirl` |
| `slipkik` | `info` `state` `trap` `charge` `yank` `part` `catch` `yield` `web` |
| `kromcrush` | `info` `state` `call` `order` `shields` `chase` `smash` `cleave` `squad` `favor` `pull` |
| `gordok` | `info` `state` `charge` `stomp` `setup` `tagteam` `knockout` `triple` `aftershock` `whirl` `leap` `gain` |
| `court` | (D15H, Da Court) `state` `round` `yank` `sudden` |

## Wailing Caverns `.dbtest wailing` subcommands

`.dbtest wailing <key> <subcommand>` (GM, map 43). `WailingCavernsTestCommand.cpp`'s header comment gives S0's
arguments (`section`, `dream look|enter|wake`, `fragments`, `awaken`, `hardmode`, `ledge`, `spawn dragon`, `go`,
`where`, `boss`, `reset`); each boss file's test table its own.

| Key | Subcommands |
| --- | --- |
| `anacondra` | `info` `state` `sow` `sowme` `slumber` `heal` `bolt` `sprout` `grow` `volley` |
| `kresh` | `info` (entry, health, slot state) `state` (phase, slides, legs, flips, Unbroken, the next slide) `slide` (a Shell Slide now, through the selected player, else the farthest; heroic runs the chain's legs) `flip` (the 8 s window now, with Righting Spin) |
| `cobrahn` | `info` `state` `strike` `stagger` `slumber` `heal` `bolt` `merge` (normal) `twin` (heroic: fells the serpent) `shudder` (heroic) |
| `pythas` | `info` `state` `storm` `clap` `slumber` `leap` `eye` `rod` `overload` (a planted rod only) |
| `skum` | `info` `state` `stampede` `pool` `bolt` `static` `skumstatic` `floor` `stalactite` `charged` (`floor`, `stalactite` and `charged` heroic only) |
| `dragon` | (D6, the rare) `info` `state` `shift` `mist` |
| `serpentis` | `info` `state` `kc` (Kill Command) `slumber` `heal` `bolt` `call` `feral` `fall` (the newest standing pet takes its health in damage: normal dies, heroic falls) |
| `verdan` | `info` `state` `slam` `earthshaker` `vines` `drag` `vine` (a Living Vine at the GM's feet) `grow <n>` (+-n Overgrowth) `aim bm\|spot` (one AI's heroic aim mode; a respawn goes back to bm) |
| `mutanus` | `info` `state` (awakening, flag, hooks, clocks) `ritual` (the scene from Waiting, no gossip) `nightmare` `crack` `terrify` `devour` `spill` `thorn` `eat` `lunge` `wipe` |
| `wakeall` | (D9H, Wake Him All at Once, heroic) `state` (flag, Fragments, offered, verdict, stand-down, the package's swallow and echoes) `garden` `storm` `kc` `strike` (one echo now) `swallow` (Swallowed Whole now) `out` (out of time now) `standdown` (the gossip's rule and action) |

## Razorfen Kraul `.dbtest kraul` subcommands

`.dbtest kraul <key> <subcommand>` (GM, map 47). `RazorfenKraulTestCommand.cpp`'s header comment gives S0's arguments
(`spawn halmgar|hunter|tainted`, `hardmode show|arm|clear`, `door open`, `willix show|start|reset`, `body`, `go`,
`where`, `slot <id> <state>`, `reset`); each boss file's test table its own. The handoff's `boss <name> <mechanic>` is
`<boss key> <mechanic>` here.

| Key | Subcommands |
| --- | --- |
| `roogug` | (D1) `info` `state` `pour` `swig` `belch` `bolt` |
| `jargba` | (D2) `info` `state` `steal` `break` `kit` `listen` `fifth` |
| `aggem` | (D3) `info` `state` `curse` `boar` `lane` |
| `ramtusk` | (D4) `info` `state` `plant` `take` `reclaim` `spear` `clap` `band` |
| `halmgar` | (D5, the rare) `info` `state` `totem` `rumbler` (drill tags 800-804 of its block 800-809: 800 and 801 drill only, 802 the live slam, 803 the slow area's marker, 804 a bolt hit; bar ids 1 bolt and 2 slam are per caster latch) |
| `agathelos` | (D6) `info` `state` `gore` `sweep` `rampage` `rage` |
| `hunter` | (D7, the rare) `info` `state` `screech` `shock` `lost` |
| `charlga` | (D8) `info` `state` `pool` `bolt` `purity` `stir` `seek` `blood` |
| `allies` | (D8H, Our New Allies, heroic) `info` (package, flag, arm allowed, this pull, slot 9) `state` (the running pull) `vial` (adds item 70920) `risen` (a wave now) `taint` (a tainted pool now) `plague` (Plague Bolts for 20 s) |
| `tainted` | (D9) `info` `state` `shed` `curse` `puddle` |

## Blackfathom Deeps `.dbtest bfd` subcommands

`.dbtest bfd <key> <subcommand>` (GM, map 48). `BlackfathomDeepsTestCommand.cpp`'s header comment gives S0's arguments
(`spawn baron`, `fires show|lit|unlit`, `hardmode show|arm|clear`, `go`, `where`, `slot <id> <state>`, `reset`); each
boss file's test table its own. The handoff's `<boss> <mechanic>` is `<boss key> <mechanic>` here.

| Key | Subcommands |
| --- | --- |
| `baron` | (D1) `info` `state` `swell` `surge` `fling` `frostbolt`. The fight's leash holds the rocks and the pool's water only (`BaronFightArena()`): nobody on a rock or in the pool for 10 s resets him (the shore is outside); he never switches victim for a player in the air between rocks |
| `ghamoora` | (D2) `info` `state` `spout` (the crawl and the Spout now, between Spouts only) `orb` (a Water Orb now, any phase, any difficulty) |
| `sarevess` | (D3) `info` `state` `arrows` (a volley now) `fork` (the bar now, through the standing rods and tornadoes) `tornado` (one more, any difficulty). Spread, line and tornado spots exclude the island's pool (`SarevessFloorArena()`) |
| `gelihast` | (D4) `info` `state` `call` `net` `march` `spear` `puffer` (each fires one now; `spear` and `puffer` work on normal too, with the heroic numbers only on a heroic map) |
| `lorgus` | (D5) `info` `state` `burst` (ends the shield now) `totem` (plants one) `static` (gives the target the hold count of Static to test the hold: 2, heroic 6) |
| `kelris` | (D6) `info` `state` `dream` `mindblast` (both fire the bar now) `wake` (wakes every dreamer clean on the next tick, the Lucid included) |
| `serrakis` | (D7) `info` `state` `murk` (the murk now) `thrash` (Thrash now) `bite` (bleeds the selected player, heroic only) `current` (stands the death helper up now, in or out of combat) |
| `akumai` | (D8) `info` `state` `pools` `stack [n]` `blast` `spit` `cloud` `bite` |
| `void` | (D8H, The Void, heroic) `info` `state` (package registered, fight live, hard mode pull) `shield` `seep [n]` `voidspawn` (kills the Voidspawn within 200 yd; a live hard mode pull only) `kit` |
| `reliquary` | (D8H) `info` (open, flag, used) `wreath` `pour` |

## Razorfen Downs `.dbtest rfd` subcommands

`.dbtest rfd <key> <subcommand>` (GM, map 129). `RazorfenDownsTestCommand.cpp`'s header comment gives S0's arguments
(`spawn ragglesnout`, `gong show|reset`, `fires show|done|clear`, `rare show|present|absent`, `hardmode show|arm|undo`,
`go`, `where`, `slot <id> <state>`, `reset`); each boss file's test table its own.

| Key | Subcommands |
| --- | --- |
| `idol` | (D1) `info` `state` `start` (skips the room-clear check) `wave` `spit` `breath` `plaguemaw` `reset`; the 3 s wipe end needs a living non-GM player in the room, or it fires |
| `tutenkash` | (D2) `info` `state` `strand` `tug` `spray` `feed` `reavers` |
| `mordresh` | (D3) `info` `state` `fireball` `nova` `rise` `light` `flock` |
| `glutton` | (D4) `info` `state` `feed` `bile` `gore` `breath` `spit` `ability` `corpselook stand\|die` (the look of the next lay) |
| `ragglesnout` | (D5, the rare) `info` `state` `dominate` `chain` `pain` `heal` `bolt` |
| `amnennar` | (D6) `info` `state` `spectre` `storm` `decay` `shadow` (turns a frost spectre; `spectre` first) |
| `longcold` | (D6H, The Long Cold, heroic) `info` `state` (package registered, fight live, hard mode pull, the sightline constant) `castdown` `stations` `sightline <0\|1>` (this pull only) |
| `phylactery` | (D6H) `info` (open, flag, used) `landings` |

## Maraudon `.dbtest mara` subcommands

`.dbtest mara <key> <subcommand>` (GM, map 349). `MaraudonTestCommand.cpp`'s header comment gives S0's arguments
(`status`, `rare show|present|absent`, `hardmode show|on|off`, `boss <slot|key>`, `go <place>`, `where`,
`slot <id> <state>`, `spewer`, `reset`); each boss file's test table its own.

| Key | Subcommands |
| --- | --- |
| `noxxion` | (D1) `info` `state` `shed` `rupture` `volley` `uppercut` `reform` |
| `razorlash` | (D2) `info` `state` `lash` `reap` `grow` `bristle` |
| `vyletongue` | (D3) `info` `state` `vanish` `barrage` `multishot` `cloud` `image` |
| `meshlok` | (D4, the rare) `info` `state` `sow` `stomp` `ripe` |
| `celebras` | (D5) `info` `state` `spirit` `twisted` `roots` `torn` `vigor` |
| `rotgrip` | (D6) `info` `state` `puncture` `snap` `thrash` `fatalbite` `rotjaw` `bleed` |
| `landslide` | (D7) `info` `state` `avalanche` `trample` `knock` |
| `gizlock` | (D8) `info` `state` `bomb` `flash` `gun` `beacon` (beacon heroic only) |
| `theradras` | (D9) `info` `state` `boulder` `dust` `gaze` `crack` `break` `crust` `devil` |
| `mother` | (D9H, Mother of the Centaur, heroic) `info` `state` `khan` `free` |
| `bound` | (D9H, Zaetar's Bound Spirit) `info` (open, flag) |

## Molten Core `.dbtest mc` subcommands

`.dbtest mc <key> <subcommand>` (GM, map 409). `MoltenCoreTestCommand.h`'s header comment lists the shell's commands;
each boss file registers its own table. A boss's own line is `.dbtest mc <boss> [heroic] [brands=<mask>] [pull]
[health N]`.

## Sunken Temple `.dbtest sunk` subcommands

`.dbtest sunk <key> <subcommand>` (GM, map 109). `SunkenTempleTestCommand.cpp`'s header comment gives S0's arguments
(`status`, `statues [show|step <0-6>]`, `boss <slot|key>`, `go <place>`, `where`, `slot <id> <state>`, `reset`); each
boss file's test table its own.

| Key | Subcommands |
| --- | --- |
| `dreamscythe` | (D1) `info` `state` `breath` `turnback` `gale` `advance [yd]` `castout` |
| `weaver` | (D2) `info` `state` `bind` `spit` `lance` `buffet` |
| `pair` | (D3, Morphaz and Hazzas) `info` |
| `jammalan` | (D4, Jammal'an and Ogom) `info` |
| `avatar` | (D5) `info` `state` `corrupt` `nova` `drain` `keeper` `feed` `pool` `reset` |
| `shade` | (D6) `info` `hardmode [show\|arm\|clear]` `state` `cloud` `sleep` `nightmare` `roar` `breath` `sweep` `poison` `dreamer` `whelps` |
| `shadehm` | (D6H, Wake the Dreamer, heroic) `info` `state` `wave` `stage2` `bed` `font` |
| `atal` | (D7) `info` `hardmode [show\|arm\|clear]` `state` `chain` `seal` `tremor` `slam` `bleed` |
| `atalhm` | (D7H, The Wardens Return, heroic) `info` `state` `land` |
| `defenders` | (D8) `info [1-6]` `state [1-6]` `guards [1-6]` |

## Zul'Gurub `.dbtest zg` subcommands

`.dbtest zg <key> <subcommand>` (GM, map 309). `ZulGurubTestCommand.h` gives the arguments; `state` adds the
offerings, the pull latches, the aspects, the ladder, the summons and the raid frame's knobs and live fight.

| Key | Subcommands |
| --- | --- |
| `health` | `<pct>`: the raid frame's test health scale for the next raid boss pull in this instance (1-100, 100 clears; refused while a fight runs) |
| `count` | `<n>`: the held count for the next pull, exactly n (0 clears; 0-80) |
| `pull` | `<jeklik\|venoxis\|marli\|arlokk\|thekal\|hakkar\|mandokir\|jindo\|gahzranka\|edge>`: pull now (the frame's `PullNow`: the nearest living non-GM player); a stock AI attacks that player |
| `summon` | `<edge\|gahz>`: the item summon (Df-36: lootable, credited, logged as a test) |
| `hardmode` | `<priest\|hakkar> <on\|off>`: a priest's offering (heroic; never while it fights or is dead); `hakkar`: the aspect override (on all five, off none) |
| `aspects` | `<0-5\|clear>`: Hakkar's aspects for his next pull (the first n loa in drink order), or back to the earned ones |
| `lockout` | (none): read only: the instance id, difficulty, reset time and each player's bind (perm or not) |
| `wave` | (none): the wave switch and each encounter's live ScriptName |
| `go` | `<entrance\|<boss key>\|altar-hireek\|altar-hethiss\|altar-shadra\|altar-shirvallah\|altar-bethekk>`: teleport |
| `boss` | `<slot> <state>`: set a slot's state |
| `jeklik` | `info` `state` (stage, cycle clock, run, dives, riders, bats, patches, counters) `shriek` (ground: the takeoff now) `land` (air: land now) `dive` (air: one Dive now) `bomb` (every rider bombs now) `bats` (a pack now) `pain` `flay` `heal` `scream` `leech` (ground: that beat now; casts take the slot first) `snatch` (heroic air: now) `frenzy` (the hard enrage now) |
| `venoxis` | `info` `state` `spit` `nova` `cloud` `fire` `snake` `poisonnova` `caustic` `serpents` `enrage` `venom <n>` (the selected player, else self) |
| `marli` | `info` `state` `wrap` `brood` `spray` `corrosive` `shock` `volley` `drain` `enlarge` `mother` (heroic) `wave` (heroic) `enrage` |
| `thekal` | `info` `state` (oath, blessing, storm, prayer, strike, guardians) `fire <blessing\|bladestorm\|prayer\|shadowstrike\|smite\|greatheal\|cleave\|silence\|pounce\|punch\|roar\|guardians\|maul\|spiritlorkhan\|spiritzath>` (the selected player as target) `fall <thekal\|lorkhan\|zath>` `tiger` |
| `arlokk` | `info` `state` `mark` `gouge` `pack` `vanish` (a hunt now; the strike 15 s later) `find` (found by the GM) `strike <ravage\|scatter\|pounce>` `leap` (heroic) `gong <stock\|floor>` (honors the 2 min cooldown) `reveal` `enrage` |
| `mandokir` | `info` `state` `xp <n>` (adds experience now, runs the level-ups it crosses) `gaze` `whirlwind` `charge` `execute` `shout` `leap` `tribute` (heroic) `ride` (the ride down from the ledge, out of combat); the mechanics queue behind whatever he is doing |
| `gahzranka` | `info` `state` `geyser` `breath` `coldsnap` `slam` `flood` (the next band now) `ebb` `freeze` (the selected player, else self) `enrage` `surface` (out of combat) |
| `edge` | `info` `state` `form <0-3>` (normal: 0 Gri'lek, 1 Hazza'rah, 2 Renataki, 3 Wushoolay) `chase` `tremor` `sleep` (marks the Lucid; the Sleep 3 s later) `blades` `ambush` `cloud` `cone` `chain` `burn` `enrage` |
| `jindo` | `info` `state` `curse` (the selected player, else the GM's nearest fight player, becomes a carrier) `shades` `wards` `shuffle` (heroic) `hex` `volunteers` `finale` `totem`; every one in a fight only |
| `jeklikhm` | `info` (slot, latch, kill slot, aspects) `state` (phase, D1's stage, takeover time, next dive / shriek / snatch, counts, riders, fire patches) `flight` (the low flight now; D1's running mechanic finishes first) `dive` `shriek` `snatch` (low flight only: that beat due now, after the running mechanic) |
| `venoxishm` | `info` `state` `molt` `splash` `blessing` `grow <steps>` |
| `marlihm` | `info` `state` `nest` (Into the nest now) `feed` (the Avatar feeds now) `mend` `shock` (the nest shocks, nest only) `wave` (the nest's mixed wave, nest only) `hatch` (the live nest egg nearest the GM) |
| `thekalhm` | `info` `state` `fire <pounce\|punch\|maul\|roar\|lick\|bloodletting\|scent\|spiritthekal\|spiritlorkhan\|spiritzath\|enrage>` (the selected player as target) `fall <thekal\|lorkhan\|zath>`; `.dbtest zg thekal tiger` brings the hard mode's phase 2 on |
| `arlokkhm` | `info` `state` `fire <bethekk\|prowler\|shroud\|pass\|feast\|rend>` (bethekk: phase 2 now as if she died; prowler: one endless prowler; shroud: a bait now, on the selected player if they may carry it; pass: the Marks pass now; feast: the Feast now; rend: a Rend stack on her tank) `gaze <0-100>` (100 brings the Feast on the next beat); arm with `.dbtest zg hardmode arlokk on` on heroic |
| `hakkar` | `info` `state` (cycle, drinks, pools, Sons, plague, pledge, cup, the ledger's last drink) `drink` (a drink now, no soak window) `tenth` (the endless drink now) `sons` (a wave now) `corrupt` `pledge` `dread` (heroic) `flay` (a stack on his tank) `pool` (a pool at the selected player, else self) `spoil` (spoil the pool under them); the mechanics in a fight only |
| `hakkarhm` | `info` (+ the aspect names and the ladder paid) `state` `shriek` `dive` `wrap` `brood` `prowlers` `pass` `gaze <0-100>` `loa <0-4>` (that loa's course runs now; the aspect must be in force) `ladder` (what the kill would pay now, no chest); every one in a fight only but `info` and `ladder`; arm with `.dbtest zg aspects 5` (or `hardmode hakkar on`) on heroic |

## T1 world bosses `.wbtest` subcommands

`.wbtest <subcommand>` (GM). Azuregos lives on map 1, Lord Kazzak on map 0; there is no instance. "The boss" is the
selected world boss, else the nearest living one within 200 yd (`state` and `despawn`: living or dead). Summons are
`TEMPSUMMON_CORPSE_TIMED_DESPAWN` with no summoner: the corpse stays lootable 600 s, a living summon despawns after 15
min idle out of combat, nothing is saved, the content gate (bundle `zul_gurub`, closed) never sees them. `pull`,
`count`, `health`, `clock` and `mech` refuse the real spawn row unless `.wbtest force` opened its window (logged as a
WARN); knobs armed on an idle spawn row lapse when that window closes.

| Subcommand | What |
| --- | --- |
| `spawn <azuregos\|kazzak> [here\|spot\|patrol]` | Summon the real entry (rework AI): at the GM (default), at the open test spot (A2 / K2), or at the stock path's first node walking the patrol. The GM must be on the boss's map |
| `go <azuregos\|kazzak\|a2\|k2> [spot\|spawn\|patrol]` | Teleport to the test spot (default), the stock spawn row or the path's first node |
| `pull` | `ACTION_PULL`: Azuregos's gossip path (hostile, attack), Kazzak's attack, on the nearest living non-GM player within 100 yd |
| `count <n>` | A test floor on the held count (0 removes it); now in a fight, else at the next pull; cleared at the fight's end |
| `health <pct>` | The test health scale, 1..100 (100 removes it); the boss and its adds; logged on the pull; cleared at the fight's end |
| `clock <s>` | The boss's fight clock (Kazzak's Doom Clock) to `s` seconds left |
| `state` | The live fights (anchor, lockout book), then the boss's frame (count, health, scale, anchor, leash, deaths) and its own lines |
| `ground [radius]` | The ground rule around the boss: 8 bearings at `radius` (25) with each verdict, the stepped pick and a 3-8 yd ring spot |
| `despawn` | End the fight (reason `gm`) and unsummon a summoned boss (a spawn row: use the `.npc` commands) |
| `force [off]` | Open (close) a 10 min window in which `pull`, `count`, `health`, `clock` and `mech` act on the real spawn row; logged as a WARN with the GM's name |
| `mech azuregos <vacuum\|frost\|fire\|arcane\|storms\|chill\|bomb\|blast\|backlash>` | One Azuregos mechanic now (W1): Arcane Vacuum, an answer of that school, the storms, Chill, the bomb, the blast, the backlash; refused out of a fight or while a Vacuum or bar runs |
| `mech kazzak <volley\|twisted\|marks\|harvest\|frenzy\|rifts\|voidbolt\|thunderclap\|soul>` | One Lord Kazzak mechanic now (W2), in a fight only: Shadow Bolt Volley, Twisted Reflection, the marks (Mark of Kazzak and Brand of the Legion), Soul Harvest, Frenzy with its fel rifts, the fel rifts, Void Bolt, Thunderclap, one harvested shade |

Log lines (`module.dungeonbosses`, INFO, `world-bosses <boss> <what> ...`): `summon ... idle=`, `test force=` / `test
knobs lapsed` / `test idle despawn`, `pull count= health= scale= anchor=`, `count held= clamped= health=`, `death
player= by= deaths=`, `lockout mark ...` / `lockout effect ...`, `evade reason=<leash|wipe|gm|other> time= deaths=
count=` (`wipe`: no player seen in the fight is alive on the threat list or within 100 yd of the pull point), `kill
time= deaths= count=[ boss detail]`, `test ...`, and one line per mechanic from each boss.
Lines the fix passes added: Azuregos `blast failed` (a Blast that ended with no kick, e.g. the tank died; `state`'s
blast line ends `failed N`); Lord Kazzak `twisted n= asked= bearers= free= busy= busy_bearers=`, `brand-fizzled
bearer= reason=dead|gone`, `void-bolt-capped target= damage= capped=`, `infernal-return back=0 dist=` / `back=1
walk_ms=` and `infernal-lost why=no-target|stuck`.

## Kit: turning lights, two-ring mines, called combinations, ranked soaks (Gnomeregan WP-KT-G)

All in `src/Kit/`, namespace `DungeonKit`, each owned by one AI (`Update` from UpdateAI; `Stop` / `Clear` from Reset,
JustDied and EnterEvadeMode). Callbacks named `on*` that take the owner run from the owner's `Update`, never from a
registry callback. Gnomeregan's machines wrap them under their own names (`LightsMachine`, `ComboMachine`); boss files
write `DungeonKit::`.

- `TurningLights` (`DungeonKitLights.h`, pure half `DungeonKitLightLogic.h`): `count` cones on a unit or a point,
  turning at `degPerSec`; `Reverse` (with a stop), `Hold`, `SetSpeed`; Spotted is judged by script (players only) with
  one 3 s latch per player across every light, `TrySpot` for a caller's own rule. Bots: each light is a hidden sector
  zone re-registered every 500 ms and on Reverse / SetSpeed (the look ahead). The Alert System, the hard mode's MT23.
- `TwoRingMines` (`DungeonKitMines.h`, `DungeonKitMineLogic.h`): a 3 yd trigger (a BM trigger) and a hidden 6 yd blast
  ring per mine, arm and life clocks, players only; `DetonateAll` (armed only by default). Thermaplugg's mines.
- `CalledCombination` (`DungeonKitCombo.h`, `DungeonKitComboLogic.h`): a chain of frame shapes (circle, donut, cone,
  rect, the halves, a lane), called in order or drawn all at once; the whole chain is registered at the call (call
  flashes, live markers, the real zones hidden), One-Two pairs, numerals (`onNumber` or the built-in stalkers),
  `onCall` / `onEnd` with the landed count. Crowd Pummeler, the hard mode's fist.
- Ranked `DwellSoaks` (`DungeonKitSoaks.h`): `DwellSoakSpec::rank`, `Reprioritize(owner, order)`, `SetRank`,
  `RankOf`, `Ranked`. Once ranked, the set registers in rank order (a Soak that registers anew re-registers every
  Soak ranked after it in the same tick), so the registry serves the lowest rank first; `Clear` unranks it. Unranked
  sets (Zul'Farrak's Ukorz) are unchanged. Thermaplugg's plates (rank = the face's priority).

Tests: `tests/kit_lights_test.cpp`, `tests/kit_mines_test.cpp`, `tests/kit_combo_test.cpp`, `tests/kit_soak_test.cpp`.

## Kit: swap rotation, threat handover, step turns, two-colored walls (Uldaman WP-KT-U)

- `SwapRotation` (`DungeonKitSwap.h`, pure `DungeonKitSwapLogic.h`): members in a fixed order, one active (aggressive),
  the others out back (passive, on their spots, still attackable and engaged); every `period` the active one calls
  (`onCall`, `callAhead` before) and swaps with the next living member, who takes its threat (`HandOverThreat`); the
  outgoing one takes the newcomer's spot. `canSwap` holds a due swap up to `maxHold`; `SwapNow` forces one. Every
  member keeps every fight player at 0 threat. The Lost Dwarves (LD1).
- `HandOverThreat(from, to)`: every fight player at 0 on `to` first, then `from`'s list copied (`to`'s own reset),
  `from` set to 0 with its entries kept.
- `TurningLights::TurnTo(owner, bearing, turn, delay)`: a step turn (the shortest way over `turn`, after an optional
  hold), the look ahead over the step; `BestCover` picks the bearing covering the most players; `Covers` reads "inside
  a light now". Olaf's Guard (LD4).
- `WallSequence::colors` (`DungeonKitFronts.h`): two-colored walls, two `LineFront`s per wall with complementary gaps,
  each `Eligible` on its color, colored carriers on the start line from the registration then rolling. The Wall of
  Stone (HM4).

Tests: `tests/kit_swap_test.cpp`, `tests/kit_lights_test.cpp`, `tests/kit_fronts_test.cpp`,
`tests/kit_fronts_parity_test.cpp`.

## Kit: death spots, held bodies and the edge (Blackrock Depths WP-KT-D1)

Death spots and held bodies (`DungeonKitBodies.h`; the Ring of Law's Acid Burst and Raise Dead, the Encore's
Ancestral Spirit):

- `DeathSpots`: the fight's dead (guid, entry, position, time, a tag). `Record(dead)` from the dying unit's `JustDied`
  or the summoner's `SummonedCreatureDies` (the spot outlives a `TEMPSUMMON_DEAD_DESPAWN` body); `TakeOldest(n)` /
  `TakeRandom(n)` hand out unused spots and mark them used (Raise Dead raises each spot once); `Find(guid)` and
  `Nearest(pos)` read them (a burst at a corpse that is gone). The same unit dying again replaces its spot. `Clear`
  from the owner's Reset / JustDied / EnterEvadeMode.
- `HeldBody`: the held-body form of `LethalGuard`, owned by the unit's own AI. The first lethal hit (or the first
  `holds`) leaves it at 1 health as a body: the feign-death look, rooted, passive, `UNIT_FLAG_NON_ATTACKABLE` (players
  and bots drop it; a friendly spell still reaches it), casts stopped, every hit absorbed, still in combat. It lies
  until `Revive(me, pct)`, `Finish(me, killer)` (the real death: `Unit::Kill`, loot to its loot recipient) or its
  `holdLimit` (Acid Burst's 2 s swell); a lethal hit with no hold left is a real death. The AI calls `Intercept` from
  `DamageTaken`, `Update` from `UpdateAI` and returns before `UpdateVictim` while `Fallen()` (a body must not evade),
  and `Reset` from `Reset` / `EnterEvadeMode`. `AllDown(states)` (pure) says a team is all fallen or dead.

The edge (`DungeonKitEdges.h`; Lord Incendius's crumbled edge, Arm Sweep, Magma Fist). The floor is a polygon of the
real walkable edge (the causeway's top), not the arena:

- `PushOverEdge(unit, floor, options)`: a computed `JumpTo` from anywhere on the floor (the first band or deep in a
  later one) to `beyondYd` (4) past the edge, along `options.bearing` or the unit's shortest way out; a concave floor's
  slits are crossed, a wide notch is a drop of its own. A player's jump ends 1 yd under the floor past the rim and the
  client falls from there (a real fall); a pet's ends on the ground below (or `landZ`). Never a fixed knockback.
- `PushAlong(unit, floor, bearing, yd)`: a fixed throw (Magma Fist's 10 yd) on the floor when it fits, else over the
  edge, never onto the rim.
- `LethalBand(owner, spec)` / `LethalBands::Add`, `AddEdges(owner, spec, edges, fromDepth, toDepth, z)`: a lethal
  two-point band: a telegraph-only persistent registry Line, `.Lethal()` from the warning on (the navmesh still sees
  floor there; the registry keeps bots out, the tank too), a 5 s warning, then `onCrumble` once and, for its life,
  everyone in it (players, and pets and guardians unless `pets = false`; never totems) pushed over the edge under a
  grace for the flight. `AddEdges` lays one band per listed polygon edge between two depths (a crumble step: 0-4 yd,
  then 4-8; or 2 yd steps on the long edges only).

The kit kills no one at the edge: a fall into lava is lethal only through its fall damage and the lava. A fight that
must not be survived pairs it with a `FallWatch` whose `onCatch` kills (`deckZ` the floor, `below` about 20 yd,
`region` the lake). Tests: `tests/dungeon_kit_test.cpp` (`TestDeathSpots`, `TestHeldBody`, `TestEdgePush`,
`TestEdgeBands`).

## Kit: the shared health pool and the damage ledger (Blackrock Depths WP-KT-D2)

The shared pool (`DungeonKitPool.h`; the Seven, one pool across seven ghosts):

- `SharedHealthPool`: owned where every member's AI reaches it (the instance, or a leader AI). `Add` the members,
  `Engage(me)` once per pull (`if (!Engaged())`: it refills the pool, sets every member full and lowers each member's
  player damage requirement, or a member brought down by the mirror alone gives no credit). Each member calls
  `DamageTaken(me, who, damage, type)`, `HealReceived(me, who, heal)` and `Update(me)` from `UpdateAI`; the wipe calls
  `Reset()`. Every hit comes off the pool and every member shows the pool's percent of its own max health. **Cleave
  once per cast**: hits of one attacker and one kind (melee, spell, DoT, heal) on different members within 250 ms (a
  DoT: the same tick) are one cast and the pool loses only the largest (`castWindowMs`); a merged hit still gives its
  attacker the full threat (`keepThreat`). Heals on a member go into the pool by the same rule; `Restore(me, amount)` /
  `RestorePct(me, pct)` heal the pool by script (Vile Communion). **All die in one tick**: the hit that empties the
  pool is clamped to leave 1 health (as `InterceptLethal`), every member is held at 1, `onEmpty` runs, and the next
  `Update` of any member kills every living member (`Unit::Kill`, in `Add` order) with the player who emptied the pool
  as the killer (credit, loot and the instance's encounter credit as for any kill).
- Known limit: the cast key is (attacker, kind, window), not the spell: the AI's `DamageTaken` has no spell id in
  this core, so two different hits of one player on two members inside the window also merge (an instant on one
  ghost while a bolt lands on another, two DoTs ticking in the same world tick). The Seven's tuning takes that loss.
- Self-kills: with no killer (`HeldBody::Finish(me)`, a pool death with no player behind it) the engine's
  `Unit::Kill(me, me)` calls the unit's own `KilledUnit(me)` before `JustDied`; guard kill taunts with
  `victim->IsPlayer()`.

The damage ledger (`DungeonKitLedger.h`; Phalanx's Throw Out):

- `DamageLedger` (10 s window): `Record(who, damage)` from `DamageTaken` credits the player behind the hit (its pet's,
  guardian's or totem's hits count for it; hits from units no player controls are dropped). `Top(me, { victim,
  lastThrown })` is the player with the most damage in the window, alive, on the map and not excluded (null when none:
  the caller's fallback); a tie goes to the one who reached the total first. `Total`, `Ranking`, `Clear` (Reset).

Tests: `tests/dungeon_kit_test.cpp` (`TestHealthPool`, `TestDamageTally`).

## Kit: growing zones, wing portals, sealed arenas, spell credit, ward, beams (Scarlet Monastery WP-KT-SM)

- `GrowingZone` / `GrowingZones` (`DungeonKitZones.h`): a persistent registry Zone that grows in steps, timed
  (`fromYd` -> `toYd` over `overMs`, one step per `stepMs`, counted from the first tick) or by hand (`GrowTo`,
  `Grow`). Each step registers the grown zone (warning `stepWarnMs`, outline only) and cancels the old one once the
  new one is live; the ground look wears the nearest `rungs` aura (on `look`, the anchor unit, or a `lookEntry`
  stalker). `lifeMs` ends it; `Cancel` / `Clear` from Reset, JustDied, EnterEvadeMode. Ironspine's Grave Rot, the
  Emerald Dream mist.
- `TurningBeams` (`DungeonKitZones.h`, L43): `count` beams around an anchor turning `stepDeg` every `stepMs`; each
  next step is a registry Line marked one step ahead (its resolve is the hit), clipped to an arena's edge; `Flip`
  reverses the turn; optional end stalkers channel a chain to the source. Herod's Ravager's Beacon.
- `WingPortals` / `PortalTravel` / `WingPortalAI` (`DungeonKitWings.h`): in-map wing portals. `Open` spawns the
  portal GO (idempotent, restored after a grid unload by `Update`); a use takes the user plus every group member on
  the map within 20 yd of the portal who is alive, out of combat and free to move to the destination (a near
  teleport with pets); the user is refused in combat; one log line per use. The instance implements
  `WingPortalHost`. `ClearOfTriggers` pins spots and landings away from exit triggers.
- `SealedArena` (`DungeonKitWings.h`): `Engage` at the pull; `delayMs` (3 s) later the door shuts (or a seal GO is
  summoned) with an emote and every living player outside the arena, in the same wing, within 60 yd of the entry
  spot is moved to it; a door opened while sealed is shut again; `Release` from Reset, JustDied, EnterEvadeMode.
  Keep the door out of the instance's DoorData. Doan's chamber, Herod's hall.
- `CreditEncounterBySpell` (`DungeonKitWings.h`) and `CreditLatch` (`DungeonKitWingLogic.h`): a spell-credit row
  (`creditType 1`) credited by the instance (`Map::UpdateEncounterState`), plus the heroic/raid bind a spell credit
  does not get by itself; the latch fires once when every listed entry is dead. The spell must exist in
  `spell_dbc`. The council, the Last Stand.
- `WardOfTheLiving` (`DungeonKitWard.h`, L38): the boss's ward aura at one stack per living add (linked by hand or
  by entry within `searchYd`), held at the cap's count; `Mitigate` when the aura is a look only. Blood Pact,
  Reader's Ward, Inquisitor's Ward.

Tests: `tests/dungeon_kit_test.cpp` (`TestGrowthPlan`, `TestNearestRung`, `TestBeamClock`, `TestBeamSegment`,
`TestTravelers`, `TestSealClock`, `TestStragglers`, `TestCreditLatch`, `TestWardRule`).

## Kit: the instanced raid boss frame (Zul'Gurub WP KT-R)

- `RaidBossAI` (`DungeonKitRaid.h`, pure `DungeonKitRaidLogic.h`): a `BossAI` registered through
  `RegisterDungeonReworkCreatureAI`, with the world bosses' frame ported (final `Reset`, `JustEngagedWith`,
  `EnterEvadeMode`, `JustDied`, `UpdateAI`, `JustSummoned`, `SummonedCreatureDespawn`; hooks `OnReset`, `OnPull`,
  `OnFightEnd`, `UpdateFight`, `UpdateIdle`, `OnBeat`, `OnKill`, `OnSummoned`, `IsHardModePull`, `HealthPerPlayer`).
  At the pull: the count from `RaidCount::ReadMap` (non-GM players on the map, alive or dead, bots in), held for the
  fight; health per player x the count clamped 10-40, percent kept; the hard mode loot bit when heroic and armed;
  the pull line `pull count= read= health= heroic= hardmode= aspects= scale= test= loot=`. `Targets(k)` re-read per
  cast; `LootCount()` = max(1, floor(held / 5)) unclamped. One end order for reset, evade, wipe, GM and kill:
  `OnFightEnd`, the spec's fight auras stripped from every player on the map, summons despawned, the record closed,
  BM's encounter ended at its next tick. `LogCycle` appends `hp=<pct>`.
- Test knobs (`RaidTest`): `ArmHealth(map, pct)` and `ArmCount(map, n)` for `.dbtest <x> health|count`, armed per
  instance, taken by the next pull (logged on its pull line), cleared when that fight ends, refused while a fight
  runs; `AddHealthFor` scales an add another AI owns; `Describe` for `.dbtest <x> state`.
- Loot (`DungeonKitLoot.h`): `AddLoot(me, listRef, count, draw)` (`Draw::Distinct` or `Draw::Repeat`) on the corpse from
  `OnKill`; `LootChest(me, goEntry, draws)` spawns a chest filled by script, recipient the raid through
  `GameObject::SetLootRecipient(Map*)`, rolled by the group's loot method on the first open, spilling into a second
  chest past 18 rows. The chest template needs `data1` 0, `data3` 1 and `data15` 1 (logged when not).
- `SpiritForm` (`DungeonKitSpirit.h`): while armed, a lethal hit on a player of the instance is caught (1 health, never
  dead), the ghost aura and look go on, the ghost is sent to a spot and raised at full health within 3 yd of a target
  unit, which is spent; a catch needs a free target; `Disarm` restores every ghost. The ghost aura must not carry aura
  176 nor shapeshift form 32 (removing it kills). Needs `AddSC_dungeon_kit_raid()` in the loader.
- `CarryVehicle`, `SeenNear`, `PowerMeter` (`DungeonKitRaidUnits.h`): a vehicle carrying a seated player along
  `MovePoint` legs with every way out ejecting; units hidden until a viewer is near (raid-wide flip, or per viewer by
  an invisibility type); a meter on a creature's power bar (energy by default, reasserted each beat, an aura stack
  mirror as the fallback).

Tests: `tests/kit_raid_test.cpp`.

## Kit: guard roster, straight trails, lantern assigner (Stormwind Stockade WP KT-S)

All in `src/Kit/`, namespace `DungeonKit`, each owned by one AI (`Update` from UpdateAI; `Clear` / `Disarm` from Reset,
JustDied and EnterEvadeMode). Callbacks named `on*` run from the owner's `Update`. BM conditions they hand out capture a
shared state cell only (never a Unit* or the helper), so a bot's stale descriptor copy stays safe.

- `GuardRoster` (`DungeonKitGuards.h`, pure `DungeonKitGuardLogic.h`): friendly NPCs that fight beside the group (F2,
  F44-F46). `Track` / `Summon` with an origin trio and a duel capacity (2 for Hamhock's trio); `Bind` (faction 35, not
  selectable, passive) and `Free` (faction 495, selectable, defensive); `Place` (teleport) and `RunTo` (MovePoint; the
  spot becomes his home on arrival, `onArrive`). `ShieldFrom(boss)`: every `Update` call drops every guard's threat on
  that boss to 0 (he never turns on them). Optional `hitPerSec`: a free guard not dueling deals that much per second to
  a named boss he fights within reach (`DealDamage`, no armor; TG5 45 / 625, HM3 190). Duels: `StartDuel` (the guard
  and the rioter attack each other, the rioter fixates the guard), a death timer (30 s) drawn as a red BM timer ring
  (a Decoy donut on the guard, the second duel's ring one step wider), the guard killed when it runs out; a rioter's
  death frees the guard, a guard's death looses the rioter (`onDuelEnd` with `DuelEnd`). `PickDuelGuard` (rule 43:
  fewest duels, then nearest), `OldestDuelRioter` and `OldestDuelCondition()` for the kill order entry on the rioter
  entry. An idle free guard re-aims at the nearest named boss in combat.
- `CrawlPickupSpec::trail` (`DungeonKitChase.h`, pure `DungeonKitTrailLogic.h`, F21): a crawl along fixed points, one
  straight `MovePoint` per leg with no path generation, joined at the nearest segment (a spark lit mid-trail walks the
  rest), stepped on every `Update` call (a bend costs at most one map update), `reach` measured along the trail.
  `TrailSpeedFor(length, 8000)` gives Kam's 8 s run; `NearTrail(points, landing, 1)` his bomb rule. Pickups without a
  trail behave as before.
- `LanternAssigner` (`DungeonKitLanterns.h`, pure `DungeonKitLanternLogic.h`, F53, F54, section 7 #23 A): lanterns on
  units (the living guards, 5 yd, 8 yd for Dextren's); every 250 ms, and on the next `Update` after `AddLantern`,
  `RemoveLantern` or `Darken` (6 s), each living player is sent to a usable lantern by one persistent registry Stack per lantern whose
  carriers are the players sent there: the tank to the lantern nearest the boss (3 yd hysteresis, so the boss is
  brought into light), the melee with him, the others kept where they are while their lantern holds and has room
  (`perLantern` 2), else the nearest with room. `litAura` (optional) is kept on usable lanterns only. `LitCondition()`
  and `ProtectEntries()` (BM-S `FrontalProtectEntry::ForUnit` per lantern) read the assigner's own usable set, so the
  bots' frontal protect list and the light assignment always agree on which lanterns are alive and lit.

Tests: `tests/kit_stockade_test.cpp`.
