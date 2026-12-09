"""
Wailing Caverns build D2, Kresh (3653): the boss WP's declarations (spells 219520-219559, creatures none;
modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below (boss_columns:
boss_kresh_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set 1972, INSTANCE_BIND with both
assist flags, detection 12; he has no stock SmartAI). Faction 7 stays (s10 #14 B: he never aggroes; the group starts his
fight), so the binding names no faction. D2 adds its spells, adds and texts in this file and extends the binding call
(one creature_template_columns call per entry: never declare 3653 twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

KRESH = 3653

kresh_3653 = creature_template_columns(KRESH, **boss_binding(KRESH))
