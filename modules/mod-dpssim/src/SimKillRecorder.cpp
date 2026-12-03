/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "SimKillRecorder.h"
#include "Unit.h"
#include <algorithm>

SimKillRecorder& SimKillRecorder::Instance()
{
    // Never deleted: the script registry holds it for the life of the process
    static SimKillRecorder* instance = new SimKillRecorder();
    return *instance;
}

SimKillRecorder::SimKillRecorder() : UnitScript("mod_dpssim_kill_recorder", true, { UNITHOOK_ON_DAMAGE })
{
}

void SimKillRecorder::Track(std::vector<ObjectGuid> const& members, ObjectGuid boss)
{
    _index.clear();
    for (size_t i = 0; i < members.size(); ++i)
        _index[members[i]] = i;
    _boss = boss;
    _taken.assign(members.size(), 0);
    _fromBoss.assign(members.size(), 0);
}

void SimKillRecorder::Reset()
{
    std::fill(_taken.begin(), _taken.end(), 0);
    std::fill(_fromBoss.begin(), _fromBoss.end(), 0);
}

void SimKillRecorder::OnDamage(Unit* attacker, Unit* victim, uint32& damage)
{
    if (!victim || !damage || _index.empty())
        return;

    auto const it = _index.find(victim->GetGUID());
    if (it == _index.end())
        return;

    _taken[it->second] += damage;
    if (attacker && attacker->GetGUID() == _boss)
        _fromBoss[it->second] += damage;
}
