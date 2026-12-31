-- Set tokens (.agents/plans/set-tokens/set-tokens.PLAN.md): the sets a set token can become, one row per token tier
-- and set. The rows are apps/dbc-tools/generate.py's (set_token(sets=) in source/items/, lib/item_sets.py); the table
-- is made here, in a file named before theirs. Read at startup by src/server/scripts/Custom/custom_set_tokens.cpp.
CREATE TABLE IF NOT EXISTS `set_token_choice` (
  `token` int unsigned NOT NULL COMMENT 'item_template.entry of the token',
  `set_id` int unsigned NOT NULL COMMENT 'ItemSet.dbc id',
  `item` int unsigned NOT NULL COMMENT 'item_template.entry the player receives',
  `cost` int unsigned NOT NULL COMMENT 'ItemExtendedCost.dbc id: what a refund of the item returns',
  `position` tinyint unsigned NOT NULL DEFAULT 0 COMMENT 'Order in the window, from 0',
  PRIMARY KEY (`token`, `set_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci
  COMMENT='Custom: the sets a set token can be traded for';

-- The tokens gain a Use: a new cache id makes every client drop its cached item templates at the next login.
UPDATE `version` SET `cache_id` = 18 WHERE `cache_id` < 18;
