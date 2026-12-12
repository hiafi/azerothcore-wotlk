-- Blackfathom Deeps build D1: Baron Aquanis (12876). His texts (the spec's Text table; rendered by
-- apps/dbc-tools source/npcs/blackfathom_deeps/_common.py creature_text_sql from baron_aquanis.py TEXTS, pinned by
-- lib/test_blackfathom_deeps_baron_aquanis.py): the stock spawn emote (group 0, "%s emerges to protect the Fathom
-- Stone!") is replaced by the aggro yell.
DELETE FROM `creature_text` WHERE `CreatureID` = 12876 AND `GroupID` IN (0, 1, 2, 3, 4);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`, `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12876, 0, 0, 'The deeps are closed to you.', 14, 0, 100, 0, 0, 0, 0, 0, 'Baron Aquanis (Blackfathom Deeps build D1)'),
(12876, 1, 0, '%s raises the pool over the rock beneath you!', 41, 0, 100, 0, 0, 0, 0, 0, 'Baron Aquanis (Blackfathom Deeps build D1)'),
(12876, 2, 0, 'Drown, all of you!', 14, 0, 100, 0, 0, 0, 0, 0, 'Baron Aquanis (Blackfathom Deeps build D1)'),
(12876, 3, 0, '%s gathers the whole pool into one wave. Reach the calm rock!', 41, 0, 100, 0, 0, 0, 0, 0, 'Baron Aquanis (Blackfathom Deeps build D1)'),
(12876, 4, 0, 'The water... remembers...', 14, 0, 100, 0, 0, 0, 0, 0, 'Baron Aquanis (Blackfathom Deeps build D1)');

-- His hover (ruling 8): gravity off over the pool and rooted. Without a movement row Creature::UpdateMovementFlags turns
-- gravity back on and he sinks into the pool (the Crowd Pummeler 6229 precedent: 1, 1, 1, 1). The heroic copy takes it
-- from the live row when WP-H's expand next runs.
DELETE FROM `creature_template_movement` WHERE `CreatureId` = 12876;
INSERT INTO `creature_template_movement` (`CreatureId`, `Ground`, `Swim`, `Flight`, `Rooted`, `Chase`, `Random`, `InteractionPauseTimer`) VALUES
(12876, 1, 1, 1, 1, NULL, NULL, NULL);
