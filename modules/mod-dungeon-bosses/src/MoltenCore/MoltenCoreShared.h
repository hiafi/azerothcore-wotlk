/*
 * mod-dungeon-bosses, Molten Core: the engine glue of the skeleton (WP-S0; HANDOFF sections 3.2, 3.11 "Raid text
 * helpers"). The pure half is MoltenCoreRework.h; KT-MC's MoltenCoreKit.h (McRaidBossAI), Brands.h and Trash.h and the
 * shared kit (src/Kit/) are beside it. Owned by WP-S0 until it reports, then by the orchestrator (a WP asks for a
 * change in its report).
 *
 *   NoAssist              every boss and boss add, each UpdateAI before UpdateVictim():
 *                         `MoltenCoreRework::NoAssist(me);`
 *   LeashOptions          the arena guard of a Molten Core boss: the arena leash, no grips (the kit's LeashPreset).
 *   FrameSpec             the raid frame's spec of a slot: the dungeon key, the boss key, the health per player.
 *   LogFiring, LogSummary one INFO line per firing "mc <key> <mechanic> hp=<pct> t=<s>[ <detail>]", and the one-line
 *                         summary of the counters at the fight's end. The pull, evade and kill lines are the frame's.
 *   RaidEmote, RaidYell   a raid-wide line by text (the brands, whose lines belong to no creature_text row). A boss's
 *                         own lines are creature_text rows with TextRange 3 (DT _common.py boss_emote / yell) and
 *                         Talk(). "%s" in the text is the speaker's name, filled in by the client.
 *   RandomPlayer(s)       the specs' random player: alive, not a game master, in the slot's room, the tank included
 *                         unless `nonTank` (rules 4 and 6); BoundsOf / FloorBounds: a room as the bots' hard bounds.
 *   Accessors             McInstance, SlotState, HeldBrands, LatchedBrands, BrandsInFight, NextBrandFor, NoteBrand,
 *                         IsHardModePull, GeddonWalked / SetGeddonWalked.
 *   GrantEmbers           every player on the map gets one Hydraxian Ember a brand held, by bag, the rest by mail.
 *                         McRaidBossAI calls it once, at the kill or at Win(), before the slot turns DONE (it refuses
 *                         afterwards); a boss file never does.
 *   OpenBrandChest        Ragnaros's kill: the brand chest, one item for every two latched brands, from the heroic
 *                         lists of the bosses whose brands were held (RaidBossAI::LootChest). Call it from OnKill.
 *   IsBotPlayer           a playerbot (no live socket): bots never click a rune.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_SHARED_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_SHARED_H

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "MoltenCoreRework.h"
#include <string>
#include <string_view>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;
class WorldObject;

namespace MoltenCoreRework
{
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;

    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    DungeonKit::RaidBossSpec FrameSpec(uint32 slot);

    // `fightMs`: the time since the pull (RaidBossAI::FightMs()). `source` may be null (hp=0).
    void LogFiring(Creature const* source, char const* key, char const* mechanic, uint32 fightMs,
        std::string const& detail = {});
    // `counters`: "<name>=<n> ..." in the WP's own words.
    void LogSummary(Creature const* source, char const* key, std::string const& counters);

    // Raid-wide by text, spoken by `source` (must be in the world): every player on the map sees it.
    void RaidEmote(WorldObject const* source, std::string_view text);
    void RaidYell(WorldObject const* source, std::string_view text);

    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    BossMechanics::SpotBounds FloorBounds(uint32 slot);

    // Players outside `slot`'s room are excluded (kBossCount: no room, the trash). A WP adds its own exclusions (a
    // player in transit or thrown, rule 6) with DungeonKit::ExcludeGuids.
    DungeonKit::PickRule RandomPlayerRule(Creature* me, uint32 slot, bool nonTank = false, float maxRange = 100.f);
    Player* RandomPlayer(Creature* me, uint32 slot, bool nonTank = false, float maxRange = 100.f);
    std::vector<Player*> RandomPlayers(Creature* me, uint32 slot, uint32 count, bool nonTank = false,
        float maxRange = 100.f);

    // A playerbot: mod-playerbots builds every bot's WorldSession with no live socket.
    bool IsBotPlayer(Player const* player);

    // The instance script of `o`'s map when it is map 409 on this build's script; else nullptr.
    InstanceScript* McInstance(WorldObject const* o);
    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    uint32 HeldBrands(InstanceScript const* instance);
    uint32 LatchedBrands(InstanceScript const* instance);
    // The brands that fire in the fight at `slot`: the held ones without the boss's own; Ragnaros reads the latch.
    // kBossCount: a trash pull, all the held ones.
    uint32 BrandsInFight(InstanceScript const* instance, uint32 slot);
    // The brand of `mask` that is next in the cycle (BRAND_NONE for an empty mask), and "this one just fired" (saved:
    // the position is kept between pulls).
    uint32 NextBrandFor(InstanceScript const* instance, uint32 mask);
    void NoteBrand(InstanceScript* instance, uint32 brand);

    // Ragnaros's IsHardModePull() body: the verdict the instance latched when his slot went IN_PROGRESS.
    bool IsHardModePull(InstanceScript const* instance);

    bool GeddonWalked(InstanceScript const* instance);
    void SetGeddonWalked(InstanceScript* instance);

    // Embers a player for the kill at `slot` now (0 once the slot is DONE), and the grant. Returns that number.
    uint32 EmbersFor(InstanceScript const* instance, uint32 slot);
    uint32 GrantEmbers(InstanceScript* instance, uint32 slot);

    // From Ragnaros's OnKill. Nothing below two latched brands. `at` null: where he stands (D10 passes dry floor).
    DungeonKit::RaidLoot OpenBrandChest(DungeonKit::RaidBossAI& ragnaros, Position const* at = nullptr);
    // The draw itself, for any latch (`.dbtest mc chest <mask>`).
    std::vector<DungeonKit::LootDraw> BrandChestDraws(uint32 latched);
    uint32 constexpr kBrandChestLifeSec = 7200;
}

#endif
