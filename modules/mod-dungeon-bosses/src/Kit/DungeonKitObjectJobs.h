/*
 * mod-dungeon-bosses, the shared dungeon kit (Dire Maul WP-KT-DM, handoff section 3.11, F52): a job at a named object
 * (Immol'thar's Chain Him Yourselves, W IM9: "Forge the Chain", a 5 s use of a dark pylon, the script naming the pylon
 * for the bots; drill row 9). The pure rules are DungeonKitObjectJobLogic.h.
 *
 * Two ways to do one job, the first to finish takes it (onDone once):
 *   - humans use the object: its GameObjectAI (JobObjectAI; Dire Maul registers it as `go_dm_dwell_object`) makes the
 *     player cast the job's use spell on themselves, not triggered, so the cast bar shows and moving or an interrupt
 *     breaks it (the stock "Disturb the Grave" pattern of this repository's Scarlet Monastery). The spell's completion
 *     leaves a marker aura on the player (a TRIGGER_SPELL into a short hidden aura, or the use spell's own aura); the
 *     job's 250 ms poll finds the marker on a player who used this object and is still within `useRangeYd`;
 *   - bots get a held Soak (DungeonKit::DwellSoaks) on an invisible anchor summoned on the object, `dwell` long, for
 *     the bots only by default (a human uses the object instead), with the spec's `who` (D9H: DPS without the gaze
 *     aura). It exists only while the job is named for bots (NameForBots) and stands down while a human casts at the
 *     object (back `yieldBackMs` after the human stops).
 *
 * The object: any clickable type (GOOBER 10 or QUESTGIVER 2) whose gameobject_template ScriptName is the dungeon's
 * JobObjectAI script. Open clears its GO_FLAG_NOT_SELECTABLE (usable), Close sets it again (spec.lockOnClose). An
 * object without the script still works for the bots (logged: humans cannot use it).
 * While the job is open the object has no creator: the client refuses a click on an object whose OBJECT_FIELD_CREATED_BY
 * is a unit hostile to the player, which is every object a boss summons. Close gives it back to its summoner, so it
 * still goes with them.
 *
 * Wailing Caverns KT-WC (F16, F17) adds three optional spec fields, all off by default: `botCarriers` (the script
 * names the bots, re-asked every poll: the Dream Portal's place order, the crossing doors' plan), `anchorPhaseMask` and
 * `configure` (a job inside the dream: its anchor and its Soak's markers in the dream phase). DungeonKitDream.h builds
 * on them (DreamPortal, DreamJobSpec, DreamCrossing).
 *
 * Call Update from UpdateAI (in combat), Clear from Reset, JustDied and EnterEvadeMode. Callbacks run inside Update.
 *
 *     DungeonKit::ObjectJobs _forge;
 *     uint32 id = _forge.Open(me, pylon, DireMaulRework::ForgeJob("immolthar", [this](Player* by, GameObject* pylon)
 *         { ForgeChain(pylon, by); }));
 *     _forge.NameForBots(me, id);      // the script names this pylon (count 3)
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_OBJECT_JOBS_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_OBJECT_JOBS_H

#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKitObjectJobLogic.h"
#include "DungeonKitSoaks.h"
#include "Duration.h"
#include "GameObjectAI.h"
#include "ObjectGuid.h"
#include <functional>
#include <map>
#include <optional>
#include <vector>

class Creature;
class GameObject;
class Player;

namespace DungeonKit
{
    struct ObjectJobSpec
    {
        // Humans.
        uint32 useSpell = 0;                // the cast a human makes on themselves at the object (0: humans cannot)
        uint32 doneAura = 0;                // the marker its completion leaves on them (0: the use spell's own aura)
        float useRangeYd = 8.f;             // a completion counts within this of the object (2D)
        uint32 yieldBackMs = 1000;          // the bots' Soak returns this long after the last human cast stopped
        // Bots.
        uint32 anchorEntry = 0;             // the invisible stalker summoned on the object for their Soak (0: no bots)
        float radius = 3.f;                 // yd round the object
        Milliseconds dwell{ 5000 };         // held this long
        BossMechanics::Eligibility who;     // the registry rule (roles, excludeAuras); carriers: see botsOnly
        uint32 excludeAura = 0;
        bool botsOnly = true;               // the Soak's carriers are the map's bots (humans use the object)
        bool draw = true;
        std::optional<BossMechanics::Color> color;
        uint32 tag = 0;
        // Wailing Caverns KT-WC (F16, F17), all optional; unset, a job behaves exactly as before.
        // The bots the held Soak names, asked at every poll while the job is named: the Soak registers anew when the
        // set changes, its count is the set's size, and an empty set means no Soak now. Replaces botsOnly's "every
        // bot on the map" (the Dream Portal's place order; the crossing doors' plan).
        std::function<std::vector<ObjectGuid>(Creature* owner)> botCarriers;
        uint32 anchorPhaseMask = 0;         // the bots' anchor is put in this phase (0: the owner's; a dream job: 2)
        // Extra registry options on every registration of the bots' Soak (a dream job: PhaseMask(2), BM-W1).
        std::function<void(BossMechanics::MechanicRef&)> configure;
        // The job.
        bool closeOnDone = true;            // done closes it (false: it stays open for the next)
        bool lockOnClose = true;            // Close makes the object unusable again (GO_FLAG_NOT_SELECTABLE)
        // Called once per completion, after the job closed (it may open the next). `taker` a human or a bot.
        std::function<void(Player* taker, GameObject* object)> onDone;
        char const* dungeon = "kit";        // LogMechanic: "<dungeon> <boss> <name>-open|-named|-done|..."
        char const* boss = "job";
        char const* name = "object-job";
    };

    class ObjectJobs
    {
    public:
        static uint32 constexpr kPollMs = 250;

        // Opens a job on `object`: usable by humans from now. Returns its id (0: refused: no owner or object, a job
        // already open on it).
        uint32 Open(Creature* owner, GameObject* object, ObjectJobSpec spec);
        // The script names this job for the bots: their held Soak at the object (while no human casts at it).
        bool NameForBots(Creature* owner, uint32 id);
        void UnnameForBots(Creature* owner, uint32 id);
        // Ends a job without a taker (humans casting at it are interrupted; the object locked per the spec).
        void Close(Creature* owner, uint32 id);
        void Update(Creature* owner, uint32 diff);
        void Clear(Creature* owner);

        bool IsOpen(uint32 id) const;
        bool IsNamed(uint32 id) const;
        uint32 JobOn(ObjectGuid object) const;      // the open job on `object` (0: none)
        std::vector<uint32> Ids() const;
        std::size_t Count() const { return _jobs.size(); }

    private:
        struct Job
        {
            uint32 id = 0;
            ObjectGuid object;
            ObjectGuid summoner;            // the object's creator, taken off it while the job is open (empty: none)
            ObjectJobSpec spec;
            bool named = false;
            ObjectGuid anchor;
            uint32 soak = 0;                // DwellSoaks id (0: none live)
            uint32 sinceHumanMs = 0;        // since a human last cast at it (counts up)
            GuidSet carriers;               // botCarriers (KT-WC): the set the live Soak was registered with
        };

        Job* Find(uint32 id);
        Job const* Find(uint32 id) const;
        void SyncSoak(Creature* owner, Job& job, bool humanCasting);
        void DropSoak(Creature* owner, Job& job);
        void Finish(Creature* owner, uint32 id, Player* taker, char const* how);
        void Shut(Creature* owner, Job& job, GameObject* object);

        std::vector<Job> _jobs;
        DwellSoaks _soaks;
        uint32 _nextId = 1;
        uint32 _pollMs = 0;
        // Bot completions caught inside DwellSoaks::Update, handled after it (job id, taker).
        std::vector<std::pair<uint32, ObjectGuid>> _botDone;
    };

    // The object's AI: a human's use starts the job's cast (only while a job armed it). A dungeon registers a named
    // subclass with RegisterDungeonReworkGameObjectAI (Dire Maul: go_dm_dwell_object).
    class JobObjectAI : public GameObjectAI
    {
    public:
        explicit JobObjectAI(GameObject* go) : GameObjectAI(go) { }

        bool GossipHello(Player* player, bool reportUse) override;

        void Arm(uint32 useSpell, char const* dungeon, char const* boss);
        void Disarm();
        bool Armed() const { return _useSpell != 0; }
        // The humans who started the cast here since the arm (guid -> game time ms of the start).
        std::map<ObjectGuid, uint64> const& Users() const { return _users; }
        void Forget(ObjectGuid player) { _users.erase(player); }

    private:
        uint32 _useSpell = 0;
        char const* _dungeon = "kit";
        char const* _boss = "job";
        std::map<ObjectGuid, uint64> _users;
    };
}

#endif
