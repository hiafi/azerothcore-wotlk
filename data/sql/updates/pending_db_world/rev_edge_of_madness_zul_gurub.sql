-- Zul'Gurub build WP-D8: The Edge of Madness (15082 to 15085), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.8, Df-16, Df-27, s3.5 rules 2 and 35; build spec
-- docs/dungeons/zul-gurub-rework.md "## The Edge of Madness (optional)", Lines). The champions' columns, the heroic
-- bodies 301473-301475, the Illusion 301476, the cloud stalker 301477 and the spells 216040-216070 are apps/dbc-tools
-- source/npcs/zul_gurub/edge.py. The brazier's permanent spawn is the S0 rev's (Df-16).

-- Df-16: the Brazier of Madness answers to the rework: lighting it summons the encounter through the instance's one
-- summon path (go_zg_edge_brazier; the stock go_brazier_of_madness picked one champion by a game event rotation).
UPDATE `gameobject_template` SET `ScriptName` = 'go_zg_edge_brazier' WHERE `entry` = 180327;

-- The lines (SPEC "Lines"; none of the four had a stock line, so the groups start at 0, rule 35): yells (type 14) and
-- raid boss emotes (type 41) reaching the whole instance (TextRange 3, Df-27). On normal one body changes entry, so
-- each form's own lines sit on its own entry; on heroic the other three bodies are 301473-301475.
DELETE FROM `creature_text` WHERE `CreatureID` BETWEEN 15082 AND 15085 AND `GroupID` BETWEEN 0 AND 6;
DELETE FROM `creature_text` WHERE `CreatureID` BETWEEN 301473 AND 301475 AND `GroupID` BETWEEN 0 AND 6;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(15082, 0, 0, 'The brazier roars. Four names burn on the tablets.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Gri''lek - The brazier is lit (EM1)'),
(15082, 1, 0, 'Gri''lek! Iron in the blood, and none of it yours!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Gri''lek - Takes the body (EM1)'),
(15083, 1, 0, 'Hazza''rah. Sleep now. I will dream you something terrible.', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hazza''rah - Takes the body (EM1)'),
(15084, 1, 0, 'Renataki! A thousand blades, and one for each of you.', 14, 0, 100, 0, 0, 0, 0, 3,
    'Renataki - Takes the body (EM1)'),
(15085, 1, 0, 'Wushoolay! The storm remembers its witch.', 14, 0, 100, 0, 0, 0, 0, 3,
    'Wushoolay - Takes the body (EM1)'),
(15082, 2, 0, '%s turns toward $n!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Gri''lek - A chase (EM2)'),
(15083, 3, 0, '%s begins to weave a dream. The Lucid stay awake!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hazza''rah - Sleep (EM6)'),
(301473, 3, 0, '%s begins to weave a dream. The Lucid stay awake!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hazza''rah (heroic body) - Sleep (EM6)'),
(15082, 4, 0, 'The madness is complete!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Gri''lek - Hard enrage (EM17)'),
(15083, 4, 0, 'The madness is complete!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hazza''rah - Hard enrage (EM17)'),
(15084, 4, 0, 'The madness is complete!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Renataki - Hard enrage (EM17)'),
(15085, 4, 0, 'The madness is complete!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Wushoolay - Hard enrage (EM17)'),
(15082, 5, 0, '%s falls, and the others take up the madness!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Gri''lek - A death (EM16, heroic)'),
(301473, 5, 0, '%s falls, and the others take up the madness!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hazza''rah (heroic body) - A death (EM16)'),
(301474, 5, 0, '%s falls, and the others take up the madness!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Renataki (heroic body) - A death (EM16)'),
(301475, 5, 0, '%s falls, and the others take up the madness!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Wushoolay (heroic body) - A death (EM16)'),
(15082, 6, 0, 'The brazier weaves a dream. The Lucid stay awake!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Gri''lek - Sleep from the brazier once Hazza''rah is dead (EM16, heroic)');
