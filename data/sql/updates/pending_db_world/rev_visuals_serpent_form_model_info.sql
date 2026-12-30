-- Classless enchants W11: the model info of Serpent Form's display 90330 (the Sethrak). A row for a display that does not
-- exist stops the server at startup, so this file sorts after rev_visuals_serpent_form.sql, which adds the display, and
-- the row is only written when the display is there.
DELETE FROM `creature_model_info` WHERE `DisplayID` = 90330;
INSERT INTO `creature_model_info` (`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`)
SELECT 90330, 0.6, 1.5, 2, 0 FROM `creaturedisplayinfo_dbc` WHERE `ID` = 90330;
