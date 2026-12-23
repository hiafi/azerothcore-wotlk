-- Molten Core build WP-S0, the skeleton's rows (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.2 items
-- 4, 6 and 10, s7.7 a). The instance keeps its stock ScriptName: the module registers its script under the same name.

-- The seven rune slabs (Koro, Zeth, Mazj, Theri, Blaz, Kress, Mohn): the script decides who may douse one. Lock 1459
-- asked for a quintessence cast; one click by any living player douses a burning rune now. The template flag 16 (not
-- selectable) stays: the instance clears it on the rune that burns after its boss's death. Their linked traps (Data3,
-- the flame circles) stay.
UPDATE `gameobject_template` SET `Data1` = 0, `ScriptName` = 'go_mcore_rune' WHERE `entry` IN (176951, 176952, 176953,
    176954, 176955, 176956, 176957);

-- The three respawn conditions of the stock raid read instance data nobody ever wrote, so they never held anything
-- back.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 29 AND `SourceGroup` = 0
    AND `SourceEntry` IN (11671, 12099, 12101);

-- The chest of the brands, spawned by the script at Ragnaros's heroic kill (DungeonKit::LootChest). The Cache of the
-- Firelord's model (display 51) and lock 57; no loot id (the script fills it), consumable, group loot rules 1 (only
-- the raid may open it). Upsert: gameobject_template rows are never deleted.
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301650, 3, 51, 'Chest of the Seven Brands', '', '', '', 1, 57, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0,
    0, 0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data3` = VALUES(`Data3`),
    `Data11` = VALUES(`Data11`), `Data13` = VALUES(`Data13`), `Data15` = VALUES(`Data15`), `AIName` = VALUES(`AIName`),
    `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301650;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301650, 0, 0, 0, 0, 0, 0, 0, 0);
