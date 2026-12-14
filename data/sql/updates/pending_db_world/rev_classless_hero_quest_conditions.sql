-- Classless Hero HC8 (ruling 15A, quests): a Hero counts as every class but the Death Knight for quests, so it takes
-- the non-Death Knight twin of a quest that has one. Three twins are gated by a quest-available class condition
-- "every class but the Death Knight" (ClassMask 1503), which a Hero (class 10, mask 512) failed, so it saw neither
-- twin: Once More Unto The Breach, Hero (13104; the DK twin 13105 is ClassMask 32) and Hellfire Fortifications
-- (13408, 13409). Each row gets the Hero bit (2015). Stock classes are unaffected.
-- ConditionValue1 is part of the primary key, so no UPDATE: delete the old and the target key, then insert.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 19 AND `SourceGroup` = 0 AND `SourceEntry` IN (13104, 13408, 13409) AND `ConditionTypeOrReference` = 15 AND `ConditionValue1` IN (1503, 2015);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(19, 0, 13104, 0, 1, 15, 0, 2015, 0, 0, 0, 0, 0, '', 'Show quest 13104 if player is not a Death Knight (a Hero included)'),
(19, 0, 13408, 0, 0, 15, 0, 2015, 0, 0, 0, 0, 0, '', 'Hellfire Fortifications - Alliance - All classes other than DK (a Hero included)'),
(19, 0, 13409, 0, 0, 15, 0, 2015, 0, 0, 0, 0, 0, '', 'Hellfire Fortifications - Horde - All classes other than DK (a Hero included)');
