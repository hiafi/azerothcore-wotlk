/*
 * mod-dungeon-bosses, Wailing Caverns: the `.dbtest wailing` command shell (WailingCavernsTestCommand.h) and WP-S0's
 * own subcommands (handoff section 3.2 item 10):
 *
 *   .dbtest wailing section <1|2>                   teleport to the Finder section's start; prints its Finder ids and
 *                                                   end boss
 *   .dbtest wailing dream look [0|1|2]              the dream look variant (s7 #25 A: SE 282, 382, 123); no number
 *                                                   prints it
 *   .dbtest wailing dream enter                     the selected player (or the GM) into the dream: Dreaming (phase
 *                                                   2) and the current look's overlay, with no owner DreamWorld (no
 *                                                   timer; the kit's login, logout, map change and death sweeps
 *                                                   still strip it)
 *   .dbtest wailing dream wake                      the selected player (or the GM) out of every dream aura
 *   .dbtest wailing fragments [show|set <n>|clear]  the Fragments of Nightmare (heroic): count, carried health, lost
 *   .dbtest wailing awaken [show|start|reset|<state>]
 *                                                   the awakening: `start` flies the Disciple now, `reset` settles it
 *                                                   by the slots, a state name forces it
 *   .dbtest wailing hardmode [show|arm|clear]       Wake Him All at Once's flag (heroic only to arm; never while
 *                                                   Mutanus fights or once he is DONE)
 *   .dbtest wailing ledge <up|down>                 the ledge helper for the GM and the GM's group's bots: up jumps
 *                                                   those by the lip to the landing; down gives the Slow Fall copy
 *                                                   and lands those on the island in the pool
 *   .dbtest wailing spawn dragon                    the rare's roll set present (and him respawned if not DONE)
 *   .dbtest wailing go <place>                      teleport: north, south, a boss key, ritual, lip, pad, shaft, pool
 *   .dbtest wailing where                           the rooms and ledge boxes of the GM's position
 *   .dbtest wailing boss <slot> <state>             set a slot's state (0 NOT_STARTED, 1 IN_PROGRESS, 3 DONE ...),
 *                                                   past the DONE-stays-DONE rule
 *   .dbtest wailing reset                           every slot NOT_STARTED, Fragments whole, the flag off, Idle
 */

#include "WailingCavernsTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitDream.h"
#include "FangLordDream.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "WailingCavernsKit.h"
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;

namespace
{
    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    uint32 Slot(InstanceScript const* instance, uint32 slot)
    {
        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }

    std::optional<uint32> AwakeningOfName(std::string const& name)
    {
        for (uint32 s = 0; s < kAwakeningStateCount; ++s)
            if (name == kAwakeningNames[s])
                return s;
        return std::nullopt;
    }

    void PrintFragments(ChatHandler* handler, InstanceScript const* instance)
    {
        handler->PSendSysMessage("fragments: count {} killed 0x{:X} lost 0x{:X}; carried health {} / {} / {} / {} "
            "(anacondra, cobrahn, pythas, serpentis; 0 = not due)", instance->GetData(DATA_FRAGMENT_COUNT),
            instance->GetData(DATA_FRAGMENT_KILLED), instance->GetData(DATA_FRAGMENT_LOST),
            instance->GetData(DATA_FRAGMENT_HEALTH_BASE), instance->GetData(DATA_FRAGMENT_HEALTH_BASE + 1),
            instance->GetData(DATA_FRAGMENT_HEALTH_BASE + 2), instance->GetData(DATA_FRAGMENT_HEALTH_BASE + 3));
    }
}

namespace WailingCavernsTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireWailingCaverns(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        uint32 const awakening = instance->GetData(DATA_AWAKENING);
        handler->PSendSysMessage("awakening {} (fang lords DONE {} of 4)", awakening < kAwakeningStateCount ?
            kAwakeningNames[awakening] : "?", instance->GetData(DATA_FANG_LORDS_DONE));
        PrintFragments(handler, instance);
        handler->PSendSysMessage("hard mode flag {} offered {} verdict {} killed {}; rare roll {} (0 unrolled, 1 "
            "present, 2 absent); dream look {}", instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_OFFERED), instance->GetData(DATA_HARD_MODE_VERDICT),
            instance->GetData(DATA_HARD_MODE_KILLED), instance->GetData(DATA_RARE_ROLL),
            instance->GetData(DATA_DREAM_LOOK));
    }
}

namespace
{
    bool HandleSection(ChatHandler* handler, uint32 number)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        FinderSection const* section = SectionByNumber(number);
        if (!section)
        {
            handler->SendErrorMessage("Usage: .dbtest wailing section <1|2>");
            return false;
        }
        handler->GetPlayer()->NearTeleportTo(section->start.x, section->start.y, section->start.z, section->start.o);
        handler->PSendSysMessage("Section {} {} (Finder {} / heroic {}): start ({:.1f}, {:.1f}, {:.1f}); ends on {} "
            "({})", section->number, section->name, section->lfgNormal, section->lfgHeroic, section->start.x,
            section->start.y, section->start.z, kBossNames[section->endSlot],
            DungeonTest::StateName(instance->GetBossState(section->endSlot)));
        return true;
    }

    bool HandleDreamLook(ChatHandler* handler, Optional<uint32> look)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        if (look)
        {
            if (*look >= kDreamLookCount)
            {
                handler->SendErrorMessage("Usage: .dbtest wailing dream look [0|1|2] (0 SE 282, 1 SE 382, 2 SE 123)");
                return false;
            }
            instance->SetData(DATA_GM_DREAM_LOOK, *look);
        }
        handler->PSendSysMessage("dream look {} (0 SE 282, 1 SE 382, 2 SE 123); the next dreamer wears it",
            instance->GetData(DATA_DREAM_LOOK));
        return true;
    }

    // A GM's dream outside a fight (KT-WC request 6): no owner DreamWorld, so the auras are registered here for the
    // kit's sweeps and StripDream, and the wake is the owner-free strip. Enter holds the instance's dream backstop
    // (DATA_GM_DREAM_HOLD, R-1-FW m4) and wake releases it: the backstop then wakes any other dreamer at its next watch
    // unless a fight runs.
    Player* DreamTarget(ChatHandler* handler)
    {
        Player* target = handler->getSelectedPlayer();
        return target ? target : handler->GetPlayer();
    }

    bool HandleDreamEnter(ChatHandler* handler)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        Player* target = DreamTarget(handler);
        if (target->GetMap() != handler->GetPlayer()->GetMap() || !target->IsAlive())
        {
            handler->SendErrorMessage("The target must be alive and on this map.");
            return false;
        }
        DungeonKit::RegisterDreamAuras(SPELL_DREAMING, { kDreamOverlays.begin(), kDreamOverlays.end() });
        if (target->HasAura(SPELL_DREAMING))
        {
            handler->PSendSysMessage("{} is already dreaming", target->GetName());
            return true;
        }
        uint32 const overlay = DreamOverlayOf(instance->GetData(DATA_DREAM_LOOK));
        instance->SetData(DATA_GM_DREAM_HOLD, 1);
        target->CastSpell(target, SPELL_DREAMING, true);
        target->CastSpell(target, overlay, true);
        handler->PSendSysMessage("{} dreaming {} (overlay {}, phase {}); `.dbtest wailing dream wake` to leave",
            target->GetName(), target->HasAura(SPELL_DREAMING) ? "on" : "FAILED", overlay, target->GetPhaseMask());
        return true;
    }

    bool HandleDreamWake(ChatHandler* handler)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        Player* target = DreamTarget(handler);
        DungeonKit::RegisterDreamAuras(SPELL_DREAMING, { kDreamOverlays.begin(), kDreamOverlays.end() });
        instance->SetData(DATA_GM_DREAM_HOLD, 0);
        bool const woke = DungeonKit::StripDream(target, "gm");
        handler->PSendSysMessage("{} {} (phase {})", target->GetName(), woke ? "woken" : "was not dreaming",
            target->GetPhaseMask());
        return true;
    }

    bool HandleFragments(ChatHandler* handler, Optional<std::string> verb, Optional<uint32> count)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : std::string("show");
        if (v == "set" || v == "clear")
        {
            if (!handler->GetPlayer()->GetMap()->IsHeroic())
            {
                handler->SendErrorMessage("The Fragments exist on heroic only.");
                return false;
            }
            uint32 const n = v == "clear" ? 0 : (count ? *count : 0);
            if (n > kLordCount)
            {
                handler->SendErrorMessage("Usage: .dbtest wailing fragments set <0..4>");
                return false;
            }
            instance->SetData(DATA_GM_FRAGMENTS, n);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest wailing fragments [show|set <n>|clear]");
            return false;
        }
        PrintFragments(handler, instance);
        return true;
    }

    bool HandleAwaken(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : std::string("show");
        if (v == "start")
            instance->SetData(DATA_GM_AWAKENING, AWAKE_FLYING);
        else if (v == "reset")
            instance->SetData(DATA_GM_AWAKENING, AwakeningSettled(instance->GetData(DATA_FANG_LORDS_DONE),
                Slot(instance, BOSS_MUTANUS)));
        else if (std::optional<uint32> const state = AwakeningOfName(v))
            instance->SetData(DATA_GM_AWAKENING, *state);
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest wailing awaken [show|start|reset|idle|flying|waiting|ritual|fight"
                "|done]");
            return false;
        }
        uint32 const awakening = instance->GetData(DATA_AWAKENING);
        Creature* disciple = instance->GetCreature(kGuidDisciple);
        handler->PSendSysMessage("awakening {}; Disciple {} at ({:.1f}, {:.1f}, {:.1f}); menu {}",
            awakening < kAwakeningStateCount ? kAwakeningNames[awakening] : "?", disciple ? "loaded" : "not loaded",
            disciple ? disciple->GetPositionX() : 0.f, disciple ? disciple->GetPositionY() : 0.f,
            disciple ? disciple->GetPositionZ() : 0.f, DiscipleMenu(awakening));
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : std::string("show");
        if (v == "arm" || v == "clear")
        {
            uint32 const value = v == "arm" ? 1 : 0;
            if (!GmHardModeAllowed(handler->GetPlayer()->GetMap()->IsHeroic(), Slot(instance, BOSS_MUTANUS), value))
            {
                handler->SendErrorMessage("Refused: heroic only to arm; never while Mutanus fights or is DONE.");
                return false;
            }
            instance->SetData(DATA_GM_HARD_MODE, value);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest wailing hardmode [show|arm|clear]");
            return false;
        }
        WailingCavernsTest::PrintRunState(handler, instance);
        return true;
    }

    // The GM and the GM's group's bots on this map.
    std::vector<Player*> GmAndBots(Player* gm)
    {
        std::vector<Player*> out{ gm };
        if (Group* group = gm->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                    if (member != gm && member->IsInWorld() && member->GetMap() == gm->GetMap() && member->IsAlive()
                        && IsBotPlayer(member))
                        out.push_back(member);
        return out;
    }

    bool HandleLedge(ChatHandler* handler, std::string verb)
    {
        if (!WailingCavernsTest::GmInstance(handler))
            return false;
        verb = Lower(verb);
        Player* gm = handler->GetPlayer();
        uint32 moved = 0;
        if (verb == "up")
        {
            Position const landing(kLedgeLanding.x, kLedgeLanding.y, kLedgeLanding.z, kLedgeLanding.o);
            for (Player* p : GmAndBots(gm))
                if (p == gm || MainSideNearLip(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
                {
                    DungeonKit::JumpTo(p, landing, 12.f, 4.f);
                    ++moved;
                }
        }
        else if (verb == "down")
        {
            for (Player* p : GmAndBots(gm))
                if (p == gm || OnIsland(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
                {
                    p->AddAura(SPELL_LEDGE_SLOW_FALL, p);
                    p->NearTeleportTo(kPoolLanding.x, kPoolLanding.y, kPoolLanding.z, p->GetOrientation());
                    ++moved;
                }
        }
        else
        {
            handler->SendErrorMessage("Usage: .dbtest wailing ledge <up|down>");
            return false;
        }
        handler->PSendSysMessage("ledge {}: {} moved (the GM and the group's bots {})", verb, moved,
            verb == "up" ? "by the lip" : "on the island");
        return true;
    }

    bool HandleSpawn(ChatHandler* handler, std::string what)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        if (Lower(what) != "dragon")
        {
            handler->SendErrorMessage("Usage: .dbtest wailing spawn dragon");
            return false;
        }
        instance->SetData(DATA_GM_RARE, DungeonKit::Roll::Present);
        handler->PSendSysMessage("rare roll present; slot 8 {}", DungeonTest::StateName(instance->GetBossState(
            BOSS_FAERIE_DRAGON)));
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!WailingCavernsTest::RequireWailingCaverns(handler))
            return false;
        name = Lower(name);
        Player* gm = handler->GetPlayer();
        auto teleport = [&](Point3 const& at, char const* label)
        {
            gm->NearTeleportTo(at.x, at.y, at.z + 1.f, at.o);
            handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", label, at.x, at.y, at.z);
            return true;
        };
        if (name == "north" || name == "south")
            return teleport(SectionByNumber(name == "north" ? SECTION_NORTH : SECTION_SOUTH)->start, name.c_str());
        if (name == "ritual")
            return teleport(kRitualSpot, "ritual");
        if (name == "lip")
            return teleport(kLedgeLip, "lip");
        if (name == "pad")
            return teleport(kLedgeLanding, "pad");
        if (name == "shaft")
            return teleport(kShaftLip, "shaft");
        if (name == "pool")
            return teleport(kPoolLanding, "pool");
        for (uint32 slot = 0; slot < kBossSpots.size(); ++slot)
        {
            if (name != kBossKeys[slot])
                continue;
            // 8 yd in front of his spot, facing him.
            Point3 const& s = kBossSpots[slot];
            Point3 const at{ s.x + 8.f * std::cos(s.o), s.y + 8.f * std::sin(s.o), s.z, s.o + 3.14159265f };
            return teleport(at, kBossKeys[slot]);
        }
        handler->SendErrorMessage("Usage: .dbtest wailing go <north|south|ritual|lip|pad|shaft|pool|a boss key "
            "(anacondra ... dragon)>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!WailingCavernsTest::RequireWailingCaverns(handler))
            return false;
        Player* gm = handler->GetPlayer();
        float const x = gm->GetPositionX();
        float const y = gm->GetPositionY();
        float const z = gm->GetPositionZ();
        bool any = false;
        for (uint32 slot = 0; slot <= BOSS_FAERIE_DRAGON; ++slot)
            if (ArenaFor(slot).Contains(Vec2{ x, y }, z))
            {
                handler->PSendSysMessage("inside: {}'s room ({} section)", kBossNames[slot],
                    kSectionNames[SectionOf(slot)]);
                any = true;
            }
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}){}; main side by the lip {}, pad {}, island {}, shaft top "
            "{}, pool {}", x, y, z, any ? "" : ", in no boss room", MainSideNearLip(x, y, z) ? 1 : 0,
            OnPad(x, y, z) ? 1 : 0, OnIsland(x, y, z) ? 1 : 0, AtShaftTop(x, y, z) ? 1 : 0, InPool(x, y, z) ? 1 : 0);
        return true;
    }

    bool HandleBoss(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save.
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest wailing boss <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (id << 8) | state);
        handler->PSendSysMessage("boss {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RESET, 1);
        handler->PSendSysMessage("reset: every slot NOT_STARTED, the Fragments whole, the flag off, the awakening "
            "idle; the stock bosses respawned (the rare as rolled)");
        return true;
    }

    template <auto Handler>
    ChatCommandTable const& Single()
    {
        static ChatCommandTable const commands =
        {
            { "", *Handler, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }

    ChatCommandTable const& DreamCommands()
    {
        static ChatCommandTable const commands =
        {
            { "look", HandleDreamLook, SEC_GAMEMASTER, Console::No },
            { "enter", HandleDreamEnter, SEC_GAMEMASTER, Console::No },
            { "wake", HandleDreamWake, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// Called from the loader after the boss files (the order does not matter: the tables are built when the command map
// loads, after every script's AddSC_).
void AddSC_dungeon_bosses_wailing_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapWailingCaverns;
    shell.dungeonName = "Wailing Caverns";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        WailingCavernsTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    WailingCavernsTest::RegisterBoss("section", Single<HandleSection>());
    WailingCavernsTest::RegisterBoss("dream", DreamCommands());
    WailingCavernsTest::RegisterBoss("fragments", Single<HandleFragments>());
    WailingCavernsTest::RegisterBoss("awaken", Single<HandleAwaken>());
    WailingCavernsTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    WailingCavernsTest::RegisterBoss("ledge", Single<HandleLedge>());
    WailingCavernsTest::RegisterBoss("spawn", Single<HandleSpawn>());
    WailingCavernsTest::RegisterBoss("go", Single<HandleGo>());
    WailingCavernsTest::RegisterBoss("where", Single<HandleWhere>());
    WailingCavernsTest::RegisterBoss("boss", Single<HandleBoss>());
    WailingCavernsTest::RegisterBoss("reset", Single<HandleReset>());
}
