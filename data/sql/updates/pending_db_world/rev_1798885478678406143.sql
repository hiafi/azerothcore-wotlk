-- Sockets cost less from item level 76 to 101 (user 2027-01-02). A socket takes budget points, and the secondary stats
-- it takes away are worth secondary_budget / budget each, which climbs from 1.5 at item level 66 to 3.3 at 101. The cost
-- is 12 * budget / secondary_budget, rounded down to a tenth: a rare gem (8) plus the socket bonus (4) pays back an
-- all-secondary piece. 101 is the top of the vanilla ladders; Outland item levels keep 8.
DELETE FROM `item_gem_value_curve` WHERE `ilvl` BETWEEN 76 AND 101;
INSERT INTO `item_gem_value_curve` (`ilvl`, `gem_budget`) VALUES
(76, 6.5),
(77, 6.2),
(78, 6.1),
(79, 5.9),
(80, 5.8),
(81, 5.6),
(82, 5.5),
(83, 5.4),
(84, 5.2),
(85, 5.0),
(86, 4.9),
(87, 4.8),
(88, 4.7),
(89, 4.5),
(90, 4.5),
(91, 4.4),
(92, 4.2),
(93, 4.2),
(94, 4.0),
(95, 4.0),
(96, 3.9),
(97, 3.9),
(98, 3.8),
(99, 3.7),
(100, 3.7),
(101, 3.6);
