-- Custom: Class Advancement UI H5, saved builds (rulings 151A-161A;
-- .agents/plans/classless-ui/h5-census/H5-BUILD-SPEC.md). One row per saved build, at most 5 per character (153A),
-- every player character (159B); bots never get rows. Exactly one row per character is active: the build on, which is
-- the live talent group (character_talent, character_spell, character_action, character_glyphs, character_hero_focus),
-- so its data columns are a stale copy written only when it is swapped out. The other rows hold their build whole.
-- Written by the CBLD protocol and the swap, deleted with the character
-- (src/server/scripts/Custom/custom_saved_builds.cpp).
CREATE TABLE IF NOT EXISTS `character_saved_build` (
  `guid` int unsigned NOT NULL COMMENT 'characters.guid',
  `build` tinyint unsigned NOT NULL COMMENT 'build id 1-255, never reused while the row lives',
  `sortOrder` tinyint unsigned NOT NULL DEFAULT '0' COMMENT 'the order the builds list shows',
  `name` varchar(24) NOT NULL COMMENT '1-24 bytes, unique per character (case-insensitive)',
  `active` tinyint unsigned NOT NULL DEFAULT '0' COMMENT '1 = the build on (the live talent group)',
  `talents` text NOT NULL COMMENT 'talentId:rank,... (rank 1-based)',
  `purchases` text NOT NULL COMMENT 'one member spell per Hero ability purchase, in learn order',
  `actions` text NOT NULL COMMENT 'button:action:type,...',
  `focus` tinyint unsigned NOT NULL DEFAULT '0' COMMENT 'Hero::StatFocus id, 0 = never picked',
  `glyphs` varchar(64) NOT NULL DEFAULT '' COMMENT 'six GlyphProperties ids a,b,c,d,e,f',
  `equipmentSet` varchar(16) NOT NULL DEFAULT '' COMMENT 'an Equipment Manager set name, empty = none',
  `enchants` text NOT NULL COMMENT 'H4 (183A) enchant slots, an opaque string; empty and unused until H4',
  PRIMARY KEY (`guid`, `build`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Custom: classless-ui H5 saved builds';
