-- Maraudon build WP-D5, Celebras the Cursed 12225, "The Keeper Within"
-- (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D5, s7 #22, s10 #11 A, #25 A, #26 A; build spec
-- docs/dungeons/maraudon-rework.md "Celebras the Cursed"). His C++ is modules/mod-dungeon-bosses
-- src/Maraudon/boss_celebras_the_cursed_rework.cpp; his binding, the treants' binding (13743), his spells
-- 222550-222569, the Spirit of Celebras 302060 and the Shade of the Curse 302061 are apps/dbc-tools
-- source/npcs/maraudon/celebras_the_cursed.py. His spawn (guid 55104) stays where it is; no spawn is inserted or
-- deleted here.

-- His stock SmartAI rows (rule 135; SELECT 2026-12-17: rows 0-4, AIName SmartAI until the DT binding clears it):
-- 0 Wrath 21807, 1 Twisted Tranquility 21793, 2 Corrupt Forces 21968 and 3 Entangling Roots 12747 are replaced by the
-- C++ (222550-222557, the treants' rise); deleted so nothing reads them again. Row 4 (on death, summon Celebras the
-- Redeemed 13716 at 726.1, 77.976, -86.59) stays as the record of the stock summon: inert under the C++ binding, the
-- instance summons the Redeemed at his DONE in its place (S0). No action list, no condition names them.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12225 AND `id` IN (0, 1, 2, 3);

-- The three stock guards (Corrupt Force of Nature 13743, guids 55107-55109) are the first wave of treants: they stand
-- at their spots (no 2 yd wander) until the first spirit sends them walking at it (S:895-897). Their spawnMask (1) is
-- WP-H's heroic emitter's.
UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0
    WHERE `guid` IN (55107, 55108, 55109) AND `id` = 13743;

-- His texts and the spirit's (rule 99: yells type 14, boss emotes type 41, says type 12; he had none). Rendered by
-- source/npcs/maraudon/_common.py creature_text_sql(12225, celebras_the_cursed.TEXTS, TEXT_COMMENT) and
-- creature_text_sql(302060, SPIRIT_TEXTS, SPIRIT_TEXT_COMMENT); lib/test_mara_celebras.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 12225 AND `GroupID` IN (0, 1, 2, 3, 4);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12225, 0, 0, 'The grove is mine. He is mine.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Celebras the Cursed (Maraudon build D5)'),
(12225, 1, 0, '%s turns on his own spirit. Interrupt him!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Celebras the Cursed (Maraudon build D5)'),
(12225, 2, 0, 'I... I see you. Strike now, while I hold it back.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Celebras the Cursed (Maraudon build D5)'),
(12225, 3, 0, 'There. He is quiet again.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Celebras the Cursed (Maraudon build D5)'),
(12225, 4, 0, '%s''s spirit gutters out. The curse has him.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Celebras the Cursed (Maraudon build D5)');

DELETE FROM `creature_text` WHERE `CreatureID` = 302060 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(302060, 0, 0, 'I am still here. Hold them off me!', 12, 0, 100, 0, 0, 0, 0, 0,
    'Spirit of Celebras (Maraudon build D5)');
