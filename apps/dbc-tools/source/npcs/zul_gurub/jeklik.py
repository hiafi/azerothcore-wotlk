"""
Zul'Gurub build WP-D1: High Priestess Jeklik (14517). STUB by WP-S0: WP-D1 owns this file from now on (spells in its
slice, its creatures, texts; HANDOFF section 3.7.1; SPEC lines 546-783). Bound now (wave 1): the ScriptName edit
below.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_columns

creature_template_columns(14517, **boss_columns('boss_jeklik_rework'))
