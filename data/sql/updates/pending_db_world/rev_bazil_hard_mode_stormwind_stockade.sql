-- Stormwind Stockade build WP-D6H, Storm the Room (Bazil Thredd's heroic hard mode)
-- (.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D6H digest, s3.7; build spec
-- docs/dungeons/stormwind-stockade-rework.md "Hard mode" and its Text table). The units 301529-301534 and the spells
-- 216930-216944 are apps/dbc-tools rows (source/npcs/stormwind_stockade/bazil_hard_mode.py); the engine side is
-- modules/mod-dungeon-bosses src/Stockade/bazil_hard_mode.cpp (BazilHardModeLogic.h names every group below).
-- Bazil 1716: groups 14-17 only (D6 owns 9-13, stock 0). The Rescued Stockade Guard 301527 is a shared entry: D6H's
-- band is 60-69 (orchestrator ruling, HANDOFF section 10), groups 60-63 here. The new entries' own groups from 0; the
-- lieutenants' lines are proposals (SP gives none), Marzon's is the spec's.
DELETE FROM `creature_text` WHERE `CreatureID` = 1716 AND `GroupID` BETWEEN 14 AND 17;
DELETE FROM `creature_text` WHERE `CreatureID` = 301527 AND `GroupID` BETWEEN 60 AND 69;
DELETE FROM `creature_text` WHERE `CreatureID` IN (301529, 301530, 301531, 301532, 301534);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(1716, 14, 0, 'You brought the Warden''s dogs into MY prison?', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Storm the Room, the hard mode''s pull'),
(1716, 15, 0, 'My friends from every block. Say hello.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Storm the Room HM5, the lieutenants (70%)'),
(1716, 16, 0, 'Marzon! Earn your gold!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Storm the Room HM6, Marzon (40%)'),
(1716, 17, 0, 'Lights out, errand boys.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Storm the Room HM8, Lights Out (20%)'),
(301527, 60, 0, 'For Stormwind! Hold the door!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Rescued Stockade Guard - Storm the Room, the hard mode''s pull'),
(301527, 61, 0, 'I can''t hold him much longer!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Rescued Stockade Guard - Storm the Room HM2, 10 s left in a duel'),
(301527, 62, 0, 'Lanterns! Stand in the light!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Rescued Stockade Guard - Storm the Room HM8, Lights Out'),
(301527, 63, 0, 'We have him! Strike now!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Rescued Stockade Guard - Storm the Room HM7, the Pin'),
(301529, 0, 0, 'To the block with you, guardsman!', 14, 0, 100, 0, 0, 0, 0, 0,
    'The Headsman - Storm the Room HM5, the Execution (proposal)'),
(301529, 1, 0, 'Next!', 14, 0, 100, 0, 0, 0, 0, 0,
    'The Headsman - Storm the Room HM5, a completed Execution (proposal)'),
(301530, 0, 0, 'Up you get, lad. One more shift.', 14, 0, 100, 0, 0, 0, 0, 0,
    'The Bottle Man - Storm the Room HM5, the raise (proposal)'),
(301531, 0, 0, '%s rolls a keg up to a guard and lights the fuse!', 41, 0, 100, 0, 0, 0, 0, 0,
    'The Sapper - Storm the Room HM5, the keg and spark (proposal)'),
(301532, 0, 0, '%s hoists a guard over his head!', 41, 0, 100, 0, 0, 0, 0, 0,
    'The Brute - Storm the Room HM5, the toss (proposal)'),
(301534, 0, 0, 'Thredd is finished. My employer will hear of this.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Marzon the Silent Blade - Storm the Room HM6, he escapes');
