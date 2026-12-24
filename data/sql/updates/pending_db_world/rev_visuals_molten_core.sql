DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 94260 AND 94272;
INSERT INTO `spellvisual_dbc` (`ID`, `PrecastKit`, `CastKit`, `ImpactKit`, `StateKit`, `StateDoneKit`, `ChannelKit`,
    `HasMissile`, `MissileModel`, `MissilePathType`, `MissileDestinationAttachment`, `MissileSound`,
    `AnimEventSoundID`, `Flags`, `CasterImpactKit`, `TargetImpactKit`, `MissileAttachment`,
    `MissileFollowGroundHeight`, `MissileFollowGroundDropSpeed`, `MissileFollowGroundApproach`,
    `MissileFollowGroundFlags`, `MissileMotion`, `MissileTargetingKit`, `InstantAreaKit`, `ImpactAreaKit`,
    `PersistentAreaKit`, `MissileCastOffsetX`, `MissileCastOffsetY`, `MissileCastOffsetZ`, `MissileImpactOffsetX`,
    `MissileImpactOffsetY`, `MissileImpactOffsetZ`) VALUES
(94260, 0, 0, 0, 94260, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94261, 0, 0, 0, 94261, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94262, 0, 0, 0, 94262, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94263, 0, 0, 0, 94263, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94264, 0, 0, 0, 94264, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94265, 0, 0, 0, 94265, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94266, 0, 0, 0, 94266, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94267, 0, 0, 0, 94267, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94268, 0, 0, 0, 94268, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94269, 0, 0, 0, 94269, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94270, 0, 0, 0, 94270, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94271, 0, 0, 0, 94271, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(94272, 0, 0, 0, 94272, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);

DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90500 AND 90506;
INSERT INTO `creaturemodeldata_dbc` (`ID`, `Flags`, `ModelName`, `SizeClass`, `ModelScale`, `BloodID`,
    `FootprintTextureID`, `FootprintTextureLength`, `FootprintTextureWidth`, `FootprintParticleScale`,
    `FoleyMaterialID`, `FootstepShakeSize`, `DeathThudShakeSize`, `SoundID`, `CollisionWidth`, `CollisionHeight`,
    `MountHeight`, `GeoBoxMinX`, `GeoBoxMinY`, `GeoBoxMinZ`, `GeoBoxMaxX`, `GeoBoxMaxY`, `GeoBoxMaxZ`,
    `WorldEffectScale`, `AttachedEffectScale`, `MissileCollisionRadius`, `MissileCollisionPush`,
    `MissileCollisionRaise`) VALUES
(90500, 0, 'SPELLS\\mace_2h_sulfuras_d_01.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0,
    1.0, 0, 0, 0),
(90501, 0, 'SPELLS\\Creature_SpellPortalLarge_Blue.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1.0, 1.0, 0, 0, 0),
(90502, 0, 'SPELLS\\Creature_SpellPortalLarge_Yellow.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 1.0, 1.0, 0, 0, 0),
(90503, 0, 'SPELLS\\Creature_SpellPortalLarge_Red.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1.0, 1.0, 0, 0, 0),
(90504, 0, 'SPELLS\\Creature_SpellPortalLarge_Green.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1.0, 1.0, 0, 0, 0),
(90505, 0, 'SPELLS\\Creature_SpellPortalLarge_Purple.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 1.0, 1.0, 0, 0, 0),
(90506, 0, 'World\\Generic\\PassiveDoodads\\Weapons\\skullspear01.mdx', 0, 1.0, 3, 4, 18.0, 12.0, 1.0, 0, 0, 0, 0,
    0.6, 3.05, 0.0, -0.160319, -0.161776, -0.013841, 0.140057, 0.188624, 3.039112, 1.0, 1.0, 0, 0, 0);

DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90500 AND 90506;
INSERT INTO `creaturedisplayinfo_dbc` (`ID`, `ModelID`, `SoundID`, `ExtendedDisplayInfoID`, `CreatureModelScale`,
    `CreatureModelAlpha`, `TextureVariation_1`, `TextureVariation_2`, `TextureVariation_3`, `PortraitTextureName`,
    `BloodLevel`, `BloodID`, `NPCSoundID`, `ParticleColorID`, `CreatureGeosetData`, `ObjectEffectPackageID`) VALUES
(90500, 90500, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90501, 90501, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90502, 90502, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90503, 90503, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90504, 90504, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90505, 90505, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90506, 90506, 0, 0, 1.64, 255, '', '', '', '', 1, 0, 0, 0, 0, 0);

DELETE FROM `creature_model_info` WHERE `DisplayID` IN (29538, 90500, 90501, 90502, 90503, 90504, 90505, 90506);
INSERT INTO `creature_model_info` (`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`,
    `DisplayID_Other_Gender`) VALUES
(29538, 2.0, 3.0, 0, 0),
(90500, 0.5, 1.0, 2, 0),
(90501, 3.0, 5.0, 2, 0),
(90502, 3.0, 5.0, 2, 0),
(90503, 3.0, 5.0, 2, 0),
(90504, 3.0, 5.0, 2, 0),
(90505, 3.0, 5.0, 2, 0),
(90506, 0.5, 1.5, 2, 0);

UPDATE `creature_model_info` SET `BoundingRadius` = 2.5, `CombatReach` = 3.75 WHERE `DisplayID` = 12391;
UPDATE `creature_model_info` SET `BoundingRadius` = 1.5, `CombatReach` = 2.0 WHERE `DisplayID` = 22814;

DELETE FROM `gameobjectdisplayinfo_dbc` WHERE `ID` BETWEEN 90002 AND 90003;
INSERT INTO `gameobjectdisplayinfo_dbc` (`ID`, `ModelName`, `Sound_1`, `Sound_2`, `Sound_3`, `Sound_4`, `Sound_5`,
    `Sound_6`, `Sound_7`, `Sound_8`, `Sound_9`, `Sound_10`, `GeoBoxMinX`, `GeoBoxMinY`, `GeoBoxMinZ`, `GeoBoxMaxX`,
    `GeoBoxMaxY`, `GeoBoxMaxZ`, `ObjectEffectPackageID`) VALUES
(90002, 'SPELLS\\mace_2h_sulfuras_d_01.M2', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -0.66, -0.32, -0.45, 1.06, 0.33, 0.45, 0),
(90003, 'item\\objectcomponents\\weapon\\hammer_2h_standard_e_01.mdx', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -0.57, -0.21,
    -0.39, 0.9, 0.22, 0.41, 0);
