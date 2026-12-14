-- Custom: help text for the Classless Hero ability selector commands (HC6, custom_hero_abilities.cpp).
DELETE FROM `command` WHERE `name` IN ('hero ability', 'hero ability learn', 'hero ability unlearn', 'hero ability list');
INSERT INTO `command` (`name`, `security`, `help`) VALUES
('hero ability', 2, 'Syntax: .hero ability $subcommand\nType .hero ability to see the list of possible subcommands or .help hero ability $subcommand to see info on subcommands.'),
('hero ability learn', 2, 'Syntax: .hero ability learn $spell\nTeaches the selected Hero (or yourself) one class ability through the ability selector rules: level, race, combat, requirements. Talent abilities and the Hero system spells are refused.'),
('hero ability unlearn', 2, 'Syntax: .hero ability unlearn $spell\nRemoves one ability from the selected Hero (or yourself), out of combat, with the abilities that need it. Talent abilities and the Hero system spells are refused.'),
('hero ability list', 2, 'Syntax: .hero ability list [known|available|all] [class]\nLists the selectable abilities of the selected Hero (or yourself): the ones it knows (default), the ones it can learn now, or all. Add a class number (1-9, 11) to narrow it; a lone class number lists the known ones of that class.');
