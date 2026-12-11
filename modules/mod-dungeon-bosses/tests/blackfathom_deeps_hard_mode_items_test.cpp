// Host tests for BlackfathomDeepsHardModeItemsLogic.h (the Blackfathom Deeps gear stage, BFDG-HM): the ids sit in the
// `blackfathom_deeps_items` reservation's hard mode slice and clear the list slice, the item spell copy pools and the
// build's `blackfathom_deeps` block; BaseOf / IsItemSpell / TierIdsOf; the Fang's filters before its one roll (a
// refused target or an item's spell never spends it); the Seep's stack and refresh rule and its product with the
// Haunted Soul Rend; the Cloak's 35% check and lockout; the pool's ally filter; the one-wash pick; the Vial Use's
// positivity (bots press it).
#include "../src/BlackfathomDeeps/BlackfathomDeepsHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace BlackfathomDeepsHardModeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsBlackfathomDeepsItems.first == 218760u && kSpellsBlackfathomDeepsItems.last == 218859u);
        CHECK(kSpellsHardModeEffects.first == 218800u && kSpellsHardModeEffects.last == 218829u);
        CHECK(kSpellsHardModeDeclared.first == 218800u && kSpellsHardModeDeclared.last == 218807u);

        std::uint32_t expected = kSpellsHardModeEffects.first;
        for (std::uint32_t id : { SPELL_VOID_TOUCHED_FANG, SPELL_SHADOW_SEEP, SPELL_CLOAK_OF_DARK_PROTECTION,
                 SPELL_DARK_PROTECTION, SPELL_DARKNESS_SPENT, SPELL_CLEAN_WATER, SPELL_CLEANSING_POOL,
                 SPELL_CLEANSING_POOL_TICK })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardModeEffects.Contains(id));
            CHECK(kSpellsHardModeDeclared.Contains(id));
            CHECK(kSpellsBlackfathomDeepsItems.Contains(id));
            CHECK(!kSpellsListEffects.Contains(id));        // FX's list effects
            CHECK(!(id >= 218830u && id <= 218859u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
            CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
            CHECK(!(id >= 218660u && id <= 218759u));       // the Razorfen Kraul gear
            CHECK(id < 220400u);                            // the Razorfen Kraul build's spells start there
            CHECK(id < 221000u);                            // ... and the Blackfathom Deeps build's
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);                        // a base spell stands for itself
        }
        CHECK(expected == 218808u);
        CHECK(!IsItemSpell(218760u));                       // a list effect (FX) is not a hard mode item spell
        CHECK(!IsItemSpell(218759u));                       // just below the reservation (never a spare inside it)
        CHECK(!IsItemSpell(218860u));                       // just above it
        // not ours: stock spells (never an id inside a reservation or a copy pool: a spare may be declared later and
        // the write run mints in the pools)
        CHECK(!IsItemSpell(845u) && BaseOf(845u) == 0u);
        CHECK(!IsItemSpell(42842u));
    }

    void TestTierIds()
    {
        // the scaled families (the Cloak's absorb, the Vial's pool and tick): the base plus the copies the write run
        // minted (none before it)
        for (std::uint32_t base : { SPELL_CLOAK_OF_DARK_PROTECTION, SPELL_DARK_PROTECTION, SPELL_CLEAN_WATER,
                 SPELL_CLEANSING_POOL, SPELL_CLEANSING_POOL_TICK })
        {
            std::uint32_t ids[kMaxTiers] = {};
            std::size_t const count = TierIdsOf(base, ids, kMaxTiers);
            CHECK(count >= 1 && count <= kMaxTiers);
            CHECK(ids[0] == base);
            for (std::size_t i = 1; i < count; ++i)
            {
                CHECK(BaseOf(ids[i]) == base);
                CHECK(IsItemSpell(ids[i]));
                CHECK(!kSpellsHardModeDeclared.Contains(ids[i]));
            }
        }
        std::uint32_t one[1] = {};
        CHECK(TierIdsOf(SPELL_DARK_PROTECTION, one, 1) == 1 && one[0] == SPELL_DARK_PROTECTION);
        // percents and the lockout: one spell for every tier, no copies
        std::uint32_t ids[kMaxTiers] = {};
        for (std::uint32_t id : { SPELL_VOID_TOUCHED_FANG, SPELL_SHADOW_SEEP, SPELL_DARKNESS_SPENT })
            CHECK(TierIdsOf(id, ids, kMaxTiers) == 1);
    }

    PayoutTarget Enemy()
    {
        PayoutTarget victim;
        victim.exists = true;
        victim.alive = true;
        victim.attackable = true;
        victim.inCombat = true;
        return victim;
    }

    ProcCast Own()
    {
        ProcCast cast;
        cast.actorIsWearer = true;
        cast.wearerAlive = true;
        return cast;
    }

    void TestFangRollsOnce()
    {
        int spell = 0;
        CastStamp const cast{ &spell, 42842u, 1, CastMoment(0, 5000) };
        PayoutTarget const enemy = Enemy();

        CastStamp rolled;
        CHECK(FangRolls(rolled, cast, Own(), enemy));               // the first target rolls
        CHECK(!FangRolls(rolled, cast, Own(), enemy));              // the same cast's second target does not
        CHECK(FangRolls(rolled, CastStamp{ &spell, 42842u, 2, CastMoment(0, 5000) }, Own(), enemy));  // next cast

        // filters first (RKG-R m2): a refused first target never spends the cast's roll
        CastStamp fresh;
        PayoutTarget sheep = enemy;
        sheep.breakableCrowdControl = true;
        CHECK(!FangRolls(fresh, cast, Own(), sheep));
        CHECK(FangRolls(fresh, cast, Own(), enemy));                // the cast's next target still rolls
        CHECK(!FangRolls(fresh, cast, Own(), enemy));

        // every filter refuses on its own, and none of them spends the roll
        PayoutTarget out = enemy;
        out.inCombat = false;
        PayoutTarget dead = enemy;
        dead.alive = false;
        PayoutTarget friendly = enemy;
        friendly.attackable = false;
        PayoutTarget pet = enemy;
        pet.playerSide = true;
        PayoutTarget gone = enemy;
        gone.exists = false;
        for (PayoutTarget const& refused : { out, dead, friendly, pet, gone })
        {
            CastStamp none;
            CHECK(!FangRolls(none, cast, Own(), refused));
            CHECK(!SameCast(none, cast));                           // nothing recorded
        }

        // the wearer's own spell only, never an item's (RKG-R nit 10), never another unit's, never a dead wearer's
        ProcCast item = Own();
        item.fromItem = true;
        ProcCast other = Own();
        other.actorIsWearer = false;
        ProcCast deadWearer = Own();
        deadWearer.wearerAlive = false;
        for (ProcCast const& refused : { item, other, deadWearer })
        {
            CastStamp none;
            CHECK(!FangRolls(none, cast, refused, enemy));
            CHECK(!SameCast(none, cast));
        }

        // an event without a spell: every one is its own attempt
        CastStamp spellless;
        CHECK(FangRolls(spellless, CastStamp{}, Own(), enemy));
        CHECK(FangRolls(spellless, CastStamp{}, Own(), enemy));
    }

    void TestSeep()
    {
        // each proc adds a stack up to 3, then only refreshes
        std::uint8_t stacks = 0;
        stacks = SeepStacksAfterProc(stacks, 3);
        CHECK(stacks == 1);
        stacks = SeepStacksAfterProc(stacks, 3);
        CHECK(stacks == 2);
        stacks = SeepStacksAfterProc(stacks, 3);
        CHECK(stacks == 3);
        stacks = SeepStacksAfterProc(stacks, 3);
        CHECK(stacks == 3);
        CHECK(SeepStacksAfterProc(0, 0) == 1);                      // no cap in the data: one stack
        CHECK(SeepStacksAfterProc(7, 3) == 3);                      // never above the cap

        // 1% a stack: 1 / 2 / 3%
        CHECK(SeepDamagePct(0, 1) == 0);
        CHECK(SeepDamagePct(1, 1) == 1);
        CHECK(SeepDamagePct(3, 1) == 3);

        // with the Haunted Soul Rend (5%) of the same wearer: the engine multiplies them, it never adds them
        CHECK(FromCasterTotalPct(3, 5) == 108);                     // 1.03 x 1.05 = 1.0815
        CHECK(FromCasterTotalPct(3, 0) == 103);
        CHECK(FromCasterTotalPct(0, 0) == 100);
        CHECK(FromCasterTotalPct(10, 10) == 121);                   // a product: 1.1 x 1.1, not 1.2
    }

    void TestCloak()
    {
        // the engine's HealthBelowPct: health under the share, the share rounded down
        CHECK(HealthUnderPct(3499, 10000, 35));
        CHECK(!HealthUnderPct(3500, 10000, 35));                    // at the threshold: not below
        CHECK(!HealthUnderPct(5000, 10000, 35));
        CHECK(HealthUnderPct(34, 100, 35) && !HealthUnderPct(35, 100, 35));
        CHECK(!HealthUnderPct(34, 99, 35));                         // 99 x 35% = 34.65, rounded down to 34
        CHECK(!HealthUnderPct(0, 10000, 0));                        // no threshold: never
        CHECK(HealthUnderPct(1, 4000000000u, 35));                  // no overflow on a huge pool

        CloakState hit;
        hit.wearerAlive = true;
        hit.belowThreshold = true;
        CHECK(CloakWraps(hit));                                     // a hit that leaves the wearer below 35%
        CloakState spent = hit;
        spent.spent = true;
        CHECK(!CloakWraps(spent));                                  // the lockout is up: once every 2 min
        CloakState killed = hit;
        killed.wearerAlive = false;
        CHECK(!CloakWraps(killed));                                 // a killing blow never wraps it
        CloakState healthy = hit;
        healthy.belowThreshold = false;
        CHECK(!CloakWraps(healthy));
        // a wearer already below 35% when the lockout ends is wrapped by the next hit (no crossing needed)
        CHECK(CloakWraps(hit));
    }

    AllyTarget Member()
    {
        AllyTarget ally;
        ally.exists = true;
        ally.alive = true;
        ally.player = true;
        ally.groupMember = true;
        return ally;
    }

    void TestPoolFilter()
    {
        AllyTarget const member = Member();
        CHECK(AreaAllyHolds(member, true));
        CHECK(!AreaAllyHolds(member, false));                       // the pool's sight decides
        AllyTarget wearer;
        wearer.exists = true;
        wearer.alive = true;
        wearer.isWearer = true;
        wearer.player = true;
        CHECK(AreaAllyHolds(wearer, true));                         // the wearer included

        AllyTarget stranger = member;
        stranger.groupMember = false;
        AllyTarget pet = member;
        pet.player = false;
        AllyTarget dead = member;
        dead.alive = false;
        AllyTarget hostile = member;
        hostile.hostile = true;
        AllyTarget charmed = member;
        charmed.charmed = true;
        AllyTarget gone = member;
        gone.exists = false;
        for (AllyTarget const& refused : { stranger, pet, dead, hostile, charmed, gone })
            CHECK(!AreaAllyHolds(refused, true));
    }

    WashCandidate Harmful(std::uint32_t dispelType)
    {
        WashCandidate aura;
        aura.harmful = true;
        aura.dispelType = dispelType;
        return aura;
    }

    void TestWash()
    {
        CHECK(Washable(Harmful(kDispelMagic)));
        CHECK(Washable(Harmful(kDispelPoison)));
        CHECK(Washable(Harmful(kDispelDisease)));
        CHECK(!Washable(Harmful(kDispelCurse)));                    // the curse stays
        CHECK(!Washable(Harmful(0)));                               // no dispel type
        WashCandidate buff = Harmful(kDispelMagic);
        buff.harmful = false;
        CHECK(!Washable(buff));                                     // never a helpful aura
        WashCandidate passive = Harmful(kDispelPoison);
        passive.passive = true;
        CHECK(!Washable(passive));
        WashCandidate immune = Harmful(kDispelMagic);
        immune.noImmunities = true;
        CHECK(!Washable(immune));
        WashCandidate banish = Harmful(kDispelMagic);
        banish.banish = true;
        CHECK(!Washable(banish));

        // one wash a tick, uniform among the washable ones: the roll picks which
        WashCandidate const auras[] = { Harmful(kDispelCurse), Harmful(kDispelPoison), buff, Harmful(kDispelDisease),
            Harmful(kDispelMagic) };
        std::size_t const count = sizeof(auras) / sizeof(auras[0]);
        CHECK(WashableCount(auras, count) == 3);
        CHECK(PickWash(auras, count, 0) == 1);                      // the poison
        CHECK(PickWash(auras, count, 1) == 3);                      // the disease
        CHECK(PickWash(auras, count, 2) == 4);                      // the magic
        CHECK(PickWash(auras, count, 3) == 1);                      // a roll past the end wraps
        bool seen[count] = {};
        for (std::size_t roll = 0; roll < 3; ++roll)
            seen[PickWash(auras, count, roll)] = true;
        CHECK(!seen[0] && seen[1] && !seen[2] && seen[3] && seen[4]);   // never the curse or the buff

        WashCandidate const clean[] = { Harmful(kDispelCurse), buff };
        CHECK(WashableCount(clean, 2) == 0);
        CHECK(PickWash(clean, 2, 0) == 2);                          // nothing to wash: `count`
        CHECK(PickWash(clean, 0, 0) == 0);
    }

    void TestVialUse()
    {
        // Clean Water 218805: effect 1 APPLY_AURA DUMMY on the wearer, effect 2 TRIGGER_SPELL of the pool (positive:
        // its targets are the wearer's spot and the ally dynobject), no AURA_IS_DEBUFF: positive, and bots press it
        UseEffect const vial[] = { { kEffectApplyAura, false, true }, { kEffectTriggerSpell, false, true }, {} };
        CHECK(UseIsPositive(false, vial, 3));
        CHECK(BotsPressUse(false, vial, 3));

        // the mutations that would hide it from the bots
        CHECK(!BotsPressUse(true, vial, 3));                        // a debuff attribute
        UseEffect const poolOnly[] = { { kEffectTriggerSpell, false, true } };
        CHECK(UseIsPositive(false, poolOnly, 1));
        CHECK(!BotsPressUse(false, poolOnly, 1));                   // no APPLY_AURA: a pool alone is invisible (G14 A)
        UseEffect const negativePool[] = { { kEffectApplyAura, false, true }, { kEffectTriggerSpell, false, false } };
        CHECK(!BotsPressUse(false, negativePool, 2));               // a negative triggered spell
        UseEffect const atEnemy[] = { { kEffectApplyAura, true, true } };
        CHECK(!BotsPressUse(false, atEnemy, 1));                    // aimed at an enemy
    }
}

int main()
{
    TestIds();
    TestTierIds();
    TestFangRollsOnce();
    TestSeep();
    TestCloak();
    TestPoolFilter();
    TestWash();
    TestVialUse();
    return Report("blackfathom_deeps_hard_mode_items_test");
}
