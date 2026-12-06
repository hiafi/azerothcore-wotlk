-- Zul'Gurub build WP-D3H: High Priestess Mar'li's hard mode, Two bodies and Into the nest (heroic only), the rows
-- dbc-tools does not declare (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.3, s3.5 rules 9, 35,
-- Df-27; build spec docs/dungeons/zul-gurub-rework.md "High Priestess Mar'li", Lines). The Avatar of Shadra 301427,
-- the Nest Egg 301428 and the spells 215670-215673 are apps/dbc-tools source/npcs/zul_gurub/marli_hard_mode.py; the
-- Avatar's display (CDI 15226) has its model info in WP-V's rev.

-- Her hard mode lines (rule 35: D3 reserved groups 10-12 for D3H; 12 stays spare). The emote is a boss emote, type
-- 41; the yell is new (no stock sound or broadcast text). Both reach the whole instance (Df-27: TextRange 3).
DELETE FROM `creature_text` WHERE `CreatureID` = 14510 AND `GroupID` BETWEEN 10 AND 12;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14510, 10, 0, '%s tears in two. The Avatar of Shadra walks out of her!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Mar''li - Two bodies (ML15, hard mode)'),
(14510, 11, 0, 'Come. See where my children sleep.', 14, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Mar''li - Into the nest (ML18, hard mode)');

-- The Avatar's own line: it, not the priestess, leaves its tank to feed on a cocoon on the hard mode (ML13; D3's
-- group 7 names her).
DELETE FROM `creature_text` WHERE `CreatureID` = 301427;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301427, 0, 0, '%s turns to feed on $n!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Avatar of Shadra - the mother feeds (ML13, hard mode)');
