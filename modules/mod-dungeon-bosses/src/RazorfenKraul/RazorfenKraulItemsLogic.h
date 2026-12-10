/*
 * mod-dungeon-bosses, Razorfen Kraul: the list item effects (the Razorfen Kraul gear stage, RKG-FX, HANDOFF section
 * 4.1): Roogug's Volatile Flask, Overlord Ramtusk's Broken Tusk and Charlga Razorflank's Draught of the Boar God. The
 * ids mirror apps/dbc-tools/source/items/razorfen_kraul_effects.py (the `razorfen_kraul_items` reservation: spells
 * 218660-218759, of which the list effects take 218660-218689; creatures 301365-301369, none used here). The engine
 * glue is razorfen_kraul_items.cpp. The hard mode items keep their own header (RazorfenKraulHardModeItemsLogic.h). The
 * dungeon build adds its own files to this folder: every name here carries the item, never a boss mechanic's name,
 * and the namespace is RazorfenKraulItems.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/razorfen_kraul_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, potencies,
 * the Haste rating, the healing done and the burn's share and tick. Only the once-per-cast stamp, the payout rule, the
 * wearer's-own-cast rule and the burn's landing and tick are script logic.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstdint>

namespace RazorfenKraulItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `razorfen_kraul_items` (the Razorfen Kraul gear stage); the copies of the scaled effects
    // mint from the item spell copy pools, never from here. The build's `razorfen_kraul` reservation starts at spell
    // 220400.
    IdSlice constexpr kSpellsRazorfenKraulItems{ 218660, 218759 };
    IdSlice constexpr kSpellsListEffects{ 218660, 218689 };
    IdSlice constexpr kSpellsListDeclared{ 218660, 218665 };

    enum RazorfenKraulItemSpells : std::uint32_t
    {
        // Roogug
        SPELL_VOLATILE_FLASK            = 218660,   // Volatile Flask, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_rfk_item_volatile_flask)
        SPELL_VOLATILE_IGNITION         = 218661,   // the Fire damage over time (pure data)
        // Overlord Ramtusk
        SPELL_RAMTUSKS_BROKEN_TUSK      = 218662,   // Ramtusk's Broken Tusk, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_rfk_item_ramtusks_broken_tusk)
        SPELL_RAMTUSKS_FURY             = 218663,   // the Haste rating buff (pure data)
        // Charlga Razorflank
        SPELL_BLOOD_OF_THE_BOAR_GOD     = 218664,   // Draught of the Boar God, Use: healing done
                                                    // (spell_rfk_item_draught_of_the_boar_god)
        SPELL_BOAR_GODS_BURN            = 218665,   // the burn on the wearer (a share of maximum health a tick)
        // 218666-218689 spare (list effects)
    };

    // The declared spell `spellId` copies (itself when declared here), else 0. The copies come from the generated
    // table (lib/item_spell_copies.py).
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        if (kSpellsListDeclared.Contains(spellId))
            return spellId;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return kSpellsListDeclared.Contains(copy.base) ? copy.base : 0;

        return 0;
    }

    // Every list effect spell, a base id or one of its tier copies (a Haunting Mark style skip asks it).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Stockade, Dire Maul and Wailing Caverns items' CastStamp, copied).
    // An area spell or ability reaches a proc check once per target it hits, all with the same Spell object; the
    // object's address, id and cast count group the hits, and `moment` (a delayed spell's launch moment, else the game
    // time of the update the spell hits in) pins the cast in time against address reuse. An event without a spell (an
    // auto attack) has a null `spell`: every one is its own attempt. The scripts record the stamp in DoCheckProc,
    // before the engine's roll, for the first target that passes the effect's own rule.
    struct CastStamp
    {
        void const* spell = nullptr;
        std::uint32_t spellId = 0;
        std::uint8_t castCount = 0;
        std::uint64_t moment = 0;
    };

    constexpr std::uint64_t CastMoment(std::uint64_t delayStart, std::uint64_t nowMs)
    {
        return delayStart != 0 ? delayStart : nowMs;
    }

    constexpr bool SameCast(CastStamp const& last, CastStamp const& now)
    {
        return now.spell != nullptr && last.spell == now.spell && last.spellId == now.spellId
            && last.castCount == now.castCount && last.moment == now.moment;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The enemy a damage payout lands on: alive, attackable by the wearer, already in combat (a bonus never pulls),
    // not under a crowd control that damage breaks, never a unit on a player's side (a player, a pet, a charmed unit).
    struct PayoutTarget
    {
        bool exists = false;
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
        bool playerSide = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.exists && victim.alive && victim.attackable && victim.inCombat && !victim.breakableCrowdControl
            && !victim.playerSide;
    }

    // Who cast what: the wearer's own spell or swing (not another unit's, never an item's: a grenade, a Use), the
    // wearer alive.
    struct ProcCast
    {
        bool actorIsWearer = false;
        bool wearerAlive = false;
        bool fromItem = false;
    };

    constexpr bool WearersOwnCast(ProcCast const& cast)
    {
        return cast.actorIsWearer && cast.wearerAlive && !cast.fromItem;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Volatile Flask: the wearer's own landed damaging spell (the data keeps hits that deal damage, U12 A) on an enemy
    // a payout may reach.
    constexpr bool VolatileFlaskCounts(ProcCast const& cast, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && PayoutReaches(victim);
    }

    // Ramtusk's Broken Tusk: the wearer's own landed melee swing or melee ability (the data keeps landed melee hits
    // with damage). The payout is a buff on the wearer, so the enemy hit is not filtered.
    constexpr bool BrokenTuskCounts(ProcCast const& cast)
    {
        return WearersOwnCast(cast);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Draught's burn (G12 A): it lands one update after the healing buff landed, from the wearer's event queue,
    // when the wearer is still in the world, alive and on the map instance it drank on. It is the wearer's own aura, so
    // clicking the buff off, an immunity or a dispel never ends it (the spell data: no dispel type, NO_IMMUNITIES,
    // NO_AURA_CANCEL).
    struct BurnStart
    {
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
    };

    struct BurnLanding
    {
        bool wearerInWorld = false;
        bool wearerAlive = false;
        std::uint32_t wearerMapId = 0;
        std::uint32_t wearerInstanceId = 0;
    };

    constexpr bool BurnLands(BurnStart const& start, BurnLanding const& now)
    {
        return now.wearerInWorld && now.wearerAlive && now.wearerMapId == start.mapId
            && now.wearerInstanceId == start.instanceId;
    }

    // One tick of a PERIODIC_DAMAGE_PERCENT aura: `pct` of maximum health, rounded up (the engine's
    // AuraEffect::HandlePeriodicDamageAurasTick ceils it). No damage taken modifier and no armor applies to the
    // percent branch. The burn is physical (RKG-R M1), so no partial resist and no school ward shrinks it.
    constexpr std::uint32_t BurnTickDamage(std::uint32_t maxHealth, std::uint32_t pct)
    {
        std::uint64_t const scaled = static_cast<std::uint64_t>(maxHealth) * pct;
        return static_cast<std::uint32_t>((scaled + 99) / 100);
    }

    // The ticks a burn of `durationMs` deals at `amplitudeMs` with no haste (the wearer's spell haste shortens the
    // tick and the engine pays the leftover on the last one, so the share grows with haste).
    constexpr std::int32_t BurnTicks(std::int32_t durationMs, std::int32_t amplitudeMs)
    {
        return amplitudeMs > 0 && durationMs > 0 ? durationMs / amplitudeMs : 0;
    }
}

#endif
