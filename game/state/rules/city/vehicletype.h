#pragma once

#include "framework/logger.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/equipment.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/vec.h"
#include <algorithm>
#include <list>
#include <map>
#include <queue>
#include <vector>

namespace OpenApoc
{
class RulesLoader;
class Image;
class VoxelMap;
class BattleMap;
class ResearchTopic;
class AgentType;
class UfopaediaEntry;

class VehicleType : public StateObject<VehicleType>
{
  public:
	enum class Type
	{
		Flying,
		UFO,
		Road,
		ATV,
		// Walks on the ground and through buildings (the Overspawn, the original's movement type 2;
		// doc/vehicle-ai-spec.md section 11)
		Walker,
	};
	enum class Direction
	{
		N,
		NNE,
		NE,
		NEE,
		E,
		SEE,
		SE,
		SSE,
		S,
		SSW,
		SW,
		SWW,
		W,
		NWW,
		NW,
		NNW
	};
	static const Vec3<float> &directionToVector(Direction);
	enum class Banking
	{
		Flat,
		Left,
		Right,
		Ascending,
		Descending,
	};
	enum class ArmourDirection
	{
		Top,
		Bottom,
		Front,
		Rear,
		Left,
		Right,
	};
	enum class MapIconType
	{
		Arrow = 0,
		SmallCircle = 1,
		LargeCircle = 2
	};

	static VehicleType::Direction getDirectionLarge(float facing);
	static VehicleType::Direction getDirectionSmall(float facing);

	template <class IterT> int getMaxConstitution(IterT first, IterT last) const
	{
		return getMaxHealth(first, last) + getMaxShield(first, last);
	}
	template <class IterT>
	int getMaxHealth(IterT first [[maybe_unused]], IterT last [[maybe_unused]]) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		return this->health;
	}
	template <class IterT> int getMaxShield(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		int maxShield = 0;

		while (first != last)
		{
			sp<VEquipmentType> vet = *first;
			if (vet->type == EquipmentSlotType::VehicleGeneral)
			{
				maxShield += vet->shielding;
			}
			++first;
		}
		return maxShield;
	}
	// This is the 'sum' of all armors?
	template <class IterT>
	int getArmor(IterT first [[maybe_unused]], IterT last [[maybe_unused]]) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		int armor = 0;
		for (auto &armorDirection : this->armour)
		{
			armor += armorDirection.second;
		}
		return armor;
	}
	template <class IterT> int getAccuracy(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		int accuracy = 0;
		std::priority_queue<int> accModifiers;

		while (first != last)
		{
			sp<VEquipmentType> vet = *first;
			if (vet->type == EquipmentSlotType::VehicleGeneral && vet->accuracy_modifier > 0)
			{
				// accuracy percentages are inverted in the data (e.g. 10% module gives 90)
				accModifiers.push(100 - vet->accuracy_modifier);
			}
			++first;
		}

		// The original combines them from the largest as p1 + p2 / 2 + p3 / 3 + ...
		// (vehicle-ai-spec.md section 7)
		int moduleEfficiency = 1;
		while (!accModifiers.empty())
		{
			accuracy += accModifiers.top() / moduleEfficiency;
			accModifiers.pop();
			moduleEfficiency++;
		}
		return accuracy;
	}
	template <class IterT> int getTopSpeed(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		return (int)getSpeed(first, last);
	}
	template <class IterT> int getAcceleration(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		// Types with a speed of their own (the UFOs and alien-tech craft) keep the type's value;
		// the others take the first engine's power / weight, 1 to 10 (doc/city-rules-spec.md 8)
		if (this->top_speed != 0)
		{
			return this->acceleration;
		}
		int weight = this->getWeight(first, last);
		while (first != last)
		{
			sp<VEquipmentType> vet = *first;
			if (vet->type == EquipmentSlotType::VehicleEngine)
			{
				return weight > 0 ? std::clamp(vet->power / weight, 1, 10) : 0;
			}
			++first;
		}
		// No engine shows a '0' acceleration in the stats ui
		return 0;
	}
	template <class IterT> int getWeight(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		int weight = this->weight;
		while (first != last)
		{
			weight += (*first)->weight;
			++first;
		}
		if (weight == 0)
		{
			LogError("Vehicle with no weight");
		}
		return weight;
	}
	template <class IterT> int getMaxFuel(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		// Zero fuel is normal on some vehicles (IE ufos/'dimension-capable' xcom)
		int fuel = 0;

		while (first != last)
		{
			sp<VEquipmentType> vet = *first;
			if (vet->type == EquipmentSlotType::VehicleEngine)
			{
				fuel += vet->max_ammo;
			}
			++first;
		}
		return fuel;
	}
	template <class IterT> int getMaxPassengers(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");
		int passengers = this->passengers;
		while (first != last)
		{
			if ((*first)->type == EquipmentSlotType::VehicleGeneral)
			{
				passengers += (*first)->passengers;
			}
			++first;
		}
		return passengers;
	}
	template <class IterT> int getMaxCargo(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");

		int cargoMax = 0;
		while (first != last)
		{
			if ((*first)->type == EquipmentSlotType::VehicleGeneral)
			{
				cargoMax += (*first)->cargo_space;
			}
			++first;
		}
		return cargoMax;
	}
	template <class IterT> int getMaxBio(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");

		int cargoMax = 0;
		while (first != last)
		{
			if ((*first)->type == EquipmentSlotType::VehicleGeneral)
			{
				cargoMax += (*first)->alien_space;
			}
			++first;
		}
		return cargoMax;
	}
	template <class IterT> float getSpeed(IterT first, IterT last) const
	{
		static_assert(std::is_same<typename std::iterator_traits<IterT>::value_type,
		                           sp<VEquipmentType>>::value,
		              "iterator must return sp<VehicleEquipmentType>");

		// Types with a speed of their own keep it; the others take the first engine's, + 4 when
		// light (doc/city-rules-spec.md 8)
		if (this->top_speed != 0)
		{
			return this->top_speed;
		}
		int weight = this->getWeight(first, last);
		while (first != last)
		{
			if ((*first)->type == EquipmentSlotType::VehicleEngine)
			{
				return (*first)->top_speed + (weight < 350 ? 4 : 0);
			}
			++first;
		}
		return 0.0f;
	}

	// This is explicitly mutable it can be used through a const ref
	// FIXME: Should this go somewhere else in the state? If the rules are meant to be immutable
	// this may be lost after serialisation?
	mutable unsigned numCreated = 0;

	Type type = Type::Flying;
	bool isGround() const;

	UString name;
	StateRef<Organisation> manufacturer;

	Vec2<float> image_offset = {0, 0};
	float acceleration = 0;
	float top_speed = 0;
	int health = 0;
	int crash_health = 0;
	int weight = 0;
	std::map<ArmourDirection, float> armour;
	int passengers = 0;
	float aggressiveness = 0;
	int score = 0;
	// The original's vehicle type number, which indexes the per-type lists of the vehicle AI
	// profiles (VehicleAIProfile); -1 for a type the original does not have
	int aiTypeIndex = -1;
	sp<Image> icon;

	// Battle data

	StateRef<BattleMap> battle_map;
	std::map<StateRef<AgentType>, int> crew_downed;
	std::map<StateRef<AgentType>, int> crew_deposit;

	// The following (equip screen, equip icon big and small) are only required
	// for vehicles able to be used by the player
	sp<Image> equipment_screen;

	sp<Image> equip_icon_big;

	sp<Image> equip_icon_small;

	MapIconType mapIconType = MapIconType::Arrow;

	// Flying and ground vehicles have a directional sprite (with optional non-flat banking)
	std::map<Banking, std::map<Direction, sp<Image>>> directional_sprites;

	// Flying vehicles and UFOs have a shadow
	Vec2<float> shadow_offset = {0, 0};
	std::map<Direction, sp<Image>> directional_shadow_sprites;

	// UFOs have a non-directional animated sprite
	std::list<sp<Image>> animation_sprites;
	// UFOs also have a 'crashed' sprite
	sp<Image> crashed_sprite;

	// Walkers are drawn from an animation (doc/vehicle-ai-spec.md section 11): for animation state
	// x 8 + facing (0 north, clockwise), its frames, each the images drawn in order, the shadow
	// first. States: 0 standing, 3 walking, 5 smashing scenery.
	std::map<int, std::vector<std::vector<sp<Image>>>> walker_animation;
	static constexpr int WALKER_STANDING = 0;
	static constexpr int WALKER_WALKING = 3;
	static constexpr int WALKER_SMASHING = 5;

	int height = 0;
	// Vehicle size, depending on facing
	std::map<float, Vec3<int>> size;
	// Vehicle voxel map vector, depending on facing
	// This set of voxelmaps is for projectile collision
	std::map<float, std::vector<sp<VoxelMap>>> voxelMaps;
	// Vehicle voxel map vector, depending on facing
	// This set of voxelmaps is for selecting vehicle with mouseclick
	std::map<float, std::vector<sp<VoxelMap>>> voxelMapsLOS;

	// Gets current facing for purpose of determining size and voxel map
	float getVoxelMapFacing(float direction) const;

	std::list<EquipmentLayoutSlot> equipment_layout_slots;
	std::list<std::pair<Vec2<int>, StateRef<VEquipmentType>>> initial_equipment_list;

	StateRef<UfopaediaEntry> ufopaedia_entry;
	// Unlocks when successful at recovering this
	std::list<StateRef<ResearchTopic>> researchUnlock;

	bool provideFreightAgent = false;
	bool provideFreightCargo = false;
	bool provideFreightBio = false;
	bool canRescueCrashed = false;
	bool canEnterDimensionGate = false;

	~VehicleType() override = default;
	VehicleType() = default;
};
}; // namespace OpenApoc
