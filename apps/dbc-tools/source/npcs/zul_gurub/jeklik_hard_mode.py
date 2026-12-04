"""
Zul'Gurub build WP-D1H: High Priestess Jeklik's hard mode, The low flight (heroic only;
.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.1 and s3.5 rule 32; build spec
docs/dungeons/zul-gurub-rework.md "### Hard mode" and JK14, rulings 31 and 34-38). WP-D1H owns this file: its spells
are kSpellsJeklikHardMode 215470-215499 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h
(JeklikHardModeLogic.h names the same ids and holds every number); the low flight's yell is the core SQL rev of D1H
(data/sql/updates/pending_db_world, "Zul'Gurub build WP-D1H").

The trigger, the kill slot and the GM arming are S0's (the instance, the altar, `.dbtest zg hardmode`). Everything the
low flight casts (the Dives, the shade, the wake, the Shriek, the pack, the Snatch, the riders' fire) is D1's
(jeklik.py); no new creature (301404-301409 stay free).

  215470  Hir'eek's Embrace   JK14 the low flight's mark on her: Hir'eek's ghost (SV 886, the shade's look), look only
  215471-215499 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_LOG
from lib.dsl.registry import spell

from ._common import ATTR0_NO_IMMUNITIES, ATTR1_NO_THREAT, ATTR4_NO_CAST_LOG, TARGET_UNIT_CASTER, kit_raw
from ._visuals import JK_SHADE_AURA

_D1H = "Zul'Gurub build WP-D1H (Jeklik's hard mode, The low flight)"

# --- ids (JeklikHardModeLogic.h Spells: the same names at the same values; lib/test_zul_gurub_jeklik_hard_mode.py pins
# them) ----------------------------------------------------------------------------------------------------------------

SPELL_HIREEKS_EMBRACE = 215470

_ICON_BAT_FORM = 497                # Jeklik Transform 23966 (jeklik.py's icon for her bat)

# --- JK14 The low flight ----------------------------------------------------------------------------------------------

hireeks_embrace_215470 = spell(
    id=SPELL_HIREEKS_EMBRACE, name="Hir'eek's Embrace", school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BAT_FORM,
    notes=f'{_D1H}, JK14: from 30% Hir\'eek takes her (ruling 31): she casts this on herself at the takeover and the '
          'script reasserts it each second until the fight ends (jeklik_hard_mode.cpp OnEnd removes it). Look and '
          'tooltip only: the no-threat, no-taunt state is the script\'s (ClearThreatAndFreeze) and the double damage '
          'of the Snatch is D1\'s (SnatchRules). Ghost_state SV 886 on the bat form, the shade\'s look (VR JK14, '
          '_visuals.py JK_SHADE_AURA); Jeklik Transform\'s icon. Not dispellable or purgeable.',
    raw_overrides=kit_raw("Hir'eek takes the High Priestess.",
                          "A bat for good. No threat; cannot be taunted. Takes double damage while feeding.",
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          SpellVisualID_1=JK_SHADE_AURA),
)
