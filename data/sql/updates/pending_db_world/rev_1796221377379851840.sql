DELETE FROM `spellvisual_dbc` WHERE `ID` BETWEEN 90800 AND 90813;
INSERT INTO `spellvisual_dbc` (`ID`, `PrecastKit`, `CastKit`, `ImpactKit`, `StateKit`, `StateDoneKit`, `ChannelKit`, `HasMissile`, `MissileModel`, `MissilePathType`, `MissileDestinationAttachment`, `MissileSound`, `AnimEventSoundID`, `Flags`, `CasterImpactKit`, `TargetImpactKit`, `MissileAttachment`, `MissileFollowGroundHeight`, `MissileFollowGroundDropSpeed`, `MissileFollowGroundApproach`, `MissileFollowGroundFlags`, `MissileMotion`, `MissileTargetingKit`, `InstantAreaKit`, `ImpactAreaKit`, `PersistentAreaKit`, `MissileCastOffsetX`, `MissileCastOffsetY`, `MissileCastOffsetZ`, `MissileImpactOffsetX`, `MissileImpactOffsetY`, `MissileImpactOffsetZ`) VALUES
(90800, 0, 0, 0, 90800, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90801, 0, 0, 0, 90801, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90802, 0, 0, 0, 90802, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90803, 0, 0, 0, 90803, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90804, 0, 0, 0, 90804, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90805, 90820, 90821, 419, 0, 0, 0, 1, 408, 0, 1, 3012, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(90806, 90822, 90823, 286, 0, 0, 0, 1, 365, 0, 1, 3011, 0, 1, 0, 0, -1, 100, 300, 750, 6, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(90807, 90824, 90825, 4991, 3531, 0, 0, 1, 4807, 0, 1, 3013, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(90808, 90826, 90827, 283, 0, 0, 0, 1, 157, 0, 1, 3087, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(90809, 0, 90828, 133, 0, 0, 0, 1, 4193, 0, 1, 3011, 0, 4, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(90810, 0, 0, 0, 90810, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90811, 0, 0, 286, 0, 0, 0, 1, 365, 0, 1, 3011, 0, 1, 0, 0, -1, 100, 300, 750, 6, 0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
(90812, 0, 0, 0, 90812, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
(90813, 0, 0, 0, 90813, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);

DELETE FROM `creaturemodeldata_dbc` WHERE `ID` BETWEEN 90870 AND 90881;
INSERT INTO `creaturemodeldata_dbc` (`ID`, `Flags`, `ModelName`, `SizeClass`, `ModelScale`, `BloodID`, `FootprintTextureID`, `FootprintTextureLength`, `FootprintTextureWidth`, `FootprintParticleScale`, `FoleyMaterialID`, `FootstepShakeSize`, `DeathThudShakeSize`, `SoundID`, `CollisionWidth`, `CollisionHeight`, `MountHeight`, `GeoBoxMinX`, `GeoBoxMinY`, `GeoBoxMinZ`, `GeoBoxMaxX`, `GeoBoxMaxY`, `GeoBoxMaxZ`, `WorldEffectScale`, `AttachedEffectScale`, `MissileCollisionRadius`, `MissileCollisionPush`, `MissileCollisionRaise`) VALUES
(90870, 0, 'SPELLS\\target_holy_state_projected.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0, 1.0, 0, 0, 0),
(90871, 0, 'SPELLS\\target_arcane_state_projected.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0, 1.0, 0, 0, 0),
(90872, 0, 'SPELLS\\target_earth_state_projected.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0, 1.0, 0, 0, 0),
(90873, 0, 'SPELLS\\target_sand_state_projected.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0, 1.0, 0, 0, 0),
(90874, 0, 'SPELLS\\target_fire_state_projected.mdx', 1, 1.0, 1, 0, 0, 0, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0, 1.0, 0, 0, 0),
(90875, 0, 'World\\Generic\\DarkIronDwarf\\Passive Doodads\\Kegs\\DarkIronKegWStand01.mdx', 0, 1.0, 3, 4, 1099956224, 1094713344, 1065353216, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 1065353216, 1065353216, 0, 0, 0),
(90876, 0, 'World\\Generic\\DarkIronDwarf\\Passive Doodads\\Kegs\\DarkIronKegBroken01.mdx', 0, 1.0, 3, 4, 1099956224, 1094713344, 1065353216, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 1065353216, 1065353216, 0, 0, 0),
(90877, 0, 'World\\Expansion02\\Doodads\\Ulduar\\UL_TitanEnergy_02.mdx', 0, 1.0, 3, 4, 1099956224, 1094713344, 1065353216, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 1065353216, 1065353216, 0, 0, 0),
(90878, 3, 'Creature\\SPELLS\\TrollTotem_Earth.mdx', 0, 1.0, 3, 4, 1099956224, 1094713344, 1065353216, 0, 0, 0, 0, 0.7, 1.5, 0.0, 0, 0, 0, 0, 0, 0, 1065353216, 1065353216, 0, 0, 0),
(90879, 3, 'Creature\\SPELLS\\TrollTotem_Air.mdx', 0, 1.0, 3, 4, 1099956224, 1094713344, 1065353216, 0, 0, 0, 0, 0.7, 1.5, 0.0, 0, 0, 0, 0, 0, 0, 1065353216, 1065353216, 0, 0, 0),
(90880, 3, 'Creature\\SPELLS\\TrollTotem_Water.mdx', 0, 1.0, 3, 4, 1099956224, 1094713344, 1065353216, 0, 0, 0, 0, 0.7, 1.5, 0.0, 0, 0, 0, 0, 0, 0, 1065353216, 1065353216, 0, 0, 0),
(90881, 3, 'Creature\\SPELLS\\TrollTotem_Fire.mdx', 0, 1.0, 3, 4, 1099956224, 1094713344, 1065353216, 0, 0, 0, 0, 0.7, 1.5, 0.0, 0, 0, 0, 0, 0, 0, 1065353216, 1065353216, 0, 0, 0);

DELETE FROM `creaturedisplayinfo_dbc` WHERE `ID` BETWEEN 90870 AND 90881;
INSERT INTO `creaturedisplayinfo_dbc` (`ID`, `ModelID`, `SoundID`, `ExtendedDisplayInfoID`, `CreatureModelScale`, `CreatureModelAlpha`, `TextureVariation_1`, `TextureVariation_2`, `TextureVariation_3`, `PortraitTextureName`, `BloodLevel`, `BloodID`, `NPCSoundID`, `ParticleColorID`, `CreatureGeosetData`, `ObjectEffectPackageID`) VALUES
(90870, 90870, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90871, 90871, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90872, 90872, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90873, 90873, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90874, 90874, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90875, 90875, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90876, 90876, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90877, 90877, 0, 0, 1.0, 255, '', '', '', '', 1, 0, 0, 0, 0, 0),
(90878, 90878, 0, 0, 1.0, 255, '', '', '', '', 0, 0, 0, 0, 0, 0),
(90879, 90879, 0, 0, 1.0, 255, '', '', '', '', 0, 0, 0, 0, 0, 0),
(90880, 90880, 0, 0, 1.0, 255, '', '', '', '', 0, 0, 0, 0, 0, 0),
(90881, 90881, 0, 0, 1.0, 255, '', '', '', '', 0, 0, 0, 0, 0, 0);

DELETE FROM `creature_model_info` WHERE `DisplayID` IN (90870, 90871, 90872, 90873, 90874, 90875, 90876, 90877, 90878, 90879, 90880, 90881);
INSERT INTO `creature_model_info` (`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`) VALUES
(90870, 0.5, 0.5, 2, 0),
(90871, 0.5, 0.5, 2, 0),
(90872, 0.5, 0.5, 2, 0),
(90873, 0.5, 0.5, 2, 0),
(90874, 0.5, 0.5, 2, 0),
(90875, 0.6, 1.0, 2, 0),
(90876, 0.6, 0.6, 2, 0),
(90877, 0.9, 1.5, 2, 0),
(90878, 0.7, 1.5, 2, 0),
(90879, 0.7, 1.5, 2, 0),
(90880, 0.7, 1.5, 2, 0),
(90881, 0.7, 1.5, 2, 0);
