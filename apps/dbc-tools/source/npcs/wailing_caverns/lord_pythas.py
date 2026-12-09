"""
Wailing Caverns build D4, Lord Pythas (3670): the boss WP's declarations (spells 219620-219669, creatures 301775-301779;
modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below (boss_columns:
boss_lord_pythas_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set 1972, INSTANCE_BIND with
both assist flags, detection 12; the S0 rev drops his stock SmartAI rows). D4 adds its spells, adds and texts in this
file and extends the binding call (one creature_template_columns call per entry: never declare 3670 twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

PYTHAS = 3670

lord_pythas_3670 = creature_template_columns(PYTHAS, **boss_binding(PYTHAS))
