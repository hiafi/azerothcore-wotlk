-- Zul'Gurub build WP-D4H: High Priest Thekal's hard mode, Tigers (HANDOFF section 3.7.4; build spec
-- docs/dungeons/zul-gurub-rework.md "## High Priest Thekal", "Hard mode" and "Lines"). Rule 35: Thekal's stock groups
-- 0-2 and D4's 3-7 stay; the three tigers' yell is group 8 (ThekalHardModeLogic.h SAY_THREE_TIGERS), reaching the
-- whole map (Df-27). The spells are apps/dbc-tools source/npcs/zul_gurub/thekal_hard_mode.py.
DELETE FROM `creature_text` WHERE `CreatureID` = 14509 AND `GroupID` = 8;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`, `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14509, 8, 0, 'RISE, brothers! The tiger takes us all!', 14, 0, 100, 0, 0, 0, 0, 3, 'High Priest Thekal - Three tigers (hard mode)');
