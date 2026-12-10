/*
 * mod-dungeon-bosses, the shared dungeon kit (Razorfen Kraul KT-RFK H6, .agents/plans/razorfen-kraul-build/
 * razorfen-kraul-build.HANDOFF.md section 3.11, rule 86; RK LESSONS W14 and flags F1, F5): BarLatch, the one cast-bar
 * latch every boss bar uses (a kickable heal, a bar that must land, a filler). Never a per-boss copy.
 *
 * Why (Wailing Caverns, fixed by hand in five bosses: Cobrahn, Anacondra, Pythas, Serpentis, Mutanus): a boss keeps
 * "my bar is up" to gate its other casts and its melee, and clears it in OnSpellCast (landed) or OnSpellFailed
 * (interrupted). A cast that fails at its end (Spell::_cast re-runs CheckCast: the target died, dreams, left line of
 * sight or range; Spell::update cancels when the target leaves the map) calls neither hook, so the flag stays set and
 * the boss stops casting and meleeing for good. Bots add a second hole: a bar started while a kick's school lockout
 * runs is refused (`bar-refused result=67`).
 *
 * How this latch closes both, by construction:
 *   - Busy(me) never trusts the stored flag: it is busy only while the bar's spell is really current (or the boss is
 *     casting anything). A stale latch cannot gate a single tick, even in a boss that forgot Check.
 *   - Check(me) once per tick (before the gate) turns a stale latch into a `Lost` result: logged `bar-lost`, no kick
 *     counted, a retry delay handed back. Start also clears a stale latch it finds.
 *   - Start waits out a school lockout (`Locked`, one `bar-locked` line per lockout) instead of casting into it.
 *   - Start arms the latch before CastSpell, so an instant bar's OnSpellCast (inside CastSpell) resolves it, and a
 *     refused cast disarms it again; OnSpellFailed during Start is ignored (the refusal is the result).
 *   - Cancel(me) disarms first, then interrupts: the boss's own interrupt (a phase change, a merge) is never a kick.
 *   - A failure on a dead caster (the death interrupt runs before JustDied) is `Died`: no kick, no retry.
 *
 * The pure half (state and rules: Arm, Landed, Failed, Lost, NoteLock, Busy) is inline and host-tested by
 * tests/kit_bar_latch_test.cpp; the engine half (Start, Check, Busy(me), OnSpellCast, OnSpellFailed, Cancel) is in
 * DungeonKitBarLatch.cpp and pinned by the same test's source checks.
 *
 * Use (one latch per casting unit; an add with bars owns its own):
 *
 *     DungeonKit::BarLatch _bars{ "rfk", "charlga" };
 *     DungeonKit::BarSpec const kChainBolt{ .spell = SPELL_CHAIN_BOLT, .tag = BAR_CHAIN_BOLT, .name = "chain-bolt",
 *                                           .kickable = true };
 *
 *     void UpdateAI(uint32 diff) override
 *     {
 *         ...
 *         if (auto r = _bars.Check(me))       // every tick, before the gate
 *             OnBarEnded(*r);
 *         if (_bars.Busy(me))
 *             return;
 *         if (_now >= _boltAt)
 *         {
 *             _boltAt = _now + kBoltEveryMs;
 *             if (_bars.Start(me, target, kChainBolt) != DungeonKit::BarStart::Started)
 *                 _boltAt = _now + _bars.RetryMs(kChainBolt);     // locked, refused or busy: try again soon
 *         }
 *         if (!_bars.Busy(me))
 *             DoMeleeAttackIfReady();
 *     }
 *     void OnSpellCast(SpellInfo const* spell) override
 *     {
 *         BossAI::OnSpellCast(spell);
 *         if (auto r = _bars.OnSpellCast(me, spell))
 *             OnBarEnded(*r);
 *     }
 *     void OnSpellFailed(SpellInfo const* spell) override
 *     {
 *         BossAI::OnSpellFailed(spell);
 *         if (auto r = _bars.OnSpellFailed(me, spell))
 *             OnBarEnded(*r);
 *     }
 *     void OnBarEnded(DungeonKit::BarResult const& r)   // r.Landed(): the effect; r.CountsAsKick(): the reward;
 *     {                                                 // r.retryMs: when to try that bar again (0: its own timer)
 *         ...
 *     }
 *     // Reset / EnterEvadeMode (alive): _bars.Cancel(me); JustDied: _bars.Reset().
 *
 * Not for channels: OnSpellCast fires when a channel starts, so the latch reads a channel as landed at its start.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_BAR_LATCH_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_BAR_LATCH_H

#include <cstdint>
#include <optional>

class Creature;
class SpellInfo;
class Unit;

namespace DungeonKit
{
    // How a bar ended.
    enum class BarEnd : std::uint8_t
    {
        Landed,         // OnSpellCast: the effect lands
        Kicked,         // OnSpellFailed with the bar's school locked: a kick (the lockout comes before the interrupt)
        Interrupted,    // OnSpellFailed without a lockout: a stun, a silence, a fear, a charm
        Lost,           // neither hook: the cast is no longer current (failed at its end)
        Died            // the caster is dead (the death interrupt, or found dead by Check)
    };

    // What Start did.
    enum class BarStart : std::uint8_t
    {
        Started,        // armed and cast (an instant bar may already have landed through OnSpellCast)
        Locked,         // the bar's school is locked by a kick: not cast, wait (RetryMs)
        Refused,        // CastSpell refused it (logged `bar-refused result=<SpellCastResult>`), no spell, or no caster
        Busy            // a bar of this latch is still casting, or the caster is casting something else
    };

    struct BarSpec
    {
        std::uint32_t spell = 0;
        std::uint32_t tag = 0;              // the boss's own bar id, handed back in the result
        char const* name = "bar";           // the log's bar=<name>
        bool kickable = false;              // the interrupt is the reward: Kicked or Interrupted counts, no retry
        std::uint32_t retryMs = 1000;       // a bar that did not land (and is not a counted kick): try again after this
    };

    struct BarResult
    {
        BarEnd end = BarEnd::Landed;
        std::uint32_t tag = 0;
        std::uint32_t spell = 0;
        std::uint64_t target = 0;           // raw guid of Start's target (0: none): ObjectGuid(r.target)
        bool kickable = false;
        std::uint32_t retryMs = 0;          // > 0: try this bar again after it (Lost; an Interrupted must-land bar)

        bool Landed() const { return end == BarEnd::Landed; }
        // The interrupt reward: a kickable bar kicked or interrupted while its caster lived (WC precedent: any
        // interrupt counts; read `end == BarEnd::Kicked` for kicks only).
        bool CountsAsKick() const { return kickable && (end == BarEnd::Kicked || end == BarEnd::Interrupted); }
    };

    class BarLatch
    {
    public:
        BarLatch(char const* dungeon = "kit", char const* boss = "boss") : _dungeon(dungeon), _boss(boss) { }

        // ---- the engine half (DungeonKitBarLatch.cpp) ----

        // Casts spec.spell at `target` (nullptr: no explicit target), not triggered; `bp0`: CastCustomSpell's first
        // base point. Order: a dead caster or no SpellInfo is Refused; a live bar or another cast is Busy (a stale bar
        // is cleared and logged `bar-lost` first); a locked school is Locked (one `bar-locked` line a lockout); then
        // the latch arms, CastSpell runs, and a refusal disarms it (`bar-refused`).
        BarStart Start(Creature* me, Unit* target, BarSpec const& spec, std::int32_t const* bp0 = nullptr);
        // Every tick, before the gate: a bar whose spell is no longer current ends Lost (`bar-lost`); a dead caster's
        // bar ends Died. nullopt: nothing ended.
        std::optional<BarResult> Check(Creature* me);
        // The gate for every other cast and the melee: the caster is casting, or this latch's bar is really current.
        bool Busy(Creature const* me) const;
        // From the AI's hooks (call the base first). nullopt: not this latch's bar.
        std::optional<BarResult> OnSpellCast(Creature* me, SpellInfo const* spell);
        std::optional<BarResult> OnSpellFailed(Creature* me, SpellInfo const* spell);
        // Disarms, then interrupts the bar's spell if it is still current (the boss's own interrupt: never a kick, no
        // result). Reset and EnterEvadeMode while alive.
        void Cancel(Creature* me);

        // ---- the pure half (host-tested) ----

        // Forgets the bar, the lockout note and the kick count, with no interrupt (JustDied; Reset after Cancel).
        void Reset()
        {
            Unarm();
            _lockLogged = false;
            _kicks = 0;
        }

        bool Armed() const { return _armed; }
        std::uint32_t Spell() const { return _armed ? _spec.spell : 0; }
        std::uint32_t Tag() const { return _armed ? _spec.tag : 0; }
        char const* Name() const { return _armed ? _spec.name : "none"; }
        std::uint64_t Target() const { return _armed ? _target : 0; }
        // Counted kicks (CountsAsKick) since the last Reset.
        std::uint32_t Kicks() const { return _kicks; }
        // The wait after a Start that did not start (Locked, Refused, Busy): the spec's retry, at least 250 ms.
        static std::uint32_t RetryMs(BarSpec const& spec) { return spec.retryMs > 250 ? spec.retryMs : 250; }

        // Arms the latch for `spec` (Start, before CastSpell). Returns the arm's serial: Start disarms a refused cast
        // only if no hook re-armed the latch in between.
        std::uint32_t Arm(BarSpec const& spec, std::uint64_t target)
        {
            _armed = true;
            _starting = true;
            _spec = spec;
            _target = target;
            return ++_serial;
        }

        // CastSpell returned OK: the bar is running (or already landed and disarmed).
        void Started(std::uint32_t serial)
        {
            if (serial == _serial)
                _starting = false;
        }

        // CastSpell refused: the arm goes (unless a hook already ended it, or re-armed the latch).
        void Refused(std::uint32_t serial)
        {
            if (serial == _serial && _armed)
                Unarm();
        }

        // OnSpellCast of `spellId`: the bar landed.
        std::optional<BarResult> Landed(std::uint32_t spellId)
        {
            if (!_armed || spellId != _spec.spell)
                return std::nullopt;
            return End(BarEnd::Landed);
        }

        // OnSpellFailed of `spellId`. Ignored while Start is still inside CastSpell (the refusal is Start's result).
        std::optional<BarResult> Failed(std::uint32_t spellId, bool alive, bool schoolLocked)
        {
            if (!_armed || _starting || spellId != _spec.spell)
                return std::nullopt;
            if (!alive)
                return End(BarEnd::Died);
            return End(schoolLocked ? BarEnd::Kicked : BarEnd::Interrupted);
        }

        // Check's rule (W14 BarLost): armed, past Start, and its spell no longer current.
        std::optional<BarResult> Lost(bool castRunning, bool alive = true)
        {
            if (!_armed || _starting)
                return std::nullopt;
            if (!alive)
                return End(BarEnd::Died);
            if (castRunning)
                return std::nullopt;
            return End(BarEnd::Lost);
        }

        // The gate: casting anything, or this latch's bar running. A latch whose spell is gone is never busy.
        bool Busy(bool casting, bool barRunning) const
        {
            return casting || (_armed && barRunning);
        }

        // A Start found the school `locked` (true) or free (false). True: log the one `bar-locked` line of this
        // lockout now. A free school ends the lockout's note.
        bool NoteLock(bool locked)
        {
            if (!locked)
            {
                _lockLogged = false;
                return false;
            }
            if (_lockLogged)
                return false;
            _lockLogged = true;
            return true;
        }

    private:
        void Unarm()
        {
            _armed = false;
            _starting = false;
            _spec = BarSpec{};
            _target = 0;
        }

        BarResult End(BarEnd end)
        {
            BarResult r;
            r.end = end;
            r.tag = _spec.tag;
            r.spell = _spec.spell;
            r.target = _target;
            r.kickable = _spec.kickable;
            bool const retry = end == BarEnd::Lost || (end == BarEnd::Interrupted && !_spec.kickable)
                || (end == BarEnd::Kicked && !_spec.kickable);
            r.retryMs = retry ? RetryMs(_spec) : 0;
            if (r.CountsAsKick())
                ++_kicks;
            Unarm();
            return r;
        }

        char const* _dungeon;
        char const* _boss;
        BarSpec _spec;
        std::uint64_t _target = 0;
        std::uint32_t _serial = 0;
        std::uint32_t _kicks = 0;
        bool _armed = false;
        bool _starting = false;
        bool _lockLogged = false;
    };
}

#endif
