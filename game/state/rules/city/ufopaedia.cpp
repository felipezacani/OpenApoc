#include "game/state/rules/city/ufopaedia.h"
#include "game/state/city/building.h"
#include "game/state/city/research.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "library/strings_format.h"
#include <algorithm>

namespace OpenApoc
{

UfopaediaEntry::UfopaediaEntry() : data_type(Data::Nothing) {}

bool UfopaediaEntry::isVisible() const { return this->dependency.satisfied(); }

sp<BuildingFunction> UfopaediaEntry::getBuildingFunction(const GameState &state,
                                                         const UString &entryId)
{
	for (const auto &f : state.building_functions)
	{
		if (f.second->ufopaedia_entry.id == entryId)
		{
			return f.second;
		}
	}
	return nullptr;
}

UString UfopaediaEntry::getInfiltrationPotential(int infiltrationSpeed)
{
	switch (infiltrationSpeed)
	{
		case 1:
			return tr("Very low");
		case 2:
			return tr("Low");
		case 3:
			return tr("Average");
		case 4:
			return tr("High");
		case 5:
			return tr("Very high");
		default:
			return "";
	}
}

std::vector<sp<AEquipmentType>> UfopaediaEntry::getArmourSet(const GameState &state,
                                                             const AEquipmentType &armour)
{
	static const BodyPart originalOrder[] = {BodyPart::Legs, BodyPart::Body, BodyPart::RightArm,
	                                         BodyPart::LeftArm, BodyPart::Helmet};
	std::vector<sp<AEquipmentType>> pieces;
	if (armour.type != AEquipmentType::Type::Armor)
	{
		return pieces;
	}
	for (const auto part : originalOrder)
	{
		for (const auto &e : state.agent_equipment)
		{
			if (e.second->type == AEquipmentType::Type::Armor && e.second->body_part == part &&
			    e.second->damage_modifier == armour.damage_modifier)
			{
				pieces.push_back(e.second);
			}
		}
	}
	return pieces;
}

std::vector<sp<UfopaediaCategory>> UfopaediaCategory::getSectionOrder(const GameState &state)
{
	static const std::vector<UString> originalOrder = {"PAEDIACATEGORY_ORGANISATIONS",
	                                                   "PAEDIACATEGORY_VEHICLES",
	                                                   "PAEDIACATEGORY_VEHICLE_EQUIPMENT",
	                                                   "PAEDIACATEGORY_EQUIPMENT",
	                                                   "PAEDIACATEGORY_BASE_FACILITIES",
	                                                   "PAEDIACATEGORY_ALIEN_CRAFT",
	                                                   "PAEDIACATEGORY_ALIENS",
	                                                   "PAEDIACATEGORY_THE_ALIEN_DIMENSION",
	                                                   "PAEDIACATEGORY_BUILDINGS"};
	std::vector<sp<UfopaediaCategory>> sections;
	for (const auto &id : originalOrder)
	{
		auto it = state.ufopaedia.find(id);
		if (it != state.ufopaedia.end())
		{
			sections.push_back(it->second);
		}
	}
	for (const auto &cat : state.ufopaedia)
	{
		if (std::find(originalOrder.begin(), originalOrder.end(), cat.first) == originalOrder.end())
		{
			sections.push_back(cat.second);
		}
	}
	return sections;
}

template <>
sp<UfopaediaEntry> StateObject<UfopaediaEntry>::get(const GameState &state, const UString &id)
{
	auto it = state.ufopaedia_entries.find(id);
	if (it == state.ufopaedia_entries.end())
	{
		LogError("No UFOPaedia entry matching ID \"{0}\"", id);
		return nullptr;
	}
	return it->second;
}

template <> const UString &StateObject<UfopaediaEntry>::getPrefix()
{
	static UString prefix = "PAEDIAENTRY_";
	return prefix;
}
template <> const UString &StateObject<UfopaediaEntry>::getTypeName()
{
	static UString name = "UfopaediaEntry";
	return name;
}

} // namespace OpenApoc
