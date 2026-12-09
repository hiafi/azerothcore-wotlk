"""
Wailing Caverns build D8, Verdan the Everliving (5775): the boss WP's declarations (spells 219790-219829, creatures
301805-301809; modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h). WP-S0 wrote the binding below
(boss_columns: boss_verdan_the_everliving_rework, SmartAI off, the s3.6 normal HealthModifier, the stun immunity set
1972, INSTANCE_BIND with both assist flags, detection 12; the S0 rev drops his stock SmartAI row). D8 adds its spells,
adds and texts in this file and extends the binding call (one creature_template_columns call per entry: never declare
5775 twice).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

VERDAN = 5775

verdan_the_everliving_5775 = creature_template_columns(VERDAN, **boss_binding(VERDAN))
