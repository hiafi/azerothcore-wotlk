-- Custom: Class Advancement UI H3, the Hero ability reset marker (rulings 124A, 141A, 143A).
-- One row per human Hero that went through the login pass of that version: every ability unlearned and its points
-- refunded (talents kept, or reset when a talent ability sat in the talents). No row: the pass runs at the next login
-- (a brand-new Hero is marked at its first login without a reset). Bots (headless sessions) are never marked. Read at
-- load, written after the pass, deleted with the character (src/server/scripts/Custom/custom_hero_abilities.cpp).
CREATE TABLE IF NOT EXISTS `character_hero_ability_reset` (
  `guid` int unsigned NOT NULL COMMENT 'characters.guid',
  `version` tinyint unsigned NOT NULL COMMENT 'the reset pass done (1: H3 ability points)',
  PRIMARY KEY (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Custom: Hero ability reset marker';
