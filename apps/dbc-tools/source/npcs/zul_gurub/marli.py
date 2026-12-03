"""
Zul'Gurub build WP-D3: High Priestess Mar'li (14510). STUB by WP-S0: WP-D3 owns this file from now on (spells in its
slice, its creatures, texts; HANDOFF section 3.7.3; SPEC lines 1027-1272). Bound now (wave 1): the ScriptName edit
below.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_columns

creature_template_columns(14510, **boss_columns('boss_marli_rework'))
