-- Zul'Gurub build WP-D6: Bloodlord Mandokir (11382), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.6, s3.5 rules 2 and 35, Df-27; build spec
-- docs/dungeons/zul-gurub-rework.md "## Bloodlord Mandokir", Lines). His template binding (boss_mandokir_rework, wave
-- 2), Ohgan's (npc_zg_mandokir_ohgan, wave 2), the Evil Spirit and the Vilebranch Tribute 301457-301458 and the spells
-- 215900-215928 are apps/dbc-tools source/npcs/zul_gurub/mandokir.py.

-- His lines (SPEC "Lines"): yells (type 14), a whisper (type 15) and raid boss emotes (type 41) reaching the whole
-- instance (TextRange 3, Df-27). The stock groups 0-4 stay as they are (rule 35); the new groups 5-10 carry their
-- lines and reuse their broadcast texts (8413's sound on the pull; 10505, 10507, 10545). The spirit's "A chained
-- spirit gives itself for $n. %d remain." is built by the script (a count no creature_text can format).
DELETE FROM `creature_text` WHERE `CreatureID` = 11382 AND `GroupID` BETWEEN 5 AND 20;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11382, 5, 0, 'I''ll feed your souls to Hakkar himself!', 14, 0, 100, 0, 0, 8413, 0, 3,
    'Bloodlord Mandokir - Pull (stock group 0)'),
(11382, 6, 0, 'Ding!', 14, 0, 100, 0, 0, 0, 10505, 3,
    'Bloodlord Mandokir - Level up (MK2, stock group 1 line 1)'),
(11382, 7, 0, 'Your deaths feed my strength!', 14, 0, 100, 0, 0, 0, 10507, 3,
    'Bloodlord Mandokir - A level from a death, level 8 (MK2, MK3, stock group 1 line 2)'),
(11382, 8, 0, 'I''m keeping my eye on you, $N!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Threatening Gaze (MK5, stock group 2)'),
(11382, 9, 0, 'Don''t make me angry. You won''t like it when I''m angry.', 15, 0, 100, 0, 0, 0, 0, 0,
    'Bloodlord Mandokir - Whisper to the watched (MK5, stock group 3, unused there)'),
(11382, 10, 0, '%s goes into a rage after seeing his raptor fall in battle!', 41, 0, 100, 0, 0, 0, 10545, 3,
    'Bloodlord Mandokir - Ohgan dies (MK11, stock group 4)'),
(11382, 11, 0, '%s has learned Whirlwind.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 2 (MK6)'),
(11382, 12, 0, '%s has learned Charge.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 3 (MK7)'),
(11382, 13, 0, '%s has learned Execute.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 4 (MK8)'),
(11382, 14, 0, '%s has learned to Whirlwind where his Charge lands.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 5 (MK7)'),
(11382, 15, 0, '%s has reached his full strength!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 8, the hard enrage (MK3, normal)'),
(11382, 16, 0, 'Kneel! Your blood is owed to the Bloodlord!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Tributes (MK13, heroic)'),
(11382, 17, 0, '%s takes his tribute.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - A Tribute beheaded (MK13, heroic)'),
(11382, 18, 0, '%s has learned to watch more of you.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 6, the Gaze 1 per 5 (MK5, heroic)'),
(11382, 19, 0, '%s has learned to Charge twice.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 7, two Charges (MK7, heroic)'),
(11382, 20, 0, '%s has learned to Execute more of the weak.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Bloodlord Mandokir - Level 8, Execute 1 per 10 (MK8, heroic)');
