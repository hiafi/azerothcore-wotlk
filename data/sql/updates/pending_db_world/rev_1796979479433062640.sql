-- Custom: help text for the Classless Hero GM test toggles (classless-hero HC0, custom_hero_test.cpp).
DELETE FROM `command` WHERE `name` IN ('hero', 'hero runes');
INSERT INTO `command` (`name`, `security`, `help`) VALUES
('hero', 2, 'Syntax: .hero $subcommand\nType .hero to see the list of possible subcommands or .help hero $subcommand to see info on subcommands.'),
('hero runes', 2, 'Syntax: .hero runes [on|off]\nToggles (or sets) Death Knight runes and runic power on your own character, for testing the Classless Hero. Not saved: logging out turns it off.');
