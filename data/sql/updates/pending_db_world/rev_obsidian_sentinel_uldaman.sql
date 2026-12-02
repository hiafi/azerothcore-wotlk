-- Uldaman build WP-D4: the Obsidian Sentinel (7023), the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D4, rules 9, 33 and 35; build spec
-- docs/dungeons/uldaman-rework.md "## Obsidian Sentinel", Text). His template (boss_obsidian_sentinel_rework, AIName
-- '', health, immunity 1972, flags), the Obsidian Shard 7209's level, health and script, the Reforging Shard 301225,
-- the Obsidian Scar 301226 and the spells 214870-214894 are apps/dbc-tools source/npcs/uldaman/obsidian_sentinel.py;
-- his encounter 1114 is WP-H's, his loot WP-L-1's. Deploy it with that binding (the S0 rev's rule): without it he
-- would keep AIName SmartAI with no rows.

-- RB-6: his stock SmartAI, replaced by the script (3 rows, SELECT 2026-11-27: Reflection 9906, Splintered Obsidian
-- 10072, Summon Obsidian Shard 10061; source type 0 only, no per-guid rows for his one spawn 29650). The basilisks'
-- own Reflection 9906 row (4863) stays.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7023;

-- The texts (SP's lines 0-6; he had no stock rows). Yells type 14, boss emotes type 41 (rule 2: center-screen and in
-- the raid warning area). The color words carry the spec's colors.
DELETE FROM `creature_text` WHERE `CreatureID` = 7023;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7023, 0, 0, 'Intruders detected. Stonevault protocols engaged.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Obsidian Sentinel - aggro'),
(7023, 1, 0, '%s''s core burns |cFFFF2020red|r. Directive: Destruction.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Obsidian Sentinel - directive Destruction (OS1)'),
(7023, 2, 0, '%s''s core cools to |cFF3070FFblue|r. Directive: Preservation.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Obsidian Sentinel - directive Preservation (OS1)'),
(7023, 3, 0, '%s''s core glows |cFFFFA020amber|r. Directive: Excavation.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Obsidian Sentinel - directive Excavation (OS1)'),
(7023, 4, 0, 'A shard breaks from %s and begins to mend it!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Obsidian Sentinel - Splinter under Preservation, the Reforging Shard (OS3b)'),
(7023, 5, 0, '%s turns its glass lance upon itself and begins to Reconstitute!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Obsidian Sentinel - Reconstitute (OS4b)'),
(7023, 6, 0, 'Protocols... incomplete...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Obsidian Sentinel - death');
