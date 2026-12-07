-- Dire Maul build WP-D5: Tendris Warpwood (11489), West (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D5 digest, s3.8, s7 #11; build spec docs/dungeons/dire-maul-2-west.md "Tendris Warpwood"). His template
-- binding, health and spells are apps/dbc-tools rows (source/npcs/dire_maul/tendris_warpwood.py); the fight is
-- modules/mod-dungeon-bosses src/DireMaul/boss_tendris_warpwood_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it, rule 9): row 0 Trample 5568, row 1 Grasping Vines 22924, row 2
-- Entangle 22994, row 3 the aggro say (the script says group 0 itself). No conditions referenced them.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11489 AND `source_type` = 0 AND `id` BETWEEN 0 AND 3;

-- s7 #11 A: the seven stock Ironbark Protectors (11459, guids 247820, 247821, 247823, 247826, 247827, 247828, 247829)
-- leave his formation; they stay as trash and no longer join his pull (his Protectors are grown Saplings, 301656).
-- The eighth row is his own (leader 248035 as member).
DELETE FROM `creature_formations` WHERE `leaderGUID` = 248035;

-- His texts (TendrisLogic.h TendrisTexts, 0-based). Group 0, the stock aggro yell (broadcast 11727), is kept.
DELETE FROM `creature_text` WHERE `CreatureID` = 11489 AND `GroupID` BETWEEN 1 AND 4;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11489, 1, 0, 'The garden floor splits as saplings push through.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Tendris Warpwood - TW1 Ancients, Rise'),
(11489, 2, 0, 'A sapling hardens into an Ironbark Protector!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Tendris Warpwood - TW1 a Sapling grows'),
(11489, 3, 0, 'Hold them, roots of the garden!', 14, 0, 100, 0, 0, 0, 0, 0, 'Tendris Warpwood - TW3 Grasping Vines'),
(11489, 4, 0, 'The gardens... who will tend them now...', 14, 0, 100, 0, 0, 0, 0, 0, 'Tendris Warpwood - death');
