-- Wailing Caverns: the lords' Dream Portal 301540 and Cobrahn's Waking Light 301547 could not be clicked. Their display
-- 90071 (Creature_SpellPortal_Green) is particles only, with no mesh. The stock green instance portal 6450 has one: it
-- is the green twin of the red portal 4711 that the Scarlet Monastery portal 301324 wears at size 0.45.
UPDATE `gameobject_template` SET `displayId` = 6450, `size` = 0.5 WHERE `entry` IN (301540, 301547);
