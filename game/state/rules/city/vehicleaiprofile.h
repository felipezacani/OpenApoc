#pragma once

#include <vector>

namespace OpenApoc
{
class VehicleType;

// One of the original game's 15 city vehicle behaviour profiles (doc/vehicle-ai-spec.md
// section 1). Every vehicle, X-COM's included, is driven by one of them: X-COM's attack modes are
// profiles 0-3, organisation fighters use 6, UFOs the profile their incursion wave names.
//
// The per-type lists are indexed by VehicleType::aiTypeIndex, the original's vehicle type number
// (0-9 the UFOs, 10-32 the human vehicles, 33 the Overspawn).
class VehicleAIProfile
{
  public:
	static constexpr int TYPE_COUNT = 34;

	// Profiles the original assigns (spec section 1); 4, 12, 13 and 14 are never used
	static constexpr int EVASIVE = 0;
	static constexpr int DEFENSIVE = 1;
	static constexpr int STANDARD = 2;
	static constexpr int AGGRESSIVE = 3;
	static constexpr int UFO_BUILDING_ATTACK = 5;
	static constexpr int ORGANISATION_FIGHTER = 6;
	static constexpr int UFO_INFILTRATION = 7;
	static constexpr int UFO_BASE_ATTACK = 8;
	// The all-out attack after the Control Chamber (doc/organisations-spec.md 10.1)
	static constexpr int UFO_ALL_OUT_ATTACK = 9;
	static constexpr int UFO_OVERSPAWN = 10;
	static constexpr int UFO_ESCORT = 11;

	// The profile a new vehicle of this type starts with
	static int defaultFor(const VehicleType &type);

	// Scores every hostile within the detection range; otherwise only answers the last attacker
	bool looksForTargets = false;
	// Keeps the per-type distance below from its target and other threats
	bool keepsDistance = false;
	// Preferred distance from each target type, in tiles; 0 = ignore that type
	std::vector<int> keepDistance;
	bool mayFire = false;
	std::vector<bool> mayFireAt;
	// Pursues its target
	bool chases = false;
	std::vector<bool> mayChase;
	// Takes evasive routes while recently fired at
	bool evades = false;
	std::vector<bool> evadesFrom;
	// In tiles (compared with half the original's tile distance)
	int detectionRange = 0;
	// The original's vehicle mission type (first-infestation-spec section 4)
	int missionType = 0;
	// Gives up below this percentage of the type's full health
	int retreatPercent = 0;

	// Per-type lookups; false / 0 for a type with no index or an index past the lists
	int keepDistanceFrom(const VehicleType &type) const;
	bool firesAt(const VehicleType &type) const;
	bool chasesType(const VehicleType &type) const;
	bool evadesType(const VehicleType &type) const;
};

} // namespace OpenApoc
