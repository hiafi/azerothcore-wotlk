-- Razorfen Downs build WP-D1, The Idol and Plaguemaw: the creature texts (rule 99; dbc-tools has no creature_text
-- table, so they are hand SQL rendered by source/npcs/razorfen_downs/_common.py creature_text_sql from the_idol.py
-- TEXTS_*; lib/test_razorfen_downs_the_idol.py pins this file to them). IdolLogic.h names the groups.
-- Belnistrasz 8516: the controller's lines, groups 10-17 (his stock groups 0-7 stay as they are).
-- The Idol 301975 (the mouth trigger): the Breath's emote. Plaguemaw 7356: his entrance emote (he has no stock
-- text). The Chef 301973: the Meat Hook yell. No spawn, template or gossip row: S0 moved Belnistrasz and bound his
-- gossip menu; Q writes the menu's text.

DELETE FROM `creature_text` WHERE `CreatureID` = 8516 AND `GroupID` IN (10, 11, 12, 13, 14, 15, 16, 17);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(8516, 10, 0, 'Here they come! Keep them off me while I work the ritual!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Belnistrasz (Razorfen Downs build D1)'),
(8516, 11, 0, 'Flamecallers! Stop their spells before they burn us all!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Belnistrasz (Razorfen Downs build D1)'),
(8516, 12, 0, 'A captain leads this pack. Cut him down first!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Belnistrasz (Razorfen Downs build D1)'),
(8516, 13, 0, 'That brute is their butcher. Stay out of his reach!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Belnistrasz (Razorfen Downs build D1)'),
(8516, 14, 0, 'Something foul comes for the oven. Plaguemaw! Kill him and the idol falls silent!', 14, 0, 100, 0, 0, 0,
    0, 0, 'Belnistrasz (Razorfen Downs build D1)'),
(8516, 15, 0, 'It is done! The idol''s fire is out.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Belnistrasz (Razorfen Downs build D1)'),
(8516, 16, 0, 'The ritual has failed. Speak to me when you are ready to try again.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Belnistrasz (Razorfen Downs build D1)'),
(8516, 17, 0, 'Clear this room first, $n. I cannot work the ritual with their kind still here.', 12, 0, 100, 0, 0, 0, 0,
    0, 'Belnistrasz (Razorfen Downs build D1)');

DELETE FROM `creature_text` WHERE `CreatureID` = 301975 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301975, 0, 0, '%s''s mouth turns toward $N!', 41, 0, 100, 0, 0, 0, 0, 0, 'The Idol (Razorfen Downs build D1)');

DELETE FROM `creature_text` WHERE `CreatureID` = 7356 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7356, 0, 0, '%s smells the oven and comes to eat.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Plaguemaw the Rotting (Razorfen Downs build D1)');

DELETE FROM `creature_text` WHERE `CreatureID` = 301973 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301973, 0, 0, 'Into the pot with you!', 14, 0, 100, 0, 0, 0, 0, 0, 'The Chef (Razorfen Downs build D1)');
