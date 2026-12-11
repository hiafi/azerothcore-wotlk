-- Razorfen Kraul build F-1d (review R-1-B n2): Earthcaller Halmgar (4842), the 30% rare, stands still at his spot.
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D5 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Earthcaller Halmgar (rare)", S:721-780.) His spawn kept the stock wander
-- (live SELECT 2026-12-10: guid 1975863, wander_distance 5, MovementType 1), so out of combat he walked away from the
-- Stone Rumbler his script keeps beside him, and after a wipe the watch called the new Rumbler where he was mid-evade.
-- His spot stays the stock one (2118.58, 1695.32, 80.3316); only the wander goes.
UPDATE `creature` SET `wander_distance` = 0, `MovementType` = 0 WHERE `id` = 4842 AND `guid` = 1975863;
