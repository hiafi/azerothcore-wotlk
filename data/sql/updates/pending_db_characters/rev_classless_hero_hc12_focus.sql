-- Custom: Classless Hero HC12, the stat focus of each talent group (rulings 96B, 98, 99C).
-- focus: 1 Strength, 2 Agility, 3 Intellect, 4 Spirit, 5 Hybrid (Hero::StatFocus). No row for a group: the Hero has
-- not picked one there and reads Strength. Written by Hero::SetFocus, read at login, deleted with the character
-- (src/server/game/Entities/Unit/HeroMechanics.cpp, src/server/scripts/Custom/custom_hero_abilities.cpp).
CREATE TABLE IF NOT EXISTS `character_hero_focus` (
  `guid` int unsigned NOT NULL COMMENT 'characters.guid',
  `talentGroup` tinyint unsigned NOT NULL COMMENT 'Player::GetActiveSpec, 0 or 1',
  `focus` tinyint unsigned NOT NULL COMMENT 'Hero::StatFocus, 1-5',
  PRIMARY KEY (`guid`, `talentGroup`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Custom: Classless Hero stat focus';
