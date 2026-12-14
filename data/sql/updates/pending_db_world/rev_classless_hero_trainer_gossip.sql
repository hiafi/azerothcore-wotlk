-- Classless Hero HC6 (decision 7, no Hero trainer): a Hero at a class trainer sees the "not your class" greeting.
-- The class trainers' greeting text rows come in pairs: "Show gossip text if player is a mage" (ClassMask 128) and
-- "if player is not a mage" (every class bit but the mage's, 1407). The "not" masks are written without the Hero's
-- bit (512), so a Hero matched neither text and fell through to the default greeting. Add the bit: the Hero is "not a
-- mage".
-- The trainer options stay "Show gossip option if player is a mage", so a Hero still gets no training option.
UPDATE `conditions` SET `ConditionValue1` = `ConditionValue1` | 512
WHERE `SourceTypeOrReferenceId` = 14 AND `ConditionTypeOrReference` = 15 AND `NegativeCondition` = 0
  AND `ConditionValue1` IN (1519, 1534, 1407, 1527, 1279, 1531, 511, 1533, 1471);
