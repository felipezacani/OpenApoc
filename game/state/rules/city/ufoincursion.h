#pragma once

#include "game/state/stateobject.h"
#include "library/strings.h"
#include <map>
#include <utility>
#include <vector>

namespace OpenApoc
{

class UFOIncursion : public StateObject<UFOIncursion>
{
  public:
	enum class PrimaryMission
	{
		Infiltration,
		Subversion,
		Attack,
		Overspawn
	};

	PrimaryMission primaryMission = PrimaryMission::Infiltration;
	std::vector<std::pair<UString, int>> primaryList;
	std::vector<std::pair<UString, int>> escortList;
	std::vector<std::pair<UString, int>> attackList;
	// Per slot of the original's wave table (`0xDC758`, doc/vehicle-ai-spec.md section 8), in the
	// order primary, escort, attack: arrivals before a UFO gives up, and the health percent below
	// which it gives up
	std::vector<int> legs;
	std::vector<int> retreatPercent;
	int priority = 0;
};

}; // namespace OpenApoc
