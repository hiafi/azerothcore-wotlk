-- Dire Maul build WP-D4H, The Nightmare Grove (Alzzin the Wildshaper's heroic hard mode)
-- (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D4H digest; build spec
-- docs/dungeons/dire-maul-1-east.md "Hard mode" Text table, "Ironbark 0"). The creatures 301650-301653 and the spells
-- 217500-217511 are apps/dbc-tools rows (source/npcs/dire_maul/alzzin_hard_mode.py). The package is
-- modules/mod-dungeon-bosses src/DireMaul/alzzin_hard_mode.cpp. Alzzin's own hard mode lines (11492 groups 6-8) are
-- D4's rev.

-- Ironbark the Redeemed's voice (301651, an invisible helper at each Dream; AZ15), heard, not seen.
DELETE FROM `creature_text` WHERE `CreatureID` = 301651;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301651, 0, 0, 'Root yourselves, little ones. I will hold the rot.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Ironbark the Redeemed - Ironbark''s Dream (AZ15, The Nightmare Grove)');
