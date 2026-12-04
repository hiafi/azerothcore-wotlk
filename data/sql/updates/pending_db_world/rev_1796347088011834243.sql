-- Zul'Gurub build WP-D1H: High Priestess Jeklik's hard mode, The low flight (14517), the row dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.1, s3.5 rules 32 and 35; build spec
-- docs/dungeons/zul-gurub-rework.md "### Hard mode", "### Lines"). Her spell 215470 is apps/dbc-tools
-- source/npcs/zul_gurub/jeklik_hard_mode.py; JeklikLogic.h SAY_LOW_FLIGHT names the group below.

-- Group 10: the low flight's yell at the takeover, the whole instance (Df-27). Groups 0-4 stay stock, 5-9 are D1's.
DELETE FROM `creature_text` WHERE `CreatureID` = 14517 AND `GroupID` = 10;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14517, 10, 0, 'Hir''eek... take me!', 14, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Jeklik - The low flight, the hard mode at 30% (JK14)');
