"""
Wailing Caverns build D7, Lord Serpentis (3673): the boss WP's declarations (spells 219730-219789, creatures
301790-301804; modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below
(boss_columns: boss_lord_serpentis_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set 1972,
INSTANCE_BIND with both assist flags, detection 12; the S0 rev drops his stock SmartAI rows; his creature_text group 0
stays: the instance says it at Cobrahn's DONE). D7 adds its spells, adds and texts in this file and extends the binding
call (one creature_template_columns call per entry: never declare 3673 twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

SERPENTIS = 3673

lord_serpentis_3673 = creature_template_columns(SERPENTIS, **boss_binding(SERPENTIS))
