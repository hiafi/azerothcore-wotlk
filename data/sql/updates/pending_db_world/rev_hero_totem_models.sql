-- Totem models for the races that have none (a Hero of any race can learn totems): `Totem::InitStats` takes the display
-- id from `player_totem_model` by the owner's race, and a missing row returned 0 (the blue-and-white box). Custom
-- mapping, not sniffed (user may change it): Human, Night Elf and Gnome (Alliance) use the Dwarf models (race 3);
-- Undead and Blood Elf (Horde) use the Orc models (race 2). Existing rows (Orc 2, Dwarf 3, Tauren 6, Troll 8, Draenei
-- 11) are untouched. TotemID 1 Fire, 2 Earth, 3 Water, 4 Air.
DELETE FROM `player_totem_model` WHERE `RaceID` IN (1, 4, 5, 7, 10);
INSERT INTO `player_totem_model` (`TotemID`, `RaceID`, `ModelID`) VALUES
(1, 1, 30754),
(2, 1, 30753),
(3, 1, 30755),
(4, 1, 30736),
(1, 4, 30754),
(2, 4, 30753),
(3, 4, 30755),
(4, 4, 30736),
(1, 5, 30758),
(2, 5, 30757),
(3, 5, 30759),
(4, 5, 30756),
(1, 7, 30754),
(2, 7, 30753),
(3, 7, 30755),
(4, 7, 30736),
(1, 10, 30758),
(2, 10, 30757),
(3, 10, 30759),
(4, 10, 30756);
