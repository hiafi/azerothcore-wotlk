-- Razorfen Kraul build D4: Overlord Ramtusk (4420), his Spearhides (4438), the War Banner (301885) and the heroic war
-- band (301886, 301887) (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D4 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Overlord Ramtusk"). The bindings, the Spearhides' numbers, the three new
-- creatures and spells 220590-220618 are apps/dbc-tools rows (source/npcs/razorfen_kraul/overlord_ramtusk.py); the
-- fight is modules/mod-dungeon-bosses src/RazorfenKraul/boss_overlord_ramtusk_rework.cpp. Live rows read with SELECT
-- on 2026-12-10: spawns 87386-87388 are spawnMask 1 (normal only: 87388 stays so, the heroic Totemic takes its spot)
-- with no formation, linked_respawn or creature_addon rows; no npc_spellclick_spells rows for 301885-301888;
-- creature_text 4420 has only the stock group 0 ("Victory! For Agamaggan!", kept).

-- The planted banner's click (ruling 35, the WC Soothe precedent): the clicker casts Tear Out the Banner (220594) at it
-- (cast_flags 1: the clicker casts, at the banner; user_type 0: any player). The kit sets the banner's spellclick flag
-- only while it stands.
DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 301885;
INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES
(301885, 220594, 1, 0);

-- His new lines (RamtuskLogic.h RamtuskTexts; group 0 stays the stock yell): aggro, the Reclaim emote, the whiff,
-- death, and the heroic fallen's jobs (axe, bandage, frenzy; D4's drafts).
DELETE FROM `creature_text` WHERE `CreatureID` = 4420 AND `GroupID` IN (1, 2, 3, 4, 5, 6, 7);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4420, 1, 0, 'Raise the banner! Razorfen, to me!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Overlord Ramtusk (Razorfen Kraul build D4)'),
(4420, 2, 0, '%s wants his banner back, $N!', 41, 0, 100, 0, 0, 0, 0, 0, 'Overlord Ramtusk (Razorfen Kraul build D4)'),
(4420, 3, 0, 'Hold still, thief!', 14, 0, 100, 0, 0, 0, 0, 0, 'Overlord Ramtusk (Razorfen Kraul build D4)'),
(4420, 4, 0, 'The banner... do not let it fall...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Overlord Ramtusk (Razorfen Kraul build D4)'),
(4420, 5, 0, 'You broke my spear? Then catch my axe!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Overlord Ramtusk (Razorfen Kraul build D4)'),
(4420, 6, 0, 'No more mending? I will bind my own wounds!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Overlord Ramtusk (Razorfen Kraul build D4)'),
(4420, 7, 0, 'My blood is up! Bring me that banner!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Overlord Ramtusk (Razorfen Kraul build D4)');
