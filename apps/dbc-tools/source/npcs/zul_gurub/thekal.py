"""
Zul'Gurub build WP-D4: High Priest Thekal (14509). STUB by WP-S0: WP-D4 owns this file from now on (spells in its
slice, its creatures, texts; HANDOFF section 3.7.4; SPEC lines 1273-1531). Bound now (wave 1): the ScriptName edit
below.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_columns

creature_template_columns(14509, **boss_columns('boss_thekal_rework'))
