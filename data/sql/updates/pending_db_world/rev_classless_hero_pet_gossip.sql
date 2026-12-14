-- Classless Hero HC7 (ruling 13A, pets): a Hero tames, so the pet trainers and Soulok Stormfury's stable option
-- treat it as a hunter. Their class conditions ask "player is a Hunter" (ClassMask 4); a Hero (class 10, mask 512)
-- matched none of them, so it read the "not a hunter" greeting and got no train or untrain option. Each row gets the
-- Hero bit (516), the negative "not a hunter" text row too, so a Hero reads the hunter greeting. Stock classes are
-- unaffected.
-- ConditionValue1 is part of the primary key, so no UPDATE: delete the old and the target key, then insert.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 14 AND `SourceGroup` = 4783 AND `SourceEntry` IN (5838, 5839) AND `ConditionTypeOrReference` = 15 AND `ConditionValue1` IN (4, 516);
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 4783 AND `SourceEntry` IN (0, 1) AND `ConditionTypeOrReference` = 15 AND `ConditionValue1` IN (4, 516);
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 9576 AND `SourceEntry` = 0 AND `ConditionTypeOrReference` = 15 AND `ConditionValue1` IN (4, 516);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(14, 4783, 5838, 0, 0, 15, 0, 516, 0, 0, 0, 0, 0, '', 'Show gossip menu 4783 text id 5838 if player is a Hunter or a Hero.'),
(14, 4783, 5839, 0, 0, 15, 0, 516, 0, 0, 1, 0, 0, '', 'Show gossip menu 4783 text id 5839 if player is not a Hunter or a Hero.'),
(15, 4783, 0, 0, 0, 15, 0, 516, 0, 0, 0, 0, 0, '', 'Show gossip menu 4783 option id 0 if player is a Hunter or a Hero.'),
(15, 4783, 1, 0, 0, 15, 0, 516, 0, 0, 0, 0, 0, '', 'Show gossip menu 4783 option id 1 if player is a Hunter or a Hero.'),
(15, 9576, 0, 0, 0, 15, 0, 516, 0, 0, 0, 0, 0, '', 'Soulok Stormfury - Show gossip option only if player is a hunter or a Hero');
