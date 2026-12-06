DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 90900 AND 90905;
INSERT INTO `spellvisual_dbc` (`ID`, `PrecastKit`, `CastKit`, `ImpactKit`, `StateKit`, `StateDoneKit`, `ChannelKit`, `HasMissile`, `MissileModel`, `MissilePathType`, `MissileDestinationAttachment`, `MissileSound`, `AnimEventSoundID`, `Flags`, `CasterImpactKit`, `TargetImpactKit`, `MissileAttachment`, `MissileFollowGroundHeight`, `MissileFollowGroundDropSpeed`, `MissileFollowGroundApproach`, `MissileFollowGroundFlags`, `MissileMotion`, `MissileTargetingKit`, `InstantAreaKit`, `ImpactAreaKit`, `PersistentAreaKit`, `MissileCastOffsetX`, `MissileCastOffsetY`, `MissileCastOffsetZ`, `MissileImpactOffsetX`, `MissileImpactOffsetY`, `MissileImpactOffsetZ`) VALUES
(90900, 0, 0, 0, 90900, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90901, 0, 0, 0, 90901, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90902, 0, 0, 0, 90902, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90903, 0, 0, 0, 90903, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90904, 0, 0, 0, 90904, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90905, 0, 0, 0, 90905, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);

DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90927 AND 90927;
INSERT INTO `creaturemodeldata_dbc` (`ID`, `Flags`, `ModelName`, `SizeClass`, `ModelScale`, `BloodID`, `FootprintTextureID`, `FootprintTextureLength`, `FootprintTextureWidth`, `FootprintParticleScale`, `FoleyMaterialID`, `FootstepShakeSize`, `DeathThudShakeSize`, `SoundID`, `CollisionWidth`, `CollisionHeight`, `MountHeight`, `GeoBoxMinX`, `GeoBoxMinY`, `GeoBoxMinZ`, `GeoBoxMaxX`, `GeoBoxMaxY`, `GeoBoxMaxZ`, `WorldEffectScale`, `AttachedEffectScale`, `MissileCollisionRadius`, `MissileCollisionPush`, `MissileCollisionRaise`) VALUES
(90927, 0, 'SPELLS\\target_void_state_projected.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0, 1.0, 0, 0, 0);

DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90920 AND 90929;
INSERT INTO `creaturedisplayinfo_dbc` (`ID`, `ModelID`, `SoundID`, `ExtendedDisplayInfoID`, `CreatureModelScale`, `CreatureModelAlpha`, `TextureVariation_1`, `TextureVariation_2`, `TextureVariation_3`, `PortraitTextureName`, `BloodLevel`, `BloodID`, `NPCSoundID`, `ParticleColorID`, `CreatureGeosetData`, `ObjectEffectPackageID`) VALUES
(90920, 185, 0, 10480, 1.399999976158142, 128, '', '', '', '', -1, 0, 0, 0, 0, 0),
(90921, 185, 0, 10479, 1.399999976158142, 128, '', '', '', '', -1, 0, 0, 0, 0, 0),
(90922, 186, 0, 7993, 1.2000000476837158, 128, '', '', '', '', -1, 0, 0, 0, 0, 0),
(90923, 185, 0, 7963, 1.2000000476837158, 128, '', '', '', '', -1, 0, 0, 0, 0, 0),
(90924, 2091, 0, 0, 2.3, 255, 'Sha''keerSkinTan', '', '', '', -1, 0, 0, 0, 0, 0),
(90925, 2091, 0, 0, 2.0, 255, 'CATMANSKIN_BLACK', '', '', '', -1, 0, 0, 0, 0, 0),
(90926, 2131, 0, 0, 1.5, 128, 'CATMANSKIN_BLACK', '', '', '', -1, 0, 0, 0, 0, 0),
(90927, 90927, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90928, 2171, 0, 0, 2.0, 128, 'MobatSkinBlue01', 'MobatSkinBlue02', 'MobatSkinBlue03', '', -1, 0, 0, 0, 0, 0),
(90929, 186, 0, 10481, 1.399999976158142, 255, '', '', '', '', -1, 0, 0, 0, 0, 0);

DELETE FROM `creature_model_info` WHERE `DisplayID` IN (90920, 90921, 90922, 90923, 90924, 90925, 90926, 90927, 90928, 90929);
INSERT INTO `creature_model_info` (`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`) VALUES
(90920, 0.4284, 2.1, 0, 0),
(90921, 0.4284, 2.1, 0, 0),
(90922, 0.3672, 1.8, 1, 0),
(90923, 0.3672, 1.8, 0, 0),
(90924, 1.5, 2.9, 0, 0),
(90925, 1.3, 2.6, 0, 0),
(90926, 1.0, 2.0, 1, 0),
(90927, 0.5, 0.5, 2, 0),
(90928, 1.5, 3.5, 1, 0),
(90929, 0.43, 2.1, 1, 0);

UPDATE `creature_model_info` SET `BoundingRadius` = 1.6, `CombatReach` = 3.0 WHERE `DisplayID` = 14792;
UPDATE `creature_model_info` SET `BoundingRadius` = 1.3, `CombatReach` = 2.6 WHERE `DisplayID` = 15013;
UPDATE `creature_model_info` SET `BoundingRadius` = 1.5, `CombatReach` = 3.5 WHERE `DisplayID` = 15191;
UPDATE `creature_model_info` SET `BoundingRadius` = 2.2, `CombatReach` = 5.0 WHERE `DisplayID` = 15226;
UPDATE `creature_model_info` SET `BoundingRadius` = 0.612, `CombatReach` = 3.0 WHERE `DisplayID` = 15269;
UPDATE `creature_model_info` SET `BoundingRadius` = 1.5, `CombatReach` = 3.0 WHERE `DisplayID` = 15296;
