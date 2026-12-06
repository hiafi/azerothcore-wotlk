-- Zul'Gurub: the Razzashi Venombrood casts Intoxicating Venom 216331, a copy of 24596 whose drunk lasts 1 minute
-- (spell_zg_intoxicating_venom) instead of stock's 15 minutes (user 2026-12-06). Same timer and target as stock.
DELETE FROM `smart_scripts` WHERE (`entryorguid` = 14532) AND (`source_type` = 0);
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`, `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`, `event_param6`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`, `action_param5`, `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`, `target_param4`, `target_x`, `target_y`, `target_z`, `target_o`, `comment`) VALUES
(14532, 0, 0, 0, 0, 0, 100, 1, 5000, 7000, 11000, 13000, 0, 0, 11, 216331, 1, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 'Razzashi Venombrood - In Combat - Cast \'Intoxicating Venom\'');
