"""
Wailing Caverns build D1, Lady Anacondra (3671): the boss WP's declarations (spells 219470-219519, creatures
301765-301769; modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below
(boss_columns: boss_lady_anacondra_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set 1972,
INSTANCE_BIND with both assist flags, detection 12; the S0 rev drops her stock SmartAI rows). D1 adds its spells, adds
and texts in this file and extends the binding call (one creature_template_columns call per entry: never declare 3671
twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

ANACONDRA = 3671

lady_anacondra_3671 = creature_template_columns(ANACONDRA, **boss_binding(ANACONDRA))
