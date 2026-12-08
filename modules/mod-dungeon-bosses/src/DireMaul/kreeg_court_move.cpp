/*
 * mod-dungeon-bosses, Dire Maul D11: Stomper Kreeg's move for Da Court (HenchmanMoves.h MOVE_KREEG_ROUND; the hard
 * mode's round 2 "Da Traps and da Drinks" beats 4 to 9 and the final round's beat 5; docs/dungeons/dire-maul-3-north.md
 * HM12, north doc 1426-1570; handoff section 3.5 D11 / D15H). Pure numbers and the path, mug and throw rules:
 * KreegLogic.h (Tune::kCourt*, CourtPath, CourtMugSpots, CourtThrowYd). Registered from AddSC_boss_stomper_kreeg_rework
 * (boss_stomper_kreeg_rework.cpp) through RegisterKreegCourtMove().
 *
 * D15H's call (HenchmanMoveArgs): `owner` casts, registers and summons (the yielded Kreeg at his post on the circle's
 * edge, or a stand-in; it must be able to hit players: hostile to them, D15H's knight setup); `anchor` is the circle's
 * middle; `targets` the round's players (empty: every living player within 45 yd of the middle); `track` keeps the
 * handles on D15H's fight. `beat`:
 *   - kCourtBeatThrowOnly (5, the final round's beat 5): "Kreeg's stomp throws everyone 10 yd out": the throw alone.
 *     Returns kCourtThrowOnlyMs.
 *   - anything else (round 2's beat 4): the full round. Returns kCourtRoundMs (12.5 s: beat 4 to beat 9):
 *       t 0      "ANOTHER ROUND!": every player thrown 10 yd out from the middle (shortened at the 34 yd bound); five
 *                mugs land 4 to 28 yd from the middle, 6 yd apart (Soaks, tag 629: fewest Drunk, DPS, then the tank,
 *                the healer last); the Whirlwind's path is shown (four 16 yd wide Lines, tag 630) and he walks to its
 *                first point.
 *       t 2.5 s  (beats 5 to 8) he walks the four 14 yd legs, one a beat, spinning: each leg's Line resolves as he
 *                passes (90% on hard mode, 80% otherwise; the tank included).
 *       t 12.5 s (beat 9) every mug still standing goes to the King: one Sloshed a mug (SPELL_SLOSHED on King Gordok,
 *                the North instance's boss guid; D15 / D15H scale his scripted hits by DireMaulKreeg::DamageMult of his
 *                stacks). The owner walks back to where he started.
 *   A player reaching a mug (2.5 yd) drinks it: one Drunk (10% less damage and healing, 40 s).
 *
 * Everything the move starts dies with it: the mugs and their discs despawn at beat 9 (or with the owner), the
 * registry handles go to `track` (and end at beat 9), the timeline runs on the owner's event queue (gone with the
 * owner). It reads no other wing's state (ruling 12) and no flag at all.
 *
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "BossMechanics.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "HenchmanMoves.h"
#include "InstanceScript.h"
#include "KreegLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <memory>
#include <string>
#include <vector>

using namespace DireMaulKreeg;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DireMaulHenchmen::HenchmanMoveArgs;

namespace
{
    char constexpr kCourtKey[] = "kreeg";
    char constexpr kAnotherRound[] = "ANOTHER ROUND!";
    uint32 constexpr kWalkPoint = 1;            // the owner's MovePoint id on the path
    float constexpr kReachYd = 45.f;            // players within this of the middle are the round's (targets empty)
    float constexpr kZBandYd = 10.f;

    std::size_t RandomIndex(std::size_t n)
    {
        return n > 1 ? std::size_t(urand(0, uint32(n - 1))) : 0;
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    void Log(Creature const* owner, char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(DireMaulRework::kLogDungeon, kCourtKey, mechanic, Acore::StringFormat("{} owner={}",
            detail, owner ? owner->GetEntry() : 0));
    }

    // `n` more stacks of `spell` from `caster` on `target` (a fresh aura is one stack; the duration refreshes).
    void AddStacks(Unit* caster, Unit* target, uint32 spell, uint32 n)
    {
        if (!caster || !target || !n)
            return;
        Aura* aura = target->GetAura(spell, caster->GetGUID());
        if (!aura)
        {
            aura = caster->AddAura(spell, target);
            if (!aura)
                return;
            --n;
        }
        if (n)
            aura->ModStackAmount(int32(std::min<uint32>(n, Tune::kStackCeiling - std::min<uint32>(
                aura->GetStackAmount(), Tune::kStackCeiling))));
    }

    float FloorZ(Creature const* owner, Vec2 p, float nearZ)
    {
        float const z = owner->GetMap()->GetHeight(owner->GetPhaseMask(), p.x, p.y, nearZ + 5.f, true, 15.f);
        return z > INVALID_HEIGHT ? z : nearZ;
    }

    // The round's players: the beat's list, else everyone alive near the middle.
    std::vector<Player*> RoundPlayers(Creature* owner, HenchmanMoveArgs const& args)
    {
        std::vector<Player*> out;
        if (!args.targets.empty())
        {
            for (ObjectGuid const& guid : args.targets)
                if (Player* player = ObjectAccessor::GetPlayer(*owner, guid))
                    if (CountsAsPlayer(player) && player->GetMap() == owner->GetMap())
                        out.push_back(player);
            return out;
        }
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && player->GetExactDist2d(args.anchor.GetPositionX(),
                args.anchor.GetPositionY()) <= kReachYd
                && std::fabs(player->GetPositionZ() - args.anchor.GetPositionZ()) <= kZBandYd)
                out.push_back(player);
        }
        return out;
    }

    // "Everyone is thrown 10 yd out from the middle" (shortened at the bound: rule 44). A player on the middle goes
    // out along a random bearing.
    uint32 Throw(Creature* owner, Vec2 center, std::vector<Player*> const& players)
    {
        uint32 thrown = 0;
        for (Player* player : players)
        {
            Vec2 const at = DungeonKit::PlaneOf(player);
            float const yd = CourtThrowYd(center, at);
            if (yd <= 0.5f)
                continue;
            Vec2 from = center;
            if (DungeonKit::Distance(center, at) < 0.5f)
                from = DungeonKit::Advance(at, frand(0.f, DungeonKit::kTwoPi), -1.f);
            player->KnockbackFrom(from.x, from.y, DungeonKit::PushSpeedXY(yd, Tune::kStompSpeedZ), Tune::kStompSpeedZ);
            ++thrown;
        }
        Log(owner, "court-throw", Acore::StringFormat("players={} thrown={}", players.size(), thrown));
        return thrown;
    }

    // One round's state, shared by its timed events (they all run on the owner's event queue).
    struct CourtRound
    {
        struct Mug
        {
            Vec2 at;
            float z = 0.f;
            ObjectGuid go;
            ObjectGuid disc;
            MechanicHandle soak;
            bool done = false;
        };

        Vec2 center;
        Position start;
        std::vector<Mug> mugs;
        std::vector<MechanicHandle> lines;
        uint32 drunk = 0;
        uint32 left = 0;
        bool hardMode = true;
    };

    void RemoveMug(Creature* owner, CourtRound::Mug& mug)
    {
        mug.done = true;
        if (mug.soak)
            Mechanic::Cancel(owner, mug.soak);
        mug.soak = {};
        if (GameObject* go = mug.go.IsEmpty() ? nullptr : owner->GetMap()->GetGameObject(mug.go))
            go->DespawnOrUnsummon();
        if (Creature* disc = mug.disc.IsEmpty() ? nullptr : owner->GetMap()->GetCreature(mug.disc))
            disc->DespawnOrUnsummon();
        mug.go.Clear();
        mug.disc.Clear();
    }

    // Every kMugPollMs until beat 9: the nearest player on a mug drinks it.
    void PollMugs(Creature* owner, std::shared_ptr<CourtRound> const& round, uint32 untilMs, uint32 elapsedMs)
    {
        if (!owner->IsInWorld())
            return;
        for (CourtRound::Mug& mug : round->mugs)
        {
            if (mug.done)
                continue;
            Player* best = nullptr;
            float bestD = Tune::kMugClaimYd;
            for (auto const& ref : owner->GetMap()->GetPlayers())
            {
                Player* player = ref.GetSource();
                if (!CountsAsPlayer(player) || std::fabs(player->GetPositionZ() - mug.z) > Tune::kMugZBandYd)
                    continue;
                float const d = player->GetExactDist2d(mug.at.x, mug.at.y);
                if (d <= bestD)
                {
                    bestD = d;
                    best = player;
                }
            }
            if (!best)
                continue;
            AddStacks(owner, best, SPELL_DRUNK, 1);
            best->SetDrunkValue(uint8(std::min<uint32>(100, best->GetDrunkValue() + Tune::kDrunkScreenPerStack)));
            ++round->drunk;
            RemoveMug(owner, mug);
            Log(owner, "court-drink", Acore::StringFormat("player={} drunk={}", best->GetName(),
                best->GetAuraCount(SPELL_DRUNK)));
        }
        uint32 const next = elapsedMs + Tune::kMugPollMs;
        if (next >= untilMs)
            return;
        owner->m_Events.AddEventAtOffset([owner, round, untilMs, next]()
        {
            PollMugs(owner, round, untilMs, next);
        }, Milliseconds(Tune::kMugPollMs));
    }

    // Beat 9: every mug left makes the King Sloshed; the path ends; the owner walks back.
    void EndRound(Creature* owner, std::shared_ptr<CourtRound> const& round)
    {
        if (!owner->IsInWorld())
            return;
        for (CourtRound::Mug& mug : round->mugs)
            if (!mug.done)
            {
                ++round->left;
                RemoveMug(owner, mug);
            }
        for (MechanicHandle const& h : round->lines)
            Mechanic::Cancel(owner, h);
        round->lines.clear();
        owner->RemoveAurasDueToSpell(SPELL_COURT_WHIRL_LOOK);
        Creature* king = nullptr;
        if (InstanceScript* instance = DireMaulRework::DireMaulInstance(owner))
        {
            ObjectGuid const guid = instance->GetGuidData(DireMaulRework::kGuidBossBase + DireMaulRework::BOSS_GORDOK);
            king = guid.IsEmpty() ? nullptr : owner->GetMap()->GetCreature(guid);
        }
        uint32 sloshed = 0;
        if (king && king->IsAlive() && round->left)
        {
            AddStacks(owner, king, SPELL_SLOSHED, round->left);
            sloshed = king->GetAuraCount(SPELL_SLOSHED);
        }
        owner->GetMotionMaster()->Clear();
        owner->GetMotionMaster()->MovePoint(kWalkPoint, round->start);
        Log(owner, "court-round-end", Acore::StringFormat("drunk={} left={} king={} king_sloshed={} hardmode={}",
            round->drunk, round->left, king ? 1 : 0, sloshed, round->hardMode ? 1 : 0));
    }

    uint32 KreegRound(HenchmanMoveArgs const& args)
    {
        Creature* owner = args.owner;
        if (!owner || !owner->IsInWorld() || !owner->GetMap())
            return 0;
        Vec2 const center{ args.anchor.GetPositionX(), args.anchor.GetPositionY() };
        std::vector<Player*> const players = RoundPlayers(owner, args);
        owner->Yell(kAnotherRound, LANG_UNIVERSAL);
        owner->CastSpell(owner, SPELL_STOMP_LOOK, true);
        Throw(owner, center, players);
        if (args.beat == Tune::kCourtBeatThrowOnly)
            return Tune::kCourtThrowOnlyMs;

        auto round = std::make_shared<CourtRound>();
        round->center = center;
        round->start = owner->GetPosition();
        round->hardMode = args.hardMode;
        float const pct = args.hardMode ? Tune::kCourtWhirlPctHardMode : Tune::kCourtWhirlPctOther;

        // The bots' bound: the challenge circle's 34 yd (D15H's own stay-inside circle and donut are its).
        BossMechanics::SpotBounds bounds;
        BossMechanics::SpotBounds::Area area;
        area.center = args.anchor;
        area.radius = Tune::kCourtBoundYd;
        area.zMin = args.anchor.GetPositionZ() - kZBandYd;
        area.zMax = args.anchor.GetPositionZ() + kZBandYd;
        bounds.areas.push_back(area);

        // Five mugs (Soaks: fewest Drunk, DPS, then the tank, the healer last; BM-D1 F58).
        BossMechanics::Ordering order;
        order.auraSpell = SPELL_DRUNK;
        order.ascending = true;
        order.roleLater = BossMechanics::Role::Tank;
        order.roleLast = BossMechanics::Role::Healer;
        std::vector<Vec2> const spots = CourtMugSpots(center, Tune::kCourtMugs, RandomIndex);
        for (Vec2 const& at : spots)
        {
            CourtRound::Mug mug;
            mug.at = at;
            mug.z = FloorZ(owner, at, args.anchor.GetPositionZ());
            uint32 const lifeSec = Tune::kCourtRoundMs / 1000 + 2;
            if (GameObject* go = owner->SummonGameObject(MugEntry(DRINK_GROG), at.x, at.y, mug.z, frand(0.f,
                DungeonKit::kTwoPi), 0.f, 0.f, 0.f, 0.f, lifeSec))
                mug.go = go->GetGUID();
            if (TempSummon* disc = owner->SummonCreature(NPC_MUG_DISC, Position(at.x, at.y, mug.z, 0.f),
                TEMPSUMMON_TIMED_DESPAWN, Tune::kCourtRoundMs + 1000))
            {
                disc->SetReactState(REACT_PASSIVE);
                disc->SetDisplayId(kDrinkDiscDisplays[DRINK_GROG], Tune::kMugDiscRadiusYd / kDiscQuadRadiusYd);
                mug.disc = disc->GetGUID();
            }
            MechanicRef ref = Mechanic::Soak(owner, BossMechanics::Anchor(Position(at.x, at.y, mug.z, 0.f)),
                Tune::kMugClaimYd, 1, Milliseconds(Tune::kCourtRoundMs));
            ref.Order(order).OneClaimPerBot().MissedSoak(BossMechanics::MissedSoakMode::Never).Within(bounds)
                .Color(BossMechanics::Color::Blue).Tag(TAG_COURT_MUG);
            mug.soak = ref.Handle();
            if (args.track && mug.soak)
                args.track(mug.soak);
            round->mugs.push_back(mug);
        }

        // The Whirlwind's path, shown now: four 16 yd wide legs, each resolving as he walks it (beats 5 to 8).
        std::vector<Vec2> const path = CourtPath(center, DungeonKit::PlaneOf(owner), RandomIndex);
        float const z = args.anchor.GetPositionZ();
        for (uint32 k = 0; k + 1 < path.size(); ++k)
        {
            Position const from(path[k].x, path[k].y, FloorZ(owner, path[k], z), 0.f);
            Position const to(path[k + 1].x, path[k + 1].y, FloorZ(owner, path[k + 1], z), 0.f);
            MechanicRef ref = Mechanic::Line(owner, BossMechanics::Anchor(from), BossMechanics::Anchor(to),
                2.f * Tune::kCourtWhirlYd, Milliseconds(CourtLegStartMs(k)));
            ref.Projectile(Tune::CourtLegSpeed()).Damage(pct).TankDamage(pct).Spell(SPELL_COURT_WHIRL_HIT)
                .Color(BossMechanics::Color::Red).Within(bounds).Tag(TAG_COURT_WHIRL);
            if (MechanicHandle const h = ref.Handle())
            {
                round->lines.push_back(h);
                if (args.track)
                    args.track(h);
            }
        }

        // He walks to the path's first point now, then a leg a beat from beat 5.
        owner->GetMotionMaster()->Clear();
        owner->GetMotionMaster()->MovePoint(kWalkPoint, Position(path[0].x, path[0].y, FloorZ(owner, path[0], z), 0.f));
        for (uint32 k = 0; k + 1 < path.size(); ++k)
        {
            Position const to(path[k + 1].x, path[k + 1].y, FloorZ(owner, path[k + 1], z), 0.f);
            owner->m_Events.AddEventAtOffset([owner, to, k]()
            {
                if (!owner->IsInWorld())
                    return;
                if (k == 0)
                    owner->AddAura(SPELL_COURT_WHIRL_LOOK, owner);
                owner->GetMotionMaster()->Clear();
                owner->GetMotionMaster()->MovePoint(kWalkPoint, to, FORCED_MOVEMENT_NONE, Tune::CourtLegSpeed());
            }, Milliseconds(CourtLegStartMs(k)));
        }

        PollMugs(owner, round, Tune::kCourtRoundMs, 0);
        owner->m_Events.AddEventAtOffset([owner, round]()
        {
            EndRound(owner, round);
        }, Milliseconds(Tune::kCourtRoundMs));

        Log(owner, "court-round", Acore::StringFormat("players={} mugs={} legs={} pct={:.0f} beat={} hardmode={}",
            players.size(), round->mugs.size(), path.size() - 1, pct, args.beat, args.hardMode ? 1 : 0));
        return Tune::kCourtRoundMs;
    }
}

// From AddSC_boss_stomper_kreeg_rework (boss_stomper_kreeg_rework.cpp declares it).
void RegisterKreegCourtMove();
void RegisterKreegCourtMove()
{
    DireMaulHenchmen::RegisterHenchmanMove(DireMaulHenchmen::MOVE_KREEG_ROUND, KreegRound);
}
