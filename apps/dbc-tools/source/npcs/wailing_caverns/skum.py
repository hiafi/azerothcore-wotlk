"""
Wailing Caverns build D5, Skum (3674): the boss WP's declarations (spells 219670-219709, creatures 301780-301784;
modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below (boss_columns:
boss_skum_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set 1972, INSTANCE_BIND with both
assist flags, detection 12; the S0 rev drops his stock SmartAI row). D5 adds its spells, adds and texts in this file and
extends the binding call (one creature_template_columns call per entry: never declare 3674 twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

SKUM = 3674

skum_3674 = creature_template_columns(SKUM, **boss_binding(SKUM))
