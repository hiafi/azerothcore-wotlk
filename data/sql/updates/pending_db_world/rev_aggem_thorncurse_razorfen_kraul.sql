-- Razorfen Kraul build D3: Aggem Thorncurse (4424) and his Boar Spirits (6021)
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D3 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Aggem Thorncurse"). His binding, the boar's binding, HealthModifier and
-- flags_extra, and spells 220550-220563 are apps/dbc-tools rows (source/npcs/razorfen_kraul/aggem_thorncurse.py); the
-- fight is modules/mod-dungeon-bosses src/RazorfenKraul/boss_aggem_thorncurse_rework.cpp. Live rows read with SELECT
-- on 2026-12-10: no formations, pools, linked_respawn or game_event rows for any guid below; no stock creature_text for
-- 4424 or 6021 (13 columns).

-- Aggem moves onto the trunk (the S0 report's request to D3; rule 95, the room holds the boar lanes).
-- Stock spot: 2082.31 1463.54 73.1789.
UPDATE `creature` SET `position_x` = 2170.9, `position_y` = 1543.5, `position_z` = 71.3, `orientation` = 4.69
WHERE `id` = 4424 AND `guid` = 87357;

-- Rule 51 / s7 #15 and #16: hide the packs that would stand in the new fight room. Kept: Defender 87355 and the
-- Champions 87411 and 87412 (the pack before him).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4516 AND `guid` = 87363;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4523 AND `guid` IN (87352, 87353);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4442 AND `guid` IN (87362, 87374);

-- His texts (AggemLogic.h AggemTexts, 0-based): aggro, the curse emote, a thorn kill on a boar, death.
DELETE FROM `creature_text` WHERE `CreatureID` = 4424 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4424, 0, 0, 'The thorns remember blood. Give them yours!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Aggem Thorncurse (Razorfen Kraul build D3)'),
(4424, 1, 0, '%s curses $N with thorns!', 41, 0, 100, 0, 0, 0, 0, 0, 'Aggem Thorncurse (Razorfen Kraul build D3)'),
(4424, 2, 0, 'My thorns! On my own kin!', 14, 0, 100, 0, 0, 0, 0, 0, 'Aggem Thorncurse (Razorfen Kraul build D3)'),
(4424, 3, 0, 'Agamaggan... take me...', 14, 0, 100, 0, 0, 0, 0, 0, 'Aggem Thorncurse (Razorfen Kraul build D3)');
