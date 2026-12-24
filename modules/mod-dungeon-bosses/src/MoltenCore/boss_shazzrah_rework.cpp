/*
 * mod-dungeon-bosses, Molten Core D5: Shazzrah (12264; docs/dungeons/molten-core-shazzrah-rework.md; HANDOFF 3.6, 3.7,
 * 3.9, 3.12, section 7 row k). Numbers and rules in ShazzrahLogic.h, the portals in PortalPairs.h (exported), data in
 * apps/dbc-tools source/npcs/molten_core/shazzrah.py, texts and the spell click in rev_shazzrah_molten_core.sql.
 * McRaidBossAI (MoltenCoreKit.h) does the health per player, the pull, evade and kill lines, the reset, the carried
 * brands and the embers.
 *
 *   N1  Four portals in two pairs, blue and gold: in at one end, out at the other. Dealt again after every long cast.
 *   N2  Arcane Explosion: 8 s, 90% (heroic 100%) to everyone who is not in transit. Whoever goes in during the cast
 *       is held until it ends.
 *   N3  Arcane Torrent: for the whole cast a stream into one portal; that pair is hot at both ends, 90% (100%).
 *   N4  Arcane Orb: into a portal, out of its partner 3 s later: 10 yd, 40%, Weakened. That pair is hot meanwhile.
 *   N5  Gate of Shazzrah: out of the cold pair a second after the cast, on the nearest player for 5 s; 20% in 10 yd.
 *   N6  Pulse: 10% every 5 s.   N7 Counterspell: 2 s windup, whoever still casts is locked out 6 s.
 *   N8  Curse: 1 per 5 players, double Arcane taken for 30 s.   N9 Magic Grounding: 10 s every 20 s, purgeable.
 *   H1  The stream swings to the other pair 4 s into the cast and catches who is in it.
 *   H2  A cursed player who comes out of a portal bursts for 40% within 10 yd.   H3 A second deal at 15 s.
 *
 * Bots never click. At the cast each bot gets an end of the pair that is cold in the end (AssignEnds) as a Soak nobody
 * sees, and the script sends it in once it stands there and the pair is cold: on heroic after the swing.
 *
 * Mirrored stock code (AGENTS.md credit rule): the kit (long cast, curse, Counterspell, Magic Grounding, the gate and
 * its turn on the player beside him) follows src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/
 * boss_shazzrah.cpp (untouched): Andrew, Andrius Peleckas, Francesco Borzi, Grimdhex, Jelle Meeus, Kargatum, Kitzunu,
 * Maelthyr, Nefertumm, Skjalf, sogladev, Viste, Winfidonarleyan, Yehonal and one more, named in the D5 report.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "BrandsLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreKitIds.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PortalPairs.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "ShazzrahLogic.h"
#include "SharedDefines.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McShazzrah;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;

    uint8 constexpr kArcane = SPELL_SCHOOL_ARCANE;
    float constexpr kRaidYd = 100.f;            // as far as a resolve spell reaches
    float constexpr kLandInYd = 3.f;            // he stands this far in from the portal
    char constexpr kKey[] = "shazzrah";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    struct boss_shazzrah_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_shazzrah_rework(Creature* creature) : McRaidBossAI(creature, kSlot),
            _arena(ArenaFor(kSlot), LeashOptions(kKey)) { }

        // ---- `.dbtest mc shazzrah` ----

        bool TestFight() const { return InFight(); }
        void TestOrb() { ThrowOrb(); }
        void TestCurse() { Curse(); }
        void TestCounter() { _loop.Jump(Tune::kCounterAtMs - 100); }
        void TestDeal() { Deal("forced"); }
        void TestWard() { Ward(); }
        // The cast in a second (not while one runs: its travelers wait for its end).
        void TestCast()
        {
            if (!_f.casting && !_f.stepping)
                _loop.Jump(Tune::kLoopMs - 1000);
        }

        std::string TestState() const
        {
            return Acore::StringFormat("loop={} casting={} deal={} stream={} way={} held={} orb={} gates={}",
                _loop.Ms(), _f.casting ? 1 : 0, _f.deal, _f.stream, _f.way, _portals.Held().size(),
                _heat.OrbInside() ? 1 : 0, _f.gatesUp ? 1 : 0);
        }

        // ---- the frame's hooks ----

        void OnReset() override
        {
            _arena.Reset();
            TakeDown();
        }

        void OnPull(Unit* /*who*/) override
        {
            _f = Fight();
            _loop.Start(Heroic());
            _heat.Reset();

            BossMechanics::EncounterOptions options;
            options.bossStateId = kSlot;
            Mechanic::BeginEncounter(me, options);

            BossMechanics::Descriptor d;
            d.dispels.emplace_back(uint32(SPELL_CURSE), uint8(1));
            d.purges.emplace_back(uint32(NPC_SHAZZRAH), uint32(SPELL_GROUNDING), uint8(1));
            Mechanic::Describe(me, std::move(d));

            OpenGates();
            _arena.Engage(me);
        }

        void OnFightEnd(DungeonKit::Raid::FightEnd /*why*/) override
        {
            LogSummary(me, kKey, Counters());
            TakeDown();
            _arena.Reset();
        }

        void OnKill(Unit* /*killer*/) override
        {
            AddLoot(BossListRef(kSlot, Heroic()));
        }

        std::string KillDetail() const override { return Counters(); }

        bool ZoneSummon(Creature* summon) const override
        {
            return summon && summon->GetEntry() != MoltenCoreKit::NPC_KIT_STALKER && summon->GetEntry() != NPC_GATE;
        }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            for (uint32 const spell : { SPELL_CURSE, SPELL_ORB_MET, SPELL_TRANSIT, SPELL_SHELTER })
                spells.push_back(spell);
        }

        // ---- the brands ----

        bool BrandBusy(uint32 /*brand*/) const override
        {
            return MoltenCoreKit::InWindows(MoltenCoreKit::kBusyShazzrah, _loop.Ms());
        }

        bool OutOfPlay(Player const* player) const override
        {
            return McRaidBossAI::OutOfPlay(player) || (player && _portals.Inside(player->GetGUID()));
        }

        // ---- the fight ----

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;     // evading

            _heat.Update(diff);
            _portals.Update(me, diff);
            HitTank();
            UpdateFixate(diff);

            LoopStep const step = _loop.Update(diff);
            if (step.fill)
                Fill();

            if (step.land)
                Land();

            if (step.curse)
                Curse();

            if (step.orb)
                ThrowOrb();

            if (step.deal)
                Deal("second");

            if (step.counter)
                Counterspell();

            if (step.lock)
                Lock();

            if (step.cast)
                BeginCast();

            if (step.swing)
                Swing();

            if (step.pulse)
                Pulse();

            if (step.ward)
                Ward();

            SendBots();
            if (!_f.casting && !_f.stepping)
                DoMeleeAttackIfReady();
        }

    private:
        struct BotRun
        {
            ObjectGuid guid;
            uint32 end = 0;
        };

        struct Fight
        {
            bool gatesUp = false;
            uint32 deal = 0;
            Pairs pairs = kDeals[0];
            // the long cast
            bool casting = false;
            bool stepping = false;              // from its end until he lands
            uint32 stream = 0;                  // the pair the stream is in
            uint32 way = 0;                     // the pair that is cold in the end
            std::vector<BotRun> runs;
            std::vector<MechanicHandle> soaks;
            ObjectGuid beam;
            // the landing
            ObjectGuid fixed;
            uint32 fixateMs = 0;
            Position landed;
            bool tankDue = false;
            bool countering = false;
            // counters
            uint32 casts = 0;
            uint32 filled = 0;
            uint32 struck = 0;
            uint32 through = 0;
            uint32 late = 0;
            uint32 orbs = 0;
            uint32 met = 0;
            uint32 curses = 0;
            uint32 bursts = 0;
            uint32 locked = 0;
            uint32 noTank = 0;
        };

        void Fire(char const* mechanic, std::string const& detail = {}) const
        {
            LogFiring(me, kKey, mechanic, FightMs(), detail);
        }

        std::string Counters() const
        {
            return Acore::StringFormat("casts={} filled={} struck={} through={} botslate={} orbs={} met={} curses={} "
                "bursts={} locked={} notank={}", _f.casts, _f.filled, _f.struck, _f.through, _f.late, _f.orbs, _f.met,
                _f.curses, _f.bursts, _f.locked, _f.noTank);
        }

        // The brand of Koro Inspires him near a standard, and a percent hit does not read the aura (rule 3).
        float Scaled(float pct) const
        {
            return me->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE) ? pct * (1.f + Tune::kInspiredPct / 100.f) : pct;
        }

        void Hit(GuidSet const& players, float pct, uint32 spell, uint32 tag, bool weakened = false)
        {
            if (players.empty())
                return;

            DungeonKit::RegistryHitSpec hit;
            hit.pct = Scaled(pct);
            hit.tankPct = hit.pct;
            hit.school = kArcane;
            hit.spellId = spell;
            hit.weakened = weakened;
            hit.tag = tag;
            DungeonKit::RegistryHit(me, players, hit);
        }

        // Everyone in the fight who is not in transit: the room's edge is no shelter.
        std::vector<Player*> InTheRoom() const
        {
            std::vector<Player*> out = MoltenCoreKit::LivingPlayers(me, kRaidYd);
            std::erase_if(out, [this](Player const* p)
            {
                return _portals.Inside(p->GetGUID()) || (McRaidBossAI::OutOfPlay(p) && !me->IsInCombatWith(p));
            });
            return out;
        }

        GuidSet GuidsInTheRoom() const
        {
            GuidSet out;
            for (Player const* p : InTheRoom())
                out.insert(p->GetGUID());

            return out;
        }

        // Every end path, and the reset.
        void TakeDown()
        {
            _portals.Clear(me);
            StopBeam();
            DropSoaks();
            LetGo();
            if (_f.casting || _f.stepping || _f.countering)
                me->InterruptNonMeleeSpells(false);

            me->SetControlled(false, UNIT_STATE_ROOT);
            me->RemoveAurasDueToSpell(SPELL_GROUNDING);
            _f = Fight();
            _heat.Reset();
            _loop.Start(false);
        }

        // ---- N1: the portals ----

        void OpenGates()
        {
            MoltenCoreKit::PortalSpec spec;
            spec.entry = NPC_GATE;
            spec.scale = Tune::kGateScale;
            spec.useYd = Tune::kUseYd;
            spec.exitYd = Tune::kExitYd;
            spec.parkSpell = SPELL_TRANSIT;
            spec.shelterSpell = SPELL_SHELTER;
            spec.gateLook = SPELL_GATE_LOOK;
            spec.onEnter = [this](Player* p, uint32 from, uint32 to) { return GoesIn(p, from, to); };
            spec.onExit = [this](std::vector<ObjectGuid> const& players, uint32 to) { ComesOut(players, to); };
            _portals.Configure(std::move(spec));

            _f.gatesUp = true;
            for (Vec2 const& corner : kCorners)
            {
                float z = kFloorZ;
                me->UpdateGroundPositionZ(corner.x, corner.y, z);
                Position at(corner.x, corner.y, z, 0.f);
                at.SetOrientation(at.GetAbsoluteAngle(kSquareCenter.x, kSquareCenter.y));
                _f.gatesUp = _portals.Open(me, at) != MoltenCoreKit::kNoPortal && _f.gatesUp;
            }
            _f.deal = urand(0, uint32(kDeals.size()) - 1);
            Deal("pull");
        }

        void Deal(char const* why)
        {
            if (!_f.gatesUp)
            {
                Fire("deal", "refused: a portal is missing, so there is no long cast");
                return;
            }

            _f.deal = NextDeal(_f.deal, urand(0, 1));
            _f.pairs = kDeals[_f.deal];
            _portals.Link(me, _f.pairs[0][0], _f.pairs[0][1], MoltenCoreKit::kDisplayPortalBlue);
            _portals.Link(me, _f.pairs[1][0], _f.pairs[1][1], MoltenCoreKit::kDisplayPortalGold);
            Fire("deal", Acore::StringFormat("why={} blue={}{} gold={}{}", why, _f.pairs[0][0], _f.pairs[0][1],
                _f.pairs[1][0], _f.pairs[1][1]));
        }

        MoltenCoreKit::PortalVerdict GoesIn(Player* player, uint32 from, uint32 to)
        {
            GuidSet const one{ player->GetGUID() };
            ++_f.through;
            if (_f.casting)
            {
                bool const hot = PairOf(_f.pairs, from) == _f.stream;
                if (hot)
                    Strike(one, "entered");

                return { MoltenCoreKit::kHeldInTransit, hot };
            }

            if (!_heat.Hot(from, to))
                return {};

            // It meets the orb inside: the hit, then out, and the burst spares them.
            ++_f.met;
            Hit(one, Tune::kOrbPct, SPELL_ORB_HIT, TAG_ORB_MET, true);
            me->CastSpell(player, SPELL_ORB_MET, true);
            Fire("orb-met", Acore::StringFormat("player={}", player->GetName()));
            return { Tune::kMeetMs, true };
        }

        // H2. One burst a wave and end, however many cursed came out there: they share a spot, and a burst each would
        // be one hit stacked. The cursed are spared, or the design's own answer would kill them.
        void ComesOut(std::vector<ObjectGuid> const& players, uint32 to)
        {
            if (!Heroic())
                return;

            uint32 cursed = 0;
            for (ObjectGuid const& guid : players)
                if (Player const* p = ObjectAccessor::GetPlayer(*me, guid))
                    cursed += p->HasAura(SPELL_CURSE);

            if (!cursed)
                return;

            ++_f.bursts;
            BossMechanics::Eligibility others;
            others.excludeAuras = { SPELL_CURSE, SPELL_TRANSIT };
            float const pct = Scaled(Tune::kCurseBurstPct);
            Mechanic::Circle(me, BossMechanics::Anchor(_portals.At(to)), Tune::kCurseBurstRadius,
                Ms(Tune::kCurseBurstWarnMs)).Damage(pct).TankDamage(pct).School(kArcane).Spell(SPELL_CURSE_BURST)
                .Eligible(others).Color(BossMechanics::Color::Purple).Tag(TAG_CURSE_BURST)
                .OnResolve([this](BossMechanics::ResolveResult const& r)
                {
                    Fire("curse-burst", Acore::StringFormat("hits={}", r.hits.size()));
                });
            Fire("curse-out", Acore::StringFormat("end={} cursed={} clean={}", to, cursed, players.size() - cursed));
        }

        // ---- N2, N3, H1: the long cast ----

        void BeginCast()
        {
            if (!_f.gatesUp || _f.casting)
                return;

            LetGo();
            _f.casting = true;
            ++_f.casts;
            _f.stream = urand(0, 1);
            _f.way = Heroic() ? _f.stream : 1 - _f.stream;
            me->StopMoving();
            me->SetControlled(true, UNIT_STATE_ROOT);
            DungeonKit::CastBar(me, SPELL_EXPLOSION_CAST, nullptr, EMOTE_EXPLOSION);
            Talk(EMOTE_TORRENT);
            Pour();
            NameEnds();
            Fire("cast", Acore::StringFormat("stream={} into={}{} way={}{} bots={}", _f.stream ? "gold" : "blue",
                _f.pairs[_f.stream][0], _f.pairs[_f.stream][1], _f.pairs[_f.way][0], _f.pairs[_f.way][1],
                _f.runs.size()));
        }

        // The stream goes into one end of the pair it is in. A stalker channels it: a caster cannot do both.
        void Pour()
        {
            Creature* beam = _f.beam ? ObjectAccessor::GetCreature(*me, _f.beam) : nullptr;
            if (!beam)
            {
                beam = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, me->GetPosition(), TEMPSUMMON_TIMED_DESPAWN,
                    Tune::kCastMs + 1000);
                if (!beam)
                    return;

                beam->SetReactState(REACT_PASSIVE);
                _f.beam = beam->GetGUID();
            }

            beam->InterruptNonMeleeSpells(false);
            if (Creature* gate = _portals.Body(me, _f.pairs[_f.stream][urand(0, 1)]))
                beam->CastSpell(gate, SPELL_BEAM, true);
        }

        void StopBeam()
        {
            if (Creature* beam = _f.beam ? ObjectAccessor::GetCreature(*me, _f.beam) : nullptr)
                beam->DespawnOrUnsummon();

            _f.beam.Clear();
        }

        void Swing()
        {
            if (!_f.casting)
                return;

            _f.stream = 1 - _f.stream;
            Talk(EMOTE_SWING);
            Pour();
            GuidSet const caught = _portals.HeldIn(_f.pairs[_f.stream][0]);
            Fire("swing", Acore::StringFormat("stream={} caught={}", _f.stream ? "gold" : "blue", caught.size()));
            if (caught.empty())
                return;

            _portals.Expose(me, caught);
            Strike(caught, "swing");
        }

        void Strike(GuidSet const& players, char const* why)
        {
            _f.struck += uint32(players.size());
            Hit(players, ExplosionPct(Heroic()), SPELL_TORRENT_HIT, TAG_TORRENT);
            Fire("torrent", Acore::StringFormat("why={} hit={}", why, players.size()));
        }

        // The room fills; then everyone in transit comes out, and he is on his way.
        void Fill()
        {
            if (!_f.casting)
                return;

            uint32 late = 0;
            for (BotRun const& run : _f.runs)
                if (Player const* bot = ObjectAccessor::GetPlayer(*me, run.guid))
                    late += bot->IsAlive() && !_portals.Inside(run.guid);

            GuidSet const room = GuidsInTheRoom();
            _f.filled += uint32(room.size());
            _f.late += late;
            Hit(room, ExplosionPct(Heroic()), SPELL_EXPLOSION_HIT, TAG_EXPLOSION);
            Fire("fill", Acore::StringFormat("hit={} through={} botslate={}", room.size(), _portals.Held().size(),
                late));

            _f.casting = false;
            _f.stepping = true;
            StopBeam();
            DropSoaks();
            _portals.Release(me);
            Talk(EMOTE_GATE);
        }

        // ---- the bots' way out ----

        void NameEnds()
        {
            std::array<uint32, 2> const ends = _f.pairs[_f.way];
            std::vector<Player*> bots;
            std::vector<Runner> runners;
            for (Player* p : InTheRoom())
            {
                if (!IsBotPlayer(p))
                    continue;

                Runner r;
                r.duty = p->HasTankSpec() || p == me->GetVictim() ? Duty::Tank
                    : p->HasHealSpec() ? Duty::Healer : Duty::Damage;
                r.cursed = p->HasAura(SPELL_CURSE);
                for (std::size_t i = 0; i < ends.size(); ++i)
                {
                    Position const at = _portals.At(ends[i]);
                    r.yd[i] = p->GetExactDist2d(&at);
                }
                bots.push_back(p);
                runners.push_back(r);
            }

            std::vector<uint8> const taken = AssignEnds(runners, Heroic());
            std::array<GuidSet, 2> who;
            _f.runs.clear();
            for (std::size_t i = 0; i < bots.size(); ++i)
            {
                who[taken[i]].insert(bots[i]->GetGUID());
                _f.runs.push_back({ bots[i]->GetGUID(), ends[taken[i]] });
            }

            // From the first moment of the cast on heroic too, where the pair is still hot: they gather there and the
            // script sends them in after the swing (SendBots), so nobody has to run 50 yd in the last 4 s.
            for (std::size_t i = 0; i < ends.size(); ++i)
            {
                if (who[i].empty())
                    continue;

                BossMechanics::Eligibility named;
                named.carriers = who[i];
                MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(_portals.At(ends[i])), Tune::kBotEnterYd,
                    uint8(std::min<std::size_t>(who[i].size(), 40)), Ms(Tune::kCastMs));
                ref.Eligible(named).MissedSoak(BossMechanics::MissedSoakMode::Never).MustMeet().NoTelegraph()
                    .Within(FloorBounds(kSlot)).Tag(TAG_WAY_OUT);
                _f.soaks.push_back(ref.Handle());
            }
        }

        void DropSoaks()
        {
            for (MechanicHandle const& soak : _f.soaks)
                Mechanic::Cancel(me, soak);

            _f.soaks.clear();
            _f.runs.clear();
        }

        void SendBots()
        {
            if (!_f.casting || _f.stream == _f.way
                || (Heroic() && _loop.Ms() < Tune::kSwingAtMs + Tune::kBotAfterSwingMs))
                return;

            for (BotRun const& run : _f.runs)
            {
                Player* bot = ObjectAccessor::GetPlayer(*me, run.guid);
                if (!bot || _portals.Inside(run.guid))
                    continue;

                Position const at = _portals.At(run.end);
                if (bot->GetExactDist2d(&at) <= Tune::kBotEnterYd)
                    _portals.Enter(me, bot, run.end);
            }
        }

        // ---- N5: the step and the landing ----

        void Land()
        {
            if (!_f.stepping)
                return;

            _f.stepping = false;
            me->SetControlled(false, UNIT_STATE_ROOT);
            uint32 const to = _f.pairs[_f.way][urand(0, 1)];
            Position const gate = _portals.At(to);
            float const in = gate.GetAbsoluteAngle(kSquareCenter.x, kSquareCenter.y);
            float const x = gate.GetPositionX() + std::cos(in) * kLandInYd;
            float const y = gate.GetPositionY() + std::sin(in) * kLandInYd;
            float z = gate.GetPositionZ();
            me->UpdateGroundPositionZ(x, y, z);
            DoCastSelf(SPELL_GATE_LOOK, true);
            me->NearTeleportTo(x, y, z, in);
            DoCastSelf(SPELL_GATE_LOOK, true);
            _f.landed.Relocate(x, y, z, in);

            Player* target = Nearest();
            if (target)
            {
                me->GetThreatMgr().AddThreat(target, 1.f, nullptr, true, true);
                me->GetThreatMgr().FixateTarget(target);
                AttackStart(target);
                _f.fixed = target->GetGUID();
                _f.fixateMs = Tune::kFixateMs;
                _f.noTank += !target->HasTankSpec();
            }

            // Everyone but the one he is on steps off it; that one is hit all the same (HitTank).
            BossMechanics::Eligibility others;
            others.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
            others.excludeAuras = { SPELL_TRANSIT };
            Mechanic::Circle(me, BossMechanics::Anchor(_f.landed), Tune::kLandRadius, Ms(Tune::kLandWarnMs))
                .Damage(Scaled(Tune::kLandPct)).School(kArcane).Spell(SPELL_LAND_HIT).Eligible(others)
                .Color(BossMechanics::Color::Purple).Tag(TAG_LANDING)
                .OnResolve([this](BossMechanics::ResolveResult const& r)
                {
                    _f.tankDue = true;
                    Fire("landing-burst", Acore::StringFormat("hits={}", r.hits.size()));
                });
            Fire("land", Acore::StringFormat("end={} on={} tank={}", to, target ? target->GetName() : "-",
                target && target->HasTankSpec() ? 1 : 0));
            Deal("landed");
        }

        Player* Nearest() const
        {
            std::vector<Player*> players = InTheRoom();
            std::erase_if(players, [this](Player const* p) { return OutOfPlay(p); });
            std::vector<Near> near;
            for (Player* p : players)
                near.push_back({ p->GetExactDist2d(&_f.landed), p->HasTankSpec() });

            std::size_t const at = PickNearest(near);
            return at < players.size() ? players[at] : nullptr;
        }

        void UpdateFixate(uint32 diff)
        {
            if (!_f.fixateMs)
                return;

            _f.fixateMs -= std::min(_f.fixateMs, diff);
            Player const* fixed = ObjectAccessor::GetPlayer(*me, _f.fixed);
            if (!_f.fixateMs || !fixed || OutOfPlay(fixed))
                LetGo();
        }

        // His threat table stands as it was: he goes back to whoever leads it.
        void LetGo()
        {
            if (_f.fixed)
                if (Unit const* fixed = me->GetThreatMgr().GetFixateTarget(); fixed && fixed->GetGUID() == _f.fixed)
                    me->GetThreatMgr().ClearFixate();

            _f.fixed.Clear();
            _f.fixateMs = 0;
        }

        // After the ring's own hit: a RegistryHit is never made inside the registry's update.
        void HitTank()
        {
            if (!_f.tankDue)
                return;

            _f.tankDue = false;
            DoCastSelf(SPELL_NOVA_LOOK, true);
            Player const* tank = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            if (tank && !_portals.Inside(tank->GetGUID()) && tank->GetExactDist2d(&_f.landed) <= Tune::kLandRadius)
                Hit({ tank->GetGUID() }, Tune::kLandPct, SPELL_LAND_HIT, TAG_LANDING_TANK);
        }

        // ---- the rest of the loop ----

        // N4. The way out is fixed at the throw, whatever is dealt while it is inside.
        void ThrowOrb()
        {
            if (!_f.gatesUp || _f.casting || _heat.OrbInside())
                return;

            uint32 const in = urand(0, uint32(kGates) - 1);
            uint32 const out = PartnerOf(_f.pairs, in);
            ++_f.orbs;
            _heat.Orb(in, out);
            Talk(EMOTE_ORB);
            if (Creature* gate = _portals.Body(me, in))
                me->CastSpell(gate, SPELL_ORB_FLIGHT, true);

            BossMechanics::Eligibility who;
            who.excludeAuras = { SPELL_ORB_MET, SPELL_TRANSIT };
            float const pct = Scaled(Tune::kOrbPct);
            Mechanic::Circle(me, BossMechanics::Anchor(_portals.At(out)), Tune::kOrbRadius, Ms(Tune::kOrbMs))
                .Damage(pct).TankDamage(pct).School(kArcane).Spell(SPELL_ORB_HIT).Weakened().Eligible(who)
                .Color(BossMechanics::Color::Purple).Tag(TAG_ORB)
                .OnResolve([this](BossMechanics::ResolveResult const& r)
                {
                    Fire("orb-burst", Acore::StringFormat("hits={}", r.hits.size()));
                });
            Fire("orb", Acore::StringFormat("in={} out={}", in, out));
        }

        void Curse()
        {
            DungeonKit::PickRule rule = RandomPlayerRule(me, kSlot);
            DungeonKit::ExcludeGuids(rule, _portals.Held());
            std::vector<Player*> const players = DungeonKit::PickPlayers(me, rule, Targets(Tune::kCursePer));
            for (Player* player : players)
                me->CastSpell(player, SPELL_CURSE, true);

            _f.curses += uint32(players.size());
            Fire("curse", Acore::StringFormat("targets={}", players.size()));
        }

        void Counterspell()
        {
            _f.countering = true;
            DungeonKit::CastBar(me, SPELL_COUNTER_CAST, nullptr, EMOTE_COUNTER);
            Mechanic::Quiet(me, GuidSet(), Ms(0), Ms(Tune::kCounterCastMs)).Tag(TAG_COUNTER);
            Fire("counterspell");
        }

        void Lock()
        {
            _f.countering = false;
            uint32 locked = 0;
            for (Player* player : InTheRoom())
            {
                if (!player->IsNonMeleeSpellCast(false, false, true))
                    continue;

                ++locked;
                me->CastSpell(player, SPELL_COUNTER_LOCK, true);
                // A cast the interrupt cannot take (no silence prevention) just stops.
                if (player->IsNonMeleeSpellCast(false, false, true))
                    player->InterruptNonMeleeSpells(false);
            }
            _f.locked += locked;
            Fire("lockout", Acore::StringFormat("caught={}", locked));
        }

        void Pulse()
        {
            GuidSet const room = GuidsInTheRoom();
            DoCastSelf(SPELL_NOVA_LOOK, true);
            Hit(room, Tune::kPulsePct, SPELL_PULSE_HIT, TAG_PULSE);
            Fire("pulse", Acore::StringFormat("hit={}", room.size()));
        }

        void Ward()
        {
            DoCastSelf(SPELL_GROUNDING, true);
            Fire("ward");
        }

        Fight _f;
        GateLoop _loop;
        HeatClock _heat;
        DungeonKit::ArenaGuard _arena;
        MoltenCoreKit::PortalPairs _portals;
    };

    // ---- .dbtest mc shazzrah ----

    boss_shazzrah_rework* Fighting(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_SHAZZRAH);
        if (!boss)
            return nullptr;

        boss_shazzrah_rework* ai = dynamic_cast<boss_shazzrah_rework*>(boss->AI());
        if (!ai || !ai->TestFight())
        {
            handler->SendErrorMessage("{}", ai ? "Shazzrah is not in a fight."
                : "Shazzrah is not running boss_shazzrah_rework (check the ScriptName).");
            return nullptr;
        }

        return ai;
    }

    template <void (boss_shazzrah_rework::*Call)()>
    bool HandleCall(ChatHandler* handler)
    {
        boss_shazzrah_rework* ai = Fighting(handler);
        if (!ai)
            return false;

        (ai->*Call)();
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleLoop(ChatHandler* handler)
    {
        boss_shazzrah_rework const* ai = Fighting(handler);
        if (!ai)
            return false;

        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "loop", HandleLoop, SEC_GAMEMASTER, Console::No },
            { "cast", HandleCall<&boss_shazzrah_rework::TestCast>, SEC_GAMEMASTER, Console::No },
            { "deal", HandleCall<&boss_shazzrah_rework::TestDeal>, SEC_GAMEMASTER, Console::No },
            { "orb", HandleCall<&boss_shazzrah_rework::TestOrb>, SEC_GAMEMASTER, Console::No },
            { "curse", HandleCall<&boss_shazzrah_rework::TestCurse>, SEC_GAMEMASTER, Console::No },
            { "quiet", HandleCall<&boss_shazzrah_rework::TestCounter>, SEC_GAMEMASTER, Console::No },
            { "ward", HandleCall<&boss_shazzrah_rework::TestWard>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_shazzrah_rework()
{
    AddSC_mcore_portal_pairs();
    RegisterDungeonReworkCreatureAI(boss_shazzrah_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
