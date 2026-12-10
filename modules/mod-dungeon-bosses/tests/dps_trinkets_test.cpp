// Host tests for DpsTrinketsLogic.h (dps trinket effects stage 1): the ids sit in their dungeons' item reservations,
// one roll per cast, the payout rule, the Backup Drive's record and replay, the Burning Page's threshold, the Vessel's
// souls, the Coin's flip and the cannon's shot.
#include "../src/DpsTrinkets/DpsTrinketsLogic.h"
#include "check.h"

using namespace DpsTrinkets;

namespace
{
    PayoutTarget Reachable()
    {
        PayoutTarget t;
        t.exists = true;
        t.alive = true;
        t.attackable = true;
        t.inCombat = true;
        return t;
    }

    ProcCast Own()
    {
        ProcCast c;
        c.actorIsWearer = true;
        c.wearerAlive = true;
        return c;
    }

    BackupHit Recordable()
    {
        BackupHit h;
        h.actorIsWearer = true;
        h.magicOrNoneClass = true;
        h.victimIsReplayTarget = true;
        h.damage = 500;
        return h;
    }

    constexpr bool In(std::uint32_t id, std::uint32_t first, std::uint32_t last)
    {
        return id >= first && id <= last;
    }

    void TestIds()
    {
        CHECK(In(SPELL_BACKUP_DRIVE, 214240, 214279) && In(SPELL_VOLT_DISCHARGE, 214240, 214279));
        CHECK(In(SPELL_SEARING_BLADE_TALISMAN, 213500, 213539) && In(SPELL_EARTHBORER_ERUPTION, 213500, 213539));
        CHECK(In(SPELL_BURNING_PAGE, 212000, 212099) && In(SPELL_PROVEN, 212000, 212099));
        CHECK(In(SPELL_VESSEL_OF_LOST_SOULS, 213800, 213839) && In(SPELL_TAILS, 213800, 213839));
        CHECK(In(SPELL_DIRECTIVE_CORE, 214680, 214719) && In(SPELL_ERADICATE, 214680, 214719));
        CHECK(In(SPELL_HEART_OF_WYRMTHALAK, 206800, 206829) && In(SPELL_SMOLDERWEBS_EYE, 206800, 206829));
        CHECK(In(SPELL_RAMSTEINS_LIGHTNING_BOLTS, 205660, 205699) && In(SPELL_CANNONBALL, 205660, 205699));
        CHECK(In(NPC_CRIMSON_CANNON, 300470, 300474));
        // One spell for every tier: no copies, so the base id comes back.
        CHECK(ItemSpellCopies::Resolve(SPELL_BURNING_PAGE, SPELL_WRITTEN_LINE) == SPELL_WRITTEN_LINE);
        CHECK(ItemSpellCopies::Resolve(SPELL_RELEASE_SOULS, SPELL_LOST_SOUL) == SPELL_LOST_SOUL);
        CHECK(ItemSpellCopies::Resolve(SPELL_CANNONBALL_RUNNER, SPELL_CANNON_FIRE) == SPELL_CANNON_FIRE);
        CHECK(ItemSpellCopies::Resolve(SPELL_BACKUP_DRIVE, SPELL_BACKUP_REPLAY) == SPELL_BACKUP_REPLAY);
    }

    void TestCastStamp()
    {
        int a = 0;
        int b = 0;
        CastStamp const first{ &a, 100, 1, 5000 };
        CHECK(SameCast(first, first));
        CHECK(!SameCast(first, CastStamp{ &b, 100, 1, 5000 }));    // another spell object
        CHECK(!SameCast(first, CastStamp{ &a, 101, 1, 5000 }));    // another spell id
        CHECK(!SameCast(first, CastStamp{ &a, 100, 2, 5000 }));    // another cast count
        CHECK(!SameCast(first, CastStamp{ &a, 100, 1, 5100 }));    // a reused address later on
        CHECK(!SameCast(CastStamp{}, CastStamp{}));                 // no spell (an auto attack): its own attempt
        CHECK(CastMoment(0, 7000) == 7000);
        CHECK(CastMoment(6500, 7000) == 6500);
    }

    void TestPayoutRule()
    {
        CHECK(PayoutReaches(Reachable()));
        CHECK(!PayoutReaches(PayoutTarget{}));
        PayoutTarget t = Reachable();
        t.inCombat = false;                 // a bonus never pulls
        CHECK(!PayoutReaches(t));
        t = Reachable();
        t.breakableCrowdControl = true;     // never breaks a sheep
        CHECK(!PayoutReaches(t));
        t = Reachable();
        t.playerSide = true;                // never a player or a pet
        CHECK(!PayoutReaches(t));
        t = Reachable();
        t.attackable = false;
        CHECK(!PayoutReaches(t));
        t = Reachable();
        t.alive = false;
        CHECK(!PayoutReaches(t));
    }

    void TestProcRules()
    {
        CastEffects direct;
        direct.directDamage = true;
        CastEffects dot;
        dot.periodicDamage = true;
        CHECK(SpellProcCounts(Own(), direct, Reachable()));
        CHECK(SpellProcCounts(Own(), dot, Reachable()));
        CHECK(!SpellProcCounts(Own(), CastEffects{}, Reachable()));    // a buff or a debuff with no damage
        ProcCast item = Own();
        item.fromItem = true;
        CHECK(!SpellProcCounts(item, direct, Reachable()));             // a grenade, a Use
        CHECK(!WeaponProcCounts(item, Reachable()));
        ProcCast other = Own();
        other.actorIsWearer = false;
        CHECK(!WeaponProcCounts(other, Reachable()));
        ProcCast dead = Own();
        dead.wearerAlive = false;
        CHECK(!WeaponProcCounts(dead, Reachable()));
        CHECK(WeaponProcCounts(Own(), Reachable()));
        PayoutTarget calm = Reachable();
        calm.inCombat = false;
        CHECK(!WeaponProcCounts(Own(), calm));
    }

    void TestBackupDrive()
    {
        CHECK(BackupRecords(Recordable()));
        BackupHit h = Recordable();
        h.fromItem = true;
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.suppressCasterProcs = true;       // an item payout's tick (the Searing Blade's sear): no cast item (L1)
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.victimIsReplayTarget = false;     // another enemy (an AoE's other targets): never counts (ruling M1 = A)
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.magicOrNoneClass = false;         // a melee or ranged class spell (Rend's ticks)
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.isReplay = true;
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.victimIsWearer = true;
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.victimPlayerSide = true;
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.damage = 0;                       // fully absorbed
        CHECK(!BackupRecords(h));
        h = Recordable();
        h.actorIsWearer = false;
        CHECK(!BackupRecords(h));

        CHECK(BackupReplayAmount(20000, 15) == 3000);
        CHECK(BackupReplayAmount(20001, 15) == 3000);  // rounds down
        CHECK(BackupReplayAmount(0, 15) == 0);
        CHECK(BackupReplayAmount(20000, 0) == 0);
        CHECK(BackupReplayAmount(20000, -5) == 0);
        CHECK(BackupReplayAmount(std::uint64_t(1) << 40, 100) == INT32_MAX);    // capped, never wraps

        CHECK(BackupReplays(true, true, 3000));
        CHECK(!BackupReplays(false, true, 3000));      // cancelled, dispelled
        CHECK(!BackupReplays(true, false, 3000));      // the wearer died
        CHECK(!BackupReplays(true, true, 0));           // nothing recorded
    }

    void TestBurningPage()
    {
        CHECK(!PageBurns(0, 10));
        CHECK(!PageBurns(8, 10));
        CHECK(PageBurns(9, 10));            // the 10th line burns it
        CHECK(PageBurns(12, 10));           // never stuck above the threshold
        CHECK(PageBurns(0, 1));
        CHECK(!PageBurns(5, 0));            // no threshold: never
    }

    void TestVessel()
    {
        SoulVictim creature;
        creature.isCreature = true;
        CHECK(WorthASoul(creature));
        SoulVictim critter = creature;
        critter.critter = true;
        CHECK(!WorthASoul(critter));
        SoulVictim totem = creature;
        totem.totem = true;
        CHECK(!WorthASoul(totem));
        SoulVictim pet = creature;
        pet.playerControlled = true;
        CHECK(!WorthASoul(pet));
        SoulVictim player;
        player.isPlayer = true;
        CHECK(!WorthASoul(player));
        player.honorTarget = true;
        CHECK(WorthASoul(player));
        CHECK(!WorthASoul(SoulVictim{}));

        CHECK(SoulTaken(true, true, true, creature));
        CHECK(!SoulTaken(false, true, true, creature));    // the mark ran out
        CHECK(!SoulTaken(true, false, true, creature));    // the wearer is dead
        CHECK(!SoulTaken(true, true, false, creature));    // the vessel is off
        CHECK(!SoulTaken(true, true, true, critter));

        // The kill proc (review L4): an unmarked kill takes the soul; a marked one leaves it to the mark (never two).
        CHECK(KillTakesSoul(false, true, creature));
        CHECK(!KillTakesSoul(true, true, creature));
        CHECK(!KillTakesSoul(false, false, creature));     // the wearer is dead
        CHECK(!KillTakesSoul(false, true, critter));
        CHECK(!KillTakesSoul(false, true, pet));

        CHECK(ReleaseCount(0) == 0);
        CHECK(ReleaseCount(3) == 3);
        CHECK(ReleaseCount(5) == 5);
        CHECK(ReleaseCount(9) == 5);
    }

    void TestCoin()
    {
        CHECK(CoinLandsTails(0));
        CHECK(CoinLandsTails(49));
        CHECK(!CoinLandsTails(50));
        CHECK(!CoinLandsTails(99));
        unsigned tails = 0;
        for (std::uint32_t roll = 0; roll < 100; ++roll)
            tails += CoinLandsTails(roll) ? 1u : 0u;

        CHECK(tails == 50);                 // an even coin
    }

    void TestCannon()
    {
        CHECK(CannonFires(true, Reachable(), true, true));
        CHECK(!CannonFires(false, Reachable(), true, true));
        CHECK(!CannonFires(true, Reachable(), false, true));
        CHECK(!CannonFires(true, Reachable(), true, false));
        PayoutTarget calm = Reachable();
        calm.inCombat = false;
        CHECK(!CannonFires(true, calm, true, true));
        CHECK(kCannonRange == 40.0f);
    }
}

int main()
{
    TestIds();
    TestCastStamp();
    TestPayoutRule();
    TestProcRules();
    TestBackupDrive();
    TestBurningPage();
    TestVessel();
    TestCoin();
    TestCannon();
    return Report("dps_trinkets_test");
}
