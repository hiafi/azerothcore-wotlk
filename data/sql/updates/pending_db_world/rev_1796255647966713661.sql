-- T1 world bosses W1: Azuregos (6109), the rows dbc-tools cannot declare (HANDOFF section 3.7.1, section 3.5 rules
-- 2, 9 and 30, section 7 #26 A and #27 A; build spec docs/dungeons/world-bosses-t1-rework.md "## Azuregos", Lines).
-- His template edit (boss_azuregos_rework, AIName '', CreatureImmunitiesId 1974), the Manastorm stalker 301305 and
-- the spells 215220-215249 are apps/dbc-tools source/npcs/world_bosses_t1/azuregos.py; the ScriptName and the 3 day
-- respawn are also the WS0 rev's. The stock boss_azuregos and its spell scripts on 21147 / 23183 stay bound and
-- unused (RB-6).

-- Section 7 #26 A: his own immunity set, the stock -294 without the Arcane school (an Arcane Mage hits him); every
-- mechanic of -294 stays (stun, root, snare, silence, fear and the rest; not interrupt: Arcane Blast is kickable).
-- A new positive id (the negative sets are never edited); live max 1973 (Emberseer), W2 takes the next.
DELETE FROM `creature_immunities` WHERE `ID` = 1974;
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1974, 0, 0, 1235123966, '', '', 0, 0, 'Azuregos (T1 world bosses): -294 without the Arcane school, mech=0x24CF3F7F(CHARM|DISORIENTED|DISARM|DISTRACT|FEAR|GRIP|ROOT|SILENCE|SLEEP|SNARE|STUN|FREEZE|KNOCKOUT|POLYMORPH|BANISH|SHIELD|SHACKLE|TURN|HORROR|DAZE|SAPPED)');

-- The texts: groups 0-2 are stock and stay untouched (the Vacuum yell, the aggro yell, the kill yell); groups 3-6 are
-- the new raid emotes (type 41) at TextRange 2 (zone: a type 41 line otherwise reaches only 40 yd, section 7 #27 A).
DELETE FROM `creature_text` WHERE `CreatureID` = 6109 AND `GroupID` BETWEEN 3 AND 6;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(6109, 3, 0, '%s draws a breath of frost!', 41, 0, 100, 0, 0, 0, 0, 2, 'Azuregos - Frost Breath (AZ2)'),
(6109, 4, 0, '%s burns with gathering flame!', 41, 0, 100, 0, 0, 0, 0, 2, 'Azuregos - Flame Nova (AZ3)'),
(6109, 5, 0, '%s pulls the arcane inward!', 41, 0, 100, 0, 0, 0, 0, 2, 'Azuregos - Arcane Implosion (AZ4)'),
(6109, 6, 0, '%s unleashes the mana he has stolen!', 41, 0, 100, 0, 0, 0, 0, 2, 'Azuregos - Backlash (AZ7)');
