#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/rules/city/vehicletype.h"

namespace OpenApoc
{

namespace
{
template <typename T> T lookup(const std::vector<T> &list, const VehicleType &type)
{
	if (type.aiTypeIndex < 0 || type.aiTypeIndex >= static_cast<int>(list.size()))
	{
		return T{};
	}
	return list[type.aiTypeIndex];
}
} // namespace

int VehicleAIProfile::keepDistanceFrom(const VehicleType &type) const
{
	return lookup(keepDistance, type);
}

bool VehicleAIProfile::firesAt(const VehicleType &type) const { return lookup(mayFireAt, type); }

bool VehicleAIProfile::chasesType(const VehicleType &type) const { return lookup(mayChase, type); }

bool VehicleAIProfile::evadesType(const VehicleType &type) const
{
	return lookup(evadesFrom, type);
}

} // namespace OpenApoc
