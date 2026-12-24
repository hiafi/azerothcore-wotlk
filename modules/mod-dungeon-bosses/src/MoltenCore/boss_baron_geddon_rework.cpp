/*
 * mod-dungeon-bosses, Molten Core D6: Baron Geddon (12056; docs/dungeons/molten-core-baron-geddon-rework.md; HANDOFF
 * 3.6, 3.7, 3.12, section 7 #15, #20, #22, #26). Numbers and rules in GeddonLogic.h, data in apps/dbc-tools
 * source/npcs/molten_core/geddon.py, texts and the end of his patrol in rev_geddon_molten_core.sql. McRaidBossAI
 * (MoltenCoreKit.h) does the health per player, the pull, evade and kill lines, the reset, the carried brands and the
 * embers.
 *
 *   N1  Living Bomb: 8 s, then 60% within 15 yd, 30% to its carrier (thrown up), 5% to the raid (2.5% from 30
 *       players on).
 *   N2  It jumps to the nearest player within 40 yd who is not Scorched (20 s) and not his tank; with nobody in reach
 *       to a random one, where it explodes 3 s later.
 *   N3  Another bomb per 20 players every 75 s, each on its own second.
 *   N4  Ignite: 1 per 5 players every 30 s, 3% of health and mana every 2 s for 20 s, Magic.
 *   N5  Seared: 8% more Fire taken a melee hit, 15 s; the tanks trade at 5.
 *   N6  Armageddon: at no health he stands 8 s, then 100% within 30 yd, and dies. The bombs go on until then.
 *   N7  Inferno: 0:20 of every 30 s he stands 8 s and pulses 5 to 50% within 20 yd.
 *   H7  Whoever an Explosion hits becomes a bomb that does not jump.   H8  Lava Wave: a third of the room floods.
 *
 * The walk: when Shazzrah is dead he walks down to that room once, by himself (UpdateIdle), cannot be attacked until he
 * is there, and stays: the walk is saved with the instance. He can be fought on his shelf before that.
 *
 * Bots: each bomb is a line of two spots 18 yd apart (Plan). A bot that carries holds one, a bot the script names
 * waits on the other (a Soak nobody sees), every other bot stays 20 to 22 yd off the carrier, so the nearest is the
 * named one. Spots keep to dry floor, out of Inferno and away from the other lines.
 *
 * Mirrored stock code (AGENTS.md credit rule): the kit (Living Bomb, Inferno's rising pulses under a root, Ignite Mana,
 * Armageddon at the end of his health) follows src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/
 * boss_baron_geddon.cpp (untouched): Andrew, Andrius Peleckas, Francesco Borzi, Grimdhex, Jelle Meeus, Kargatum,
 * Kitzunu, Maelthyr, Nefertumm, Winfidonarleyan, Yehonal, ZhengPeiRu21 and one more, named in the D6 report.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "BrandsLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitLanes.h"
#include "GeddonLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreKitIds.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McGeddon;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;

    uint8 constexpr kFire = SPELL_SCHOOL_FIRE;
    float constexpr kRaidYd = 100.f;            // as far as a resolve spell reaches
    uint32 constexpr kIdlePollMs = 500;
    char constexpr kKey[] = "geddon";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    struct boss_baron_geddon_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_baron_geddon_rework(Creature* creature) : McRaidBossAI(creature, kSlot) { }

        // ---- `.dbtest mc geddon` ----

        bool TestFight() const { return InFight(); }
        void TestBomb() { LightFuse(FightMs(), true); }
        void TestIgnite() { Ignite(); }
        void TestInferno() { StartInferno(FightMs()); }
        void TestWave() { StartWave(FightMs()); }

        void TestMistake()
        {
            if (Player* player = RandomPlayer(me, _room))
                Mistake(player);
        }

        void TestArmageddon()
        {
            uint32 lethal = me->GetHealth();
            Unit::DealDamage(me, me, lethal);
        }

        // Out of a fight, whether Shazzrah is dead or not.
        bool TestWalk()
        {
            if (InFight() || !me->IsAlive() || _walking || _settled)
                return false;

            BeginWalk();
            return true;
        }

        std::string TestState() const
        {
            return Acore::StringFormat("t={} room={} walking={} settled={} bombs={} mistakes={} lines={} inferno={} "
                "lava={} ending={}", InFight() ? FightMs() / 1000 : 0, kBossKeys[_room], _walking ? 1 : 0,
                _settled ? 1 : 0, _bombs.Count(), _mistakes.Count(), _f.lines.size(), _f.inferno ? 1 : 0,
                _f.lava ? int32(_f.sector) : -1, _f.ending ? 1 : 0);
        }

        // ---- the frame's hooks ----

        void OnReset() override
        {
            _arena.Reset();
            TakeDown();
            _hold.Reset();
            // Nobody may be near his shelf when Shazzrah dies: he has to be awake to walk.
            if (!_settled && me->IsAlive())
                me->setActive(true);
        }

        void OnPull(Unit* /*who*/) override
        {
            TakeDown();
            _hold.Reset();
            _calmMs = 0;
            me->SetReactState(REACT_AGGRESSIVE);
            _room = RoomSlot(ArenaFor(SLOT_SHAZZRAH).Contains(DungeonKit::PlaneOf(me), me->GetPositionZ()));
            _floor = ArenaFor(_room);
            _arena.Configure(_floor, LeashOptions(kKey));

            BossMechanics::EncounterOptions options;
            options.bossStateId = kSlot;
            Mechanic::BeginEncounter(me, options);

            BossMechanics::Descriptor d;
            d.dispels.emplace_back(uint32(SPELL_IGNITE), uint8(1));
            d.tauntSwaps.emplace_back(uint32(NPC_BARON_GEDDON), uint32(SPELL_SEARED), uint8(Tune::kSearedSwapAt));
            Mechanic::Describe(me, std::move(d));

            _arena.Engage(me);
            Fire("room", Acore::StringFormat("at={} bombs={}", kBossKeys[_room], Targets(Tune::kBombPer)));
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
            return summon && summon->GetEntry() != MoltenCoreKit::NPC_KIT_STALKER;
        }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            for (uint32 const spell : { SPELL_BOMB, SPELL_SCORCHED, SPELL_IGNITE, SPELL_SEARED })
                spells.push_back(spell);
        }

        // ---- the brands ----

        bool BrandBusy(uint32 /*brand*/) const override
        {
            return _f.zero || MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGeddon, FightMs())
                || MoltenCoreKit::EndingSoon(_bombs.LeftMs());
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_BOMB }; }

        // His slot's room is the shelf; the fight's is the one he was pulled in.
        bool OutOfPlay(Player const* player) const override
        {
            return player && !_floor.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ());
        }

        // ---- damage hooks: both only note (rule 11) ----

        void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
        {
            McRaidBossAI::DamageTaken(attacker, damage, type, mask);
            if (InFight())
                _hold.Intercept(me, attacker, damage, [this] { _f.zero = true; });
        }

        void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
        {
            McRaidBossAI::DamageDealt(victim, damage, type, mask);
            if (InFight() && damage && type == DIRECT_DAMAGE && (mask & SPELL_SCHOOL_MASK_FIRE) && victim
                && victim->IsPlayer())
                _f.seared.push_back(victim->GetGUID());
        }

        // ---- the fight ----

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;     // evading

            uint32 const now = FightMs();
            uint32 const before = std::min(_f.clockMs, now);
            _f.clockMs = now;
            if (_f.burst || (_f.ending && now >= _f.endMs + 1000))
            {
                DoCastSelf(SPELL_ARMAGEDDON_LOOK, true);
                _hold.LetDie(me);
                return;
            }

            Sear();
            _bombs.Update(me, diff);
            _mistakes.Update(me, diff);
            Explosions(now);
            if (_f.zero && !_f.ending)
                Armageddon(now);

            if (!_f.ending)
            {
                std::vector<NewBomb> const fresh = NewBombs(before, now, Targets(Tune::kBombPer),
                    WaveStep(Held()));
                for (NewBomb const& bomb : fresh)
                    LightFuse(now, !bomb.index);

                if (Strikes(before, now, Tune::kIgniteAtMs, Tune::kLoopMs))
                    Ignite();

                if (Heroic() && Strikes(before, now, Tune::kWaveAtMs, Tune::kLoopMs))
                    StartWave(now);

                if (Strikes(before, now, Tune::kInfernoAtMs, Tune::kLoopMs))
                    StartInferno(now);
            }

            UpdateInferno(now);
            UpdateWave(now);
            UpdateLines(now);
            if (!_f.inferno && !_f.ending)
                DoMeleeAttackIfReady();
        }

        void UpdateIdle(uint32 diff) override
        {
            if (!me->IsAlive() || me->IsInEvadeMode() || InFight())
                return;

            if (_walking)
            {
                _walkMs += diff;
                if (_walkMs >= Tune::kWalkMaxMs)
                    Settle("late");
                else
                    _walk.Update(me, diff);
                return;
            }

            if (_calmMs)
            {
                _calmMs -= std::min(_calmMs, diff);
                if (!_calmMs)
                    me->SetReactState(REACT_AGGRESSIVE);
            }

            _idleMs += diff;
            if (_settled || _idleMs < kIdlePollMs)
                return;

            _idleMs = 0;
            InstanceScript const* mc = McInstance(me);
            if (GeddonWalked(mc))
                Settle("loaded");
            else if (SlotState(mc, SLOT_SHAZZRAH) == DungeonKit::State::Done)
                BeginWalk();
        }

    private:
        // A bomb that jumps, and the two spots of its line.
        struct Line
        {
            uint32 id = 0;
            uint32 dueMs = 0;
            ObjectGuid carrier;
            Position last;                      // where the carrier was seen last (they may leave the map)
            Vec2 hold;                          // where they stand, or will
            std::optional<Vec2> before;         // the spot the bomb came from
            std::optional<Vec2> pad;            // the catch marker
            ObjectGuid catcher;
            uint32 plannedMs = 0;
            std::vector<MechanicHandle> marks;
        };

        struct Blast
        {
            ObjectGuid carrier;
            Position at;
            std::vector<ObjectGuid> hits;
            bool mistake = false;
            bool lost = false;                  // the carrier died or left: no Explosion
        };

        struct LavaTile
        {
            Tile tile;
            uint32 atMs = 0;
        };

        struct Fight
        {
            uint32 clockMs = 0;
            uint32 nextId = 0;
            std::vector<Line> lines;
            std::vector<Blast> blasts;
            std::vector<ObjectGuid> seared;
            // Inferno
            bool inferno = false;
            uint32 infernoMs = 0;
            uint32 pulses = 0;
            MechanicHandle circle;
            // Lava Wave
            uint32 sector = kNoSector;
            std::optional<Sector> lava;
            uint32 floodMs = 0;
            bool flooded = false;
            std::vector<LavaTile> tiles;
            // Armageddon
            bool zero = false;
            bool ending = false;
            bool burst = false;
            uint32 endMs = 0;
            // counters
            uint32 lit = 0;
            uint32 blastCount = 0;
            uint32 hit = 0;
            uint32 caught = 0;
            uint32 jumps = 0;
            uint32 stray = 0;
            uint32 mistakes = 0;
            uint32 ignites = 0;
            uint32 infernos = 0;
            uint32 infernoHits = 0;
            uint32 waves = 0;
            uint32 lavaHits = 0;
            uint32 noPad = 0;
            uint32 topSeared = 0;
        };

        void Fire(char const* mechanic, std::string const& detail = {}) const
        {
            LogFiring(me, kKey, mechanic, FightMs(), detail);
        }

        std::string Counters() const
        {
            return Acore::StringFormat("room={} lit={} explosions={} hit={} jumps={} caught={} astray={} nopad={} "
                "mistakes={} ignites={} infernos={} infernohits={} waves={} lavahits={} seared={}", kBossKeys[_room],
                _f.lit, _f.blastCount, _f.hit, _f.jumps, _f.caught, _f.stray, _f.noPad, _f.mistakes, _f.ignites,
                _f.infernos, _f.infernoHits, _f.waves, _f.lavaHits, _f.topSeared);
        }

        // The brand of Koro Inspires him near a standard, and a percent hit does not read the aura (rule 3).
        float Scaled(float pct) const
        {
            return me->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE) ? pct * (1.f + Tune::kInspiredPct / 100.f) : pct;
        }

        void Hit(GuidSet const& players, float pct, uint32 spell, uint32 tag)
        {
            if (players.empty())
                return;

            DungeonKit::RegistryHitSpec hit;
            hit.pct = Scaled(pct);
            hit.tankPct = hit.pct;
            hit.school = kFire;
            hit.spellId = spell;
            hit.weakened = false;
            hit.tag = tag;
            DungeonKit::RegistryHit(me, players, hit);
        }

        // Everyone in the fight, whom an edge of the room does not save.
        std::vector<Player*> Raid(float yd = kRaidYd) const
        {
            std::vector<Player*> out = MoltenCoreKit::LivingPlayers(me, yd);
            std::erase_if(out, [this](Player const* p) { return OutOfPlay(p) && !me->IsInCombatWith(p); });
            return out;
        }

        Player* Find(ObjectGuid guid) const
        {
            return guid ? ObjectAccessor::GetPlayer(*me, guid) : nullptr;
        }

        bool Carries(Player const* player) const
        {
            return _bombs.Carries(player->GetGUID()) || _mistakes.Carries(player->GetGUID());
        }

        Position OnFloor(Vec2 at) const
        {
            // His shelf slopes, and rock hangs 6 to 15 yd over its ends. The map is asked and not he: GetMapHeight adds
            // his own 8 yd of height to where the search starts.
            constexpr float kUpYd = 6.f;
            float const z = me->GetMap()->GetHeight(me->GetPhaseMask(), at.x, at.y, me->GetPositionZ() + kUpYd);
            return Position(at.x, at.y, z > INVALID_HEIGHT ? z : me->GetPositionZ(), 0.f);
        }

        // Every end path, and the reset.
        void TakeDown()
        {
            for (Line& line : _f.lines)
                Unmark(line);
            _bombs.Clear(me);
            _mistakes.Clear(me);
            if (_f.circle)
                Mechanic::Cancel(me, _f.circle);
            if (_f.ending)
                me->InterruptNonMeleeSpells(false);
            if (_f.ending || _f.inferno)
                me->SetControlled(false, UNIT_STATE_ROOT);
            me->RemoveAurasDueToSpell(SPELL_INFERNO);
            _f = Fight();
        }

        // ---- N1 to N3: the bombs ----

        MoltenCoreKit::BombSpec Bomb(uint32 fuseMs, bool mistake)
        {
            MoltenCoreKit::BombSpec spec;
            spec.auraSpell = SPELL_BOMB;
            spec.fuseMs = fuseMs;
            spec.radius = Tune::kBombYd;
            spec.pct = Scaled(Tune::kBombPct);
            spec.carrierPct = Scaled(Tune::kBombSelfPct);
            spec.blastSpell = SPELL_BOMB_BLAST;
            spec.selfSpell = SPELL_BOMB_SELF;
            spec.tag = mistake ? TAG_MISTAKE : TAG_BOMB;
            return spec;
        }

        // Puts a bomb of `set` on `player`. What it does when it is over waits for Explosions().
        bool Arm(MoltenCoreKit::LivingBombs& set, Player* player, uint32 fuseMs, bool mistake)
        {
            MoltenCoreKit::BombSpec spec = Bomb(fuseMs, mistake);
            ObjectGuid const guid = player->GetGUID();
            spec.onBlast = [this, guid, mistake](Player* /*carrier*/, Position const& at,
                BossMechanics::ResolveResult const& r)
            {
                _f.blasts.push_back({ guid, at, r.hits, mistake, false });
            };
            spec.onLost = [this, mistake](ObjectGuid carrier)
            {
                _f.blasts.push_back({ carrier, {}, {}, mistake, true });
            };
            return set.Arm(me, player, std::move(spec));
        }

        std::vector<uint32> OtherDues(uint32 id) const
        {
            std::vector<uint32> out;
            for (Line const& line : _f.lines)
                if (line.id != id)
                    out.push_back(line.dueMs);
            return out;
        }

        std::vector<JumpCandidate> Candidates(std::vector<Player*> const& players, Position const& at,
            ObjectGuid old) const
        {
            std::vector<ObjectGuid> holders;
            for (Line const& line : _f.lines)
                holders.push_back(line.carrier);
            std::vector<JumpCandidate> out;
            for (Player const* p : players)
            {
                JumpCandidate c;
                c.yd = p->GetExactDist2d(&at);
                c.scorched = p->GetGUID() == old || p->HasAura(SPELL_SCORCHED);
                c.carries = HasBomb(p->GetGUID(), old, Carries(p), holders);
                c.hisTank = p == me->GetVictim();
                c.outOfPlay = OutOfPlay(p);
                out.push_back(c);
            }
            return out;
        }

        // N1, N3: a new bomb, on a random player.
        void LightFuse(uint32 now, bool say)
        {
            if (say)
                Talk(EMOTE_BOMB);
            std::vector<Player*> const players = Raid();
            std::optional<std::size_t> const who = PickStray(Candidates(players, me->GetPosition(), ObjectGuid::Empty),
                [](uint32 n) { return urand(0, n - 1); });
            if (!who)
            {
                Fire("bomb", "nobody can carry it");
                return;
            }
            Line line;
            line.id = ++_f.nextId;
            line.dueMs = FreeSecond(now + Tune::kFuseMs, OtherDues(line.id));
            _f.lines.push_back(line);
            ++_f.lit;
            Fire("bomb", Acore::StringFormat("id={} on={} up={}", line.id, players[*who]->GetName(), _f.lines.size()));
            Pass(line.id, players[*who], now, true);
        }

        Line* LineOf(uint32 id)
        {
            auto const it = std::find_if(_f.lines.begin(), _f.lines.end(), [id](Line const& l) { return l.id == id; });
            return it == _f.lines.end() ? nullptr : &*it;
        }

        // The line's bomb is `next`'s until its due time. `moves`: a bot takes it somewhere first.
        void Pass(uint32 id, Player* next, uint32 now, bool moves)
        {
            Line* line = LineOf(id);
            if (!line)
                return;
            // They were to catch another one: that line needs somebody else.
            uint32 orphan = 0;
            for (Line& other : _f.lines)
                if (other.id != id && other.catcher == next->GetGUID())
                    orphan = other.id;

            line->carrier = next->GetGUID();
            line->last = next->GetPosition();
            line->catcher.Clear();
            if (!Arm(_bombs, next, line->dueMs - now, false))
            {
                Fire("bomb", Acore::StringFormat("id={} refused", id));
                Unmark(*line);
                std::erase_if(_f.lines, [id](Line const& l) { return l.id == id; });
                return;
            }
            Plan(*line, now, moves);
            if (Line* other = orphan ? LineOf(orphan) : nullptr)
                Plan(*other, now, false);
        }

        void Explosions(uint32 now)
        {
            std::vector<Blast> const blasts = std::move(_f.blasts);
            _f.blasts.clear();
            ResolveBlasts(blasts, [this, now](Blast const& blast) { Jump(blast, now); }, [this](Blast const& blast)
            {
                ++_f.blastCount;
                uint32 hit = 0;
                for (ObjectGuid const& guid : blast.hits)
                    if (Player* player = Find(guid))
                    {
                        ++hit;
                        if (Heroic())
                            Mistake(player);
                    }
                _f.hit += hit;
                Player* carrier = Find(blast.carrier);
                Fire(blast.mistake ? "mistake-explosion" : "explosion", Acore::StringFormat("carrier={} hit={}",
                    carrier ? carrier->GetName() : "-", hit));
                if (carrier && carrier->IsAlive())
                {
                    carrier->CastSpell(carrier, SPELL_BOMB_LOOK, true);
                    carrier->KnockbackFrom(blast.at.GetPositionX(), blast.at.GetPositionY(), 0.f, Tune::kThrowSpeedZ);
                }
            });
        }

        // N2. The Explosion's hit on the raid, the burn on the old carrier, and the next one.
        void Jump(Blast const& blast, uint32 now)
        {
            auto const it = std::find_if(_f.lines.begin(), _f.lines.end(), [&blast](Line const& l)
            {
                return l.carrier == blast.carrier;
            });
            if (it == _f.lines.end())
                return;

            Line& line = *it;
            uint32 const id = line.id;
            Position const at = blast.lost ? line.last : blast.at;
            ObjectGuid const named = line.catcher;
            Player* old = Find(blast.carrier);
            Unmark(line);
            line.catcher.Clear();
            std::vector<Player*> const players = Raid();
            if (!blast.lost)
            {
                GuidSet all;
                for (Player const* p : players)
                    all.insert(p->GetGUID());
                Hit(all, BombRaidPct(Targets(Tune::kBombPer)), SPELL_BOMB_RAID, TAG_BOMB_RAID);
                if (old && old->IsAlive())
                    me->CastSpell(old, SPELL_SCORCHED, true);
            }

            std::vector<JumpCandidate> const pool = Candidates(players, at, blast.carrier);
            std::optional<std::size_t> to = PickNearest(pool);
            bool const reached = to.has_value();
            if (!reached)
                to = PickStray(pool, [](uint32 n) { return urand(0, n - 1); });
            if (!to)
            {
                Fire("jump", Acore::StringFormat("id={} nobody can carry it: it is out", id));
                std::erase_if(_f.lines, [id](Line const& l) { return l.id == id; });
                return;
            }

            Player* next = players[*to];
            ++_f.jumps;
            _f.caught += reached && next->GetGUID() == named;
            _f.stray += !reached;
            // Its own second goes on: from the time it was due, not from this update. A bomb out of a dead carrier's
            // hands keeps its fuse, 3 s at least.
            uint32 const least = now + Tune::kArrivalFuseMs;
            uint32 const wanted = blast.lost ? std::max(line.dueMs, least)
                : reached ? std::max(line.dueMs + Tune::kFuseMs, least)
                : std::max(line.dueMs + Tune::kArrivalFuseMs, least - 500);
            line.dueMs = FreeSecond(wanted, OtherDues(id));
            line.before = Vec2{ at.GetPositionX(), at.GetPositionY() };
            if (old && old->IsAlive() && old != next)
                old->CastSpell(next, SPELL_BOMB_JUMP, true);
            Fire("jump", Acore::StringFormat("id={} from={} to={} yd={:.0f} fuse={} why={}", id, old ? old->GetName()
                : "-", next->GetName(), pool[*to].yd, line.dueMs - now, blast.lost ? "carrier-lost"
                : !reached ? "astray" : next->GetGUID() == named ? "caught" : "nearest"));
            bool const wet = _f.lava && InSector(*_f.lava, DungeonKit::PlaneOf(next), 1.f);
            Pass(id, next, now, !reached || blast.lost || wet);
        }

        // H7: it lands on anyone, Scorched or a tank, but not on somebody who carries one already.
        void Mistake(Player* player)
        {
            if (!MoltenCoreKit::CountsAsPlayer(player) || Carries(player)
                || !Arm(_mistakes, player, Tune::kFuseMs, true))
                return;

            ++_f.mistakes;
            bool const tank = player == me->GetVictim();
            Fire("mistake", Acore::StringFormat("on={} tank={} up={}", player->GetName(), tank ? 1 : 0,
                _mistakes.Count()));
            if (tank)
                Mechanic::TauntSwapNow(me);
        }

        // ---- the bots' lines ----

        void Unmark(Line& line)
        {
            for (MechanicHandle const& h : line.marks)
                Mechanic::Cancel(me, h);
            line.marks.clear();
            line.pad.reset();
        }

        Floor FloorFor(uint32 id) const
        {
            Floor out;
            out.boss = DungeonKit::PlaneOf(me);
            out.lava = _f.lava;
            for (Line const& line : _f.lines)
                if (line.id != id)
                {
                    out.carriers.push_back(line.hold);
                    if (line.pad)
                        out.catches.push_back(*line.pad);
                }
            for (Player const* p : Raid())
                if (_mistakes.Carries(p->GetGUID()))
                    out.carriers.push_back(DungeonKit::PlaneOf(p));
            return out;
        }

        static Duty DutyOf(Player* player)
        {
            return player->HasHealSpec() ? Duty::Healer : player->HasTankSpec() ? Duty::OffTank
                : player->HasMeleeSpec() ? Duty::Melee : Duty::Ranged;
        }

        // Where the carrier holds, where the next one waits and who that is, until the bomb explodes. Only bots are
        // named and nothing is drawn: a player stands where they like, and the bomb takes the nearest.
        void Plan(Line& line, uint32 now, bool moves)
        {
            Unmark(line);
            line.catcher.Clear();
            line.plannedMs = now;
            Player* carrier = Find(line.carrier);
            if (!carrier || line.dueMs <= now + 500)
                return;

            uint32 const fuse = line.dueMs - now;
            Floor const floor = FloorFor(line.id);
            line.hold = DungeonKit::PlaneOf(carrier);
            bool const bot = IsBotPlayer(carrier);
            if (bot && moves)
                if (std::optional<Pad> const pad = CarryPad(_floor, floor, line.hold,
                    Tune::kBotSpeed * float(fuse > 1000 ? fuse - 1000 : 0) / 1000.f))
                    line.hold = pad->at;

            std::vector<Player*> bots;
            for (Player* p : Raid())
                if (IsBotPlayer(p) && !OutOfPlay(p))
                    bots.push_back(p);
            BossMechanics::SpotBounds const bounds = BoundsOf(_floor);
            if (bot)
            {
                std::unordered_map<ObjectGuid, Position> spot;
                spot.emplace(carrier->GetGUID(), OnFloor(line.hold));
                MechanicRef ref = Mechanic::Spot(me, spot, Ms(fuse), Tune::kHoldRadius);
                ref.NoTelegraph().Within(bounds).Tag(TAG_CARRY_SPOT);
                line.marks.push_back(ref.Handle());
            }

            std::optional<Pad> const pad = CatchPad(_floor, floor, line.hold, line.before);
            if (!pad)
            {
                ++_f.noPad;
                Fire("no-pad", Acore::StringFormat("id={}", line.id));
            }
            else
            {
                line.pad = pad->at;
                std::vector<CatchCandidate> all;
                for (Player* p : bots)
                {
                    CatchCandidate c;
                    c.duty = DutyOf(p);
                    if (Aura const* burn = p->GetAura(SPELL_SCORCHED))
                        c.scorchedMs = uint32(std::max(0, burn->GetDuration()));
                    c.busy = Carries(p) || Catches(p->GetGUID(), line.id);
                    c.hisTank = p == me->GetVictim();
                    c.yd = DungeonKit::Distance(DungeonKit::PlaneOf(p), pad->at);
                    all.push_back(c);
                }
                if (std::optional<std::size_t> const who = PickCatcher(all, fuse))
                {
                    line.catcher = bots[*who]->GetGUID();
                    BossMechanics::Eligibility named;
                    named.carriers = { line.catcher };
                    named.playersOnly = true;
                    MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(OnFloor(pad->at)), Tune::kCatchRadius, 1,
                        Ms(fuse));
                    ref.Eligible(named).MissedSoak(BossMechanics::MissedSoakMode::Never).MustMeet().NoTelegraph()
                        .Within(bounds).Tag(TAG_CATCH);
                    line.marks.push_back(ref.Handle());
                }
            }

            // Everyone else farther off than the one who waits. An empty list would mean every player.
            BossMechanics::Eligibility rest;
            rest.playersOnly = true;
            for (Player const* p : bots)
                if (p != carrier && p != me->GetVictim() && p->GetGUID() != line.catcher && !Carries(p)
                    && !Catches(p->GetGUID(), line.id))
                    rest.carriers.insert(p->GetGUID());
            if (rest.carriers.empty())
                return;
            float const wait = line.pad ? DungeonKit::Distance(line.hold, *line.pad) : Tune::kCatchYd;
            float const clear = std::max(_f.lines.size() > 2 ? Tune::kKeepClearTightYd : Tune::kKeepClearYd,
                wait + Tune::kCatchRadius);
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(OnFloor(line.hold)), clear, Ms(fuse));
            ref.Eligible(rest).NoTelegraph().Within(bounds).Tag(TAG_KEEP_CLEAR);
            line.marks.push_back(ref.Handle());
        }

        bool Catches(ObjectGuid guid, uint32 notId) const
        {
            return std::any_of(_f.lines.begin(), _f.lines.end(), [guid, notId](Line const& l)
            {
                return l.id != notId && l.catcher == guid;
            });
        }

        // A player who carries walks where they want, and a bot that was to catch can die: planned again.
        void UpdateLines(uint32 now)
        {
            for (Line& line : _f.lines)
            {
                Player* carrier = Find(line.carrier);
                if (!carrier || !carrier->IsAlive())
                    continue;

                line.last = carrier->GetPosition();
                if (line.dueMs < now + Tune::kReplanUntilMs || now < line.plannedMs + Tune::kReplanMs)
                    continue;

                bool const strays = !IsBotPlayer(carrier)
                    && DungeonKit::Distance(DungeonKit::PlaneOf(carrier), line.hold) > Tune::kStrayYd;
                Player const* catcher = Find(line.catcher);
                bool const gone = line.catcher && (!catcher || !catcher->IsAlive() || OutOfPlay(catcher)
                    || catcher == me->GetVictim() || Carries(catcher));
                if (strays || gone)
                    Plan(line, now, false);
            }
        }

        // ---- N4, N5 ----

        void Ignite()
        {
            DungeonKit::PickRule rule = RandomPlayerRule(me, _room);
            for (Player const* p : Raid())
                if (p->HasAura(SPELL_IGNITE))
                    rule.exclude.push_back(p->GetGUID().GetRawValue());
            std::vector<Player*> const players = DungeonKit::PickPlayers(me, rule, Targets(Tune::kIgnitePer));
            for (Player* player : players)
            {
                int32 const tick = int32(DungeonKit::RefFlatOn(me, player, Scaled(Tune::kIgnitePct)));
                me->CastCustomSpell(player, SPELL_IGNITE, &tick, nullptr, nullptr, true);
            }
            _f.ignites += uint32(players.size());
            Fire("ignite", Acore::StringFormat("targets={}", players.size()));
        }

        void Sear()
        {
            std::vector<ObjectGuid> const hits = std::move(_f.seared);
            _f.seared.clear();
            for (ObjectGuid const& guid : hits)
            {
                Player* tank = Find(guid);
                if (!tank || !tank->IsAlive())
                    continue;
                uint32 const stacks = DungeonKit::AddStacks(tank, SPELL_SEARED, 1, me, Tune::kSearedMax);
                _f.topSeared = std::max(_f.topSeared, stacks);
                Fire("seared", Acore::StringFormat("tank={} stacks={}", tank->GetName(), stacks));
            }
        }

        // ---- N7 ----

        void StartInferno(uint32 now)
        {
            if (_f.inferno || _f.ending)
                return;

            _f.inferno = true;
            _f.infernoMs = now;
            _f.pulses = 0;
            ++_f.infernos;
            me->StopMoving();
            me->SetControlled(true, UNIT_STATE_ROOT);
            DoCastSelf(SPELL_INFERNO, true);
            Talk(EMOTE_INFERNO);
            // The circle alone: the pulses grow, so the script lands them.
            _f.circle = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kInfernoYd, Ms(Tune::kInfernoTickMs))
                .Persistent(Ms(Tune::kInfernoMs - Tune::kInfernoTickMs), Ms(Tune::kInfernoTickMs))
                .Color(BossMechanics::Color::Orange).Within(BoundsOf(_floor)).Tag(TAG_INFERNO).Handle();
            Fire("inferno");
        }

        void UpdateInferno(uint32 now)
        {
            while (_f.inferno && now >= _f.infernoMs + (_f.pulses + 1) * Tune::kInfernoTickMs)
            {
                float const pct = kInfernoPct[_f.pulses];
                GuidSet near;
                for (Player const* p : Raid(Tune::kInfernoYd))
                    near.insert(p->GetGUID());
                DoCastSelf(SPELL_INFERNO_PULSE, true);
                Hit(near, pct, SPELL_INFERNO_HIT, TAG_INFERNO_HIT);
                _f.infernoHits += uint32(near.size());
                Fire("inferno-pulse", Acore::StringFormat("n={} pct={:.0f} hit={}", _f.pulses + 1, pct, near.size()));
                if (++_f.pulses >= kInfernoPct.size())
                    StopInferno();
            }
        }

        void StopInferno()
        {
            if (!_f.inferno)
                return;

            _f.inferno = false;
            Mechanic::Cancel(me, _f.circle);
            _f.circle = MechanicHandle();
            me->RemoveAurasDueToSpell(SPELL_INFERNO);
            me->SetControlled(false, UNIT_STATE_ROOT);
        }

        // ---- N6 ----

        void Armageddon(uint32 now)
        {
            StopInferno();
            _f.ending = true;
            _f.endMs = now + Tune::kArmageddonMs;
            me->StopMoving();
            me->SetControlled(true, UNIT_STATE_ROOT);
            DungeonKit::CastBar(me, SPELL_ARMAGEDDON, nullptr, EMOTE_SERVICE);
            float const pct = Scaled(Tune::kArmageddonPct);
            Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kArmageddonYd, Ms(Tune::kArmageddonMs)).Damage(pct)
                .TankDamage(pct).School(kFire).Spell(SPELL_ARMAGEDDON_HIT).Color(BossMechanics::Color::Red)
                .Within(BoundsOf(_floor)).Tag(TAG_ARMAGEDDON)
                .OnResolve([this](BossMechanics::ResolveResult const& r)
                {
                    _f.burst = true;
                    Fire("armageddon-burst", Acore::StringFormat("hits={}", r.hits.size()));
                });
            Fire("armageddon", Acore::StringFormat("bombs={}", _f.lines.size()));
        }

        // ---- H8 ----

        void StartWave(uint32 now)
        {
            if (_f.lava || _f.ending)
                return;

            _f.sector = NextSector(_f.sector, urand(0, 5));
            Sector const sector{ DungeonKit::PlaneOf(me), kSectorBearing[_f.sector] };
            _f.lava = sector;
            _f.floodMs = now + Tune::kWaveWarnMs;
            _f.flooded = false;
            _f.tiles.clear();
            for (Tile const& tile : TilesOf(sector, _floor))
                _f.tiles.push_back({ tile, _f.floodMs + tile.afterMs });
            ++_f.waves;
            Talk(EMOTE_WAVE);

            Position apex = me->GetPosition();
            apex.SetOrientation(sector.bearing);
            float const pct = Scaled(Tune::kWavePct);
            Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex), Tune::kWaveArcDeg,
                WaveLength(_floor, sector.apex)), Ms(Tune::kWaveWarnMs)).Persistent(Ms(Tune::kWaveFloodMs),
                Ms(Tune::kWaveTickMs)).Damage(pct).TankDamage(pct).School(kFire).Spell(SPELL_LAVA_HIT)
                .ZTolerance(Tune::kWaveZYd).Color(BossMechanics::Color::Orange).Within(BoundsOf(_floor)).Tag(TAG_LAVA)
                .OnHit([this](Unit* hit) { _f.lavaHits += hit && hit->IsPlayer(); });
            Fire("wave", Acore::StringFormat("sector={}", _f.sector));

            for (Line& line : _f.lines)
            {
                WaveMove const move = AfterWarning(sector, now, line.dueMs, line.hold, line.pad);
                if (move == WaveMove::None)
                    continue;
                if (line.before && InSector(sector, *line.before, 1.f))
                    line.before.reset();
                Plan(line, now, move == WaveMove::Both);
            }
        }

        void UpdateWave(uint32 now)
        {
            if (!_f.lava)
                return;

            if (!_f.flooded && now >= _f.floodMs)
            {
                _f.flooded = true;
                if (_f.inferno)                 // he stands anyway: he turns to what he floods
                    me->SetFacingTo(_f.lava->bearing);
                DoCastSelf(SPELL_WAVE_LOOK, true);
            }
            uint32 const over = _f.floodMs + Tune::kWaveFloodMs;
            for (LavaTile& tile : _f.tiles)
            {
                if (!tile.atMs || now < tile.atMs || now >= over)
                    continue;
                tile.atMs = 0;
                if (Creature* look = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, OnFloor(tile.tile.at),
                    TEMPSUMMON_TIMED_DESPAWN, over - now))
                {
                    look->SetReactState(REACT_PASSIVE);
                    look->CastSpell(look, tile.tile.small ? SPELL_LAVA_FLOOR_SMALL : SPELL_LAVA_FLOOR, true);
                }
            }
            if (now >= over)
            {
                _f.lava.reset();
                _f.tiles.clear();
            }
        }

        // ---- the walk ----

        void BeginWalk()
        {
            _walking = true;
            _walkMs = 0;
            _leg = 0;
            me->SetReactState(REACT_PASSIVE);
            me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            me->SetImmuneToAll(true);
            me->SetWalk(false);
            Log("walk", Acore::StringFormat("from={:.0f},{:.0f}", me->GetPositionX(), me->GetPositionY()));
            Leg();
        }

        void Leg()
        {
            if (_leg >= kWalk.size())
            {
                Settle("walked");
                return;
            }

            Point3 const& to = kWalk[_leg];
            DungeonKit::WalkSpec spec;
            spec.speed = Tune::kWalkSpeed;
            spec.honorSlows = false;
            spec.reach = _leg + 1 < kWalk.size() ? 3.f : 1.5f;
            auto const next = [this]
            {
                ++_leg;
                Leg();
            };
            spec.onArrive = [next](Creature* /*walker*/, WorldObject* /*target*/) { next(); };
            spec.onStuck = [this, next](Creature* walker)
            {
                if (_leg + 1 < kWalk.size())
                {
                    Point3 const& at = kWalk[_leg];
                    walker->NearTeleportTo(at.x, at.y, at.z, walker->GetOrientation());
                }
                next();
            };
            if (!_walk.StartAt(me, Position(to.x, to.y, to.z), std::move(spec)))
                Settle("refused");
        }

        // In Shazzrah's room for good. For a minute he starts nothing by himself: the raid is still at the loot.
        void Settle(char const* why)
        {
            _walk.Stop(me);
            _walking = false;
            _settled = true;
            Position home(kSettle.x, kSettle.y, kSettle.z, kSettle.o);
            float z = home.GetPositionZ();
            me->UpdateGroundPositionZ(home.GetPositionX(), home.GetPositionY(), z);
            home.Relocate(home.GetPositionX(), home.GetPositionY(), z, home.GetOrientation());
            if (me->GetExactDist2d(&home) > 3.f)
                me->NearTeleportTo(home);
            else
                me->SetFacingTo(home.GetOrientation());
            me->SetHomePosition(home);
            me->SetImmuneToAll(false);
            me->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            me->SetReactState(REACT_DEFENSIVE);
            _calmMs = Tune::kCalmMs;
            SetGeddonWalked(McInstance(me));
            me->setActive(false);
            Log("settled", Acore::StringFormat("why={} s={}", why, _walkMs / 1000));
        }

        Fight _f;
        MoltenCoreKit::LivingBombs _bombs;
        MoltenCoreKit::LivingBombs _mistakes;
        MoltenCoreKit::HoldAtOne _hold;
        DungeonKit::ArenaGuard _arena;
        DungeonKit::Walker _walk;
        uint32 _room = kSlot;
        Arena _floor = ArenaFor(kSlot);
        // the walk
        bool _walking = false;
        bool _settled = false;
        std::size_t _leg = 0;
        uint32 _walkMs = 0;
        uint32 _calmMs = 0;
        uint32 _idleMs = 0;
    };

    // 225327 Ignite: each tick takes as much of the player's own mana as it does of their health.
    class spell_mcore_geddon_ignite : public AuraScript
    {
        PrepareAuraScript(spell_mcore_geddon_ignite);

        void Burn(AuraEffect const* /*aurEff*/)
        {
            Unit* target = GetTarget();
            uint32 const mana = target ? target->GetMaxPower(POWER_MANA) : 0;
            if (mana)
                target->ModifyPower(POWER_MANA, -int32(float(mana) * Tune::kIgnitePct / 100.f));
        }

        void Register() override
        {
            OnEffectPeriodic += AuraEffectPeriodicFn(spell_mcore_geddon_ignite::Burn, EFFECT_0,
                SPELL_AURA_PERIODIC_DAMAGE);
        }
    };

    // ---- .dbtest mc geddon ----

    boss_baron_geddon_rework* Rework(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_BARON_GEDDON);
        if (!boss)
            return nullptr;

        boss_baron_geddon_rework* ai = dynamic_cast<boss_baron_geddon_rework*>(boss->AI());
        if (!ai)
            handler->SendErrorMessage("Baron Geddon is not running boss_baron_geddon_rework (check the ScriptName).");
        return ai;
    }

    template <void (boss_baron_geddon_rework::*Call)()>
    bool HandleCall(ChatHandler* handler)
    {
        boss_baron_geddon_rework* ai = Rework(handler);
        if (!ai)
            return false;

        if (!ai->TestFight())
        {
            handler->SendErrorMessage("Baron Geddon is not in a fight.");
            return false;
        }

        (ai->*Call)();
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleLoop(ChatHandler* handler)
    {
        boss_baron_geddon_rework const* ai = Rework(handler);
        if (!ai)
            return false;

        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleWalk(ChatHandler* handler)
    {
        boss_baron_geddon_rework* ai = Rework(handler);
        if (!ai)
            return false;

        if (!ai->TestWalk())
        {
            handler->SendErrorMessage("He is dead, in a fight, on his way or there already.");
            return false;
        }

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
            { "walk", HandleWalk, SEC_GAMEMASTER, Console::No },
            { "bomb", HandleCall<&boss_baron_geddon_rework::TestBomb>, SEC_GAMEMASTER, Console::No },
            { "mistake", HandleCall<&boss_baron_geddon_rework::TestMistake>, SEC_GAMEMASTER, Console::No },
            { "ignite", HandleCall<&boss_baron_geddon_rework::TestIgnite>, SEC_GAMEMASTER, Console::No },
            { "inferno", HandleCall<&boss_baron_geddon_rework::TestInferno>, SEC_GAMEMASTER, Console::No },
            { "wave", HandleCall<&boss_baron_geddon_rework::TestWave>, SEC_GAMEMASTER, Console::No },
            { "armageddon", HandleCall<&boss_baron_geddon_rework::TestArmageddon>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_baron_geddon_rework()
{
    RegisterDungeonReworkCreatureAI(boss_baron_geddon_rework, kInstanceScriptName);
    RegisterSpellScript(spell_mcore_geddon_ignite);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
