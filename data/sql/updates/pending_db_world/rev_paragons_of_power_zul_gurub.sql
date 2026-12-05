-- Zul'Gurub build WP L-2: the 27 Paragons of Power quests (8053-8079) are disabled (HANDOFF Df-15). Their input, the
-- nine Primal Hakkari tokens (19716-19724), no longer drops: the Mandokir, Jin'do and priest pools that held them are
-- gone (apps/dbc-tools source/items/zul_gurub_loot.py), and the T1 tier tokens replace them. The Zanza's Idol quests
-- (8184-8192) and the Heart of Hakkar quest (8183) keep their stock rewards. Reverse: delete these 27 rows.
DELETE FROM `disables` WHERE `sourceType` = 1 AND `entry` IN (
    8053, 8054, 8055, 8056, 8057, 8058, 8059, 8060, 8061, 8062, 8063, 8064, 8065, 8066, 8067, 8068, 8069, 8070,
    8071, 8072, 8073, 8074, 8075, 8076, 8077, 8078, 8079
);
INSERT INTO `disables` (`sourceType`, `entry`, `flags`, `params_0`, `params_1`, `comment`) VALUES
(1, 8053, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8054, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8055, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8056, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8057, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8058, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8059, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8060, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8061, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8062, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8063, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8064, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8065, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8066, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8067, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8068, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8069, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8070, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8071, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8072, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8073, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8074, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8075, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8076, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8077, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8078, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)'),
(1, 8079, 0, '', '', 'Zul''Gurub: Paragons of Power retired (Primal Hakkari tokens no longer drop)');
