/*
 * mod-dungeon-bosses, Zul'Gurub: the hard mode item effects (the Zul'Gurub gear stage; designer text:
 * docs/dungeons/zul-gurub-rework.md ## Loot, the six "Hard mode" tables). The ids mirror
 * apps/dbc-tools/source/items/zul_gurub_hard_mode_effects.py and source/npcs/zul_gurub/hard_mode_items.py (the
 * `zul_gurub_items` reservation: spells 216400-216499, creatures 301340-301349). The engine glue is
 * hard_mode_items.cpp. ZGG-FX1 wrote Jeklik, Venoxis and Mar'li; ZGG-FX2 appends Thekal, Arlokk and Hakkar.
 *
 * Pure: no engine headers, so the host test (tests/zul_gurub_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: proc chances and internal cooldowns are the
 * spell_proc rows, damage and healing are potency, the ground's radius, pulse and ally count are 216427's and
 * 216432's, the dive's line length and target cap are 216422's. Only the event rules, the once-per-cast bookkeeping,
 * the heal pick, the dive line's width and the spiderling's look are script numbers. Every hard mode item has one tier
 * (81 Epic), so no effect has per-tier copies and the scripts cast the base ids. ZGG-FX3 applied the designer
 * rulings G-1 to G-19 (zul-gurub-gear.QUESTIONS.md).
 */

#ifndef MOD_DUNGEON_BOSSES_ZUL_GURUB_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZUL_GURUB_HARD_MODE_ITEMS_LOGIC_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ZulGurubHardModeItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `zul_gurub_items` (the Zul'Gurub gear stage). 216400-216419 are the list effects
    // (zul_gurub_effects.py, pure data, no script); 216420-216449 FX-1's hard mode; 216450-216499 FX-2's.
    IdSlice constexpr kSpellsZulGurubItems{ 216400, 216499 };
    IdSlice constexpr kSpellsListEffects{ 216400, 216419 };
    IdSlice constexpr kSpellsHardModeFx1{ 216420, 216449 };
    IdSlice constexpr kSpellsHardModeFx2{ 216450, 216499 };
    IdSlice constexpr kCreaturesZulGurubItems{ 301340, 301349 };

    enum ZulGurubHardModeItemSpells : std::uint32_t
    {
        // Jeklik
        SPELL_HIREEKS_SCREECH           = 216420,   // Hir'eek's Screech, Use: interrupt and pushback immunity (data)
        SPELL_WINGS_OF_VENGEANCE        = 216421,   // Wings of Vengeance, Equip: the proc aura
                                                    // (spell_zg_item_wings_of_vengeance)
        SPELL_VENGEFUL_DIVE             = 216422,   // the bat's dive, split along a line (potency)
                                                    // (spell_zg_item_vengeful_dive)
        // Venoxis
        SPELL_HETHISS_SHED_FANG         = 216423,   // Hethiss's Shed Fang, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_zg_item_wound_on_hit)
        SPELL_HETHISS_VENOM             = 216424,   // the stacking Venom (potency, data)
        SPELL_CENSER_OF_SERENITY        = 216425,   // Censer of Serenity, Equip: the proc aura
                                                    // (spell_zg_item_censer_of_serenity)
        SPELL_SERENE_CLEANSE            = 216426,   // removes one poison (data)
        SPELL_BLESSED_GROUND            = 216427,   // the ground circle (a look, data)
        SPELL_BLESSED_GROUND_HEAL       = 216428,   // the ground's heal (potency, data)
        // Mar'li
        SPELL_SHADRAS_SPINNERET         = 216429,   // Shadra's Spinneret, Use: 40% less damage taken (data)
        SPELL_BROODMOTHERS_SILK_LEGGINGS = 216430,  // Broodmother's Silk Leggings, Equip: the proc aura
                                                    // (spell_zg_item_broodmothers_silk_leggings)
        SPELL_SPIDERLING_BITE           = 216431,   // the spiderling's bites, a damage over time (potency)
                                                    // (spell_zg_item_spiderling_bite)
        SPELL_BLESSED_GROUND_PULSE      = 216432,   // the wearer's pulse, heals in the circle
                                                    // (spell_zg_item_blessed_ground)
        // 216433-216449 spare (FX-1)
        // Thekal (FX-2 from here)
        SPELL_SHIRVALLAHS_OATH          = 216450,   // Shirvallah's Oath, Equip: PROC_TRIGGER_SPELL on crits
                                                    // (spell_zg_item_one_roll_per_cast)
        SPELL_TIGERS_BLESSING           = 216451,   // the stacking Haste rating buff (data)
        SPELL_TIGERS_REND               = 216452,   // Tiger's Rend, Equip: the proc aura (spell_zg_item_tigers_rend)
        SPELL_SAVAGE_REND               = 216453,   // the bleed three Gathering Fury stacks unleash (potency, data)
        // Arlokk
        SPELL_BETHEKKS_SHROUD           = 216454,   // Bethekk's Shroud, Equip: the attack proc and the 20 sec clock
                                                    // (spell_zg_item_bethekks_shroud)
        SPELL_BETHEKKS_STALK            = 216455,   // the ready buff (data)
        SPELL_BETHEKKS_AMBUSH           = 216456,   // the ambush on melee attack power (potency, data)
        SPELL_MARK_OF_ARLOKK            = 216457,   // Mark of Arlokk, Equip: the proc aura
                                                    // (spell_zg_item_mark_of_arlokk)
        SPELL_MARK_OF_ARLOKK_MARK       = 216458,   // the mark, a damage over time (potency)
                                                    // (spell_zg_item_shadow_panther)
        // Hakkar
        // 216459 retired (G-18 B: Zin'rokh is a Chance on hit at 3 ppm carrying 216460 itself)
        SPELL_BLOOD_DRINK               = 216460,   // Zin'rokh's drink (potency, data); triggers its heal
        SPELL_BLOOD_DRINK_HEAL          = 216461,   // the drink's heal on the wearer (potency, data)
        SPELL_HEARTSPIKE                = 216462,   // Heartspike of the Blood God, Equip: the proc aura
                                                    // (spell_zg_item_heartspike)
        SPELL_CORRUPTED_BLOOD           = 216463,   // the first infection, which jumps (spell_zg_item_corrupted_blood)
        SPELL_CORRUPTED_BLOOD_SPREAD    = 216464,   // a spread copy, which never jumps (spell_zg_item_corrupted_blood)
        SPELL_BLOODLETTERS_LONGBOW      = 216465,   // Bloodletter's Longbow, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_zg_item_wound_on_hit)
        SPELL_BLOODLETTERS_WOUND        = 216466,   // the bleed (potency, data)
        SPELL_STAFF_OF_THE_BLOOD_PLEDGE = 216467,   // Staff of the Blood Pledge, Equip: the proc aura
                                                    // (spell_zg_item_staff_of_the_blood_pledge)
        SPELL_HAKKARS_FAVOR             = 216468,   // the Favor's Shadow burst (potency, data)
        SPELL_BULWARK_OF_THE_FIVE_LOA   = 216469,   // Bulwark of the Five Loa, Equip: the block proc
                                                    // (spell_zg_item_bulwark_of_the_five_loa)
        SPELL_SHIRVALLAHS_AID           = 216470,   // the five loa aids (spell_zg_item_loa_aid): the tiger
        SPELL_BETHEKKS_AID              = 216471,   // the panther: Dodge rating
        SPELL_HETHISS_AID               = 216472,   // the serpent: a heal over time
        SPELL_HIREEKS_AID               = 216473,   // the bat: Haste rating
        SPELL_SHADRAS_AID               = 216474,   // the spider: less damage taken
        SPELL_TIGERS_POUNCE             = 216475,   // the tiger's pounce (potency, data)
        SPELL_SCEPTER_OF_THE_SOULFLAYER = 216476,   // Scepter of the Soulflayer, Equip: the proc aura
                                                    // (spell_zg_item_scepter_of_the_soulflayer)
        SPELL_SOUL_SIPHON               = 216477,   // the siphon (potency, data)
        SPELL_SOUL_SIPHON_HEAL          = 216478,   // the siphon's heal (potency, data)
        // ZGG-FX3 (the designer rulings)
        SPELL_GATHERING_FURY            = 216479,   // Tiger's Rend's stack on the wearer (data)
        SPELL_BETHEKKS_AMBUSH_RANGED    = 216480,   // the ambush on ranged attack power (potency, data)
        SPELL_HAKKARS_FAVOR_HEAL        = 216481,   // the Favor's heal (potency, data)
        // 216482-216499 spare
    };

    enum ZulGurubHardModeItemCreatures : std::uint32_t
    {
        NPC_BROODMOTHERS_SPIDERLING     = 301340,   // the Leggings' look-only spiderling
        NPC_SHADOW_PANTHER              = 301341,   // the Mark of Arlokk's look-only panther
        NPC_LOA_SHIRVALLAH              = 301342,   // the Bulwark's five look-only loa
        NPC_LOA_BETHEKK                 = 301343,
        NPC_LOA_HETHISS                 = 301344,
        NPC_LOA_HIREEK                  = 301345,
        NPC_LOA_SHADRA                  = 301346,
        // 301347-301349 spare
    };

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5, "A cast rolls once"; the Zul'Farrak Stormcharged Fang's guard). An area
    // spell reaches a proc check once per target it hits, all with the same Spell object, so the object's address
    // groups the hits; it never identifies a cast alone, because the allocator reuses a freed Spell's address and
    // triggered spells all carry cast count 0. `moment` pins the cast in time: a delayed (traveling) spell's launch
    // moment (Spell::GetDelayStart, the same for every target it reaches later), else the game time of the update the
    // immediate spell hits in. An event without a spell (an auto attack) has a null `spell`: every swing is its own
    // attempt.
    //
    // The scripts record the stamp in DoCheckProc, which the engine runs before the chance roll and the internal
    // cooldown's start (Aura::GetProcEffectMask): a cast's later targets never roll again, whether the first rolled
    // a proc or not.
    struct CastStamp
    {
        void const* spell = nullptr;
        std::uint32_t spellId = 0;
        std::uint8_t castCount = 0;
        std::uint64_t moment = 0;
    };

    // The `moment` of a cast: the delayed spell's launch moment when it has one, else the current game time.
    constexpr std::uint64_t CastMoment(std::uint64_t delayStart, std::uint64_t nowMs)
    {
        return delayStart != 0 ? delayStart : nowMs;
    }

    // True when `now` is the cast that already rolled. An event without a spell never matches.
    constexpr bool SameCast(CastStamp const& last, CastStamp const& now)
    {
        return now.spell != nullptr && last.spell == now.spell && last.spellId == now.spellId
            && last.castCount == now.castCount && last.moment == now.moment;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The enemy a damage payout lands on (Wings of Vengeance's dive, the spiderling's bites): alive, attackable by the
    // wearer and already in combat (a bonus never pulls), and, with `ticksLater` (a payout that ticks after the hit,
    // or one that must not break a crowd control the triggering attack just applied, like a Gouge or a Blind), not
    // under a crowd control that damage breaks. Every item script passes true (ZGG-R m1).
    struct PayoutTarget
    {
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim, bool ticksLater)
    {
        return victim.alive && victim.attackable && victim.inCombat
            && !(ticksLater && victim.breakableCrowdControl);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Censer of Serenity

    // A heal that rolls the Censer: a heal of the wearer's own (not an item's Use, not the ground's own heal, not a
    // heal sized from another heal, e.g. Beacon of Light: IGNORE_CASTER_MODIFIERS), that landed on somebody and
    // restored some health (`amount` is HealInfo's effective heal: a full overheal is 0 and never rolls).
    struct HealEvent
    {
        std::uint32_t spellId = 0;
        std::uint32_t amount = 0;
        bool hasTarget = false;
        bool fromItem = false;
        bool ignoresCasterModifiers = false;
    };

    // The heal rule every heal proc here shares; `ownHeal` is the proc's own payout, which never feeds it.
    constexpr bool HealRolls(HealEvent const& heal, std::uint32_t ownHeal)
    {
        return heal.spellId != 0 && heal.amount > 0 && heal.hasTarget && !heal.fromItem
            && !heal.ignoresCasterModifiers && heal.spellId != ownHeal;
    }

    constexpr bool CenserRolls(HealEvent const& heal)
    {
        return HealRolls(heal, SPELL_BLESSED_GROUND_HEAL);
    }

    // The ground's heal pick: the injured allies in the circle, lowest health fraction first, at most `count`. An
    // ally is a group member (the wearer included, alone without a group), a player (never a pet), alive and injured;
    // the script filters the circle and the sight before it asks.
    struct Ally
    {
        std::uint64_t id = 0;
        std::uint32_t health = 0;
        std::uint32_t maxHealth = 0;
    };

    constexpr bool IsInjured(std::uint32_t health, std::uint32_t maxHealth)
    {
        return health > 0 && health < maxHealth;
    }

    // A's health fraction is below B's (cross-multiplied: no rounding).
    constexpr bool LowerHealthFraction(std::uint32_t healthA, std::uint32_t maxA, std::uint32_t healthB,
        std::uint32_t maxB)
    {
        return std::uint64_t(healthA) * maxB < std::uint64_t(healthB) * maxA;
    }

    // Stable: two allies at the same fraction keep the order the search found them in.
    inline std::vector<Ally> MostInjured(std::vector<Ally> allies, std::int32_t count)
    {
        allies.erase(std::remove_if(allies.begin(), allies.end(), [](Ally const& ally)
        {
            return !IsInjured(ally.health, ally.maxHealth);
        }), allies.end());
        std::stable_sort(allies.begin(), allies.end(), [](Ally const& a, Ally const& b)
        {
            return LowerHealthFraction(a.health, a.maxHealth, b.health, b.maxHealth);
        });
        std::size_t const cap = count > 0 ? std::size_t(count) : 0;
        if (allies.size() > cap)
            allies.resize(cap);
        return allies;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Broodmother's Silk Leggings

    // The bite keeps going while the wearer is alive and in combat and the target lives (the target's death removes
    // the aura by itself; the check also covers a target that left the map). Otherwise the bite and the spiderling
    // end at once.
    constexpr bool SpiderlingStays(bool wearerAlive, bool wearerInCombat, bool targetAlive)
    {
        return wearerAlive && wearerInCombat && targetAlive;
    }

    // The spiderling stays as long as the bite (216431's 10 sec) plus a little, so a bite that runs its full length
    // still sees it on the last tick; the bite's end sends it away first. It appears this far beyond the edge of the
    // target's hit box, on the wearer's side.
    std::uint32_t constexpr kSpiderlingStayMs = 10500;
    float constexpr kSpiderlingGap = 1.0f;

    constexpr float SpiderlingDistance(float targetCombatReach)
    {
        return (targetCombatReach > 0.0f ? targetCombatReach : 0.0f) + kSpiderlingGap;
    }

    // ================================================================================================================
    // ZGG-FX2: Thekal, Arlokk and Hakkar

    // A hit that landed (a normal or a critical hit, ProcFlagsHit): the Shroud's ambush spends its stalk on one; a
    // miss, dodge or parry spends nothing.
    std::uint32_t constexpr kHitNormal = 0x1;
    std::uint32_t constexpr kHitCritical = 0x2;

    constexpr bool LandedHit(std::uint32_t hitMask)
    {
        return (hitMask & (kHitNormal | kHitCritical)) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bethekk's Shroud: `seconds` (216454's effect 2 amount) have passed since `lastMs` (the last ambush since ZGG-FX3,
    // G-13 B; StalkArms adds the in-combat rule). A clock that went back never fires.
    std::uint64_t constexpr kMsPerSecond = 1000;

    constexpr bool StalkReady(std::uint64_t nowMs, std::uint64_t lastMs, std::int32_t seconds)
    {
        std::uint64_t const waitMs = std::uint64_t(seconds > 0 ? seconds : 0) * kMsPerSecond;
        return nowMs >= lastMs && nowMs - lastMs >= waitMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Mark of Arlokk: the panther follows the spiderling's rules (stays while the wearer is alive and in combat and the
    // target lives; outlasts the 10 sec mark a little; appears beside the target on the wearer's side).
    constexpr bool PantherStays(bool wearerAlive, bool wearerInCombat, bool targetAlive)
    {
        return SpiderlingStays(wearerAlive, wearerInCombat, targetAlive);
    }

    std::uint32_t constexpr kPantherStayMs = 10500;

    // ----------------------------------------------------------------------------------------------------------------
    // An enemy a spread or a siphon may pick (Heartspike's Corrupted Blood, the Scepter's siphon): alive, attackable
    // by the wearer, fighting the wearer or the group (Engagement::IsEngagedWithOwnerOrGroup, so it never pulls), in
    // sight of the point it is picked from, within the radius, not under a crowd control damage breaks, never a player
    // or a unit a player controls (pets, charmed players), and for a spread not already carrying the wearer's blood.
    struct EnemyCandidate
    {
        std::uint64_t id = 0;
        float distance = 0.0f;
        bool alive = false;
        bool attackable = false;
        bool engaged = false;
        bool inSight = false;
        bool playerSide = false;
        bool breakableCrowdControl = false;
        bool carriesBlood = false;
    };

    constexpr bool EnemyEligible(EnemyCandidate const& enemy, float radius)
    {
        return enemy.alive && enemy.attackable && enemy.engaged && enemy.inSight && !enemy.playerSide
            && !enemy.breakableCrowdControl && !enemy.carriesBlood && enemy.distance <= radius;
    }

    // The nearest eligible enemy's index, or -1. Ties keep the order the search found them in.
    inline int NearestEligible(std::vector<EnemyCandidate> const& enemies, float radius)
    {
        int best = -1;
        for (std::size_t i = 0; i < enemies.size(); ++i)
        {
            if (!EnemyEligible(enemies[i], radius))
                continue;
            if (best < 0 || enemies[i].distance < enemies[std::size_t(best)].distance)
                best = int(i);
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heartspike of the Blood God: Corrupted Blood never outlives the fight. Every tick needs the wearer alive and in
    // combat and the carrier alive, in combat and not on the player side (a carrier a priest mind controls later);
    // otherwise it ends at once.
    constexpr bool BloodStays(bool wearerAlive, bool wearerInCombat, bool carrierAlive, bool carrierInCombat,
        bool carrierPlayerSide)
    {
        return wearerAlive && wearerInCombat && carrierAlive && carrierInCombat && !carrierPlayerSide;
    }

    // Linear spreading (Systems.md section 6): only the first infection (216463) jumps, one enemy a tick, until its
    // cap (216463's effect 2 amount); a spread copy (216464) never jumps.
    constexpr bool BloodJumps(std::uint32_t spellId, std::int32_t jumpsDone, std::int32_t cap)
    {
        return spellId == SPELL_CORRUPTED_BLOOD && jumpsDone >= 0 && jumpsDone < cap;
    }

    // The first infection lands on the enemy the spell hit only when it could take a spread too (in combat, no
    // breakable crowd control) and is never a player or a unit a player controls.
    constexpr bool BloodTakes(PayoutTarget const& victim, bool playerSide)
    {
        return PayoutReaches(victim, true) && !playerSide;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bulwark of the Five Loa: a block calls one loa at random (G-15 A).
    std::uint32_t constexpr kLoaCount = 5;

    constexpr std::uint32_t LoaAidForRoll(std::uint32_t roll)
    {
        switch (roll % kLoaCount)
        {
            case 0: return SPELL_SHIRVALLAHS_AID;
            case 1: return SPELL_BETHEKKS_AID;
            case 2: return SPELL_HETHISS_AID;
            case 3: return SPELL_HIREEKS_AID;
            default: return SPELL_SHADRAS_AID;
        }
    }

    // The look-only loa an aid brings, or 0 for any other spell.
    constexpr std::uint32_t LoaCreatureFor(std::uint32_t aidSpellId)
    {
        switch (aidSpellId)
        {
            case SPELL_SHIRVALLAHS_AID: return NPC_LOA_SHIRVALLAH;
            case SPELL_BETHEKKS_AID: return NPC_LOA_BETHEKK;
            case SPELL_HETHISS_AID: return NPC_LOA_HETHISS;
            case SPELL_HIREEKS_AID: return NPC_LOA_HIREEK;
            case SPELL_SHADRAS_AID: return NPC_LOA_SHADRA;
            default: return 0;
        }
    }

    // A loa stays while the wearer is alive and in combat; it outlasts the 10 sec aid a little (the aid's end sends
    // it away first) and walks this far behind the wearer.
    constexpr bool LoaStays(bool wearerAlive, bool wearerInCombat)
    {
        return wearerAlive && wearerInCombat;
    }

    std::uint32_t constexpr kLoaStayMs = 10500;
    float constexpr kLoaFollowDistance = 2.0f;

    // ----------------------------------------------------------------------------------------------------------------
    // Scepter of the Soulflayer: the Censer's heal rule (a heal of the wearer's own that landed), never its own heal.
    // The siphon picks the nearest eligible enemy within 216476's effect 1 radius of the wearer and heals the most
    // injured group members within the same radius (the count is that effect's amount).
    constexpr bool SoulflayerRolls(HealEvent const& heal)
    {
        return HealRolls(heal, SPELL_SOUL_SIPHON_HEAL);
    }

    // ================================================================================================================
    // ZGG-FX3: the designer rulings

    // ----------------------------------------------------------------------------------------------------------------
    // Wings of Vengeance's dive (G-9 B): a line from the wearer through the target, as long as 216422's effect radius
    // past the target and kDiveHalfWidth each side (plus the enemy's own combat reach). The result is how far past the
    // target the enemy stands along the line, or a negative value when it is not in the line (beside or in front of the
    // target, beyond the length, or no line at all when the wearer stands on the target).
    float constexpr kDiveHalfWidth = 2.5f;
    float constexpr kDiveMinSpan = 0.1f;

    struct LineSpot
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    inline float BehindInLine(LineSpot wearer, LineSpot target, LineSpot enemy, float enemyReach, float length)
    {
        float dx = target.x - wearer.x;
        float dy = target.y - wearer.y;
        float const span = std::sqrt(dx * dx + dy * dy);
        if (span < kDiveMinSpan)
            return -1.0f;
        dx /= span;
        dy /= span;
        float const ex = enemy.x - target.x;
        float const ey = enemy.y - target.y;
        float const along = ex * dx + ey * dy;
        float const across = std::fabs(ex * dy - ey * dx);
        float const reach = enemyReach > 0.0f ? enemyReach : 0.0f;
        if (along <= 0.0f || along > length + reach || across > kDiveHalfWidth + reach)
            return -1.0f;
        return along;
    }

    // An enemy the area search found around the target: `eligible` is EnemyEligible (fighting the wearer or the
    // group, alive, attackable, in sight, no breakable crowd control, never a player side unit), `behind` is
    // BehindInLine's answer.
    struct DiveCandidate
    {
        std::uint64_t id = 0;
        bool eligible = false;
        float behind = -1.0f;
    };

    // The units the dive hits: the target first, then the eligible enemies in the line, nearest behind first, at most
    // `cap` in all (216422's MaxTargets; the target alone when the cap is 1 or less). Ties keep the search's order.
    inline std::vector<std::uint64_t> DiveTargets(std::uint64_t target, std::vector<DiveCandidate> others,
        std::int32_t cap)
    {
        others.erase(std::remove_if(others.begin(), others.end(), [target](DiveCandidate const& other)
        {
            return other.id == target || !other.eligible || other.behind <= 0.0f;
        }), others.end());
        std::stable_sort(others.begin(), others.end(), [](DiveCandidate const& a, DiveCandidate const& b)
        {
            return a.behind < b.behind;
        });
        std::vector<std::uint64_t> hits{ target };
        for (DiveCandidate const& other : others)
        {
            if (std::int32_t(hits.size()) >= cap)
                break;
            hits.push_back(other.id);
        }
        return hits;
    }

    // The dive's damage is split evenly among the units it hits, so the total stays the one-target payout.
    constexpr std::int32_t DiveShare(std::int32_t damage, std::size_t hits)
    {
        return hits > 1 ? std::int32_t(damage / std::int32_t(hits)) : damage;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tiger's Rend (G-12 B): each proc adds a Gathering Fury stack on the wearer; the proc that brings it to its cap
    // (216479's CumulativeAura) spends the stacks on the Savage Rend bleed.
    constexpr bool RendReleases(std::uint32_t stacks, std::uint32_t cap)
    {
        return cap > 0 && stacks >= cap;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bethekk's Shroud (G-13 B and C): the stalk arms in combat only, once the re-arm seconds (216454's effect 2) have
    // passed since the last ambush (no ambush yet: at once). The ambush reads the higher attack power: the ranged copy
    // only when ranged attack power is strictly higher.
    constexpr bool StalkArms(bool inCombat, std::uint64_t nowMs, std::uint64_t lastAmbushMs, std::int32_t rearmSeconds)
    {
        return inCombat && (lastAmbushMs == 0 || StalkReady(nowMs, lastAmbushMs, rearmSeconds));
    }

    constexpr std::uint32_t AmbushFor(float meleeAttackPower, float rangedAttackPower)
    {
        return rangedAttackPower > meleeAttackPower ? SPELL_BETHEKKS_AMBUSH_RANGED : SPELL_BETHEKKS_AMBUSH;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Staff of the Blood Pledge (G-19 B): the payout follows the cast. A heal rolls on the shared heal rule (never its
    // own Favor heal); a damaging spell's enemy takes the Shadow burst under Corrupted Blood's rule (in combat, no
    // breakable crowd control, never a player side unit).
    constexpr bool PledgeHealRolls(HealEvent const& heal)
    {
        return HealRolls(heal, SPELL_HAKKARS_FAVOR_HEAL);
    }

    constexpr bool PledgeStrikes(PayoutTarget const& victim, bool playerSide)
    {
        return PayoutReaches(victim, true) && !playerSide;
    }
}

#endif
