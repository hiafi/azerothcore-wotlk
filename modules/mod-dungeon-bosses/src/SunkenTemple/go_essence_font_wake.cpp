/*
 * mod-dungeon-bosses, Sunken Temple D6H: the Essence Font (GO 148512, spawn 14724), Wake the Dreamer's trigger, the
 * stub WP-S0 pre-wired (handoff section 3.2): the script name the S0 rev binds (gameobject_template.ScriptName
 * go_essence_font_wake). D6H fills it: the gossip option (heroic, human users only, out of combat, the Shade neither
 * fighting nor DONE: SunkenTempleRework::ShadeHardModeOpen / ShadeHardModeCheck) that sends
 * SetGuidData(DATA_SHADE_HM_TOGGLE, player); the instance checks again and toggles the saved flag. The stub keeps the
 * stock use (GossipHello returns false: the default gossip and quest dialog run).
 */

#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "Player.h"
#include "SunkenTempleRework.h"
#include "WakeTheDreamerLogic.h"

using namespace SunkenTempleRework;

struct go_essence_font_wake : public GameObjectAI
{
    explicit go_essence_font_wake(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* /*player*/, bool /*reportUse*/) override
    {
        return false;   // D6H: the Wake the Dreamer option
    }
};

void AddSC_go_essence_font_wake_rework()
{
    RegisterDungeonReworkGameObjectAI(go_essence_font_wake, SunkenTempleRework::kInstanceScriptName);
}
