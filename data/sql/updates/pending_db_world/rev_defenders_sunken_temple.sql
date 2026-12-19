-- Sunken Temple build WP-D8, the six statue Defenders 5712-5717 (.agents/plans/sunken-temple-build/
-- sunken-temple-build.HANDOFF.md s3.5 D8; build spec docs/dungeons/sunken-temple-rework.md S:1719-1813). Their
-- binding (ScriptName boss_atalai_defender_rework, AIName '', health, immunity 1982) and their new spells and creatures
-- (224310-224330, 302210-302215) are dbc-tools rows (source/npcs/sunken_temple/defenders.py); this rev carries what
-- dbc-tools does not write. The S0 rev moves their spawns to their statues' ledges; no spawn moves here. They have no
-- texts (none stock, none in the spec). Their lootid (5712-5717) stays: the carrier of the shared list's one roll.

-- Their stock SmartAI rows go (rule 151): the rework script carries every fight, and each "On Death - Set Instance
-- Data 11" row is replaced by the instance's slot DONE (BossAI's death). Zolo 5712 rows 0-2 (Chain Lightning, Skeleton
-- Totem, death), Gasher 5713 rows 0-1 (Strike, death), Loro 5714 rows 0-2 (Improved Blocking, Shield Slam, death),
-- Hukku 5715 rows 0-7 (Guardians, Shadow Bolt, Volley, Curse of Blood, three despawns on reset, death), Zul'Lor 5716
-- rows 0-2 (Cleave, Frailty, death), Mijan 5717 rows 0-4 (Thorns Aura, Renew, Healing Ward, Healing Wave, death). No
-- guid row, no action list, no type 22 condition on these rows (SELECT 2026-12-19).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5712 AND `id` BETWEEN 0 AND 2;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5713 AND `id` BETWEEN 0 AND 1;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5714 AND `id` BETWEEN 0 AND 2;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5715 AND `id` BETWEEN 0 AND 7;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5716 AND `id` BETWEEN 0 AND 2;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5717 AND `id` BETWEEN 0 AND 4;
