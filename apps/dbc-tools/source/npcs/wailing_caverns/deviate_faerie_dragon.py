"""
Wailing Caverns build D6, the Deviate Faerie Dragon (5912): the boss WP's declarations (spells 219710-219729, creatures
301785-301789; modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below
(boss_columns: boss_deviate_faerie_dragon_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set
1972, INSTANCE_BIND with both assist flags, detection 12; the S0 rev drops his stock SmartAI row, the 85% despawn). His
15% roll is the instance's (s7 #15 A); his Reset() queues the despawn again after _Reset. D6 adds its spells, adds and
texts in this file and extends the binding call (one creature_template_columns call per entry: never declare 5912
twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

FAERIE_DRAGON = 5912

deviate_faerie_dragon_5912 = creature_template_columns(FAERIE_DRAGON, **boss_binding(FAERIE_DRAGON))
