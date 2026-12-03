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

#ifndef MODULE_DPSSIM_SIMKILLRECORDER_H
#define MODULE_DPSSIM_SIMKILLRECORDER_H

#include "ObjectGuid.h"
#include "ScriptMgr.h"
#include <unordered_map>
#include <vector>

// The mechanics sim's kill mode (SIM-K) intake recorder: every damage any group member takes (Unit::DealDamage's
// OnDamage hook: after absorbs, before the kill check), by member, and the part the boss itself dealt. The tank
// intake and the deaths' context in the kill report. Observational only: `damage` is never changed.
//
// Same rules as every recorder here (EventRecorder.h): heap-allocated at runtime, never deleted (the script registry
// keeps a pointer to it), one per process. Instance() builds it on first use; Track() replaces what it watches.
class SimKillRecorder : public UnitScript
{
public:
    static SimKillRecorder& Instance();

    // Watches `members` (index = group order) and `boss`; clears every total
    void Track(std::vector<ObjectGuid> const& members, ObjectGuid boss);
    void Reset();

    void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override;

    [[nodiscard]] uint64 GetTaken(size_t member) const { return member < _taken.size() ? _taken[member] : 0; }
    [[nodiscard]] uint64 GetFromBoss(size_t member) const
    {
        return member < _fromBoss.size() ? _fromBoss[member] : 0;
    }

private:
    SimKillRecorder();

    std::unordered_map<ObjectGuid, size_t> _index;
    ObjectGuid _boss;
    std::vector<uint64> _taken;
    std::vector<uint64> _fromBoss;
};

#endif
