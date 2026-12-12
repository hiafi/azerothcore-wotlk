-- Blackfathom Deeps build D8H, The Void (Aku'mai's hard mode): the Twilight Reliquary's two gossip pages
-- (go_twilight_reliquary; TheVoidLogic.h kReliquaryTextOpen / kReliquaryTextArmed). The option and its confirm box
-- are the script's (code options, no gossip_menu rows). The text is RELIQUARY_TEXTS in
-- apps/dbc-tools/source/npcs/blackfathom_deeps/akumai_hard_mode.py (lib/test_blackfathom_deeps_the_void.py pins the
-- two). npc_text 900125 and 900126 were free (live max 900124, SELECT 2026-12-11).
DELETE FROM `npc_text` WHERE `ID` IN (900125, 900126);
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`,
    `Probability0`) VALUES (900125, 'A reliquary of black glass, still warm from Kelris''s hands. '
    'The rite inside it is not finished. A last word would wake what sleeps below.',
    'A reliquary of black glass, still warm from Kelris''s hands. The rite inside it is not finished. '
    'A last word would wake what sleeps below.', 0, 0, 1),
(900126, 'The reliquary hums. Shadow runs from it toward the Portal of Aku''Mai, and something below drinks it in.',
    'The reliquary hums. Shadow runs from it toward the Portal of Aku''Mai, and something below drinks it in.',
    0, 0, 1);
