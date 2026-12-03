-- Content gate CG-1: the vanilla Mark of Kazzak script (spell 21056) is retired with the Kazzak rework; the world
-- boss kit casts its own mark. The stock Outland spell_mark_of_kazzak_aura (32960) is untouched.
DELETE FROM `spell_script_names` WHERE `spell_id` = 21056 AND `ScriptName` = 'spell_mark_of_kazzak';
