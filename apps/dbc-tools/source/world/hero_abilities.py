"""
The Classless Hero's spellbook rows (Classless Hero HC6, decision 12B): one `SkillLineAbility` row per selectable
ability, `ClassMask` 512 (Hero only) on the ability's class Hero line (`source/world/hero_class.py` declares the ten
lines), so a Hero's spells sort onto one spellbook tab per class.

The rows come from `hero_abilities.json`, which `write_class_advancement.py` writes from the same ability table as the
client's `ClassAdvancementData.lua` and the world table `hero_ability` (rerun it after a class, talent or trainer
change; `--check` says when it is stale). Rows are in (class, spell) order and take the ids of the
`reservations.hero_abilities` block in that order.

`AcquireMethod` 0 on purpose: a method 1 or 2 row makes `Player::learnSkillRewardedSpells` teach the spell as soon as
the Hero holds the line. The line is granted by `HeroAbilities.cpp` when the Hero learns its first spell of the class;
the stock spec rows of the same spells have no `SkillRaceClassInfo` row for class 10, so a Hero never holds them.
"""

from pathlib import Path

from lib import hero_abilities
from lib.dsl.registry import skill_line_ability

HERO_MASK = 1 << (hero_abilities.HERO_CLASS - 1)
_JSON = Path(__file__).with_name("hero_abilities.json")

if _JSON.is_file():
    for _index, _row in enumerate(hero_abilities.parse_json(_JSON.read_text(encoding="utf-8"))):
        skill_line_ability(id=hero_abilities.sla_id(_index), skill_line=hero_abilities.skill_line_id(_row["class"]),
                           spell_id=_row["spell"], class_mask=HERO_MASK, race_mask=0, min_skill_line_rank=1,
                           acquire_method=0)
