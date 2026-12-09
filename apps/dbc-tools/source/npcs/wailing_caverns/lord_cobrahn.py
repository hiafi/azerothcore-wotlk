"""
Wailing Caverns build D3, Lord Cobrahn (3669): the boss WP's declarations (spells 219560-219619, creatures
301770-301774; modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below
(boss_columns: boss_lord_cobrahn_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set 1972,
INSTANCE_BIND with both assist flags, detection 12; the S0 rev drops his stock SmartAI rows). D3 adds its spells, adds
and texts in this file and extends the binding call (one creature_template_columns call per entry: never declare 3669
twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

COBRAHN = 3669

lord_cobrahn_3669 = creature_template_columns(COBRAHN, **boss_binding(COBRAHN))
