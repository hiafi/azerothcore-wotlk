-- Molten Core build T2: trash kit B, and what the stock scripts leave behind
-- (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.13). The bindings and the spells 225960-225976 are
-- apps/dbc-tools rows (source/npcs/molten_core/trash_b.py). Live rows read with SELECT on 2026-12-23: no
-- creature_text row for the six kinds, no creature_template_addon aura, no timed action list (source_type 9) behind
-- the SmartAI rows below. No spawn, path or formation row: those are rev_trash_molten_core.sql's.

-- Lava Surger, Molten Destroyer, Firewalker and Flameguard run on C++ scripts now: their SmartAI rows (Surge,
-- Knockdown and Massive Tremor, Incite Flames and Fire Blossom, Cone of Fire and Melt Armor) would only log errors at
-- the load. Lava Elemental 12076 and Lava Reaver 12100 had none.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (11659, 11666, 11667, 12101);
