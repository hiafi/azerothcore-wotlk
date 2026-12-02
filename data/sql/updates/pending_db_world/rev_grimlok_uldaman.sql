-- Uldaman build WP-D7: Grimlok (4854) and his basilisk (301244), the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D7, rules 9, 21, 33 and 40; build spec
-- docs/dungeons/uldaman-rework.md "## Grimlok", Text; s7 #26 (g) A). His template (boss_grimlok_rework, AIName '',
-- health, immunity 1972, flags), the four totems 301240-301243, the basilisk's template 301244, the Totem Field stalker
-- 301245 and the spells 214990-215011 are apps/dbc-tools source/npcs/uldaman/grimlok.py. His loot is untouched (L-1).

-- His SmartAI (RB-6): row 0 said line 0 on aggro and row 1 line 1 on a kill (the script says both now), rows 2-6 cast
-- Lightning Bolt 9532, Chain Bolt 8292, Shrink 11892, Tremor Totem 8143 and, at 40%, Bloodlust 6742 (retired as casts;
-- Chain Bolt and Bloodlust are the copies 215000 and 215005). AIName '' turns them off; the rows go so nothing reads
-- them again.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 4854;

-- His basilisk (s7 #26 (g) A, rule 40): the Jadespine Basilisk beside him (guid 27529) becomes its own entry 301244
-- with the encounter's AI, on both difficulties (rule 21: spawnMask 3); the three trash basilisks (guids 30084, 30089,
-- 33520) keep 4863 and its SmartAI (Reflection 9906, Crystalline Slumber 3636). Guarded: a second run changes nothing.
UPDATE `creature` SET `id` = 301244, `spawnMask` = 3 WHERE `guid` = 27529 AND `id` IN (4863, 301244);

-- The texts: lines 0 and 1 are stock ("Me Grimlok, king!", "Die! Die!", kept); the stock group 2 (a second "Die!
-- Die!" no row ever said) gives way to SP's lines 2-9. Yells type 14, boss emotes type 41 (rule 2: center-screen and
-- in the raid warning area); line 8 names its target ($n).
DELETE FROM `creature_text` WHERE `CreatureID` = 4854 AND `GroupID` BETWEEN 2 AND 9;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4854, 2, 0, '%s slams down a |cFFB08040Stoneskin|r totem!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - Totem Fields, Stoneskin (GK1)'),
(4854, 3, 0, '%s slams down a |cFFFFFFFFWindfury|r totem!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - Totem Fields, Windfury (GK1)'),
(4854, 4, 0, '%s slams down a |cFF4080FFHealing Spring|r totem!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - Totem Fields, Healing Spring (GK1)'),
(4854, 5, 0, '%s slams down a |cFFFF3020Magma|r totem!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - Totem Fields, Magma (GK1)'),
(4854, 6, 0, 'Rocks! Rocks for you!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - Earthen Spikes (GK4)'),
(4854, 7, 0, 'Grimlok''s pet! Rage!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - Bloodlust (GK5)'),
(4854, 8, 0, '%s hurls a |cFFFF3020Magma|r totem at $n!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - Linked Totems, the thrown Magma totem, heroic (GK6)'),
(4854, 9, 0, 'Grimlok... still... king...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Grimlok - death');
