/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: classless enchants W9, what the Nature healer enchants share: the world side (EnchantNatureHeal.h).

#include "EnchantNatureHeal.h"
#include "DataMap.h"
#include "DruidMechanics.h"
#include "DynamicObject.h"
#include "PaladinMechanics.h"
#include "Player.h"
#include "ShamanMechanics.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include <array>
#include <vector>

namespace MysticEnchants::NatureHeal
{
    // What ExtendUpTo added to each running aura of one owner. An entry belongs to one application: an aura that was
    // refreshed or applied again has a later refresh time, so its old entry no longer matches.
    struct ExtensionLog : public DataMap::Base
    {
        struct Entry
        {
            ObjectGuid caster;
            uint32 spellId = 0;
            Milliseconds refreshTime = 0ms;
            int32 added = 0;
        };

        std::vector<Entry> entries;
    };

    static char const* const EXTENSION_LOG_KEY = "MysticEnchants::NatureHeal::ExtensionLog";

    // The entry of `aura`, set back to 0 if it is from an earlier application.
    static ExtensionLog::Entry& GetExtensionEntry(Aura const* aura)
    {
        WorldObject* owner = aura->GetOwner();
        auto& entries = owner->CustomData.GetDefault<ExtensionLog>(EXTENSION_LOG_KEY)->entries;
        auto entry = std::find_if(entries.begin(), entries.end(), [aura](ExtensionLog::Entry const& candidate)
        {
            return candidate.spellId == aura->GetId() && candidate.caster == aura->GetCasterGUID();
        });

        if (entry == entries.end())
        {
            // Those whose aura is gone, so that the list stays as short as the auras on the owner.
            if (Unit const* unit = owner->ToUnit())
                std::erase_if(entries, [unit](ExtensionLog::Entry const& candidate)
                {
                    return !unit->HasAura(candidate.spellId, candidate.caster);
                });

            entries.push_back({ aura->GetCasterGUID(), aura->GetId(), aura->GetRefreshTime(), 0 });
            return entries.back();
        }

        if (entry->refreshTime != aura->GetRefreshTime())
        {
            entry->refreshTime = aura->GetRefreshTime();
            entry->added = 0;
        }

        return *entry;
    }

    Aura* ApplyHot(Unit* caster, Unit* ally, uint32 hotSpellId, RunningHot running)
    {
        if (!caster || !ally)
            return nullptr;

        std::array<int32, MAX_SPELL_EFFECTS> timers{};
        if (Aura const* old = ally->GetAura(hotSpellId, caster->GetGUID()))
        {
            if (running == RunningHot::NeverShorten && WouldShorten(old->GetDuration(), old->CalcMaxDuration(caster)))
                return nullptr;

            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
                if (AuraEffect const* effect = old->GetEffect(i))
                    timers[i] = effect->GetPeriodicTimer();
        }

        Aura* hot = caster->AddAura(hotSpellId, ally);
        if (!hot)
            return nullptr;

        // The refresh started the tick clock again (AuraEffect::CalculatePeriodic).
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            if (AuraEffect* effect = hot->GetEffect(i))
                if (timers[i] > 0 && effect->GetAuraType() == SPELL_AURA_PERIODIC_HEAL)
                    effect->SetPeriodicTimer(KeptTimer(timers[i], effect->GetAmplitude()));

        return hot;
    }

    int32 ExtendUpTo(Aura* aura, int32 ms, int32 limitMs)
    {
        if (!aura || aura->IsRemoved() || aura->IsPermanent())
            return 0;

        ExtensionLog::Entry& entry = GetExtensionEntry(aura);
        int32 const fits = FittingExtension(ms, entry.added, limitMs);
        if (!fits)
            return 0;

        entry.added += fits;
        Druid::ExtendHot(aura, fits);
        return fits;
    }

    int32 ExtendHealingRain(Unit* shaman, int32 ms, int32 limitMs)
    {
        if (!shaman)
            return 0;

        // Two auras under one id: the pulses are a periodic aura on the shaman, the ground effect belongs to the zone
        // and lives as long as the zone's own aura. A pulse without its zone heals nobody. The zone's aura belongs to the
        // zone but is also applied to a shaman who stands in it, so GetAura could return it: ask for the owned aura.
        Aura* rain = shaman->GetOwnedAura(ShamanData::SPELL_HEALING_RAIN, shaman->GetGUID());
        DynamicObject* zone = shaman->GetDynObject(ShamanData::SPELL_HEALING_RAIN);
        if (!rain || !zone)
            return 0;

        int32 const added = ExtendUpTo(rain, ms, limitMs);
        if (added)
            zone->SetDuration(rain->GetDuration());

        return added;
    }

    void GrantLightsGrace(Player* player)
    {
        if (!player)
            return;

        // Six separate spells with no group between them: a rank 1 and a rank 3 buff would both raise the heal.
        for (uint32 lower : { PaladinData::SPELL_LIGHT_S_GRACE_FLASH_R1, PaladinData::SPELL_LIGHT_S_GRACE_FLASH_R2,
            PaladinData::SPELL_LIGHT_S_GRACE_HOLY_LIGHT_R1, PaladinData::SPELL_LIGHT_S_GRACE_HOLY_LIGHT_R2 })
            player->RemoveAurasDueToSpell(lower);

        player->CastSpell(player, PaladinData::SPELL_LIGHT_S_GRACE_FLASH_R3, TRIGGERED_FULL_MASK);
        player->CastSpell(player, PaladinData::SPELL_LIGHT_S_GRACE_HOLY_LIGHT_R3, TRIGGERED_FULL_MASK);
    }

    bool GrantNaturesGrace(Player* player)
    {
        int32 const haste = Druid::GetRankAmount(player,
            { SPELL_NATURES_GRACE_R3, SPELL_NATURES_GRACE_R2, SPELL_NATURES_GRACE_R1 }, EFFECT_0);
        if (haste <= 0)
            return false;

        // As the talent's own proc: the rank's value replaces the buff's.
        player->CastCustomSpell(Druid::SPELL_NATURES_GRACE_BUFF, SPELLVALUE_BASE_POINT0, haste, player, true);
        return true;
    }

    bool PlantLivingSeed(Player* player, Unit* ally, uint32 heal)
    {
        int32 const pct = Druid::GetRankAmount(player,
            { Druid::SPELL_LIVING_SEED_R3, Druid::SPELL_LIVING_SEED_R2, Druid::SPELL_LIVING_SEED_R1 }, EFFECT_0);
        int32 const amount = LivingSeedAmount(heal, pct);
        if (!ally || !ally->IsAlive() || !amount)
            return false;

        AuraEffect const* running = ally->GetAuraEffect(SPELL_LIVING_SEED_BUFF, EFFECT_0, player->GetGUID());
        if (running && running->GetAmount() >= amount)
            running->GetBase()->RefreshDuration();
        else
            player->CastCustomSpell(SPELL_LIVING_SEED_BUFF, SPELLVALUE_BASE_POINT0, amount, ally, true);

        return true;
    }
}
