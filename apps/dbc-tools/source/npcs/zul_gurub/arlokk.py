"""
Zul'Gurub build WP-D5: High Priestess Arlokk (14515). STUB by WP-S0: WP-D5 owns this file from now on (spells in its
slice, its creatures, texts; HANDOFF section 3.7.5; SPEC lines 1532-1777). Bound now (wave 1): the ScriptName edit
below.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_columns

creature_template_columns(14515, **boss_columns('boss_arlokk_rework'))
