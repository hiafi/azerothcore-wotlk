/*
 * mod-dungeon-bosses, Dire Maul D14: Captain Kromcrush (14325), "The Captain" (hub rulings 85-91, 104, 108, 121, 130).
 * Build spec docs/dungeons/dire-maul-3-north.md "Captain Kromcrush" (CK1-CK9, Build spec 1173-1233) and the favor
 * frame (north doc 45-84); handoff section 3.5 D14 digest, 3.6, 3.8, 3.9 row 14, section 7 #27 A, #28 A, #30 A,
 * #31 A (b) and (g), section 10. Bound by apps/dbc-tools source/npcs/dire_maul/captain_kromcrush.py (SmartAI off on
 * 14325, the squad copies 301710-301713); this WP's rev (rev_captain_kromcrush_dire_maul.sql) drops his SmartAI rows,
 * adds his texts and hides the stock hall garrison the squad replaces. Pure rules and numbers: KromcrushLogic.h. His
 * Da Court move: kromcrush_court_move.cpp (registered from AddSC below).
 *
 *   CK1 The call at 10 s, then every 30 s: the next group of his squad not yet in the fight ("Help me crush these
 *       punys!"). The squad (19 script copies, s7 #27 A) waits in four ranks 30, 40, 50 and 60 yd behind him.
 *   CK2 A rank attacked, or a player within 8 yd of a waiting member: its whole group joins at once ("Hey! Kromcrush
 *       not call you yet!"), and he joins too if he was not fighting yet.
 *   CK3-CK5 An order every 15 s (heroic 10 s) from 14 s, in turn: a 2.5 s (2 s) Nature bar, kickable ("Hey! Kromcrush
 *       was talkin'!"); with no one in the fight to hear it, "...Where everybody go?" and nothing. Shields Up: the
 *       hearers take 50% less damage for 8 s. Get Da Little One: a random player is marked and every member in the
 *       fight chases them for 8 s, 50% faster, blows of 30% (40%) instead of swings, taunts do nothing. Smash 'Em:
 *       each Captain and Reaver winds up 2 s, then an 8 yd circle round itself for 50% (70%), once a player; the
 *       Mage-Lord a 6 yd Flamestrike under a random player. Heroic: standing orders (HM table: Shields 50/60/70%,
 *       the chase until they die with a new mark and 25% more speed a landing, Smash again every 12 s, 3 s sooner a
 *       landing).
 *   CK6 Mortal Cleave at 8 s, then every 12 s: a 2 s bar, an 8 yd 90 degree cone in front of him (s7 #31 A (g)), 50%
 *       (70%) and 50% less healing taken for 5 s.
 *   CK7 The Captain's Temper: a stack a squad ogre dead (12 at most), 5% damage and attack speed each ("Dat was a good
 *       one!"); a Mastiff gives nothing ("Dat just a dog.").
 *   CK8 The favor No One Left to Order: with all 19 dead he yields at 10% (KT-DM Yield: credit, chest and favor are
 *       the instance's); dead with any member alive, no favor. The bots' DPS hold him at 12% while any member lives
 *       (s7 #28 A). R16 (F-1e): no health floor; a bot-heavy group earns the favor by pulling the ranks early (CK2's
 *       run-into from RankPullSpot, the bot side is F-1b's) so the squad dies before he reaches 12%.
 *   CK9 The squad's moves: Dark Strike, Sunder Armor, Rend, Frostbolt (heroic: Shadow Shock, Demoralizing Shout,
 *       Mortal Strike, Cleave, stacking Rend, Tendon Rip, Pack, Frostbolt's slow, Flamestrike's patch, Fire Blast).
 *
 * His scripted hits carry the Temper by hand (TemperMult; resolve copies ignore his modifiers, rule 2). Every firing
 * logs one INFO line "dire-maul-build kromcrush <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul kromcrush
 * info|state|call|order|shields|chase|smash|cleave|squad|favor|pull` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "KromcrushLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MechanicFlee.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulKromcrush;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

void RegisterKromcrushCourtMove();      // kromcrush_court_move.cpp: MOVE_KROMCRUSH_ORDERS for Da Court

struct boss_captain_kromcrush_rework;

namespace
{
    char constexpr kKey[] = "kromcrush";
    uint8 constexpr kSchoolPhysical = 0;    // SPELL_SCHOOL_NORMAL
    uint8 constexpr kSchoolFire = 2;        // SPELL_SCHOOL_FIRE
    // His stock SmartAI rows 19-21 (dropped with the rest; the rev drops their conditions): npcflag 1 at each reset;
    // once the King is dead (stock North word DATA_NORTH_WING == 3) faction 45 and npcflag 3 (gossip and quests).
    uint32 constexpr kKingDeadWord = 3;
    uint32 constexpr kFactionGordokFriendly = 45;

    enum KromcrushTestActions : int32
    {
        ACTION_TEST_CALL        = 1,
        ACTION_TEST_ORDER       = 2,
        ACTION_TEST_SHIELDS     = 3,
        ACTION_TEST_CHASE       = 4,
        ACTION_TEST_SMASH       = 5,
        ACTION_TEST_CLEAVE      = 6,
        ACTION_TEST_SQUAD_DOWN  = 7,
        ACTION_TEST_FAVOR       = 8,
        ACTION_TEST_PULL        = 9,    // F-1e (R16): the next waiting rank pulled early, as a run-into would
    };
    uint32 constexpr DATA_TEST_ENGAGED = 1;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::size_t RandomIndex(std::size_t n)
    {
        return n > 1 ? std::size_t(urand(0, uint32(n - 1))) : 0;
    }

    // Living players within `yd` of `o` (GMs aside).
    std::vector<Player*> PlayersNear(WorldObject const* o, float yd)
    {
        std::vector<Player*> out;
        if (!o || !o->GetMap())
            return out;
        for (auto const& ref : o->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource())
                if (CountsAsPlayer(player) && o->GetDistance(player) <= yd)
                    out.push_back(player);
        return out;
    }

    Player* RandomPlayerNear(WorldObject const* o, float yd)
    {
        std::vector<Player*> const players = PlayersNear(o, yd);
        return players.empty() ? nullptr : players[RandomIndex(players.size())];
    }

    // A script hit of `pct` of the target's reference row (tank or not) by `spell` (a DT _script_hit copy).
    void ScriptHit(Unit* source, Unit* target, uint32 spell, float pct)
    {
        int32 const amount = int32(DungeonKit::RefFlatOn(source, target, pct));
        source->CastCustomSpell(target, spell, &amount, nullptr, nullptr, true);
    }

    // A script-set amount on effect 0 of `spell` on `unit` (rule 25: reasserted on every sync); `ms` < 0: lasting.
    Aura* SetAuraAmount(Unit* caster, Unit* unit, uint32 spell, int32 amount, int32 ms)
    {
        Aura* aura = unit->GetAura(spell);
        if (!aura)
            aura = caster->AddAura(spell, unit);
        if (!aura)
            return nullptr;
        if (ms != 0)
        {
            aura->SetMaxDuration(ms);
            aura->SetDuration(ms);
        }
        if (AuraEffect* effect = aura->GetEffect(EFFECT_0))
            if (effect->GetAmount() != amount)
                effect->ChangeAmount(amount);
        return aura;
    }

    // An aura of `spell` on `unit` lasting `ms` (the mark: its amount is the DT row's).
    void SetAuraDuration(Unit* caster, Unit* unit, uint32 spell, int32 ms)
    {
        Aura* aura = unit->GetAura(spell);
        if (!aura)
            aura = caster->AddAura(spell, unit);
        if (!aura)
            return;
        aura->SetMaxDuration(ms);
        aura->SetDuration(ms);
    }

    // A stacking aura at exactly `stacks` (0: removed).
    void SetStacks(Unit* caster, Unit* unit, uint32 spell, uint32 stacks)
    {
        if (!stacks)
        {
            unit->RemoveAurasDueToSpell(spell);
            return;
        }
        Aura* aura = unit->GetAura(spell);
        if (!aura)
            aura = caster->AddAura(spell, unit);
        if (aura && aura->GetStackAmount() != stacks)
            aura->SetStackAmount(uint8(std::min<uint32>(stacks, 255)));
    }

    // The CK5 / CK9 Flamestrike: a 6 yd circle under `target` after 2 s, 50% (heroic 70%); heroic, the burning patch
    // for 15 s at 20% a second (tag 594) with its look on a stalker. `owner` registers (Kromcrush while he fights, else
    // the Mage-Lord). The handles go to `track`.
    void Flamestrike(Creature* owner, Player* target, bool heroic, BossMechanics::SpotBounds const& bounds,
        std::function<void(MechanicHandle)> const& track)
    {
        Position const at = target->GetPosition();
        float const pct = heroic ? Tune::kSmashHeroicPct : Tune::kSmashNormalPct;
        MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(at), Tune::kFlamestrikeYd,
            Ms(Tune::kFlamestrikeWarnMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolFire).Spell(SPELL_FLAMESTRIKE_HIT).Within(bounds)
            .Color(BossMechanics::Color::Orange).Tag(kTagFlamestrike);
        track(ref.Handle());
        if (!heroic)
            return;
        MechanicRef patch = Mechanic::Circle(owner, BossMechanics::Anchor(at), Tune::kFlamestrikeYd,
            Ms(Tune::kFlamestrikeWarnMs));
        patch.Persistent(Ms(Tune::kPatchMs), Ms(Tune::kPatchTickMs)).Damage(Tune::kPatchPct)
            .TankDamage(Tune::kPatchPct).School(kSchoolFire).Spell(SPELL_FLAMESTRIKE_PATCH).Within(bounds)
            .Color(BossMechanics::Color::Orange).Tag(kTagFlamePatch);
        track(patch.Handle());
        if (TempSummon* look = owner->SummonCreature(NPC_BURNING_PATCH, at, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kFlamestrikeWarnMs + Tune::kPatchMs + 500))
        {
            look->SetReactState(REACT_PASSIVE);
            look->m_Events.AddEventAtOffset([look]()
            {
                look->CastSpell(look, SPELL_PATCH_LOOK, true);
            }, Ms(Tune::kFlamestrikeWarnMs));
        }
    }

    boss_captain_kromcrush_rework* KromcrushOf(Creature* member);
}

// --------------------------------------------------------------------------------------------------------------------
// The squad (301710-301713): one AI for the four copies
// ---------------------------------------------------------------------------------------------------------------------

struct npc_kromcrush_squad_rework : public ScriptedAI
{
    explicit npc_kromcrush_squad_rework(Creature* creature) : ScriptedAI(creature)
    {
        KindOfEntry(creature->GetEntry(), _kind);
    }

    // ---- what Kromcrush sets ---------------------------------------------------------------------------------------

    void Bind(uint8 group, uint8 index, uint32 health)
    {
        _group = group;
        _index = index;
        _health = health;
        AssertHealth(true);
    }

    uint8 Group() const { return _group; }
    Kind GetKind() const { return _kind; }
    bool Waiting() const { return _waiting; }

    // CK1 / CK2: the member joins the fight on `who` (the nearest player when null).
    void Release(Unit* who)
    {
        if (!_waiting || !me->IsAlive())
            return;
        _waiting = false;
        me->SetReactState(REACT_AGGRESSIVE);
        DoZoneInCombat(me, 120.f);
        Unit* target = who ? who : me->SelectNearestPlayer(120.f);
        if (target)
            AttackStart(target);
    }

    // F-1e (R-1-N Minor 6): a called member that evaded (back at its rank, out of combat, so the bots' ignore and the
    // DC's never-target box keep them off it) rejoins on `who` while Kromcrush still fights.
    bool Rejoin(Unit* who)
    {
        if (_waiting || !who || !me->IsAlive() || me->IsInCombat() || me->IsInEvadeMode() || me->GetVictim() == who)
            return false;
        me->SetReactState(REACT_AGGRESSIVE);
        AttackStart(who);
        return true;
    }

    // Kromcrush died (the rest stand as trash) or the member was left: orders off, normal moves.
    void Unbind()
    {
        ClearOrders();
        if (_waiting)
        {
            _waiting = false;
            me->SetReactState(REACT_AGGRESSIVE);
        }
    }

    // CK3: Shields Up at `pct` (normal for 8 s; heroic standing).
    void SetShields(float pct, bool standing)
    {
        _shieldsPct = pct;
        _shieldsStanding = standing;
        SetAuraAmount(me, me, SPELL_SHIELDS, -int32(pct), int32(standing ? Tune::kStandingMs : Tune::kShieldsMs));
    }

    // CK4: the chase on `mark` at `speedPct` (normal 8 s; heroic until the member dies or the mark does).
    void StartChase(Player* mark, float speedPct, bool standing)
    {
        _mark = mark->GetGUID();
        _chaseSpeedPct = speedPct;
        SetAuraAmount(me, me, SPELL_CHASE, int32(speedPct), int32(standing ? Tune::kStandingMs : Tune::kChaseMs));
        me->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_TAUNT, true);
        me->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_ATTACK_ME, true);
        if (me->HasUnitState(UNIT_STATE_CASTING) && !_smashBatch)
            me->InterruptNonMeleeSpells(false);
        me->Attack(mark, true);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveChase(mark);
    }

    void EndChase()
    {
        if (_mark.IsEmpty() && !me->HasAura(SPELL_CHASE))
            return;
        _mark.Clear();
        _chaseSpeedPct = 0.f;
        me->RemoveAurasDueToSpell(SPELL_CHASE);
        me->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_TAUNT, false);
        me->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_ATTACK_ME, false);
    }

    ObjectGuid Mark() const { return _mark; }

    // CK5: the Smash bar for batch `batch` (Kromcrush resolves the strike: once a player a batch).
    bool StartSmashBar(uint32 batch)
    {
        if (!me->IsAlive() || me->HasUnitState(UNIT_STATE_LOST_CONTROL))
            return false;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        if (me->CastSpell(me, SPELL_SMASH_BAR, false) != SPELL_CAST_OK)
            return false;
        _smashBatch = batch;
        return true;
    }

    // CK5 heroic: Smash 'Em standing (the red sign kept over it).
    void SetSmashStanding(bool on)
    {
        if (on && !me->HasAura(SPELL_SMASH_SIGN_STANDING))
            me->CastSpell(me, SPELL_SMASH_SIGN_STANDING, true);
        else if (!on)
            me->RemoveAurasDueToSpell(SPELL_SMASH_SIGN_STANDING);
    }

    // ---- the engine's hooks ----------------------------------------------------------------------------------------

    void Reset() override
    {
        CancelMine();
        ClearOrders();
        _now = 0;
        _started = false;
        _syncMs = 0;
        _smashBatch = 0;
        if (_waiting)
            me->SetReactState(REACT_PASSIVE);
        AssertHealth(true);
    }

    void JustEngagedWith(Unit* who) override
    {
        if (_waiting)
        {
            PulledEarly(who);
            return;
        }
        StartMoves();
    }

    void AttackedBy(Unit* attacker) override
    {
        if (_waiting)
            PulledEarly(attacker);
    }

    void DamageTaken(Unit* attacker, uint32& /*damage*/, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (_waiting && attacker)
            PulledEarly(attacker);
    }

    void JustDied(Unit* killer) override;

    void EnterEvadeMode(EvadeReason why) override
    {
        CancelMine();
        EndChase();
        ScriptedAI::EnterEvadeMode(why);
    }

    // Rule 15: a bar that ended without its cast leaves nothing behind.
    void OnSpellFailed(SpellInfo const* spell) override;

    void OnSpellCast(SpellInfo const* spell) override;

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (_waiting || !me->IsAlive())
            return;
        if (!_started && me->IsInCombat())
            StartMoves();
        if (!_started)
            return;
        _now += diff;
        _syncMs += diff;
        if (_syncMs >= Tune::kAuraSyncMs)
        {
            _syncMs = 0;
            SyncAuras();
        }
        if (UpdateChase())
            return;
        if (!UpdateVictim())
            return;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (UpdateMoves())
            return;
        DoMeleeAttackIfReady();
    }

private:
    struct Live
    {
        ObjectGuid owner;
        MechanicHandle handle;
    };

    bool Heroic() const
    {
        return IsHeroicMap(me);
    }

    void AssertHealth(bool fill)
    {
        if (!_health || !me->IsAlive())
            return;
        if (me->GetMaxHealth() != _health)
        {
            me->SetCreateHealth(_health);
            me->SetMaxHealth(_health);
            fill = true;
        }
        if (fill)
            me->SetHealth(_health);
    }

    void PulledEarly(Unit* who);

    void StartMoves()
    {
        _started = true;
        _now = 0;
        bool const heroic = Heroic();
        switch (_kind)
        {
            case Kind::Captain:
                _dueA = Tune::kDarkStrikeFirstMs;
                _dueB = heroic ? Tune::kShadowShockFirstMs : 0;
                _dueC = heroic ? Tune::kShoutFirstMs : 0;
                break;
            case Kind::Reaver:
                _dueA = Tune::kSunderFirstMs;
                _dueB = heroic ? Tune::kWoundFirstMs : 0;
                _dueC = heroic ? Tune::kReaverCleaveFirstMs : 0;
                break;
            case Kind::Mastiff:
                _dueA = Tune::kBiteFirstMs;
                _dueB = 0;
                _dueC = 0;
                break;
            case Kind::MageLord:
                _dueA = Tune::kFrostboltFirstMs;
                _dueB = heroic ? Tune::kFireBlastFirstMs : 0;
                _dueC = heroic ? Tune::kFlamestrikeFirstMs : 0;
                break;
        }
    }

    // Rule 25: the script-set amounts reasserted every second; the Pack counted.
    void SyncAuras()
    {
        AssertHealth(false);
        if (_shieldsPct > 0.f)
        {
            if (Aura* aura = me->GetAura(SPELL_SHIELDS))
            {
                if (AuraEffect* effect = aura->GetEffect(EFFECT_0))
                    if (effect->GetAmount() != -int32(_shieldsPct))
                        effect->ChangeAmount(-int32(_shieldsPct));
            }
            else
                _shieldsPct = 0.f;      // ran out (normal) or was dispelled
        }
        if (_chaseSpeedPct > 0.f)
            if (Aura* aura = me->GetAura(SPELL_CHASE))
                if (AuraEffect* effect = aura->GetEffect(EFFECT_0))
                    if (effect->GetAmount() != int32(_chaseSpeedPct))
                        effect->ChangeAmount(int32(_chaseSpeedPct));
        if (_kind == Kind::Mastiff && Heroic())
            SetStacks(me, me, SPELL_PACK, PackCount());
    }

    // CK9 heroic Pack: the other living Mastiffs within 10 yd.
    uint32 PackCount() const
    {
        uint32 n = 0;
        std::list<Creature*> dogs;
        me->GetCreatureListWithEntryInGrid(dogs, NPC_SQUAD_MASTIFF, Tune::kPackYd);
        for (Creature* dog : dogs)
            if (dog != me && dog->IsAlive())
                ++n;
        return n;
    }

    float PackMult() const
    {
        if (_kind != Kind::Mastiff || !Heroic())
            return 1.f;
        return 1.f + Tune::kPackPct * float(me->GetAuraCount(SPELL_PACK)) / 100.f;
    }

    // CK4: the chase replaces the threat table: the mark, and blows instead of swings. True while chasing.
    bool UpdateChase()
    {
        if (_mark.IsEmpty())
            return false;
        Player* mark = ObjectAccessor::GetPlayer(*me, _mark);
        if (!CountsAsPlayer(mark) || mark->GetMap() != me->GetMap())
        {
            EndChase();     // the mark died or left: the threat table again (Kromcrush ends it for everyone)
            return false;
        }
        if (!me->HasAura(SPELL_CHASE))
        {
            EndChase();     // the 8 s ran out (normal)
            return false;
        }
        if (me->HasUnitState(UNIT_STATE_CASTING) || me->HasUnitState(UNIT_STATE_LOST_CONTROL))
            return true;    // a Smash bar, a stun or a root: it waits
        if (me->GetVictim() != mark)
            me->Attack(mark, true);
        if (me->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
            me->GetMotionMaster()->MoveChase(mark);
        if (me->isAttackReady() && me->IsWithinMeleeRange(mark))
        {
            float const pct = (Heroic() ? Tune::kChaseBlowHeroicPct : Tune::kChaseBlowNormalPct) * PackMult();
            me->SetFacingToObject(mark);
            ScriptHit(me, mark, SPELL_CHASE_BLOW, pct);
            me->resetAttackTimer();
        }
        return true;
    }

    // CK9: one move a tick at most; true when one started a bar.
    bool UpdateMoves()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        bool const heroic = Heroic();
        switch (_kind)
        {
            case Kind::Captain:
                if (_dueA && _now >= _dueA)
                {
                    _dueA = NextDue(_dueA, Tune::kDarkStrikeEveryMs, _now);
                    ScriptHit(me, victim, SPELL_DARK_STRIKE, heroic ? Tune::kDarkStrikeHeroicPct
                        : Tune::kDarkStrikeNormalPct);
                }
                if (_dueC && _now >= _dueC)
                    return StartShout();
                if (_dueB && _now >= _dueB)
                {
                    if (Player* target = RandomPlayerNear(me, Tune::kRandomPlayerYd))
                    {
                        int32 const amount = int32(DungeonKit::RefFlatOn(me, target, Tune::kShadowShockPct));
                        if (me->CastCustomSpell(target, SPELL_SHADOW_SHOCK, &amount, nullptr, nullptr, false)
                            == SPELL_CAST_OK)
                        {
                            _dueB = NextDue(_dueB, Tune::kShadowShockEveryMs, _now);
                            return true;
                        }
                    }
                    _dueB = _now + Tune::kRetryMs;
                }
                break;
            case Kind::Reaver:
                if (_dueA && _now >= _dueA)
                {
                    _dueA = NextDue(_dueA, Tune::kSunderEveryMs, _now);
                    me->CastSpell(victim, SPELL_SUNDER_ARMOR, true);
                }
                if (_dueB && _now >= _dueB)
                {
                    _dueB = NextDue(_dueB, Tune::kWoundEveryMs, _now);
                    me->CastSpell(victim, SPELL_MORTAL_WOUND, true);
                }
                if (_dueC && _now >= _dueC)
                    return StartReaverCleave(victim);
                break;
            case Kind::Mastiff:
                if (_dueA && _now >= _dueA)
                {
                    _dueA = NextDue(_dueA, Tune::kBiteEveryMs, _now);
                    Bite(victim, heroic);
                }
                break;
            case Kind::MageLord:
                if (_dueC && _now >= _dueC)
                {
                    _dueC = NextDue(_dueC, Tune::kFlamestrikeEveryMs, _now);
                    if (Player* target = RandomPlayerNear(me, Tune::kRandomPlayerYd))
                        OwnFlamestrike(target);
                }
                if (_dueB && _now >= _dueB)
                {
                    _dueB = NextDue(_dueB, Tune::kFireBlastEveryMs, _now);
                    if (Player* target = RandomPlayerNear(me, Tune::kRandomPlayerYd))
                        ScriptHit(me, target, SPELL_FIRE_BLAST, Tune::kFireBlastPct);
                }
                if (_dueA && _now >= _dueA)
                {
                    Player* target = RandomPlayerNear(me, Tune::kRandomPlayerYd);
                    if (target)
                    {
                        uint32 const spell = heroic ? SPELL_FROSTBOLT_H : SPELL_FROSTBOLT;
                        float const pct = heroic ? Tune::kFrostboltHeroicPct : Tune::kFrostboltNormalPct;
                        int32 const amount = int32(DungeonKit::RefFlatOn(me, target, pct));
                        if (me->CastCustomSpell(target, spell, &amount, nullptr, nullptr, false) == SPELL_CAST_OK)
                        {
                            _dueA = NextDue(_dueA, Tune::kFrostboltEveryMs, _now);
                            return true;
                        }
                    }
                    _dueA = _now + Tune::kRetryMs;
                }
                break;
        }
        return false;
    }

    // Rend (3% / 4% a second for 10 s: spell_dungeon_refflat_periodic, the heroic percent in MiscValueB); heroic
    // stacking (the engine multiplies a tick by the stacks) and Tendon Rip. The Pack reaches its swings and blows.
    void Bite(Unit* victim, bool heroic)
    {
        me->CastSpell(victim, SPELL_REND, true);
        if (Aura* rend = victim->GetAura(SPELL_REND, me->GetGUID()))
        {
            if (!heroic)
                rend->SetStackAmount(1);    // normal: one bleed, refreshed
            else if (rend->GetStackAmount() > Tune::kRendStackCeiling)
                rend->SetStackAmount(uint8(Tune::kRendStackCeiling));   // rule 48: technical ceiling
        }
        if (heroic)
            me->CastSpell(victim, SPELL_TENDON_RIP, true);
    }

    // The registry owner of a squad shape: Kromcrush while he fights, else the member itself.
    Creature* ShapeOwner();

    void Track(Creature* owner, MechanicHandle handle)
    {
        if (handle)
            _live.push_back({ owner->GetGUID(), handle });
    }

    void CancelMine()
    {
        for (Live const& l : _live)
            if (Creature* owner = ObjectAccessor::GetCreature(*me, l.owner))
                Mechanic::Cancel(owner, l.handle);
        _live.clear();
        _shout = {};
        _cleave = {};
    }

    void CancelOne(MechanicHandle& handle)
    {
        if (!handle)
            return;
        for (auto it = _live.begin(); it != _live.end(); ++it)
            if (it->handle == handle)
            {
                if (Creature* owner = ObjectAccessor::GetCreature(*me, it->owner))
                    Mechanic::Cancel(owner, handle);
                _live.erase(it);
                break;
            }
        handle = {};
    }

    void ClearOrders()
    {
        EndChase();
        _shieldsPct = 0.f;
        _shieldsStanding = false;
        me->RemoveAurasDueToSpell(SPELL_SHIELDS);
        SetSmashStanding(false);
    }

    // Heroic Captain: Demoralizing Shout, a 2 s bar; players within 10 yd at its end deal 25% less damage for 10 s.
    bool StartShout()
    {
        if (me->CastSpell(me, SPELL_SHOUT_BAR, false) != SPELL_CAST_OK)
        {
            _dueC = _now + Tune::kRetryMs;
            return false;
        }
        _dueC = NextDue(_dueC, Tune::kShoutEveryMs, _now);
        Creature* owner = ShapeOwner();
        MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(me), Tune::kShoutYd, Ms(Tune::kShoutCastMs));
        ref.Within(FloorBounds(BOSS_KROMCRUSH)).Color(BossMechanics::Color::Purple).Tag(kTagShout);
        _shout = ref.Handle();
        Track(owner, _shout);
        return true;
    }

    // Heroic Reaver: Cleave, a 2 s bar, an 8 yd 90 degree cone at its target for 60%.
    bool StartReaverCleave(Unit* victim)
    {
        me->SetFacingToObject(victim);
        if (me->CastSpell(me, SPELL_REAVER_CLEAVE_BAR, false) != SPELL_CAST_OK)
        {
            _dueC = _now + Tune::kRetryMs;
            return false;
        }
        _dueC = NextDue(_dueC, Tune::kReaverCleaveEveryMs, _now);
        Position apex = me->GetPosition();
        apex.SetOrientation(me->GetAngle(victim));
        Creature* owner = ShapeOwner();
        MechanicRef ref = Mechanic::Zone(owner, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kReaverCleaveAngleDeg, Tune::kReaverCleaveYd), Ms(Tune::kReaverCleaveCastMs));
        ref.Damage(Tune::kReaverCleavePct).TankDamage(Tune::kReaverCleavePct).School(kSchoolPhysical)
            .Spell(SPELL_REAVER_CLEAVE_HIT).Within(FloorBounds(BOSS_KROMCRUSH)).Color(BossMechanics::Color::Red)
            .Tag(kTagSquadCleave);
        _cleave = ref.Handle();
        Track(owner, _cleave);
        return true;
    }

    void OwnFlamestrike(Player* target)
    {
        Creature* owner = ShapeOwner();
        Flamestrike(owner, target, true, FloorBounds(BOSS_KROMCRUSH), [this, owner](MechanicHandle h)
        {
            Track(owner, h);
        });
    }

    std::vector<Live> _live;
    MechanicHandle _shout;
    MechanicHandle _cleave;
    ObjectGuid _mark;
    Kind _kind = Kind::Captain;
    uint8 _group = 0;
    uint8 _index = 0;
    uint32 _health = 0;
    uint32 _smashBatch = 0;
    uint64 _now = 0;
    uint64 _dueA = 0;
    uint64 _dueB = 0;
    uint64 _dueC = 0;
    uint32 _syncMs = 0;
    float _shieldsPct = 0.f;
    float _chaseSpeedPct = 0.f;
    bool _shieldsStanding = false;
    bool _started = false;
    bool _waiting = true;
};

// --------------------------------------------------------------------------------------------------------------------
// Captain Kromcrush
// ---------------------------------------------------------------------------------------------------------------------

struct boss_captain_kromcrush_rework : public BossAI
{
    explicit boss_captain_kromcrush_rework(Creature* creature)
        : BossAI(creature, BOSS_KROMCRUSH), _arena(ArenaFor(BOSS_KROMCRUSH), LeashOptions(kKey)),
        _bounds(FloorBounds(BOSS_KROMCRUSH))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        Cleanup("reset", true);
        _Reset();
        if (me->IsAlive() && !IsYielded(me))
        {
            me->SetFullHealth();    // rule 47 (RB-71)
            me->ReplaceAllNpcFlags(UNIT_NPC_FLAG_GOSSIP);   // stock row 21
            _kingDeadApplied = false;
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        if (IsYielded(me))
            return;
        // F-1e (R-1-N Minor 5): a pull in the first idle second (a re-aggro right after an evade, a fresh grid) has no
        // squad yet: place it now (SpawnSquad refuses a done slot and a squad already placed).
        SpawnSquad();
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull", false);     // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        _engaged = true;
        _callAt = Tune::kCallFirstMs;
        _orderAt = Tune::kOrderFirstMs;
        _cleaveAt = Tune::kCleaveFirstMs;
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_KROMCRUSH;
        Mechanic::BeginEncounter(me, options);
        Describe();
        Mechanic::SetPhase(me, SquadAlive() ? kPhaseSquadAlive : kPhaseSquadDown);
        for (Member const& m : _members)
            if (m.called && !m.dead)
                if (Creature* c = MemberCreature(m))
                    Mechanic::TrackUnit(me, c);
        _arena.Engage(me);
        Talk(SAY_AGGRO);
        Log("engage", Acore::StringFormat("heroic={} who={} squad={} alive={} groups-in={}", _heroic ? 1 : 0,
            who ? who->GetName() : "-", _members.size(), SquadAlive(), GroupsInFight()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (IsYielded(me))
            return;     // he stands down at his spot (KT-DM's walk; YieldedTick finishes it)
        Log("evade", Acore::StringFormat("reason={} dead={} temper={}", uint32(why), _deadCount, _temper));
        Cleanup("evade", true);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        Log("death", Acore::StringFormat("killer={} squad-alive={} temper={} favor=none",
            killer ? killer->GetName() : "-", SquadAlive(), _temper));
        LeaveSquadAsTrash();
        BossAI::JustDied(killer);
        Cleanup("death", false);
    }

    // The squad is not his summons (BossAI would despawn it at his death; the rest of it stands as trash).
    void JustSummoned(Creature* summon) override
    {
        if (summon && IsSquadEntry(summon->GetEntry()))
            return;
        BossAI::JustSummoned(summon);
    }

    // Yielded: the opt-in of Da Court (S0's; heroic, five favors, the confirm). Otherwise the template's menu (the
    // Ogre Suit's talk) is the engine's.
    void sGossipHello(Player* player) override
    {
        if (player && IsYielded(me))
            KromcrushOptInHello(player, me);
    }

    // The Ogre Suit's talk (stock menu 5738 option 0; walkthrough): no walk away any more. He sees through the suit,
    // tells the joke and attacks.
    void sGossipSelect(Player* player, uint32 menuId, uint32 gossipListId) override
    {
        if (!player)
            return;
        if (KromcrushOptInSelect(player, me, player->PlayerTalkClass->GetGossipOptionAction(gossipListId)))
            return;
        if (menuId != kSuitGossipMenu || gossipListId != kSuitGossipOption || IsYielded(me) || !me->IsAlive()
            || me->IsInCombat())
            return;
        CloseGossipMenuFor(player);
        Talk(SAY_SUIT_JOKE, player);
        player->RemoveAurasDueToSpell(SPELL_OGRE_SUIT);
        Log("suit", Acore::StringFormat("player={}", player->GetName()));
        AttackStart(player);
    }

    // CK8: with the squad down the hit that would kill him leaves him standing; the yield is decided on the next tick
    // (never inside the damage hook: KT-DM's Yield contract). No floor while the squad stands (R16).
    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!_engaged || _yieldRefused)
            return;
        damage = ClampedDamage(damage, uint32(me->GetHealth()), SquadAlive());
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell)
            return;
        Order o = Order::Shields;
        if (OrderOfSpell(spell->Id, o) && _orderPending)
        {
            _orderPending = false;
            ClearSigns();
            ++_orderIndex;
            LandOrder(o, "cast");
        }
        else if (spell->Id == SPELL_MORTAL_CLEAVE)
            _cleaveZone = {};
    }

    // Rule 15: a bar that ended without its cast leaves nothing behind; a kicked order is the yell and the ring.
    // F-1e (R-1-N Minor 4): a bar the cleanup or the yield interrupts (InterruptSpell calls this at once) is cleared
    // quietly: no yell, no ring, no count.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell)
            return;
        Order o = Order::Shields;
        if (!_engaged || _yielding)
        {
            if (OrderOfSpell(spell->Id, o) && _orderPending)
            {
                _orderPending = false;
                ClearSigns();
                ++_orderIndex;
            }
            else if (spell->Id == SPELL_MORTAL_CLEAVE)
                CancelHandle(_cleaveZone);
            return;
        }
        if (OrderOfSpell(spell->Id, o) && _orderPending)
        {
            _orderPending = false;
            ClearSigns();
            ++_orderIndex;
            ++_ordersStopped;
            if (me->IsAlive())
            {
                Talk(SAY_STOPPED);
                me->CastSpell(me, SPELL_ORDER_STOPPED, true);
            }
            Log("order-stopped", Acore::StringFormat("order={} stopped={}", OrderName(o), _ordersStopped));
        }
        else if (spell->Id == SPELL_MORTAL_CLEAVE)
        {
            CancelHandle(_cleaveZone);
            Log("cleave-stopped", "the bar ended without the cast");
        }
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_CALL:
                _callAt = _now;
                break;
            case ACTION_TEST_ORDER:
                _orderAt = _now;
                break;
            case ACTION_TEST_SHIELDS:
                LandOrder(Order::Shields, "test");
                break;
            case ACTION_TEST_CHASE:
                LandOrder(Order::Chase, "test");
                break;
            case ACTION_TEST_SMASH:
                LandOrder(Order::Smash, "test");
                break;
            case ACTION_TEST_CLEAVE:
                _cleaveAt = _now;
                break;
            case ACTION_TEST_SQUAD_DOWN:
                for (Member& m : _members)
                    if (!m.dead)
                        if (Creature* c = MemberCreature(m))
                            if (c->IsAlive())
                                Unit::Kill(me, c);
                break;
            case ACTION_TEST_FAVOR:
                me->SetHealth(std::max<uint32>(1, uint32(float(me->GetMaxHealth()) * Tune::kYieldPct / 100.f)));
                break;
            case ACTION_TEST_PULL:
            {
                int const g = NextWaitingGroup();
                if (g >= 0)
                    PullGroup(std::size_t(g), me->GetVictim(), "test-pull");
                break;
            }
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        return id == DATA_TEST_ENGAGED ? (_engaged ? 1 : 0) : 0;
    }

    // `.dbtest diremaul kromcrush state`.
    std::string DescribeState() const
    {
        std::string groups;
        for (std::size_t g = 0; g < kGroupCount; ++g)
            groups += Acore::StringFormat("{}{}:{}", g ? " " : "", g + 1, GroupInFight(g) ? "in" : "waiting");
        return Acore::StringFormat("engaged={} heroic={} t={}s hp={:.1f} | squad alive={} of {} dead={} [{}] | call in "
            "{} | early pull {} | order {} ({}) in {}{} stopped={} | cleave in {} | temper={} | mark={} chasers={} "
            "smashes={} | favor={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now / 1000, me->GetHealthPct(), SquadAlive(),
            kSquadSize, _deadCount, groups, Until(_callAt), PullSpotText(), _orderIndex + 1,
            OrderName(OrderAt(_orderIndex)), Until(_orderAt),
            _orderPending ? " (casting)" : "", _ordersStopped, Until(_cleaveAt), _temper,
            _mark.IsEmpty() ? std::string("-") : std::to_string(_mark.GetCounter()), _flee.size(), _smashes.size(),
            _yieldRefused ? "refused" : (SquadAlive() ? "squad-standing" : "open"));
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (IsYielded(me))
        {
            YieldedTick(me);    // KT-DM: a walk that ended short is finished by a teleport
            return;
        }
        _pollMs += diff;
        if (_pollMs >= Tune::kRunIntoPollMs)
        {
            _pollMs = 0;
            PollRunInto();
            if (_engaged)
                PollStrays();
        }
        if (!me->IsInCombat())
            UpdateIdle(diff);
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his corridor and hall, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        if (!_yieldRefused && DecideFavor(SquadAlive(), me->GetHealthPct()) == FavorVerdict::Yield)
        {
            if (DecideTheFavor())
                return;     // he yielded
        }
        UpdateChaseState();
        UpdateSmashes();
        UpdateStandingSmash();
        if (_now >= _callAt)
            Call();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_now >= _orderAt && StartOrder())
            return;
        if (_now >= _cleaveAt && StartCleave())
            return;
        DoMeleeAttackIfReady();
    }

    // ---- from the squad's AI --------------------------------------------------------------------------------------

    // CK2: a waiting member was attacked or run into: its group joins at once (and he joins if he was idle).
    void MemberPulled(Creature* member, Unit* who)
    {
        Member* m = Find(member->GetGUID());
        if (!m || m->called || m->dead)
            return;
        PullGroup(m->group, who, "early");
    }

    // A member died: the count, the Temper (CK7), the favor's phase.
    void MemberDied(Creature* member)
    {
        Member* m = Find(member->GetGUID());
        if (!m || m->dead)
            return;
        m->dead = true;
        ++_deadCount;
        auto flee = _flee.find(member->GetGUID());
        if (flee != _flee.end())
        {
            CancelHandle(flee->second);
            _flee.erase(flee);
        }
        if (!_engaged)
            return;
        if (IsOgre(m->kind))
        {
            ++_ogresDead;
            uint32 const stacks = TemperStacks(_ogresDead);
            if (stacks != _temper)
            {
                _temper = stacks;
                SetStacks(me, me, SPELL_TEMPER, _temper);
            }
            Talk(SAY_GOOD_ONE);
        }
        else
            Talk(SAY_JUST_A_DOG);
        uint32 const alive = SquadAlive();
        Log("squad-death", Acore::StringFormat("kind={} group={} alive={} temper={} mult={:.2f}", KindName(m->kind),
            m->group + 1, alive, _temper, TemperMult(_temper)));
        if (!alive)
        {
            Mechanic::SetPhase(me, kPhaseSquadDown);
            Log("squad-down", Acore::StringFormat("the whole squad is dead: he yields at {:.0f}%", Tune::kYieldPct));
        }
        if (_flee.empty() && !_mark.IsEmpty())
            EndChase("chasers-dead");
    }

    void SmashStruck(Creature* smasher, uint32 batch)
    {
        auto it = std::find_if(_smashes.begin(), _smashes.end(), [batch](Smash const& s) { return s.id == batch; });
        if (it == _smashes.end())
            return;
        smasher->CastSpell(smasher, SPELL_SMASH_LOOK, true);
        uint32 hit = 0;
        for (Player* player : PlayersNear(smasher, Tune::kSmashYd + 1.f))
        {
            if (smasher->GetExactDist2d(player) > Tune::kSmashYd
                || std::fabs(player->GetPositionZ() - smasher->GetPositionZ()) > Tune::kSmashZBandYd)
                continue;
            if (!it->hit.insert(player->GetGUID()).second)
                continue;   // one hit a player a Smash
            ScriptHit(smasher, player, SPELL_SMASH_HIT, it->pct);
            ++hit;
        }
        auto circle = it->circles.find(smasher->GetGUID());
        if (circle != it->circles.end())
        {
            CancelHandle(circle->second);
            it->circles.erase(circle);
        }
        Log("smash-strike", Acore::StringFormat("batch={} by={} hit={} pct={:.0f} standing={}", batch,
            KindName(KindOf(smasher)), hit, it->pct, it->standing ? 1 : 0));
    }

    void SmashFailed(Creature* smasher, uint32 batch)
    {
        auto it = std::find_if(_smashes.begin(), _smashes.end(), [batch](Smash const& s) { return s.id == batch; });
        if (it == _smashes.end())
            return;
        auto circle = it->circles.find(smasher->GetGUID());
        if (circle != it->circles.end())
        {
            CancelHandle(circle->second);
            it->circles.erase(circle);
        }
        Log("smash-stopped", Acore::StringFormat("batch={} by={}", batch, KindName(KindOf(smasher))));
    }

    // The registry owner for the squad's shapes while he fights.
    bool Fighting() const
    {
        return _engaged && me->IsAlive() && me->IsInCombat();
    }

    Creature* Body() const
    {
        return me;
    }

private:
    struct Member
    {
        ObjectGuid guid;
        Kind kind = Kind::Captain;
        uint8 group = 0;
        uint8 index = 0;
        bool called = false;
        bool dead = false;
        Standing standing;
        uint64 smashAt = 0;     // heroic standing Smash: the next one
    };

    struct Smash
    {
        uint32 id = 0;
        uint64 until = 0;
        float pct = 0.f;
        bool standing = false;
        std::set<ObjectGuid> hit;
        std::map<ObjectGuid, MechanicHandle> circles;
    };

    // ---- the squad -------------------------------------------------------------------------------------------------

    static npc_kromcrush_squad_rework* SquadAI(Creature* c)
    {
        return c && c->IsAIEnabled ? dynamic_cast<npc_kromcrush_squad_rework*>(c->AI()) : nullptr;
    }

    Creature* MemberCreature(Member const& m) const
    {
        return m.guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, m.guid);
    }

    Member* Find(ObjectGuid guid)
    {
        for (Member& m : _members)
            if (m.guid == guid)
                return &m;
        return nullptr;
    }

    Kind KindOf(Creature const* c) const
    {
        Kind k = Kind::Captain;
        KindOfEntry(c->GetEntry(), k);
        return k;
    }

    // Members never spawned count as standing (no favor without the whole squad dead).
    uint32 SquadAlive() const
    {
        return _deadCount >= kSquadSize ? 0 : uint32(kSquadSize) - _deadCount;
    }

    // F-1e (R16): the next rank not yet in the fight (the one a bot group pulls early), or -1.
    int NextWaitingGroup() const
    {
        std::array<bool, kGroupCount> inFight{};
        for (std::size_t g = 0; g < kGroupCount; ++g)
            inFight[g] = GroupInFight(g);
        return NextGroupToCall(inFight);
    }

    std::string PullSpotText() const
    {
        int const g = NextWaitingGroup();
        if (g < 0)
            return "none";
        Vec2 const at = RankPullSpot(std::size_t(g));
        return Acore::StringFormat("rank {} at ({:.1f}, {:.1f})", g + 1, at.x, at.y);
    }

    bool GroupInFight(std::size_t g) const
    {
        for (Member const& m : _members)
            if (m.group == g && m.called)
                return true;
        return false;
    }

    uint32 GroupsInFight() const
    {
        uint32 n = 0;
        for (std::size_t g = 0; g < kGroupCount; ++g)
            if (GroupInFight(g))
                ++n;
        return n;
    }

    // The idle squad: placed when he stands idle, alive, not yielded and his slot not done (a fresh squad after a
    // wipe: the old one was despawned with the cleanup).
    void SpawnSquad()
    {
        if (_squadSpawned)
            return;
        InstanceScript* instance = DireMaulInstance(me);
        if (!instance || SlotState(instance, BOSS_KROMCRUSH) == DungeonKit::State::Done)
            return;
        _squadSpawned = true;
        _members.clear();
        _deadCount = 0;
        bool const heroic = IsHeroicMap(me);
        uint32 placed = 0;
        for (SquadSlot const& s : SquadLayout())
        {
            Member m;
            m.kind = s.kind;
            m.group = s.group;
            m.index = s.index;
            Position const pos(s.at.x, s.at.y, s.z, s.facing);
            if (TempSummon* c = me->SummonCreature(EntryOf(s.kind), pos, TEMPSUMMON_MANUAL_DESPAWN))
            {
                m.guid = c->GetGUID();
                c->SetHomePosition(pos);
                uint32 const health = (heroic ? Tune::kSquadHealthHeroic : Tune::kSquadHealthNormal)
                    [std::size_t(s.kind)];
                if (npc_kromcrush_squad_rework* ai = SquadAI(c))
                    ai->Bind(s.group, s.index, health);
                ++placed;
            }
            _members.push_back(m);
        }
        Log("squad-placed", Acore::StringFormat("members={} of {} heroic={}", placed, kSquadSize, heroic ? 1 : 0));
    }

    // `corpses` false: a dead member's body stays (the yield, R-1-N M1); a wipe or reset despawns the lot.
    void DespawnSquad(bool corpses = true)
    {
        for (Member const& m : _members)
            if (Creature* c = MemberCreature(m))
                if (corpses || c->IsAlive())
                    c->DespawnOrUnsummon();
        _members.clear();
        _deadCount = 0;
        _squadSpawned = false;
    }

    // He died with members standing: they stay as trash on the way to the King, orders off.
    void LeaveSquadAsTrash()
    {
        uint32 left = 0;
        for (Member const& m : _members)
            if (!m.dead)
                if (Creature* c = MemberCreature(m))
                    if (npc_kromcrush_squad_rework* ai = SquadAI(c))
                    {
                        ai->Unbind();
                        ++left;
                    }
        Log("squad-left", Acore::StringFormat("members={}", left));
    }

    // CK1 / CK2: group `g` joins the fight on `who`.
    void PullGroup(std::size_t g, Unit* who, char const* why)
    {
        if (g >= kGroupCount || GroupInFight(g))
            return;
        uint32 joined = 0;
        for (Member& m : _members)
        {
            if (m.group != g || m.dead)
                continue;
            m.called = true;
            if (Creature* c = MemberCreature(m))
                if (npc_kromcrush_squad_rework* ai = SquadAI(c))
                {
                    ai->Release(who);
                    if (_engaged)
                        Mechanic::TrackUnit(me, c);
                    ++joined;
                }
        }
        bool const early = std::string(why) != "call";
        if (early && me->IsAlive())
            Talk(SAY_NOT_CALLED);
        Log(early ? "pulled-early" : "call", Acore::StringFormat("group={} why={} members={} who={}", g + 1, why,
            joined, who ? who->GetName() : "-"));
        if (!_engaged && me->IsAlive() && !me->IsInCombat() && who && who->IsAlive())
            AttackStart(who);
    }

    void Call()
    {
        std::array<bool, kGroupCount> inFight{};
        for (std::size_t g = 0; g < kGroupCount; ++g)
            inFight[g] = GroupInFight(g);
        int const g = NextGroupToCall(inFight);
        _callAt = g < 0 ? std::numeric_limits<uint64>::max() : NextDue(_callAt, Tune::kCallEveryMs, _now);
        if (g < 0)
            return;
        Talk(SAY_CALL);
        Unit* target = me->GetVictim();
        PullGroup(std::size_t(g), target, "call");
    }

    // CK2 "run into": a player within 8 yd of a waiting member pulls its group. R16 (F-1e): this is also the bots'
    // early pull: a bot standing on RankPullSpot(next rank) brings exactly that rank in (F-1b owns the bot side).
    void PollRunInto()
    {
        if (!_squadSpawned || !me->IsAlive() || me->IsInEvadeMode())
            return;
        for (Member const& m : _members)
        {
            if (m.called || m.dead)
                continue;
            Creature* c = MemberCreature(m);
            if (!c || !c->IsAlive())
                continue;
            for (Player* player : PlayersNear(c, Tune::kRunIntoYd))
                if (c->IsValidAttackTarget(player))
                {
                    Log("run-into", Acore::StringFormat("player={} group={} yd={:.1f}", player->GetName(), m.group + 1,
                        c->GetDistance(player)));
                    PullGroup(m.group, player, "run-into");
                    return;
                }
        }
    }

    // F-1e (R-1-N Minor 6): a called member that evaded walks back to its rank out of combat; while he fights, it
    // rejoins on his victim (the tank he is reaching), so the favor's last bodies never stand out of the bots' reach.
    void PollStrays()
    {
        Unit* victim = me->GetVictim();
        if (!victim || !victim->IsAlive())
            return;
        for (Member const& m : _members)
        {
            if (!m.called || m.dead)
                continue;
            Creature* c = MemberCreature(m);
            npc_kromcrush_squad_rework* ai = SquadAI(c);
            if (!ai || !ai->Rejoin(victim))
                continue;
            Mechanic::TrackUnit(me, c);
            Log("rejoin", Acore::StringFormat("kind={} group={} on={}", KindName(m.kind), m.group + 1,
                victim->GetName()));
        }
    }

    // The members of the fight who hear `o` (CK3-CK5: Mastiffs only the chase).
    std::vector<Creature*> Hearers(Order o) const
    {
        std::vector<Creature*> out;
        for (Member const& m : _members)
            if (m.called && !m.dead && Hears(m.kind, o))
                if (Creature* c = MemberCreature(m))
                    if (c->IsAlive() && c->IsInCombat())
                        out.push_back(c);
        return out;
    }

    // ---- CK3-CK5 the orders ----------------------------------------------------------------------------------------

    bool StartOrder()
    {
        Order const o = OrderAt(_orderIndex);
        std::vector<Creature*> const hearers = Hearers(o);
        if (hearers.empty())
        {
            Talk(SAY_NOBODY);
            ++_orderIndex;
            _orderAt = NextDue(_orderAt, Tune::OrderEveryMs(_heroic), _now);
            Log("order-nobody", Acore::StringFormat("order={}", OrderName(o)));
            return false;
        }
        SpellCastResult const result = me->CastSpell(me, OrderSpell(o, _heroic), false);
        if (result != SPELL_CAST_OK)
        {
            _orderAt = _now + Tune::kRetryMs;   // rule 15
            Log("order-refused", Acore::StringFormat("order={} result={}", OrderName(o), uint32(result)));
            return false;
        }
        _orderAt = NextDue(_orderAt, Tune::OrderEveryMs(_heroic), _now);
        _orderPending = true;
        Talk(OrderText(o));
        _signed.clear();
        for (Creature* c : hearers)
        {
            c->CastSpell(c, OrderSign(o), true);
            _signed.push_back(c->GetGUID());
        }
        Log("order", Acore::StringFormat("order={} hearers={} cast={} next_in={}", OrderName(o), hearers.size(),
            Tune::OrderCastMs(_heroic), _orderAt - _now));
        return true;
    }

    void ClearSigns()
    {
        for (ObjectGuid const& guid : _signed)
            if (Creature* c = ObjectAccessor::GetCreature(*me, guid))
                for (std::size_t i = 0; i < kOrderCount; ++i)
                    c->RemoveAurasDueToSpell(OrderSign(Order(i)));
        _signed.clear();
    }

    void LandOrder(Order o, char const* how)
    {
        std::vector<Creature*> const hearers = Hearers(o);
        if (hearers.empty())
        {
            Log("order-landed-nobody", Acore::StringFormat("order={} how={}", OrderName(o), how));
            return;
        }
        switch (o)
        {
            case Order::Shields:
                LandShields(hearers);
                break;
            case Order::Chase:
                LandChase(hearers);
                break;
            case Order::Smash:
                LandSmash(hearers);
                break;
        }
        Log("order-landed", Acore::StringFormat("order={} how={} hearers={}", OrderName(o), how, hearers.size()));
    }

    void LandShields(std::vector<Creature*> const& hearers)
    {
        for (Creature* c : hearers)
        {
            Member* m = Find(c->GetGUID());
            npc_kromcrush_squad_rework* ai = SquadAI(c);
            if (!m || !ai)
                continue;
            if (m->standing.shields < 255)
                ++m->standing.shields;
            float const pct = ShieldsPct(_heroic, _heroic ? m->standing.shields : 1);
            ai->SetShields(pct, _heroic);
        }
    }

    // CK4: a random player (not his tank while another stands, not the last mark while another stands: rule 46).
    Player* PickMark()
    {
        std::vector<Player*> players = PlayersNear(me, Tune::kRandomPlayerYd + 40.f);
        std::vector<Player*> pick;
        Unit const* tank = me->GetVictim();
        for (Player* p : players)
            if (p != tank && p->GetGUID() != _lastMark)
                pick.push_back(p);
        if (pick.empty())
            for (Player* p : players)
                if (p != tank)
                    pick.push_back(p);
        if (pick.empty())
            pick = players;
        return pick.empty() ? nullptr : pick[RandomIndex(pick.size())];
    }

    void LandChase(std::vector<Creature*> const& hearers)
    {
        Player* mark = PickMark();
        if (!mark)
        {
            Log("chase-no-mark", "no player to mark");
            return;
        }
        EndChase("new-mark");
        _mark = mark->GetGUID();
        _lastMark = _mark;
        uint32 const markMs = _heroic ? Tune::kStandingMs : Tune::kChaseMs;
        SetAuraDuration(me, mark, SPELL_MARK, int32(markMs));
        _chaseEndAt = _heroic ? 0 : _now + Tune::kChaseMs;
        float topSpeed = 0.f;
        for (Creature* c : hearers)
        {
            Member* m = Find(c->GetGUID());
            npc_kromcrush_squad_rework* ai = SquadAI(c);
            if (!m || !ai)
                continue;
            if (m->standing.chase < 255)
                ++m->standing.chase;
            uint32 const landings = _heroic ? m->standing.chase : 1;
            float const speed = ChaseSpeedPct(_heroic, landings);
            if (ChaseSpeedCeilingReached(landings))
                Log("chase-ceiling", Acore::StringFormat("landings={} speed={:.0f}", landings, speed));
            topSpeed = std::max(topSpeed, speed);
            ai->StartChase(mark, speed, _heroic);
            _flee[c->GetGUID()] = RegisterFlee(c, mark, markMs);
        }
        Log("chase", Acore::StringFormat("mark={} chasers={} speed<={:.0f} standing={} tag={}", mark->GetName(),
            _flee.size(), topSpeed, _heroic ? 1 : 0, kTagLittleOne));
    }

    // The flee circle on a chaser for the mark (G1-N 591; BM-D2's flee toward the ranged).
    MechanicHandle RegisterFlee(Creature* chaser, Player* mark, uint32 lastMs)
    {
        BossMechanics::Eligibility who;
        who.carriers.insert(mark->GetGUID());
        who.playersOnly = true;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(chaser), Tune::kChaseCatchYd, Ms(500));
        ref.Persistent(Ms(lastMs), Ms(500)).Eligible(who).NoTelegraph()
            .Flee(BossMechanics::Flee::Spec().TowardRoles(BossMechanics::Flee::kTowardRanged).TankStays(true))
            .Tag(kTagLittleOne);
        MechanicHandle const h = ref.Handle();
        Track(h);
        return h;
    }

    void EndChase(char const* why)
    {
        if (_mark.IsEmpty() && _flee.empty())
            return;
        for (auto& [guid, handle] : _flee)
        {
            CancelHandle(handle);
            if (Creature* c = ObjectAccessor::GetCreature(*me, guid))
                if (npc_kromcrush_squad_rework* ai = SquadAI(c))
                    ai->EndChase();
        }
        _flee.clear();
        if (Player* mark = ObjectAccessor::GetPlayer(*me, _mark))
            mark->RemoveAurasDueToSpell(SPELL_MARK);
        if (!_mark.IsEmpty())
            Log("chase-end", Acore::StringFormat("why={}", why));
        _mark.Clear();
        _chaseEndAt = 0;
    }

    void UpdateChaseState()
    {
        if (_mark.IsEmpty())
            return;
        Player* mark = ObjectAccessor::GetPlayer(*me, _mark);
        if (!CountsAsPlayer(mark))
            EndChase("mark-gone");
        else if (_chaseEndAt && _now >= _chaseEndAt)
            EndChase("time");
    }

    // CK5: each Captain and Reaver hearer winds up; the Mage-Lord's Flamestrike under a random player.
    void LandSmash(std::vector<Creature*> const& hearers)
    {
        std::vector<Creature*> smashers;
        for (Creature* c : hearers)
        {
            Kind const k = KindOf(c);
            if (k == Kind::MageLord)
            {
                if (Player* target = RandomPlayerNear(c, Tune::kRandomPlayerYd))
                    Flamestrike(me, target, _heroic, _bounds, [this](MechanicHandle h) { Track(h); });
                continue;
            }
            smashers.push_back(c);
            if (!_heroic)
                continue;
            if (Member* m = Find(c->GetGUID()))
            {
                if (m->standing.smash < 255)
                    ++m->standing.smash;
                m->smashAt = _now + Tune::kSmashWindUpMs + SmashStandingMs(m->standing.smash);
                if (npc_kromcrush_squad_rework* ai = SquadAI(c))
                    ai->SetSmashStanding(true);
            }
        }
        StartSmash(smashers, false);
    }

    void StartSmash(std::vector<Creature*> const& smashers, bool standing)
    {
        if (smashers.empty())
            return;
        Smash s;
        s.id = ++_smashSeq;
        s.until = _now + Tune::kSmashWindUpMs + 1000;
        s.pct = _heroic ? Tune::kSmashHeroicPct : Tune::kSmashNormalPct;
        s.standing = standing;
        for (Creature* c : smashers)
        {
            npc_kromcrush_squad_rework* ai = SquadAI(c);
            if (!ai || !ai->StartSmashBar(s.id))
                continue;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(c), Tune::kSmashYd, Ms(Tune::kSmashWindUpMs));
            ref.Within(_bounds).Color(BossMechanics::Color::Red).Tag(kTagSmash);
            s.circles[c->GetGUID()] = ref.Handle();
            Track(ref.Handle());
        }
        if (s.circles.empty())
            return;
        Log("smash", Acore::StringFormat("batch={} smashers={} pct={:.0f} standing={}", s.id, s.circles.size(), s.pct,
            standing ? 1 : 0));
        _smashes.push_back(std::move(s));
    }

    void UpdateSmashes()
    {
        for (auto it = _smashes.begin(); it != _smashes.end();)
        {
            if (_now < it->until)
            {
                ++it;
                continue;
            }
            for (auto& [guid, handle] : it->circles)
                CancelHandle(handle);
            it = _smashes.erase(it);
        }
    }

    // CK5 heroic: a member under a standing Smash smashes again every 12 s, 3 s sooner a further landing.
    void UpdateStandingSmash()
    {
        if (!_heroic)
            return;
        for (Member& m : _members)
        {
            if (m.dead || !m.standing.smash || !m.smashAt || _now < m.smashAt)
                continue;
            Creature* c = MemberCreature(m);
            if (!c || !c->IsAlive())
                continue;
            if (c->HasUnitState(UNIT_STATE_LOST_CONTROL) || c->HasUnitState(UNIT_STATE_CASTING))
            {
                m.smashAt = _now + Tune::kRetryMs;
                continue;
            }
            m.smashAt = _now + Tune::kSmashWindUpMs + SmashStandingMs(m.standing.smash);
            StartSmash({ c }, true);
        }
    }

    // ---- CK6 Mortal Cleave -----------------------------------------------------------------------------------------

    bool StartCleave()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        me->SetFacingToObject(victim);
        SpellCastResult const result = me->CastSpell(me, SPELL_MORTAL_CLEAVE, false);
        if (result != SPELL_CAST_OK)
        {
            _cleaveAt = _now + Tune::kRetryMs;  // rule 15
            Log("cleave-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _cleaveAt = NextDue(_cleaveAt, Tune::kCleaveEveryMs, _now);
        float const pct = (_heroic ? Tune::kCleaveHeroicPct : Tune::kCleaveNormalPct) * TemperMult(_temper);
        Position apex = me->GetPosition();
        apex.SetOrientation(me->GetAngle(victim));
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kCleaveAngleDeg, Tune::kCleaveYd), Ms(Tune::kCleaveCastMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_MORTAL_CLEAVE_HIT)
            .Rider(SPELL_MORTAL_WOUND).Within(_bounds).Color(BossMechanics::Color::Red).Tag(kTagMortalCleave);
        _cleaveZone = ref.Handle();
        Track(_cleaveZone);
        Log("cleave", Acore::StringFormat("target={} pct={:.1f} temper={} next_in={}", victim->GetName(), pct, _temper,
            _cleaveAt - _now));
        return true;
    }

    // ---- CK8 the favor ---------------------------------------------------------------------------------------------

    // Returns true when he yielded (the AI stands down).
    // `summons` holds only his own summons (looks, stalkers): the squad is not in it (JustSummoned), so the kit's
    // Yield never despawns the squad's corpses (R-1-N M1).
    bool DecideTheFavor()
    {
        YieldSpec spec;
        spec.why = "no-one-left-to-order";
        spec.clearPlayerAuras = { SPELL_MARK, SPELL_MORTAL_WOUND, SPELL_DEMORALIZED, SPELL_REND, SPELL_TENDON_RIP };
        spec.summons = &summons;
        _yielding = true;   // F-1e (R-1-N Minor 4): the kit's interrupt is no kicked order
        YieldResult const result = Yield(me, BOSS_KROMCRUSH, spec);
        _yielding = false;
        Log("yield", Acore::StringFormat("result={} temper={} stopped={}", YieldResultName(result), _temper,
            _ordersStopped));
        if (result != YieldResult::Yielded)
        {
            _yieldRefused = true;   // refused: the fight goes on to his death (no favor)
            return false;
        }
        Talk(SAY_YIELD);    // F-1e (R-1-N nit): only once the yield is known
        StandDown();
        return true;
    }

    // After the yield: KT-DM ended his encounter, despawned his summons and walks him to his spot before the arena;
    // the rest of the fight's state goes here (no registry call: the encounter is over).
    void StandDown()
    {
        _live.clear();
        _flee.clear();
        _smashes.clear();
        _cleaveZone = {};
        _mark.Clear();
        _signed.clear();
        _engaged = false;
        _orderPending = false;
        _arena.Reset();
        events.Reset();
        scheduler.CancelAll();
        me->RemoveAurasDueToSpell(SPELL_TEMPER);
        // F-1e (R-1-N M1): the bodies stay for their loot (Ogre Warbeads, the Shackle Key) and go with corpse decay;
        // only a living member (none, at a yield) is despawned.
        DespawnSquad(false);
    }

    // ---- idle ------------------------------------------------------------------------------------------------------

    void UpdateIdle(uint32 diff)
    {
        if (!me->IsAlive() || _engaged || me->IsInEvadeMode())
            return;
        _idleMs += diff;
        if (_idleMs < Tune::kIdleTickMs)
            return;
        _idleMs = 0;
        SpawnSquad();
        KingDeadLook();
    }

    // Stock rows 19-20 (kept, spec "His return to a friendly faction after the King dies"): the King dead, he turns
    // to the ogres' faction 45 with his gossip and quests (npcflag 3). Not while yielded (KT-DM's state is his then).
    void KingDeadLook()
    {
        if (_kingDeadApplied || IsYielded(me) || !instance || instance->GetData(DATA_NORTH_WING) != kKingDeadWord)
            return;
        _kingDeadApplied = true;
        me->SetFaction(kFactionGordokFriendly);
        me->ReplaceAllNpcFlags(NPCFlags(UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER));
        Log("king-dead", "faction 45, npcflag 3 (stock rows 19-20)");
    }

    // ---- bots ------------------------------------------------------------------------------------------------------

    // Interrupts: his three orders first, then Frostbolt, then Shadow Shock. Kill order: Mastiffs, the Mage-Lord,
    // Captains, Reavers, then him (normal: a shielded member waits for its shield; heroic shields never end). The
    // DPS hold him at 12% while any member lives (s7 #28 A: the tank keeps hitting). A waiting member is never
    // touched (CK2, ruling 130). The chase: controls by kind on the chasers (no taunt), the mark's bearer never
    // casts them, due within 10 yd of the mark; the flee circle on each chaser.
    void Describe()
    {
        BossMechanics::Descriptor d;
        for (bool heroic : { false, true })
            for (std::size_t i = 0; i < kOrderCount; ++i)
                d.interrupts.emplace_back(DireMaulKromcrush::NPC_KROMCRUSH, OrderSpell(Order(i), heroic), 3);
        d.interrupts.emplace_back(NPC_SQUAD_MAGE_LORD, SPELL_FROSTBOLT, 2);
        d.interrupts.emplace_back(NPC_SQUAD_MAGE_LORD, SPELL_FROSTBOLT_H, 2);
        d.interrupts.emplace_back(NPC_SQUAD_CAPTAIN, SPELL_SHADOW_SHOCK, 1);

        BossMechanics::Condition const unshielded = _heroic ? BossMechanics::Condition::Always()
            : BossMechanics::Condition::LacksAura(SPELL_SHIELDS);
        d.targets.emplace_back(NPC_SQUAD_MASTIFF, 5, BossMechanics::Who::Dps, unshielded);
        d.targets.emplace_back(NPC_SQUAD_MAGE_LORD, 4, BossMechanics::Who::Dps, unshielded);
        d.targets.emplace_back(NPC_SQUAD_CAPTAIN, 3, BossMechanics::Who::Dps, unshielded);
        d.targets.emplace_back(NPC_SQUAD_REAVER, 2, BossMechanics::Who::Dps, unshielded);
        d.targets.emplace_back(DireMaulKromcrush::NPC_KROMCRUSH, 1, BossMechanics::Who::Dps);

        for (std::size_t k = 0; k < kKindCount; ++k)
            d.ignores.push_back(BossMechanics::IgnoreEntry(EntryOf(Kind(k)), BossMechanics::Condition::Custom(
                [](Unit const* unit) { return unit && !unit->IsInCombat(); })));
        std::vector<BossMechanics::Condition> hold;
        hold.push_back(BossMechanics::Condition::BelowPct(Tune::kHoldPct));
        hold.push_back(BossMechanics::Condition::Phase(kPhaseSquadAlive));
        d.ignores.push_back(BossMechanics::IgnoreEntry(DireMaulKromcrush::NPC_KROMCRUSH,
            BossMechanics::Condition::AllOf(std::move(hold))).For(BossMechanics::Who::Dps));

        uint8 constexpr kinds = BossMechanics::kAllControlBits
            & uint8(~BossMechanics::ControlBit(BossMechanics::ControlKind::Taunt));
        for (std::size_t k = 0; k < kKindCount; ++k)
        {
            uint32 const entry = EntryOf(Kind(k));
            d.controls.push_back(BossMechanics::ControlEntry::Kinds(entry, kinds).WhileAura(SPELL_CHASE)
                .Protect(SPELL_MARK, Tune::kControlProtectYd));
            d.holds.push_back(BossMechanics::HoldEntry::Controls(entry, SPELL_CHASE, kinds));
        }
        Mechanic::Describe(me, std::move(d));
    }

    // ---- bookkeeping, cleanup --------------------------------------------------------------------------------------

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    void CancelHandle(MechanicHandle& handle)
    {
        if (handle)
            Mechanic::Cancel(me, handle);
        handle = {};
    }

    std::string Until(uint64 at) const
    {
        if (at == std::numeric_limits<uint64>::max())
            return "never";
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    void Log(char const* mechanic, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={:.1f}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), float(_now) / 1000.f));
    }

    // RB-1: everything of the pull in one place: the registry handles, the chase (the mark on the player, the flee
    // circles, the chasers' state), the smashes, his bars, his Temper, the players' auras of the fight, the clocks,
    // counters and latches, the leash; with `squad` the squad itself (a wipe: a fresh squad at the next idle tick).
    // Safe twice.
    void Cleanup(char const* why, bool squad)
    {
        bool const was = _engaged;
        bool const hadSquad = squad && !_members.empty();
        _engaged = false;
        EndChase(why);
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _flee.clear();
        _smashes.clear();
        _cleaveZone = {};
        _orderPending = false;  // F-1e (R-1-N Minor 4): the interrupt below is no kicked order
        ClearSigns();
        summons.DespawnAll();
        if (me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        me->RemoveAurasDueToSpell(SPELL_TEMPER);
        uint32 cleared = 0;
        if (squad)
        {
            DespawnSquad();
            if (Map* map = me->FindMap())
                for (auto const& ref : map->GetPlayers())
                    if (Player* player = ref.GetSource())
                        for (uint32 spell : { SPELL_MARK, SPELL_MORTAL_WOUND, SPELL_DEMORALIZED, SPELL_REND,
                            SPELL_TENDON_RIP, SPELL_SUNDER_ARMOR, SPELL_FROSTBOLT_H })
                            if (player->HasAura(spell))
                            {
                                player->RemoveAurasDueToSpell(spell);
                                ++cleared;
                            }
        }
        _now = 0;
        _callAt = 0;
        _orderAt = 0;
        _cleaveAt = 0;
        _orderIndex = 0;
        _orderPending = false;
        _ordersStopped = 0;
        _ogresDead = 0;
        _temper = 0;
        _smashSeq = 0;
        _yieldRefused = false;
        _lastMark.Clear();
        _arena.Reset();
        if (was || cleared || hadSquad)
            Log("cleanup", Acore::StringFormat("why={} squad={} auras-cleared={}", why, squad ? 1 : 0, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds _bounds;
    std::vector<Member> _members;
    std::vector<MechanicHandle> _live;
    std::map<ObjectGuid, MechanicHandle> _flee;
    std::vector<Smash> _smashes;
    std::vector<ObjectGuid> _signed;
    MechanicHandle _cleaveZone;
    ObjectGuid _mark;
    ObjectGuid _lastMark;
    uint64 _now = 0;
    uint64 _callAt = 0;
    uint64 _orderAt = 0;
    uint64 _cleaveAt = 0;
    uint64 _chaseEndAt = 0;
    uint32 _orderIndex = 0;
    uint32 _ordersStopped = 0;
    uint32 _deadCount = 0;
    uint32 _ogresDead = 0;
    uint32 _temper = 0;
    uint32 _smashSeq = 0;
    uint32 _pollMs = 0;
    uint32 _idleMs = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _orderPending = false;
    bool _squadSpawned = false;
    bool _yieldRefused = false;
    bool _yielding = false;
    bool _kingDeadApplied = false;
};

// ---- the squad's calls into Kromcrush ------------------------------------------------------------------------------

namespace
{
    boss_captain_kromcrush_rework* KromcrushOf(Creature* member)
    {
        TempSummon* summon = member ? member->ToTempSummon() : nullptr;
        Unit* summoner = summon ? summon->GetSummonerUnit() : nullptr;
        Creature* boss = summoner ? summoner->ToCreature() : nullptr;
        if (!boss || boss->GetEntry() != DireMaulKromcrush::NPC_KROMCRUSH || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_captain_kromcrush_rework*>(boss->AI());
    }
}

void npc_kromcrush_squad_rework::PulledEarly(Unit* who)
{
    if (!_waiting || !who)
        return;
    Player* player = who->GetCharmerOrOwnerPlayerOrPlayerItself();
    if (!player)
        return;
    if (boss_captain_kromcrush_rework* boss = KromcrushOf(me))
        boss->MemberPulled(me, player);
    else
        Release(player);    // no captain: it fights on its own
}

void npc_kromcrush_squad_rework::JustDied(Unit* /*killer*/)
{
    CancelMine();
    if (boss_captain_kromcrush_rework* boss = KromcrushOf(me))
        boss->MemberDied(me);
    ClearOrders();
}

void npc_kromcrush_squad_rework::OnSpellCast(SpellInfo const* spell)
{
    if (!spell)
        return;
    if (spell->Id == SPELL_SMASH_BAR)
    {
        uint32 const batch = _smashBatch;
        _smashBatch = 0;
        if (boss_captain_kromcrush_rework* boss = KromcrushOf(me))
            boss->SmashStruck(me, batch);
    }
    else if (spell->Id == SPELL_SHOUT_BAR)
    {
        for (Player* player : PlayersNear(me, Tune::kShoutYd + 1.f))
            if (me->GetExactDist2d(player) <= Tune::kShoutYd
                && std::fabs(player->GetPositionZ() - me->GetPositionZ()) <= Tune::kSmashZBandYd)
                me->CastSpell(player, SPELL_DEMORALIZED, true);
        CancelOne(_shout);
    }
    else if (spell->Id == SPELL_REAVER_CLEAVE_BAR)
        _cleave = {};
}

void npc_kromcrush_squad_rework::OnSpellFailed(SpellInfo const* spell)
{
    if (!spell)
        return;
    if (spell->Id == SPELL_SMASH_BAR)
    {
        uint32 const batch = _smashBatch;
        _smashBatch = 0;
        if (boss_captain_kromcrush_rework* boss = KromcrushOf(me))
            boss->SmashFailed(me, batch);
    }
    else if (spell->Id == SPELL_SHOUT_BAR)
        CancelOne(_shout);
    else if (spell->Id == SPELL_REAVER_CLEAVE_BAR)
        CancelOne(_cleave);
}

Creature* npc_kromcrush_squad_rework::ShapeOwner()
{
    boss_captain_kromcrush_rework* boss = KromcrushOf(me);
    return boss && boss->Fighting() ? boss->Body() : me;
}

// --------------------------------------------------------------------------------------------------------------------
// `.dbtest diremaul kromcrush`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_captain_kromcrush_rework* KromcrushAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulKromcrush::NPC_KROMCRUSH);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_captain_kromcrush_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Captain Kromcrush is not running boss_captain_kromcrush_rework (check "
                "the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_captain_kromcrush_rework* ai = KromcrushAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("{}", "Captain Kromcrush is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("kromcrush {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, DireMaulKromcrush::NPC_KROMCRUSH, BOSS_KROMCRUSH);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_captain_kromcrush_rework* ai = KromcrushAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("kromcrush: {}", ai->DescribeState());
        return true;
    }

    bool HandleCall(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CALL, "call"); }
    bool HandleOrder(ChatHandler* handler) { return Fire(handler, ACTION_TEST_ORDER, "order"); }
    bool HandleShields(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SHIELDS, "shields"); }
    bool HandleChase(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CHASE, "chase"); }
    bool HandleSmash(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SMASH, "smash"); }
    bool HandleCleave(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CLEAVE, "cleave"); }
    bool HandleSquad(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SQUAD_DOWN, "squad"); }
    bool HandleFavor(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FAVOR, "favor"); }
    bool HandlePull(ChatHandler* handler) { return Fire(handler, ACTION_TEST_PULL, "pull"); }

    ChatCommandTable const& KromcrushTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",       HandleInfo,       SEC_GAMEMASTER, Console::No },
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "call",       HandleCall,       SEC_GAMEMASTER, Console::No },
            { "order",      HandleOrder,      SEC_GAMEMASTER, Console::No },
            { "shields",    HandleShields,    SEC_GAMEMASTER, Console::No },
            { "chase",      HandleChase,      SEC_GAMEMASTER, Console::No },
            { "smash",      HandleSmash,      SEC_GAMEMASTER, Console::No },
            { "cleave",     HandleCleave,     SEC_GAMEMASTER, Console::No },
            { "squad",      HandleSquad,      SEC_GAMEMASTER, Console::No },
            { "favor",      HandleFavor,      SEC_GAMEMASTER, Console::No },
            { "pull",       HandlePull,       SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_captain_kromcrush_rework()
{
    RegisterDungeonReworkCreatureAI(boss_captain_kromcrush_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_kromcrush_squad_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("kromcrush", KromcrushTestCommands());
    RegisterKromcrushCourtMove();
}
