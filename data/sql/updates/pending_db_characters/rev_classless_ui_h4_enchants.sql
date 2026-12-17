-- Custom: Class Advancement UI H4, enchants (rulings 180B-197A; .agents/plans/classless-ui/h4-census/H4-BUILD-SPEC.md).
-- The enchant library: one row per enchant an account learned on this realm (180B: per account, per realm; the
-- characters database is per realm, so no realm column). Written by the Mystic Scroll and the GM commands, read at
-- login; kept when a character is deleted (src/server/scripts/Custom/custom_mystic_enchants.cpp). The Classic realm's
-- copy stays empty. The slots are character_saved_build.enchants (H5).
CREATE TABLE IF NOT EXISTS `account_mystic_enchant` (
  `account` int unsigned NOT NULL COMMENT 'account.id (auth database)',
  `enchant` smallint unsigned NOT NULL COMMENT 'world mystic_enchant.id',
  `learned_at` int unsigned NOT NULL DEFAULT '0' COMMENT 'unix time',
  PRIMARY KEY (`account`, `enchant`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='Custom: classless-ui H4 enchant library';
