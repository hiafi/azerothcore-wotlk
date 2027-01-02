-- Gear sockets: about 2,000 shipped items gain sockets and pay for them in stats (apps/dbc-tools/lib/socket_picks.py).
-- A new cache id makes every client drop its cached item templates at the next login.
UPDATE `version` SET `cache_id` = 19 WHERE `cache_id` < 19;
