DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94050 AND 94052;
INSERT INTO `spellvisual_dbc` (`ID`, `PrecastKit`, `CastKit`, `ImpactKit`, `StateKit`, `StateDoneKit`, `ChannelKit`, `HasMissile`, `MissileModel`, `MissilePathType`, `MissileDestinationAttachment`, `MissileSound`, `AnimEventSoundID`, `Flags`, `CasterImpactKit`, `TargetImpactKit`, `MissileAttachment`, `MissileFollowGroundHeight`, `MissileFollowGroundDropSpeed`, `MissileFollowGroundApproach`, `MissileFollowGroundFlags`, `MissileMotion`, `MissileTargetingKit`, `InstantAreaKit`, `ImpactAreaKit`, `PersistentAreaKit`, `MissileCastOffsetX`, `MissileCastOffsetY`, `MissileCastOffsetZ`, `MissileImpactOffsetX`, `MissileImpactOffsetY`, `MissileImpactOffsetZ`) VALUES
(94050, 0, 0, 0, 94050, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(94051, 94051, 6909, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1485, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(94052, 726, 94052, 3031, 221, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0);

DELETE FROM `gameobjectdisplayinfo_dbc` WHERE `ID` BETWEEN 90070 AND 90071;
INSERT INTO `gameobjectdisplayinfo_dbc` (`ID`, `ModelName`, `Sound_1`, `Sound_2`, `Sound_3`, `Sound_4`, `Sound_5`, `Sound_6`, `Sound_7`, `Sound_8`, `Sound_9`, `Sound_10`, `GeoBoxMinX`, `GeoBoxMinY`, `GeoBoxMinZ`, `GeoBoxMaxX`, `GeoBoxMaxY`, `GeoBoxMaxZ`, `ObjectEffectPackageID`) VALUES
(90070, 'World\\Kalimdor\\WailingCaverns\\PassiveDoodads\\FangDruids\\WC_DruidOfTheThunderSpine.mdx', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1.2208, -0.15, -0.059, 1.2318, 0.7322, 3.5938, 0),
(90071, 'Spells\\Creature_SpellPortal_Green.mdx', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -0.7993, -2.5327, -0.1705, 0.7994, 2.4474, 3.9922, 0);
