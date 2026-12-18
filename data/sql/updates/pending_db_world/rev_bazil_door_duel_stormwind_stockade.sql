-- Stormwind Stockade playtest fix PT1 (user 2026-12-18, ruling A), Bazil Thredd's door duel: a rioter stopped at the
-- door duels his Rescued Stockade Guard and the guard yells once per Rally (modules/mod-dungeon-bosses
-- src/Stockade/boss_bazil_thredd_rework.cpp UpdateStopped, BazilLogic.h GUARD_YELL_HOLD_DOOR). The guard 301527 is a
-- shared entry: D6's band is 50-59 (D6H's 60-69), group 50 here.
DELETE FROM `creature_text` WHERE `CreatureID` = 301527 AND `GroupID` BETWEEN 50 AND 59;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301527, 50, 0, 'Hold the door!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Rescued Stockade Guard - Bazil Thredd BT1, the door duel (once per Rally)');
