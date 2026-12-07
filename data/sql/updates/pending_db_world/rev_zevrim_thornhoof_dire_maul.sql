-- Dire Maul build WP-D1: Zevrim Thornhoof (11490), East (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D1 digest, s3.8; build spec docs/dungeons/dire-maul-1-east.md "Zevrim Thornhoof"). His template binding,
-- health and spells are apps/dbc-tools rows (source/npcs/dire_maul/zevrim_thornhoof.py); the fight is
-- modules/mod-dungeon-bosses src/DireMaul/boss_zevrim_thornhoof_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it, rule 9): row 0 Intense Pain 22478, row 1 Sacrifice 22651, row 2 the
-- death's instance data 0 = 1 (the rework instance writes it at his DONE). No conditions referenced them.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11490 AND `source_type` = 0 AND `id` BETWEEN 0 AND 2;

-- His five yells (he had none in stock; ZevrimLogic.h ZevrimTexts, 0-based).
DELETE FROM `creature_text` WHERE `CreatureID` = 11490;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11490, 0, 0, 'More blood for the stone.', 14, 0, 100, 0, 0, 0, 0, 0, 'Zevrim Thornhoof - aggro'),
(11490, 1, 0, 'Onto the altar with you!', 14, 0, 100, 0, 0, 0, 0, 0, 'Zevrim Thornhoof - ZT1 Sacrifice'),
(11490, 2, 0, 'Rise, Ironbark! Your roots are mine!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Zevrim Thornhoof - ZT3 Ironbark''s Roots'),
(11490, 3, 0, 'It drinks. It drinks deep.', 14, 0, 100, 0, 0, 0, 0, 0, 'Zevrim Thornhoof - ZT1 the knife falls'),
(11490, 4, 0, 'The chain... is broken...', 14, 0, 100, 0, 0, 0, 0, 0, 'Zevrim Thornhoof - death');
