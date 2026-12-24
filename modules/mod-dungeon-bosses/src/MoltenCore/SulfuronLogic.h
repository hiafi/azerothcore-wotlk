/*
 * mod-dungeon-bosses, Molten Core D7: Sulfuron Harbinger's pure rules and numbers
 * (docs/dungeons/molten-core-sulfuron-harbinger-rework.md; HANDOFF 3.5 to 3.8, 3.12, section 7 #20 A and #21 A). No
 * engine header: tests/mcore_sulfuron_test.cpp includes it as it is. The data twin is apps/dbc-tools
 * source/npcs/molten_core/sulfuron.py (lib/test_mcore_sulfuron.py pins every shared number).
 *
 *   ids        spells 225400-225424, creatures 302320-302323, texts, the drill tags 1710-1717
 *   Tune       every number of the fight. "(default)" marks a value the boss file leaves unset (the D7 report lists
 *              them as designer questions).
 *   KindOf     heroic's fixed order: Fire, Shadow, Fire, Force
 *   Clocks     SpearAfter (every 15 s, from 6:00 every 5 s) and After (a plain grid)
 *   PickFor    whom a pulled spear flies at: the puller's own target, else by kind for a bot, else the nearest priest
 *   PickSpot   where a bot tank holds him or the pack, clear of the standards
 *   Lodge      heroic: the spears standing in flamewakers, how many of a kind in each, when each falls out again
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_SULFURON_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_SULFURON_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <vector>

namespace McSulfuron
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_SULFURON;
    constexpr std::uint32_t kPriests = 4;

    // ---- ids --------------------------------------------------------------------------------------------------------

    enum Spells : std::uint32_t
    {
        SPELL_STOCK_DARK_STRIKE     = 19777,    // kept as it is

        SPELL_SPEAR_HIT             = 225400,   // 40% within 8 yd (resolve copy, Fire)
        SPELL_STANDARD_BURN         = 225401,   // 10% every 2 s within 10 yd (resolve copy, Fire)
        SPELL_INSPIRED              = 225402,   // a flamewaker near a standard
        SPELL_PULL                  = 225403,   // the click: 2 s at the standard
        SPELL_PULL_HIT              = 225404,   // 30% to the puller (resolve copy, Fire)
        SPELL_PIERCED_PRIEST        = 225405,   // normal: +50% taken, no casts, 10 s
        SPELL_PIERCED_HIM           = 225406,   // +10% taken a stack
        SPELL_PIERCED_PRIEST_H      = 225407,   // heroic: +25% taken a stack
        SPELL_SHADOWED              = 225408,   // heroic: a Shadow spear in a priest: no casts, no healing
        SPELL_FORCED                = 225409,   // heroic: a Force spear: half attack speed, never Inspired
        SPELL_SHOUT_CAST            = 225410,   // the 1 s bar
        SPELL_SHOUT_HIT             = 225411,   // the raid's hit (resolve copy, Physical)
        SPELL_HAND_CAST             = 225412,   // the 2 s bar
        SPELL_HAND_HIT              = 225413,   // 30% within 10 yd (resolve copy, Fire)
        SPELL_PAIN                  = 225414,   // 5% every 3 s for 18 s, Magic
        SPELL_DARK_MENDING          = 225415,   // the 2 s heal: the kick
        SPELL_IMPALE_CAST           = 225416,   // the 3 s bar
        SPELL_IMPALE_HIT            = 225417,   // 60% on his tank (resolve copy, Physical)
        SPELL_IMPALED               = 225418,   // double damage from the next Impale, 30 s
        SPELL_SHADOW_MENDING        = 225419,   // heroic: a Shadow standard mends (the script's amount)
        SPELL_FORCE_PULSE           = 225420,   // heroic: a Force standard throws (look)
        SPELL_STANDARD_FIRE         = 225421,   // the fire under a standard (look)
        SPELL_SHADOW_GROUND         = 225422,   // heroic: the ground of a Shadow standard (look)
        SPELL_SHADOW_FLIGHT         = 225423,   // heroic: a Shadow spear in flight (look)
        SPELL_VOICE_BOUND           = 225424,   // heroic: a Shadow spear in him: his next Shout is halved
    };
    constexpr std::uint32_t kSpellFirst = 225400;
    constexpr std::uint32_t kSpellLast = 225424;

    enum Creatures : std::uint32_t
    {
        NPC_STANDARD_FIRE           = 302320,
        NPC_STANDARD_SHADOW         = 302321,
        NPC_STANDARD_FORCE          = 302322,
        NPC_FORCE_GROUND            = 302323,   // the disc under a Force standard (helper)
    };

    // creature_text groups of 12098 (rev_sulfuron_molten_core.sql).
    enum Texts : std::uint8_t
    {
        EMOTE_SPEAR                 = 0,
        EMOTE_HAND                  = 1,
        EMOTE_SHOUT                 = 2,
        EMOTE_IMPALE                = 3,
        EMOTE_FALL                  = 4,
    };

    enum Tags : std::uint32_t
    {
        TAG_SPEAR                   = 1710,
        TAG_BURN                    = 1711,
        TAG_PULL                    = 1712,
        TAG_SHOUT                   = 1713,
        TAG_HAND                    = 1714,
        TAG_IMPALE                  = 1715,
        TAG_HIS_SPOT                = 1716,     // bots: where his tank holds him
        TAG_PACK_SPOT               = 1717,     // bots: where the off tank holds the priests
    };

    // ---- numbers ----------------------------------------------------------------------------------------------------

    namespace Tune
    {
        constexpr std::uint32_t kPriestHealth = 65000;          // a player
        constexpr std::uint32_t kPriestHealthHeroic = 75000;

        // N1 Flame Spear
        constexpr std::uint32_t kSpearFirstMs = 5000;
        constexpr std::uint32_t kSpearEveryMs = 15000;
        constexpr std::uint32_t kWallMs = 360000;               // from 6:00...
        constexpr std::uint32_t kSpearWallMs = 5000;            // ...every 5 s
        constexpr std::uint32_t kSpearPerPlayers = 20;
        constexpr float kSpearYd = 8.f;
        constexpr std::uint32_t kSpearWarnMs = 2000;
        constexpr float kSpearPct = 40.f;

        // N2 the standard
        constexpr float kStandardYd = 10.f;
        constexpr float kBurnPct = 10.f;
        constexpr std::uint32_t kBurnTickMs = 2000;
        // (default) The fire is 2 yd wider than the spear's circle, and the shared helper lights it at once: whoever
        // stepped just out of the circle would stand in it. So the ring shows this long before the first burn.
        constexpr std::uint32_t kBurnWarnMs = 2000;
        constexpr std::uint32_t kInspireLingerMs = 5000;
        constexpr float kInspireDamagePct = 25.f;

        // N3 the pull
        constexpr std::uint32_t kPullMs = 2000;
        constexpr float kPullPct = 30.f;
        constexpr std::uint32_t kPiercedMs = 10000;
        constexpr float kPierceLossPct = 10.f;                  // of a priest's maximum health
        constexpr float kPierceLossPctHeroic = 5.f;
        constexpr float kPullerMinHealthPct = 60.f;             // bots (30% of it goes)
        constexpr std::uint32_t kBotsAfterMs = 3000;            // humans alone this long

        // N4 Rallying Shout: the bar begins on the beat, the hit lands at its end
        constexpr std::uint32_t kShoutFirstMs = 8000;
        constexpr std::uint32_t kShoutEveryMs = 10000;
        constexpr std::uint32_t kShoutCastMs = 1000;            // (default)
        constexpr float kShoutPct = 5.f;
        constexpr float kShoutPerStandardPct = 2.f;             // heroic above 20 players: ShoutPerStandard

        // N5 Hand of Ragnaros
        constexpr std::uint32_t kHandFirstMs = 12000;
        constexpr std::uint32_t kHandEveryMs = 30000;
        constexpr std::uint32_t kHandCastMs = 2000;
        constexpr float kHandYd = 10.f;
        constexpr float kHandPct = 30.f;
        constexpr float kHandThrowYd = 15.f;                    // (default)
        constexpr float kThrowSpeedZ = 7.f;

        // N6 Shadow Word: Pain
        constexpr std::uint32_t kPainFirstMs = 10000;
        constexpr std::uint32_t kPainEveryMs = 15000;
        constexpr std::uint32_t kPainPerPlayers = 5;
        constexpr float kPainPct = 5.f;
        constexpr std::uint32_t kPainTickMs = 3000;
        constexpr std::uint32_t kPainMs = 18000;

        // N7 Impale
        constexpr std::uint32_t kImpaleFirstMs = 10000;         // (default) after the last priest
        constexpr std::uint32_t kImpaleEveryMs = 20000;
        constexpr std::uint32_t kImpaleCastMs = 3000;           // section 7 #20 A: 60% after 3 s
        constexpr float kImpalePct = 60.f;
        constexpr float kImpaledFactor = 2.f;
        constexpr std::uint32_t kImpaledMs = 30000;

        // N8 Dark Mending, Dark Strike (stock timers)
        constexpr std::uint32_t kMendCastMs = 2000;
        constexpr std::uint32_t kMendFirstMinMs = 15000;
        constexpr std::uint32_t kMendFirstMaxMs = 30000;
        constexpr std::uint32_t kMendMinMs = 15000;
        constexpr std::uint32_t kMendMaxMs = 20000;
        constexpr std::uint32_t kMendRetryMs = 2000;
        constexpr float kMendRangeYd = 60.f;
        constexpr float kMendPriestPct = 15.f;
        constexpr float kMendHimPct = 3.f;
        constexpr std::uint32_t kStrikeMinMs = 4000;
        constexpr std::uint32_t kStrikeMaxMs = 7000;

        // H8 a pulled spear stays, then falls
        constexpr std::uint32_t kLodgedMs = 10000;
        constexpr std::uint32_t kFallEmoteMs = 2000;            // (default) the emote before the fall

        // H9 the kinds
        constexpr float kShadowMendPct = 2.f;                   // a second
        constexpr std::uint32_t kForceEveryMs = 5000;
        constexpr float kForceThrowYd = 10.f;                   // (default)

        // H10 Pierced has no cap by design; a ceiling far past what the spears allow, for the counter and the look
        constexpr std::uint32_t kPiercedCeiling = 40;
        // Spears in play at once (standing and lodged), a safety for the registry and the floor: past it he throws none
        constexpr std::uint32_t kSpearsCeiling = 60;

        // The bots' spots: him east, the pack west, more than the Hand's reach apart
        constexpr float kHisSpotYd = 4.f;
        constexpr float kPackSpotYd = 5.f;
        constexpr std::uint32_t kParkMs = 20000;
        constexpr std::uint32_t kParkRenewMs = 15000;
    }

    inline Point3 constexpr kHisSpot{ 618.f, -1175.f, -195.7f, 3.14f };
    inline Point3 constexpr kPackSpot{ 594.f, -1172.f, -195.7f, 0.f };

    // ---- the spears -------------------------------------------------------------------------------------------------

    enum class Kind : std::uint8_t { Fire, Shadow, Force };
    constexpr std::size_t kKinds = 3;

    // The n-th spear of the fight (from 0). Normal throws only Fire.
    constexpr Kind KindOf(std::uint32_t n, bool heroic)
    {
        if (!heroic)
            return Kind::Fire;
        constexpr std::array<Kind, 4> order{ Kind::Fire, Kind::Shadow, Kind::Fire, Kind::Force };
        return order[n % order.size()];
    }

    constexpr char const* NameOf(Kind kind)
    {
        return kind == Kind::Fire ? "fire" : kind == Kind::Shadow ? "shadow" : "force";
    }

    constexpr std::uint32_t StandardOf(Kind kind)
    {
        return kind == Kind::Fire ? NPC_STANDARD_FIRE : kind == Kind::Shadow ? NPC_STANDARD_SHADOW
            : NPC_STANDARD_FORCE;
    }

    // ---- clocks -----------------------------------------------------------------------------------------------------

    // The first point of the grid `first + n * every` after `now`.
    constexpr std::uint32_t After(std::uint32_t now, std::uint32_t first, std::uint32_t every)
    {
        return now < first ? first : first + ((now - first) / every + 1) * every;
    }

    // The next volley after `now`: every 15 s from 0:05, from 6:00 every 5 s.
    constexpr std::uint32_t SpearAfter(std::uint32_t now)
    {
        std::uint32_t const next = After(now, Tune::kSpearFirstMs, Tune::kSpearEveryMs);
        if (next < Tune::kWallMs)
            return next;
        return now < Tune::kWallMs ? Tune::kWallMs : After(now, Tune::kWallMs, Tune::kSpearWallMs);
    }

    // ---- percents ---------------------------------------------------------------------------------------------------

    // Percent hits read the reference row and ignore the caster's auras: Inspire's +25% is multiplied in here.
    constexpr float Inspired(float pct, bool inspired)
    {
        return inspired ? pct * (1.f + Tune::kInspireDamagePct / 100.f) : pct;
    }

    // Heroic never loses a standard and their number follows the raid's size: above 20 players each one adds less, 1%
    // at 40.
    constexpr float ShoutPerStandard(bool heroic, std::uint32_t players)
    {
        if (!heroic || players <= 20)
            return Tune::kShoutPerStandardPct;
        return Tune::kShoutPerStandardPct * 20.f / float(std::min<std::uint32_t>(players, 40));
    }

    constexpr float ShoutPct(std::size_t standing, bool halved, float perStandard = Tune::kShoutPerStandardPct)
    {
        float const pct = Tune::kShoutPct + perStandard * float(standing);
        return halved ? pct / 2.f : pct;
    }

    constexpr float ImpalePct(bool impaled)
    {
        return impaled ? Tune::kImpalePct * Tune::kImpaledFactor : Tune::kImpalePct;
    }

    constexpr float PierceLossPct(bool heroic)
    {
        return heroic ? Tune::kPierceLossPctHeroic : Tune::kPierceLossPct;
    }

    // ---- whom a pulled spear flies at -------------------------------------------------------------------------------

    struct Body
    {
        std::uint64_t id = 0;
        bool him = false;                   // Sulfuron; else a priest
        float yd = 0.f;                     // from the standard
        bool mending = false;               // casting Dark Mending now
        bool shadowed = false;              // a Shadow spear in it
        bool forced = false;                // a Force spear in it
        bool nearStandard = false;          // standing by another standard (Inspired there)
    };

    // `bodies`: the living flamewakers, the priests in kill order, him anywhere. `chosen`: the puller's own target (0:
    // none, or not one of them). A human's choice always wins; without one the nearest priest, and him when none
    // lives (ruling 65). A bot's spear follows the kind: Fire the kill target; Shadow a priest who is mending, else
    // one without, else him; Force one standing by a standard, else one without. A kind that would add nothing
    // anywhere goes to the kill target. 0: nobody.
    inline std::uint64_t PickFor(std::vector<Body> const& bodies, Kind kind, std::uint64_t chosen, bool bot)
    {
        Body const* him = nullptr;
        Body const* kill = nullptr;         // the first living priest
        Body const* nearest = nullptr;
        for (Body const& b : bodies)
        {
            if (chosen && b.id == chosen && !bot)
                return b.id;
            if (b.him)
            {
                him = &b;
                continue;
            }
            if (!kill)
                kill = &b;
            if (!nearest || b.yd < nearest->yd)
                nearest = &b;
        }
        std::uint64_t const first = kill ? kill->id : him ? him->id : 0;
        if (!bot)
            return nearest ? nearest->id : first;
        auto const firstOf = [&bodies](auto const& fits) -> std::uint64_t
        {
            for (Body const& b : bodies)
                if (fits(b))
                    return b.id;
            return 0;
        };
        std::uint64_t pick = 0;
        if (kind == Kind::Shadow)
        {
            pick = firstOf([](Body const& b) { return !b.him && b.mending && !b.shadowed; });
            // The kill target last: it is the one the raid kicks anyway.
            if (!pick)
                pick = firstOf([kill](Body const& b) { return !b.him && !b.shadowed && &b != kill; });
            if (!pick)
                pick = firstOf([](Body const& b) { return !b.him && !b.shadowed; });
            if (!pick)
                pick = firstOf([](Body const& b) { return b.him && !b.shadowed; });
        }
        else if (kind == Kind::Force)
        {
            pick = firstOf([](Body const& b) { return b.nearStandard && !b.forced; });
            if (!pick)
                pick = firstOf([](Body const& b) { return !b.forced; });
        }
        return pick ? pick : first;
    }

    // ---- heroic: the spears standing in flamewakers -----------------------------------------------------------------

    class Lodge
    {
    public:
        struct Spear
        {
            std::uint64_t target = 0;
            Kind kind = Kind::Fire;
            std::uint32_t leftMs = 0;
        };

        void Add(std::uint64_t target, Kind kind, std::uint32_t ms = Tune::kLodgedMs)
        {
            _spears.push_back({ target, kind, ms });
        }

        // The spears that fall out now.
        std::vector<Spear> Update(std::uint32_t diff)
        {
            std::vector<Spear> out;
            for (Spear& s : _spears)
                s.leftMs = s.leftMs > diff ? s.leftMs - diff : 0;
            auto const falls = [](Spear const& s) { return s.leftMs == 0; };
            std::copy_if(_spears.begin(), _spears.end(), std::back_inserter(out), falls);
            _spears.erase(std::remove_if(_spears.begin(), _spears.end(), falls), _spears.end());
            return out;
        }

        // Everything in `target` falls out at the next Update (it died).
        void Loosen(std::uint64_t target)
        {
            for (Spear& s : _spears)
                if (s.target == target)
                    s.leftMs = 0;
        }

        std::uint32_t Count(std::uint64_t target, Kind kind) const
        {
            return std::uint32_t(std::count_if(_spears.begin(), _spears.end(), [target, kind](Spear const& s)
            {
                return s.target == target && s.kind == kind;
            }));
        }

        // The shortest time left (0: none lodged).
        std::uint32_t SoonestMs() const
        {
            std::uint32_t soonest = 0;
            for (Spear const& s : _spears)
                if (!soonest || s.leftMs < soonest)
                    soonest = s.leftMs;
            return soonest;
        }

        std::size_t Size() const { return _spears.size(); }
        void Clear() { _spears.clear(); }

    private:
        std::vector<Spear> _spears;
    };

    // ---- the bots' spots --------------------------------------------------------------------------------------------

    // Where a tank holds its charge: `home`, or the nearest point to it with `kHoldYd` of room to the walls and clear
    // of every standard; with `other`, out of the Hand's reach of him and near enough for one healer. A spear in the
    // spot itself would leave ParkClear nothing to choose from. nullopt: the floor is full.
    constexpr float kHoldYd = 4.f;
    constexpr float kApartMinYd = 20.f;
    constexpr float kApartMaxYd = 34.f;

    inline std::optional<Vec2> PickSpot(Arena const& room, Vec2 home, float z, std::vector<Vec2> const& standards,
        std::optional<Vec2> other = {})
    {
        auto const fits = [&](Vec2 p)
        {
            for (int i = 0; i < 8; ++i)
            {
                float const a = 0.7853982f * float(i);
                if (!room.Contains({ p.x + std::cos(a) * kHoldYd, p.y + std::sin(a) * kHoldYd }, z))
                    return false;
            }
            for (Vec2 const& s : standards)
                if (std::hypot(p.x - s.x, p.y - s.y) < Tune::kStandardYd + kHoldYd)
                    return false;
            if (!other)
                return true;
            float const apart = std::hypot(p.x - other->x, p.y - other->y);
            return apart >= kApartMinYd && apart <= kApartMaxYd;
        };
        if (fits(home))
            return home;
        for (float r = 2.f; r <= 44.f; r += 2.f)
            for (int i = 0; i < 24; ++i)
            {
                float const a = 0.2617994f * float(i);
                Vec2 const p{ home.x + std::cos(a) * r, home.y + std::sin(a) * r };
                if (fits(p))
                    return p;
            }
        return {};
    }

    // The registry's worst case: spots for bots, a volley in the air, one job a standard, the fire's one set, and the
    // hits of a second. `brands` is KT-MC's number for a held set.
    constexpr std::uint32_t PeakMechanics(std::uint32_t volley, std::uint32_t standards, std::uint32_t brands)
    {
        std::uint32_t const spots = 1 + kPriests;
        std::uint32_t const own = 1 /* fire */ + 1 /* Hand */ + 1 /* Shout */ + 1 /* Impale */;
        return spots + own + volley * 2 + standards * 2 + brands;
    }
}

#endif
