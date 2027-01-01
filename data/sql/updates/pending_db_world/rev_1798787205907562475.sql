-- Fork balance change (not retail data): reusable quest objects that took 30 seconds to refill after being looted now
-- take 1 second, like most other quest objects, so a group does not queue for one item each. `Data2` of a chest is
-- its restock time in seconds.
UPDATE `gameobject_template` SET `Data2` = 1, `VerifiedBuild` = 0 WHERE `type` = 3 AND `Data2` = 30 AND `entry` IN (
    119,    -- Abercrombie's Crate
    290,    -- Furlbrow's Wardrobe
    321,    -- Tear of Tilloa
    1594,   -- Berard's Bookshelf
    1736,   -- Shipment of Iron
    1760,   -- Weathered Bookcase
    2084,   -- Musquash Root
    2691,   -- Stone of East Binding
    28024,  -- Caravan Chest
    50982,  -- The Charred Oak
    58369,  -- Stolen Iron Chest
    85563,  -- Dead-tooth's Strongbox
    92420,  -- Bailor's Ore
    174728, -- Damaged Crate
    181671, -- Fel Horde Banner
    184310, -- Suspicious Outhouse
    185220, -- Massive Treasure Chest
    186885, -- Amani Vase
    186886, -- Eagle Figurine
    190208  -- Dull Carving Knife
);
