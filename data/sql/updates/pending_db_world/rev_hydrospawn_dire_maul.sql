-- Dire Maul build WP-D2: Hydrospawn (13280), East (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D2
-- digest, s3.8; build spec docs/dungeons/dire-maul-1-east.md "Hydrospawn"). His template binding, health and spells,
-- the Hydroling's and the Massive Geyser's are apps/dbc-tools rows (source/npcs/dire_maul/hydrospawn.py); the fight is
-- modules/mod-dungeon-bosses src/DireMaul/boss_hydrospawn_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- The stock SmartAI goes (the script replaces it, rule 9): Hydrospawn rows 0-3 (Riptide 22419, Submersion 22420,
-- Summon Hydroling 22714, Massive Geyser 22421), the Massive Geyser's rows 0-1 (Water 22422 at 1 s, passive on
-- summon; it is no longer summoned) and the Hydroling's row 0 (attack on spawn: the script walks it to a spout). No
-- conditions referenced them.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 13280 AND `source_type` = 0 AND `id` BETWEEN 0 AND 3;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14122 AND `source_type` = 0 AND `id` BETWEEN 0 AND 1;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14350 AND `source_type` = 0 AND `id` = 0;

-- His spawn stops wandering (digest: MovementType 1, wander 5, becomes 0; he holds his pool and the arena guard leashes
-- him 40 yd from it). The addon's path 2484180 is unused at MovementType 0; cleared so nothing walks him.
UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `guid` = 248418 AND `id` = 13280;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 248418 AND `path_id` = 2484180;

-- His three emotes (he had none in stock; HydrospawnLogic.h HydrospawnTexts, 0-based): boss emotes type 41, the
-- Hydroling line a plain emote (type 16), Language 0.
DELETE FROM `creature_text` WHERE `CreatureID` = 13280;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(13280, 0, 0, '%s draws the cavern''s water up. Find a waterspout!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Hydrospawn - HS1 Flash Flood'),
(13280, 1, 0, 'The water is not done. Another wave!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Hydrospawn - HS1 heroic, each later wave'),
(13280, 2, 0, 'A Hydroling flows toward a waterspout.', 16, 0, 100, 0, 0, 0, 0, 0,
    'Hydrospawn - HS4 Thirsty Hydroling');
