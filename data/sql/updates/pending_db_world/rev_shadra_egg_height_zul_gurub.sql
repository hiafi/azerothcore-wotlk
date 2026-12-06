-- Zul'Gurub: the egg of Shadra (the clickable altar) sits on the serpent altar base's top surface, z 132.4 read with
-- .gps standing beside it in game (user 2026-12-06); it was 134.1, the base's model box top.
UPDATE `gameobject` SET `position_z` = 132.4 WHERE `id` = 301422 AND `guid` = 3014220;
