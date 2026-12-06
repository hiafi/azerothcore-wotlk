-- Zul'Gurub build WP-D2H: High Priest Venoxis's hard mode, Serenity (heroic only), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.2, s3.5 rules 2, 32 and 35; build spec
-- docs/dungeons/zul-gurub-rework.md "## High Priest Venoxis", "### Hard mode", Lines). The spirit's template 301415 and
-- the spells 215570-215577 are apps/dbc-tools source/npcs/zul_gurub/venoxis_hard_mode.py; the altar, the offering and
-- the kill slot are WP-S0's.

-- His two hard mode lines (SPEC "Lines"): raid boss emotes (type 41) reaching the whole instance (TextRange 3, Df-27),
-- after D2's groups 3-8. The Molt says D2's group 7 ("Ssserenity...at lassst!") first, then group 9.
DELETE FROM `creature_text` WHERE `CreatureID` = 14507 AND `GroupID` BETWEEN 9 AND 10;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14507, 9, 0, '%s splits his skin. Something larger crawls out!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priest Venoxis - The Molt (VX11, hard mode)'),
(14507, 10, 0, 'The spirit of Venoxis lays the Light on $n!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priest Venoxis - Blessing of Serenity (VX13, hard mode)');
