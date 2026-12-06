/*
 * mod-dungeon-bosses, Zul'Gurub: the shared engine glue (ZulGurubKit.h): the altars (go_zg_altar), the offering
 * (spell_zg_blood_offering), the summon path and the title grant (WP-S0; HANDOFF section 3.2.5, Df-8 to Df-11, Df-16,
 * Df-21, Df-36; SPEC rulings 34, 37). The altar follows the Gnomeregan Clearance Console (thermaplugg_hard_mode.cpp
 * go_gnomer_clearance_console, this repository): a questgiver gameobject whose AI answers the gossip, refuses bots
 * without a word and is lit while its flag is set.
 */

#include "ZulGurubKit.h"
#include "Chat.h"
#include "CreatureAIImpl.h"
#include "DBCStores.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "Player.h"
#include "ScriptedGossip.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "WorldSession.h"
#include <algorithm>
#include <string>
#include <string_view>

using namespace ZulGurubRework;

namespace
{
    // Gossip actions (GOSSIP_SENDER_MAIN; the option rows are kAltarGossipMenu's).
    uint32 constexpr kActionOffer = 1;
    uint32 constexpr kActionClean = 2;

    void LogLine(char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(kLogDungeon, "instance", mechanic, detail);
    }
}

namespace ZulGurubKit
{
    InstanceScript* ZgInstance(WorldObject const* obj)
    {
        if (!obj || !obj->IsInWorld() || obj->GetMapId() != kMapZulGurub || !InstanceHasScript(obj,
            kInstanceScriptName))
            return nullptr;
        return obj->GetInstanceScript();
    }

    uint32 SlotState(InstanceScript const* instance, uint32 slot)
    {
        return instance ? SettledSlotState(uint32(instance->GetBossState(slot))) : uint32(NOT_STARTED);
    }

    bool IsHardModePull(WorldObject const* boss, uint32 slot)
    {
        InstanceScript const* instance = ZgInstance(boss);
        return instance && HasHardMode(slot) && instance->GetData(PullArmedData(slot)) != 0;
    }

    uint32 AspectMask(InstanceScript const* instance)
    {
        return instance ? instance->GetData(DATA_ASPECT_MASK) & kAspectMaskAll : 0;
    }

    uint32 AspectCount(InstanceScript const* instance)
    {
        return ZulGurubRework::AspectCount(AspectMask(instance));
    }

    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }

    AltarVerdict UseAltar(Player* player, Priest const& priest, bool arm, WorldObject* altar, bool gm)
    {
        InstanceScript* instance = ZgInstance(player);
        if (!player || !instance)
            return ALTAR_NO_ALTAR;
        bool const heroic = DungeonKit::IsHeroicMap(player);
        uint32 const slot = SlotState(instance, priest.slot);
        bool const armed = instance->GetData(OfferingData(priest.slot)) != 0;
        AltarVerdict verdict = AltarCheck(heroic, !gm && IsBotPlayer(player), !gm && player->IsInCombat(), slot,
            armed, arm);
        if (verdict == ALTAR_ACCEPTED)
        {
            instance->SetData(OfferingData(priest.slot), arm ? 1 : 0);
            if ((instance->GetData(OfferingData(priest.slot)) != 0) != arm)
                verdict = ALTAR_PRIEST_FIGHTING;    // the instance's own check refused (it logged why)
        }
        if (verdict != ALTAR_ACCEPTED)
        {
            if (verdict != ALTAR_BOT && !gm)
                ChatHandler(player->GetSession()).SendNotification(std::string_view(AltarRefusalText(verdict)));
            LogLine("altar-refused", Acore::StringFormat("loa={} player={} want={} verdict={} gm={}", priest.loaName,
                player->GetName(), arm ? "offer" : "clean", uint32(verdict), gm ? 1 : 0));
            return verdict;
        }
        if (arm && !gm)
        {
            // Ruling 37: a visual and a sound, 500 damage to the player as flavor (the spell script never kills).
            player->CastSpell(player, SPELL_BLOOD_OFFERING, true);
            if (altar)
                altar->PlayDirectSound(kOfferingSound);
        }
        LogLine(arm ? "offering" : "altar-cleaned", Acore::StringFormat("loa={} priest={} player={} gm={}",
            priest.loaName, kBossNames[priest.slot], player->GetName(), gm ? 1 : 0));
        return ALTAR_ACCEPTED;
    }

    SummonVerdict SummonEncounter(InstanceScript* instance, uint32 what)
    {
        if (!instance)
            return SUMMON_FAILED;
        instance->SetData(DATA_SUMMON, what);
        return SummonVerdict(instance->GetData(DATA_SUMMON));
    }

    uint32 GrantGodslayer(Map* map)
    {
        CharTitlesEntry const* title = sCharTitlesStore.LookupEntry(kGodslayerTitleId);
        if (!map || !title)
        {
            LOG_ERROR("module.dungeonbosses", "zg instance godslayer: {} (CharTitles {} needs the chartitles_dbc "
                "overlay row)", map ? "no title row" : "no map", kGodslayerTitleId);
            return 0;
        }
        uint32 granted = 0;
        for (MapReference const& ref : map->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || player->IsGameMaster() || player->HasTitle(title))
                continue;
            player->SetTitle(title);
            ++granted;
            LogLine("godslayer", Acore::StringFormat("player={}", player->GetName()));
        }
        return granted;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The five altars 301420-301424 (Df-10, Df-11; rulings 34, 37): questgivers (type 2, gossip menu kAltarGossipMenu in
// Data3) the S0 rev spawns on both difficulties. Heroic: "Offer your blood." arms the priest's hard mode (the box asks
// first), "Clean the altar." disarms it; normal: the loa does not answer (no option). Refused in combat, while the
// priest fights or once it is dead; bots get no menu at all (Df-9). Lit (GO_STATE_ACTIVE) while its offering holds.
// ---------------------------------------------------------------------------------------------------------------------
struct go_zg_altar : public GameObjectAI
{
    explicit go_zg_altar(GameObject* go) : GameObjectAI(go), _priest(PriestOfAltar(go->GetEntry())) { }

    void UpdateAI(uint32 diff) override
    {
        if (_pollMs > diff)
        {
            _pollMs -= diff;
            return;
        }
        _pollMs = kAltarPollMs;
        InstanceScript* instance = ZulGurubKit::ZgInstance(me);
        GOState const want = instance && _priest && instance->GetData(OfferingData(_priest->slot)) ? GO_STATE_ACTIVE
            : GO_STATE_READY;
        if (me->GetGoState() != want)
            me->SetGoState(want);
    }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (reportUse || !player)
            return true;
        InstanceScript* instance = ZulGurubKit::ZgInstance(me);
        if (!instance || !_priest)
        {
            LOG_ERROR("module.dungeonbosses", "zg altar {} at ({:.1f}, {:.1f}): no priest or no Zul'Gurub instance",
                me->GetEntry(), me->GetPositionX(), me->GetPositionY());
            return true;
        }
        if (ZulGurubKit::IsBotPlayer(player))
            return true;        // Df-9: no menu, no line
        bool const heroic = DungeonKit::IsHeroicMap(me);
        uint32 const slot = ZulGurubKit::SlotState(instance, _priest->slot);
        bool const armed = instance->GetData(OfferingData(_priest->slot)) != 0;
        ClearGossipMenuFor(player);
        if (heroic && slot != DONE)
        {
            if (armed)
                AddGossipItemFor(player, kAltarGossipMenu, kAltarOptionClean, GOSSIP_SENDER_MAIN, kActionClean);
            else
                AddGossipItemFor(player, kAltarGossipMenu, kAltarOptionOffer, GOSSIP_SENDER_MAIN, kActionOffer);
        }
        SendGossipMenuFor(player, AltarTextFor(*_priest, heroic, slot, armed), me->GetGUID());
        return true;
    }

    // The option was chosen (after the box, for the offer): every check again (the state may have moved).
    bool GossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return true;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        ClearGossipMenuFor(player);     // the engine's own gossip select then finds nothing to do
        CloseGossipMenuFor(player);
        if (!_priest || (action != kActionOffer && action != kActionClean))
            return true;
        if (ZulGurubKit::UseAltar(player, *_priest, action == kActionOffer, me, false) == ALTAR_ACCEPTED)
        {
            me->SetGoState(action == kActionOffer ? GO_STATE_ACTIVE : GO_STATE_READY);
            _pollMs = kAltarPollMs;
        }
        return true;
    }

private:
    Priest const* _priest;
    uint32 _pollMs = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The offering 216330 (ruling 37): 500 shadow on the offerer, as flavor. Never lethal: the amount stops at the
// offerer's health minus 1 (absorbs only lower it).
// ---------------------------------------------------------------------------------------------------------------------
class spell_zg_blood_offering : public SpellScript
{
    PrepareSpellScript(spell_zg_blood_offering);

    void SetDamage(SpellEffIndex /*effIndex*/)
    {
        Unit* target = GetHitUnit();
        if (!target)
            return;
        uint32 const health = target->GetHealth();
        uint32 const amount = health > 1 ? std::min<uint32>(kOfferingDamage, health - 1) : 0;
        SetEffectValue(static_cast<int32>(amount));
    }

    void Register() override
    {
        OnEffectLaunchTarget += SpellEffectFn(spell_zg_blood_offering::SetDamage, EFFECT_0, SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Intoxicating Venom 216331 (user 2026-12-06): the stock Razzashi Venombrood cast without its Inebriate 100, which
// sobered one point every 9 s (15 minutes drunk). The player is fully drunk while the 1 minute aura holds and gets the
// earlier drunk value back when it ends (death already sobers, so a death removal leaves it at 0).
// ---------------------------------------------------------------------------------------------------------------------
class spell_zg_intoxicating_venom : public AuraScript
{
    PrepareAuraScript(spell_zg_intoxicating_venom);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (!player)
            return;
        _before = player->GetDrunkValue();
        player->SetDrunkValue(kFullyDrunk);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (!player || GetTargetApplication()->GetRemoveMode() == AURA_REMOVE_BY_DEATH)
            return;
        player->SetDrunkValue(_before);
    }

    void Register() override
    {
        OnEffectApply += AuraEffectApplyFn(spell_zg_intoxicating_venom::HandleApply, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_zg_intoxicating_venom::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }

    static constexpr uint8 kFullyDrunk = 100;
    uint8 _before = 0;
};

void AddSC_zul_gurub_kit()
{
    RegisterDungeonReworkGameObjectAI(go_zg_altar, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_blood_offering);
    RegisterSpellScript(spell_zg_intoxicating_venom);
}
