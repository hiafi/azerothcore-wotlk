/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "SimBot.h"
#include "AiFactory.h"
#include "Creature.h"
#include "HeroAbilities.h"
#include "HeroMechanics.h"
#include "HeroProfileRules.h"
#include "Log.h"
#include "MysticEnchants.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "Player.h"
#include "PlayerbotFactory.h"
#include "Playerbots.h"
#include "SimActor.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <set>

namespace
{
    // Tames `entry` for `bot` and spends the pet's talent points, the way a live bot gets its pet: the body of
    // PlayerbotFactory::InitPet() (Player::CreatePet(), then the pet re-levelled to the owner, happiness and health
    // full, autocast on for every active pet spell) followed by PlayerbotFactory::InitPetTalents() (the
    // Playerbots.PremadeHunterPetLink.<type>.<points> lines). InitPet() itself picks a random tameable creature of
    // the preferred families, which a sim cannot have, so the creature is the profile's fixed one. Core code saves
    // the new pet (Player::CreatePet(): SavePetToDB(PET_SAVE_AS_CURRENT)) - to the sim's throwaway characters
    // schema only; this function adds no save of its own.
    Pet* TameSimPet(Player* bot, uint32 entry)
    {
        CreatureTemplate const* tmpl = sObjectMgr->GetCreatureTemplate(entry);
        if (!tmpl || !tmpl->family)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: pet creature {} does not exist or has no creature family.", entry);
            return nullptr;
        }

        // A leftover stable record (the pet of an earlier death, removed from the world) makes CreatePet() refuse
        if (PetStable* stable = bot->GetPetStable())
        {
            stable->CurrentPet.reset();
            stable->UnslottedPets.clear();
        }

        Pet* pet = bot->CreatePet(entry);
        if (!pet)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: Player::CreatePet({}) failed for the sim actor.", entry);
            return nullptr;
        }

        pet->InitStatsForLevel(bot->GetLevel());
        pet->SetLevel(bot->GetLevel());
        pet->SetPower(POWER_HAPPINESS, pet->GetMaxPower(Powers(POWER_HAPPINESS)));
        pet->SetHealth(pet->GetMaxHealth());

        for (auto const& [spellId, petSpell] : pet->m_spells)
        {
            if (petSpell.state == PETSPELL_REMOVED)
                continue;

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            if (!spellInfo || spellInfo->IsPassive())
                continue;

            pet->ToggleAutocast(spellInfo, true);
        }

        PlayerbotFactory factory(bot, bot->GetLevel());
        factory.InitPetTalents();

        uint32 const maxPoints = pet->GetMaxTalentPointsForLevel(pet->GetLevel());
        uint32 const freePoints = pet->GetFreeTalentPoints();
        LOG_INFO("server.dpssim", "mod-dpssim: tamed pet '{}' (creature {}, family {}), level {}, {} of {} talent "
            "point(s) spent, {} spell(s).", pet->GetName(), entry, uint32(tmpl->family), pet->GetLevel(),
            maxPoints > freePoints ? maxPoints - freePoints : 0, maxPoints, pet->m_spells.size());
        return pet;
    }
}

namespace
{
    // Whether a Hero actor learned any kit spell of its profile class (a hero_ability row of that class it knows). With
    // none, the bot would idle or white-swing and the run would still write a normal-looking report.
    bool HasHeroKit(Player* bot)
    {
        uint8 const profileClass = PlayerbotAI::BotClass(bot);
        uint32 known = 0;
        for (Hero::Abilities::Ability const& ability : Hero::Abilities::GetTable())
            if (ability.classId == profileClass && bot->HasSpell(ability.spell))
                ++known;

        if (known != 0)
        {
            LOG_INFO("server.dpssim", "mod-dpssim: SimBot::Create() - Hero kit: {} spells of profile class {}.",
                known, profileClass);
            return true;
        }

        LOG_ERROR("server.dpssim", "mod-dpssim: SimBot::Create() - the Hero actor knows no kit spell of its profile "
            "class {} (hero_ability rows: {}); aborting instead of simming a bot with no abilities.", profileClass,
            Hero::Abilities::GetTable().size());
        return false;
    }
}

SimBot::~SimBot()
{
    delete _ai;
}

bool SimBot::Create(Player* bot, std::vector<Creature*> const& targets, std::string const& playerbotTalents,
    bool playerbotGlyphs, uint32 petCreatureEntry, bool engage)
{
    if (!bot || targets.empty() || !targets.front())
        return false;

    _petCreatureEntry = petCreatureEntry;

    Creature* target = targets.front();

    // Teaches every trainer-taught spell appropriate to the bot's class/level - the same,
    // unmodified utility a real random bot uses (PlayerbotFactory::InitAvailableSpells(),
    // src/Bot/Factory/PlayerbotFactory.cpp). Touches zero SQL: it self-casts a "teach spell"
    // trigger spell per learnable spell, same mechanism as SimActor's own learnSpell() calls (see
    // that class's doc comment) - just iterated over every spell the bot's trainers would teach
    // instead of one hardcoded id, since FrostMageStrategy's actions reference several spells
    // (Frostbolt, Ice Lance, Fire Blast, Frost Nova, ...).
    PlayerbotFactory factory(bot, bot->GetLevel());
    // A Hero (Classless Hero HC10) has no class trainer: its kit is its profile class's hero_ability rows, which the
    // factory teaches in InitClassSpells() (Hero::Abilities::LearnAllAvailable). Called where Randomize() calls it,
    // before the talents and again after the second pass (ranks that need a talent spell). A stock actor keeps the
    // trainer path only, as before.
    bool const hero = Hero::IsHero(bot);
    if (hero)
        factory.InitClassSpells();

    factory.InitAvailableSpells();

    // Spends the talent build passed in as `playerbotTalents` - either DpsSim.PlayerbotTalents
    // directly, or a loaded DpsSim.Profile's own PlayerbotTalents value (see DpsSim.cpp and
    // SimProfile.h) - a talent string in mod-playerbots' own dash-separated tab format
    // (Playerbots.PremadeSpecLink.<cls>.<spec>.<level>'s format: "<arcane><-fire><-frost>", each
    // character a 0-9 point count for that tree's talents in row/col order), parsed via
    // PlayerbotAIConfig::ParseTempTalentsOrder() and applied via
    // PlayerbotFactory::InitTalentsByParsedSpecLink() - both public, reused, unmodified
    // mod-playerbots utilities. Deliberately NOT PlayerbotFactory::InitTalentsBySpecNo(): that
    // function looks up a level-indexed premade slot (Playerbots.PremadeSpecLink.<cls>.<spec>.<lvl>)
    // and has a real, live bug (confirmed 2026-09-11, reported upstream - not fixed here) where its
    // level loop walks from the bot's own level up to a hardcoded 80 rather than stopping at the
    // bot's level, so a level-60 bot ends up with additional, higher-level entries applied on top -
    // observed live turning a "frost pve" build into 18 Arcane / 3 Frost points, which flipped
    // AiFactory::GetPlayerSpecTab() to Arcane and made the "rotation" spam Arcane Blast instead of
    // Frostbolt. Owning our own talent string here (independent of level/spec-slot indexing
    // entirely) sidesteps that bug completely rather than working around it, and is also the
    // "talent config" the plan doc's M3 section asked for - see DpsSim.PlayerbotTalents' own conf
    // doc comment for the format and how to test a different build.
    //
    // This position string is only as good as the tree it was authored against - this
    // deployment's custom, expanded talent trees (confirmed live 2026-09-11: the Frost tab alone
    // carries 31 entries against a stock WotLK Frost tree's ~20, plus extra columns/tiers) mean a
    // string authored against the stock tree lands its points on different talents than intended.
    // To get a string that's guaranteed correct for THIS tree, build the intended spec on a live
    // bot (via this same mechanism, "talents apply <link>" whispered to the bot in-game, or
    // PlayerbotFactory::InitTalentsTree()'s auto-pick) and read it back with "talents link"
    // (Ai/Base/Actions/ChangeTalentsAction.cpp's new SpecLink(), added 2026-09-11) rather than
    // hand-authoring or reusing an old string - that command serializes whatever points the bot
    // actually has spent, in the tree's current live shape, via mod-playerbots' own (previously
    // unused) TalentSpec::GetTalentLink().
    //
    // Not optional for seeing "a proper rotation with conditionals and priorities" in the first
    // place: FrostMageStrategy's proc-based triggers (Fingers of Frost, Brain Freeze) and its pet
    // triggers (no/has/new pet -> Water Elemental) all gate on talents an untalented bot simply
    // doesn't have, so without spending real points the rotation can only ever be "spam Frostbolt" -
    // which is exactly and only what a zero-talent bot showed in earlier testing.
    if (!playerbotTalents.empty())
    {
        // The profile class for a Hero actor (SimActor::Config::HeroProfileClass): the talent string is that class's
        // trees, which a Hero may learn (core Hero::MayLearnTalentTab, HC10 77B). getClass() for a stock actor.
        std::vector<std::vector<uint32>> const parsed =
            PlayerbotAIConfig::ParseTempTalentsOrder(PlayerbotAI::BotClass(bot), playerbotTalents);
        PlayerbotFactory::InitTalentsByParsedSpecLink(bot, parsed, false);
    }

    // A Hero twin's stat focus (Classless Hero HC12): the one a Hero bot of its profile class and spec picks (ruling
    // 109A), after the talents set the spec tab. Memory only: the sim must never write the characters DB.
    if (hero)
    {
        uint8 const specTab = AiFactory::GetPlayerSpecTab(bot);
        Hero::SetFocus(bot, ai::hero_profile::ProfileFocus(PlayerbotAI::BotClass(bot), specTab), false);
    }

    // Re-teach after spending talents, same order PlayerbotFactory::Randomize() uses for a real
    // bot (InitAvailableSpells() -> InitTalentsTree() -> InitAvailableSpells() again) - some
    // talent-unlocked spells only show up as "available" on this second pass.
    factory.InitAvailableSpells();
    if (hero)
    {
        factory.InitClassSpells();
        if (!HasHeroKit(bot))
            return false;
    }

    // Gear the actor could not wear before its spells were taught (an off-hand weapon needs Dual Wield, which a
    // shaman, hunter or warrior learns from the trainer; a Hero's second two-hander needs Titan's Grip and its relic
    // the kit's class line): equip it now
    SimActor::EquipDeferredGear(bot);

    // The premade glyphs a live random bot gets (PlayerbotFactory::InitGlyphs(), after its talents, since the set is
    // picked by spec tab). Before AddPlayerbotData() below, so the factory has no PlayerbotAI yet and InitGlyphs()
    // skips its "custom_glyphs" early return, applying the Playerbots.PremadeSpecGlyph set for the bot's level.
    if (playerbotGlyphs)
    {
        factory.InitGlyphs();
        LOG_INFO("server.dpssim", "mod-dpssim: SimBot::Create() - glyphs (slots 0-5): {} {} {} {} {} {}",
            bot->GetGlyph(0), bot->GetGlyph(1), bot->GetGlyph(2), bot->GetGlyph(3), bot->GetGlyph(4),
            bot->GetGlyph(5));
    }

    // A hunter's ranged weapon needs no arrows: the "Requires No Ammo" aura (46699). The core grants it at login, on a
    // level change and after a real cast, none of which has necessarily happened for this actor yet (GiveLevel() ran
    // before the actor was in the world), so ask the factory, as it does for a live bot. The spells and talents above
    // come first, as for a live bot.
    if (PlayerbotAI::BotClass(bot) == CLASS_HUNTER)
        factory.InitAmmo();

    // The hunter pet, after the talents (some raise the pet's stats or its talent points) and before the AI exists,
    // as in PlayerbotFactory::Randomize() (InitPet() then InitPetTalents() with no PlayerbotAI yet)
    if (_petCreatureEntry != 0)
    {
        if (PlayerbotAI::BotClass(bot) != CLASS_HUNTER)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimBot::Create() - a pet creature ({}) was given to a class that "
                "has no hunter pet.", _petCreatureEntry);
            return false;
        }

        if (!TameSimPet(bot, _petCreatureEntry))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimBot::Create() - the hunter pet could not be created.");
            return false;
        }
    }

    // DpsSim.Enchants, after the gear (a clause may need an off-hand weapon) and the talents
    for (uint32 enchantId : _enchants)
    {
        MysticEnchants::Definition const* enchant = MysticEnchants::FindDefinition(enchantId);
        if (!enchant)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimBot::Create() - there is no enchant {} (world table "
                "mystic_enchant).", enchantId);
            return false;
        }

        MysticEnchants::ForceEnchant(bot, *enchant);
    }

    // Every enchant first: a clause may need another one
    for (uint32 enchantId : _enchants)
    {
        MysticEnchants::Definition const* enchant = MysticEnchants::FindDefinition(enchantId);
        LOG_INFO("server.dpssim", "mod-dpssim: DpsSim.Enchants - {} ({}) is on, usable clauses mask {} of {} "
            "clause(s), {} taught spell(s).", enchant->name, enchantId,
            MysticEnchants::UsableClauseMask(bot, *enchant), enchant->clauses.size(), enchant->taughtSpells.size());
    }

    // DpsSim.DisableSpells, after every spell, talent and the pet are in place. A spell neither the actor nor its pet
    // knows (a typo, a triggered spell, another family's) fails the job rather than producing a baseline run named
    // ".no<id>".
    if (!RemoveDisabledSpells(bot, true))
        return false;

    // Build the PlayerbotAI through PlayerbotsMgr::AddPlayerbotData() - the same entry point a
    // real bot login uses - rather than `new PlayerbotAI(bot)` directly, and keep only a borrowed
    // pointer to it (~SimBot() still owns cleanup via delete, same as before; see its comment).
    // This class's original design deliberately skipped PlayerbotsMgr registration on the theory
    // that nothing would ever need to look this bot up via GET_PLAYERBOT_AI(). That assumption was
    // wrong: mod-playerbots' OWN internal logic calls GET_PLAYERBOT_AI(bot) on itself, not just for
    // external lookups by a master. Concretely, AttackersValue::IsPossibleTarget() - the function
    // backing the "current target"/"invalid target" trigger - opens with
    // `if (!GET_PLAYERBOT_AI(bot)) return false;`. Unregistered, that always returns false, so
    // every target (including our own seeded one) reads as impossible, the "invalid target"
    // trigger fires "drop target" (relevance 99, beating every default-action relevance in
    // FrostMageStrategy, which top out at 10), and the bot permanently loses its target the first
    // time that trigger gets evaluated - which is itself throttled to only happen once `minimal`
    // mode clears (see AllowActivity()/BotActiveAlone below), explaining why this looked like a
    // silent "the queue never runs anything" bug rather than an obvious immediate failure.
    // Confirmed via live instrumentation, not guessed.
    PlayerbotsMgr::instance().AddPlayerbotData(bot, true);
    _ai = PlayerbotsMgr::instance().GetPlayerbotAI(bot);
    if (!_ai)
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimBot::Create() - PlayerbotsMgr::AddPlayerbotData() did not produce a PlayerbotAI.");
        return false;
    }

    // Seed the AiObjectContext's own "current target" value. This is NOT the same as
    // bot->SetSelection() - CurrentTargetValue (Ai/Base/Value/CurrentTargetValue.cpp) keeps its
    // own internal GUID (`selection`), set only via this Value's own Set(), never read from the
    // Player's live selection. CastSpellAction::GetTargetName() (the base class every class's
    // "cast this spell" action derives from, including CastFrostboltAction) resolves its target
    // through exactly this value ({ return "current target"; }) - without seeding it, every such
    // action has no target to act on and silently reports itself not possible/useful, which is
    // why the real rotation did nothing at all in the first live test of this class (confirmed via
    // a live diagnostic: bot->IsInCombat() read true for 5 real seconds with zero action taken).
    // A kill run (engage false) seeds nothing: the boss is not pulled yet (Azuregos is not even hostile)
    _ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(engage ? target : nullptr);

    // What the strategy factories resolved for this actor's class and spec tab (AiFactory::AddDefault*Strategies()),
    // so a run log shows which rotation was actually driving it (e.g. a hunter: bm / mm / surv, plus bdps and aoe)
    {
        auto const join = [](std::vector<std::string> const& names)
        {
            std::string joined;
            for (std::string const& name : names)
                joined += (joined.empty() ? "" : ", ") + name;
            return joined;
        };
        LOG_INFO("server.dpssim", "mod-dpssim: SimBot::Create() - strategies resolved: combat [{}], non-combat [{}].",
            join(_ai->GetStrategies(BOT_STATE_COMBAT)), join(_ai->GetStrategies(BOT_STATE_NON_COMBAT)));
    }

    // Bootstrap combat - see this class's doc comment on Create() for why this is needed rather
    // than just calling bot->Attack(target, true) and waiting. Pure combat/threat state, the same
    // engage ReestablishCombatState() uses between iterations (see EngageTargets()).
    // This replaced a hardcoded Frostbolt pull (2026-10-05), which made every class cast Frostbolt as hit #0.
    if (!engage)
    {
        // The kill run's bot stays out of combat on its non-combat engine until the pull
        _ai->AllowActivity(ALL_ACTIVITY, true);
        return true;
    }
    if (!EngageTargets(targets))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimBot::Create() - engaging the dummies did not put the bot in "
            "combat.");
        return false;
    }

    // The same "check activity" a real bot login does (PlayerbotHolder::OnBotLogin()). PlayerbotAI::
    // AllowActivity() caches its answer for ~4.5-5 s and the cache starts out false, so without this
    // the first iteration ran in minimal mode (only relevance >= 100 triggers, then a passiveDelay park),
    // leaving the bot idle for its first ~5 s (2026-10-05, RetPaladinSim; later iterations, with the cache
    // already true, opened at ~0.2 s). Called after the combat flag so the answer is "in combat, active".
    _ai->AllowActivity(ALL_ACTIVITY, true);

    // Entering combat alone is not enough: PlayerbotAI::DoNextAction() never switches
    // currentEngine to BOT_STATE_COMBAT on its own just because bot->IsInCombat() is true - that
    // switch only happens from inside specific actions (AttackAction/PullActions, both call
    // ChangeEngine(BOT_STATE_COMBAT) themselves), which are normally reached via a master's
    // "attack" command or a non-combat "being attacked" trigger, neither of which applies to an
    // autonomous, masterless bot pulling a passive, never-retaliating target dummy. Confirmed by
    // a live diagnostic run: bot->IsInCombat() read true for a full 5 seconds after the pull
    // landed (matching the training dummy's own 5s combat-timeout - see SimTarget.h) while
    // GetState() stayed BOT_STATE_NON_COMBAT the entire time, so the engine never got a chance to
    // act on it - Engine::DoNextAction() was never called on the combat engine at all. We are
    // standing in for "the thing that decided to pull" here, so it's our job to do what a real
    // pull action would have done: flip the engine ourselves, once, right after the pull lands.
    _ai->ChangeEngine(BOT_STATE_COMBAT);

    return true;
}

bool SimBot::EnsurePet()
{
    if (_petCreatureEntry == 0 || !_ai)
        return true;

    Player* bot = _ai->GetBot();
    Pet* pet = bot->GetPet();
    if (pet && pet->IsAlive())
        return true;

    if (pet)
    {
        // Revive Pet's own steps (Spell::EffectResurrectPet), without its position change and database save
        LOG_WARN("server.dpssim", "mod-dpssim: the hunter pet is dead at the start of the iteration - reviving it.");
        pet->ReplaceAllDynamicFlags(UNIT_DYNFLAG_NONE);
        pet->RemoveUnitFlag(UNIT_FLAG_SKINNABLE);
        pet->setDeathState(DeathState::Alive);
        pet->ClearUnitState(uint32(UNIT_STATE_ALL_STATE & ~(UNIT_STATE_POSSESSED)));
        pet->SetFullHealth();
        pet->SetDisplayId(pet->GetNativeDisplayId());
        return true;
    }

    LOG_WARN("server.dpssim", "mod-dpssim: the hunter pet is gone at the start of the iteration - taming it again.");
    if (!TameSimPet(bot, _petCreatureEntry))
        return false;

    // A new pet learned its family's spells again (an actor spell is already out of the book, so nothing is required
    // to be known here)
    return RemoveDisabledSpells(bot, false);
}

bool SimBot::RemoveDisabledSpells(Player* bot, bool mustBeKnown)
{
    bool allKnown = true;
    for (uint32 spellId : _disabledSpells)
    {
        bool removed = false;
        if (bot->HasSpell(spellId))
        {
            bot->removeSpell(spellId, SPEC_MASK_ALL, false);
            removed = true;
        }

        if (Pet* pet = bot->GetPet())
            if (pet->HasSpell(spellId))
            {
                // removeSpell also takes it off the pet bar and out of the autocast list
                pet->removeSpell(spellId, false);
                removed = true;
            }

        if (removed)
            LOG_INFO("server.dpssim", "mod-dpssim: DpsSim.DisableSpells - spell {} taken out of the spellbook.",
                spellId);
        else if (mustBeKnown)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.DisableSpells - neither the actor nor its pet knows spell "
                "{} (a typo, a spell another spell triggers, or another family's) - aborting.", spellId);
            allKnown = false;
        }
    }

    return allKnown;
}

void SimBot::UpdateAI(uint32 diff)
{
    if (!_ai)
        return;

    // A spell that moves the caster by a near teleport (Killing Spree's strikes, Shadowstep...) leaves
    // IsBeingTeleportedNear() set until the client acknowledges it, and PlayerbotAI::UpdateAI() returns early until
    // then. Live bots get the ack from PlayerbotHolder::UpdateSessions() every world tick; the sim bot is in no holder,
    // so it is sent here, through the same PlayerbotAI::HandleTeleportAck() (with its 1-2 s next-check delay, as
    // live). Only a living actor's near teleport: a far one (map change) or a dead actor's release is the iteration
    // reset's job.
    AckNearTeleport();
    _ai->UpdateAI(diff);
}

void SimBot::AckNearTeleport()
{
    if (!_ai)
        return;
    Player* bot = _ai->GetBot();
    if (bot && bot->IsAlive() && bot->IsBeingTeleportedNear())
        _ai->HandleTeleportAck();
}

void SimBot::SilenceAI()
{
    if (_ai)
        _ai->SetNextCheckDelay(0x7FFFFFFF);
}

bool SimBot::EngageTargets(std::vector<Creature*> const& targets)
{
    Player* bot = _ai ? _ai->GetBot() : nullptr;
    if (!bot)
        return false;

    bool allEngaged = true;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        Creature* dummy = targets[i];
        if (!dummy)
            continue;

        dummy->EngageWithTarget(bot);
        if (!bot->IsInCombatWith(dummy))
        {
            LOG_WARN("server.dpssim", "mod-dpssim: dummy #{} ({}) - EngageWithTarget() did not put the bot in combat "
                "with it; falling back to SetInCombatWith(), so it may not count as an enemy until it is hit.", i,
                dummy->GetGUID().ToString());
            bot->SetInCombatWith(dummy);
        }
        allEngaged = allEngaged && bot->IsInCombatWith(dummy);
    }

    // ThreatManager's AddThreat skips an evading unit, so an evading dummy would not count as an enemy
    for (size_t i = 0; i < targets.size(); ++i)
    {
        if (targets[i] && targets[i]->IsInEvadeMode())
            LOG_WARN("server.dpssim", "mod-dpssim: dummy #{} ({}) is in evade mode after the engage - the bot is not "
                "on its threat list, so it is missing from the bot's attackers.", i, targets[i]->GetGUID().ToString());
    }

    return allEngaged;
}

uint8 SimBot::GetMyAttackerCount() const
{
    return _ai ? _ai->GetAiObjectContext()->GetValue<uint8>("my attacker count")->Get() : 0;
}

ObjectGuid SimBot::GetCurrentTarget() const
{
    if (!_ai)
        return ObjectGuid::Empty;

    Unit* target = _ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return target ? target->GetGUID() : ObjectGuid::Empty;
}

void SimBot::ResolveGroupMaster()
{
    if (!_ai || _ai->GetMaster())
        return;

    Player* master = _ai->FindNewMaster();
    if (!master)
        return;

    _ai->SetMaster(master);
    _ai->ResetStrategies();
    _ai->ChangeEngine(BOT_STATE_COMBAT);

    auto const join = [](std::vector<std::string> const& names)
    {
        std::string joined;
        for (std::string const& name : names)
            joined += (joined.empty() ? "" : ", ") + name;
        return joined;
    };
    LOG_INFO("server.dpssim", "mod-dpssim: SimBot::ResolveGroupMaster() - master is group member '{}' (guid {}); "
        "strategies after the reset: combat [{}], non-combat [{}].", master->GetName(), master->GetGUID().ToString(),
        join(_ai->GetStrategies(BOT_STATE_COMBAT)), join(_ai->GetStrategies(BOT_STATE_NON_COMBAT)));
}

Unit* SimBot::GetPartyMemberToHeal() const
{
    if (!_ai)
        return nullptr;

    return _ai->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
}

void SimBot::LogHealTargetVisibility(std::vector<Player*> const& members) const
{
    if (!_ai)
        return;

    Player* bot = _ai->GetBot();
    float const range = sPlayerbotAIConfig.HealDistance * 2;
    size_t visible = 0;
    std::string hidden;
    for (size_t i = 0; i < members.size(); ++i)
    {
        Player* member = members[i];
        if (member->IsAlive() && member->GetMapId() == bot->GetMapId() && !member->IsCharmed() &&
            bot->GetDistance2d(member) < range && bot->IsWithinLOSInMap(member))
            ++visible;
        else
            hidden += (hidden.empty() ? "" : ", ") + std::to_string(i);
    }

    Unit* picked = GetPartyMemberToHeal();
    LOG_INFO("server.dpssim", "mod-dpssim: party member to heal - {} of {} members meet the heal-target conditions "
        "(range {:.0f} yd, line of sight){}{}; the bot's \"party member to heal\" is {} ({:.0f}% health).", visible,
        members.size(), range, hidden.empty() ? "" : "; not: ", hidden,
        picked ? picked->GetName() : std::string("nobody"), picked ? picked->GetHealthPct() : 0.0f);
}

void SimBot::HandleTeleportAck()
{
    if (_ai)
        _ai->HandleTeleportAck();
}

std::vector<std::string> SimBot::RemoveStrategies(std::vector<std::string> const& names)
{
    std::vector<std::string> removed;
    if (!_ai)
        return removed;

    for (BotState state : {BOT_STATE_COMBAT, BOT_STATE_NON_COMBAT})
    {
        std::string removals;
        for (std::string const& name : _ai->GetStrategies(state))
        {
            if (std::find(names.begin(), names.end(), name) == names.end())
                continue;

            removals += (removals.empty() ? "-" : ",-") + name;
            removed.push_back((state == BOT_STATE_COMBAT ? "combat:" : "non-combat:") + name);
        }
        if (!removals.empty())
            _ai->ChangeStrategy(removals, state);
    }

    return removed;
}

std::string SimBot::DescribeStrategies() const
{
    if (!_ai)
        return std::string();

    auto const join = [](std::vector<std::string> const& names)
    {
        std::string joined;
        for (std::string const& name : names)
            joined += (joined.empty() ? "" : ", ") + name;
        return joined;
    };
    return "combat [" + join(_ai->GetStrategies(BOT_STATE_COMBAT)) + "], non-combat [" +
        join(_ai->GetStrategies(BOT_STATE_NON_COMBAT)) + "]";
}

namespace
{
    // The only non-combat strategies kept during the pre-pull buff phase. The rule: what the masterless bot's
    // non-combat engine would use to buff itself, and nothing that moves, travels, mounts, loots, quests, grinds,
    // follows or assists. That is the class's "nc" rotation (the class's own override of "nc", plus the generic
    // "buff"), and the buff, pet and cure strategies AiFactory::AddDefaultNonCombatStrategies() adds per class:
    //   Priest    cure, rshadow                       Paladin  bthreat, barmor, bsanc, bmight, bwisdom, bcast,
    //   Hunter    bdps, pet                                      baoe, cure
    //   Shaman    cure                                Mage     bdps, bmana, cure
    //   Warlock   felhunter, felguard, imp, spellstone, firestone, ss self
    // Everything else the engine carries is dropped for the phase and restored after it: "dps assist", "tank
    // assist" and "pull" (they attack), "follow", "stay", "mount", "quest", "loot", "gather", "duel", "pvp",
    // "grind", "rpg"/"new rpg", "travel", "move random" (they wander or fight), "food" (it would sit down to
    // eat/drink; resources are refilled afterwards anyway), and the chat/packet/emote/ready-check/rebuff-request
    // strategies, which do nothing for a masterless bot. Names that are not in the engine are simply not found, so
    // the list can cover every class at once.
    std::set<std::string> const kBuffPhaseStrategies = {
        "nc", "buff", "cure", "rshadow", "pet", "bdps", "bmana", "bthreat", "barmor", "bsanc", "bmight", "bwisdom",
        "bcast", "baoe", "felhunter", "felguard", "imp", "spellstone", "firestone", "ss self",
    };
}

bool SimBot::BeginBuffPhase()
{
    if (!_ai)
        return false;

    Player* bot = _ai->GetBot();

    // Out of combat with everything, including the dummy (combat refs are mutual): the non-combat engine only runs
    // its buff triggers out of combat, and PlayerbotAI::DoNextAction() clears "current target" if it starts the
    // phase in combat. The pet and guardians stop too: a pet still swinging at the dummy would pull the bot straight
    // back into combat (Unit::AtTargetAttacked engages the owner). The pull afterwards is ReestablishCombatState().
    bot->CombatStopWithPets(true);
    _ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(nullptr);

    _removedStrategies.clear();
    std::string removals;
    for (std::string const& name : _ai->GetStrategies(BOT_STATE_NON_COMBAT))
    {
        if (kBuffPhaseStrategies.count(name))
            continue;

        _removedStrategies.push_back(name);
        removals += (removals.empty() ? "-" : ",-") + name;
    }
    if (!removals.empty())
        _ai->ChangeStrategy(removals, BOT_STATE_NON_COMBAT);

    _ai->ChangeEngine(BOT_STATE_NON_COMBAT);
    // A delay left by the last tick of the previous fight is counted down by UpdateAI() diffs, not the clock, so
    // the iteration gap never ages it out
    _ai->SetNextCheckDelay(0);

    if (!_loggedBuffStrategies)
    {
        _loggedBuffStrategies = true;
        std::string kept;
        for (std::string const& name : _ai->GetStrategies(BOT_STATE_NON_COMBAT))
            kept += (kept.empty() ? "" : ", ") + name;
        std::string removed;
        for (std::string const& name : _removedStrategies)
            removed += (removed.empty() ? "" : ", ") + name;
        LOG_INFO("server.dpssim", "mod-dpssim: pre-pull buff phase strategies - kept [{}], removed for the phase [{}].",
            kept, removed);
    }

    // Out of combat PlayerbotAI may decide a lone bot is not "active" and run only relevance >= 100 triggers
    return _ai->AllowActivity(ALL_ACTIVITY, true);
}

void SimBot::EndBuffPhase()
{
    if (!_ai || _removedStrategies.empty())
        return;

    std::string additions;
    for (std::string const& name : _removedStrategies)
        additions += (additions.empty() ? "+" : ",+") + name;
    _removedStrategies.clear();
    _ai->ChangeStrategy(additions, BOT_STATE_NON_COMBAT);
}

void SimBot::ReestablishCombatState(std::vector<Creature*> const& targets)
{
    if (!_ai || targets.empty() || !targets.front())
        return;

    // **Root cause confirmed 2026-09-13** via temporary diagnostic logging (SimDaemon.cpp's
    // RunPlayerbotBatch() loop) added specifically to catch this: a reproduction showed
    // `actor alive=true inCombat=false engine=combat, target alive=true inWorld=true` on every
    // iteration once the failure started - i.e. neither a death nor a despawn (both ruled out
    // directly), and the AI's own *cached* engine state genuinely was BOT_STATE_COMBAT (so the
    // very first fix attempt below, which only reasserted that, could never have worked - it was
    // already true). The actual problem is Unit::IsInCombat() itself reading false: real combat
    // entry/exit is tracked by CombatManager, entirely separate from PlayerbotAI's own currentState
    // cache, and something (most likely npc_training_dummy's own no-damage combat timeout -
    // src/server/scripts/World/npcs_special.cpp - tracked purely in real per-attacker Milliseconds
    // ticked down every Map::Update() call with zero awareness that sim iterations exist, so
    // whatever time was left on it when one iteration's DurationMs cutoff hit runs out early into
    // the next iteration) is calling CombatManager::EndCombat() on the actor for real between
    // iterations - and since nothing else ever re-engages combat for a masterless bot outside of
    // Create()'s own one-time pull (see its doc comment), it never recovers on its own.
    //
    // The fix: Unit::SetInCombatWith() - the actual CombatManager primitive real combat entry
    // itself uses (confirmed by reading CombatManager::SetInCombatWith(), not assumed) - creates a
    // real combat reference on both sides, sets Unit::IsInCombat() true for real, and notifies each
    // side's AI via UnitAI::JustEnteredCombat() (CombatManager::NotifyAICombat()), which for the
    // target dummy IS npc_training_dummy::JustEnteredCombat() - refreshing its internal timer to a
    // full fresh 5 seconds as a direct side effect, with no spell cast, GCD, or other AI-visible
    // action involved. This is deliberately NOT the same thing an earlier, reverted attempt tried
    // (re-casting the Frostbolt pull Create() used to make, to force a similar refresh) - that approach also
    // refreshed the dummy's timer, but injecting an externally-driven CastSpell() into an
    // already-running PlayerbotAI turned the original *rare* failure into a *near-100%-reproducible*
    // one instead, almost certainly by confusing the AI's own action-selection state with a cast it
    // never decided to make itself. SetInCombatWith() is pure state manipulation, not an action, so
    // it doesn't have that failure mode.
    //
    // The engage is now Unit::EngageWithTarget() from each dummy (EngageTargets()): the same pure state change,
    // plus the threat-list entry the bot's enemy counts need. It also restores what BeginBuffPhase()'s
    // CombatStopWithPets(true) dropped, so every iteration starts with every dummy engaged.
    EngageTargets(targets);

    // Same two calls Create() makes once at startup - cheap, harmless no-ops if neither was
    // actually disturbed (which, per the above, the engine state usually wasn't - only
    // Unit::IsInCombat() was).
    _ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(targets.front());
    _ai->ChangeEngine(BOT_STATE_COMBAT);

    // Act from the first tick of the fight. AllowActivity() caches its answer for ~5 s: a "false" taken out of
    // combat during the pre-pull buff phase would otherwise still stand at the pull, and the minimal-mode tick that
    // reads it parks the bot for passiveDelay (10 s). Re-checked now, in combat, it is true. The check delay left
    // by the previous tick is counted down by UpdateAI() diffs, not the clock, so it is cleared too.
    _ai->AllowActivity(ALL_ACTIVITY, true);
    _ai->SetNextCheckDelay(0);
}

void SimBot::RestartCombatClock()
{
    if (_ai)
        _ai->ChangeEngineOnCombat();
}
