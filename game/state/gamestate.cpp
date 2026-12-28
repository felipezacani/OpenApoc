#include "game/state/gamestate.h"
#include "framework/configfile.h"
#include "framework/data.h"
#include "framework/framework.h"
#include "framework/modinfo.h"
#include "framework/options.h"
#include "game/state/battle/battle.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/facility.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehicleai.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gameevent.h"
#include "game/state/gametime.h"
#include "game/state/message.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/battle/battlecommonsamplelist.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/battleunitanimationpack.h"
#include "game/state/rules/battle/battleunitimagepack.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/rules/city/citycommonimagelist.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/ufogrowth.h"
#include "game/state/rules/city/ufoincursion.h"
#include "game/state/rules/city/ufomissionpreference.h"
#include "game/state/rules/city/ufopaedia.h"
#include "game/state/rules/city/vammotype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/doodadtype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/doodad.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_vehicle.h"
#include "library/strings_format.h"
#include <cstdlib>
#include <ctime>
#include <random>

namespace OpenApoc
{

GameState::GameState() : player(this) {}

GameState::~GameState()
{
	// A test arena has no mission location or base to report back to: its game is thrown away
	if (this->current_battle && this->current_battle->arena)
	{
		this->current_battle = nullptr;
	}
	if (this->current_battle)
	{
		Battle::finishBattle(*this);
		Battle::exitBattle(*this);
	}
	for (auto &a : this->agents)
	{
		a.second->destroy();
	}
	for (auto &v : this->vehicles)
	{
		auto vehicle = v.second;
		vehicle->removeFromMap(*this);
		// Detach some back-pointers otherwise we get circular sp<> dependencies and leak
		// FIXME: This is not a 'good' way of doing this, maybe add a destroyVehicle() function? Or
		// make StateRefWeak<> or something?
		//
		vehicle->city.clear();
		vehicle->homeBuilding.clear();
		vehicle->currentBuilding.clear();
		vehicle->missions.clear();
		vehicle->equipment.clear();
		vehicle->mover = nullptr;
	}
	for (auto &b : this->player_bases)
	{
		for (auto &f : b.second->facilities)
		{
			if (f->lab)
			{
				f->lab->assigned_agents.clear();
				f->lab->current_project.clear();
				f->lab.clear();
			}
		}
		b.second->building.clear();
	}
	for (auto &org : this->organisations)
	{
		org.second->current_relations.clear();
	}
	for (auto &t : this->scenery_tile_types)
	{
		// Some damaged tile links can loop, causing a leak if they're not broken
		t.second->damagedTile.clear();
	}
	for (auto &building : this->buildings)
	{
		auto &bld = building.second;
		bld->city.clear();
		bld->function.clear();
		bld->owner.clear();
		bld->base_layout.clear();
		bld->base.clear();
		bld->battle_map.clear();
		bld->preset_crew.clear();
		bld->current_crew.clear();
		bld->currentVehicles.clear();
		bld->currentAgents.clear();
		bld->researchUnlock.clear();
		bld->accessTopic.clear();
	}
}

// Just a handy shortcut since it's shown on every single screen
UString GameState::getPlayerBalance() const { return formatCurrency(this->getPlayer()->balance); }

UString GameState::formatCurrency(int64_t amount) const
{
	auto formatted = Strings::fromInteger(amount);

	if (config().getBool("OpenApoc.NewFeature.formatAsCurrency"))
		formatted = Strings::formatTextAsCurrency(formatted);

	return formatted;
}

StateRef<Organisation> GameState::getOrganisation(const UString &orgID)
{
	return StateRef<Organisation>(this, orgID);
}

const StateRef<Organisation> &GameState::getPlayer() const { return this->player; }
StateRef<Organisation> GameState::getPlayer() { return this->player; }
const StateRef<Organisation> &GameState::getAliens() const { return this->aliens; }
StateRef<Organisation> GameState::getAliens() { return this->aliens; }
const StateRef<Organisation> &GameState::getGovernment() const { return this->government; }
StateRef<Organisation> GameState::getGovernment() { return this->government; }
const StateRef<Organisation> &GameState::getCivilian() const { return this->civilian; }
StateRef<Organisation> GameState::getCivilian() { return this->civilian; }

void GameState::initState()
{
	if (current_battle)
	{
		current_battle->initBattle(*this);
	}

	// Saves from before the fuel rule held engine fuel in units of stores
	if (!fuelInPoints)
	{
		for (auto &v : vehicles)
		{
			for (auto &e : v.second->equipment)
			{
				if (e->type->type == EquipmentSlotType::VehicleEngine)
				{
					e->ammo = std::min(e->ammo * FUEL_POINTS_PER_UNIT, e->getMaxAmmo());
				}
			}
		}
		fuelInPoints = true;
	}

	// Saves from before the picture offsets of ground vehicles were corrected
	// (doc/city-view-spec.md 2a)
	for (auto &t : vehicle_types)
	{
		auto &offset = t.second->image_offset;
		if (t.second->type == VehicleType::Type::Road && offset.y == 12.0f)
		{
			offset.y = 18.0f;
		}
		else if (t.second->type == VehicleType::Type::Walker && offset.y == 78.0f)
		{
			offset.y = 104.0f;
		}
	}

	// Older saves can have buildings listing agents that have left, or have died since
	for (auto &b : this->buildings)
	{
		auto &listed = b.second->currentAgents;
		for (auto it = listed.begin(); it != listed.end();)
		{
			auto agent = agents.find(it->id);
			if (agent == agents.end() || agent->second->currentBuilding.id != b.first)
			{
				LogWarning("Removing stale agent {0} from building {1}", it->id, b.first);
				it = listed.erase(it);
			}
			else
			{
				++it;
			}
		}
	}

	// A shot can outlive the vehicle that fired it, but the save no longer has that vehicle, so the
	// shot cannot hit anything in its name: drop it. The firer of the others is looked up now, as
	// it may be gone by the time the shot ends.
	for (auto &c : this->cities)
	{
		auto &projectiles = c.second->projectiles;
		for (auto it = projectiles.begin(); it != projectiles.end();)
		{
			auto &p = *it;
			if (!p->trackedVehicle.id.empty() && !vehicles.count(p->trackedVehicle.id))
			{
				p->trackedVehicle.clear();
				p->turnRate = 0;
			}
			if (!p->firerVehicle.id.empty() && !vehicles.count(p->firerVehicle.id))
			{
				it = projectiles.erase(it);
				continue;
			}
			p->firerVehicle.getSp();
			++it;
		}
	}

	for (auto &c : this->cities)
	{
		auto &city = c.second;
		for (auto &s : city->scenery)
		{
			for (auto &b : city->buildings)
			{
				Vec2<int> pos2d{s->initialPosition.x, s->initialPosition.y};
				if (b->bounds.within(pos2d))
				{
					s->building = b;
					if (s->isAlive() && !s->type->commonProperty)
					{
						s->building->buildingParts.insert(s->initialPosition);
					}
					break;
				}
			}
		}
		// The original's structure total of each intact building (spec section 4)
		for (auto &b : city->buildings)
		{
			b->originalStructure = 0;
		}
		for (auto &t : city->initial_tiles)
		{
			if (t.first.z >= 10 || t.second->tile_type != SceneryTileType::TileType::General)
			{
				continue;
			}
			Vec2<int> pos2d{t.first.x, t.first.y};
			for (auto &b : city->buildings)
			{
				if (b->bounds.within(pos2d))
				{
					b->originalStructure += t.second->value;
					break;
				}
			}
		}
	}
	for (auto &c : this->cities)
	{
		auto &city = c.second;
		city->initCity(*this);
		if (newGame)
		{
			// if (c.first == "CITYMAP_HUMAN")
			{
				city->fillRoadSegmentMap(*this);
				city->initialSceneryLinkUp();

				// Use values provided with original maps for now
				// Uncomment this if algoritm improves
				// for (auto &b : c.second->buildings)
				//{
				//	b->initBuilding(*this);
				//}
			}
		}
		// Add vehicles to map
		for (auto &v : this->vehicles)
		{
			auto vehicle = v.second;
			if (vehicle->city == city && !vehicle->currentBuilding && !vehicle->betweenDimensions)
			{

				city->map->addObjectToMap(*this, vehicle);
			}
			vehicle->strategyImages = city_common_image_list->strategyImages;
			vehicle->setupMover();
		}
		for (auto &p : c.second->projectiles)
		{
			if (p->trackedVehicle)
				p->trackedObject = p->trackedVehicle->tileObject;
		}
		if (city->portals.empty())
		{
			city->generatePortals(*this);
		}
	}
	// Fill links for weapon's ammo
	for (auto &t : this->agent_equipment)
	{
		for (auto &w : t.second->weapon_types)
		{
			w->ammo_types.emplace(this, t.first);
		}

		// Fixing brainsucker pod store space for older saves
		if (t.first == "AEQUIPMENTTYPE_BRAINSUCKER_POD")
		{
			t.second->store_space = 1;
		}
	}

	for (auto &a : this->agent_types)
	{
		a.second->gravLiftSfx = battle_common_sample_list->gravlift;
	}
	for (auto &a : this->agents)
	{
		a.second->leftHandItem = a.second->getFirstItemInSlot(EquipmentSlotType::LeftHand, false);
		a.second->rightHandItem = a.second->getFirstItemInSlot(EquipmentSlotType::RightHand, false);
	}

	// In case this is an older savegame, check that all critical data is there
	if (this->agent_salary.empty())
	{
		this->agent_salary = {{AgentType::Role::Soldier, 600},
		                      {AgentType::Role::BioChemist, 800},
		                      {AgentType::Role::Physicist, 800},
		                      {AgentType::Role::Engineer, 800}};
	}
	if (this->agent_fired_penalty.empty())
	{
		this->agent_fired_penalty = {{AgentType::Role::Soldier, 0},
		                             {AgentType::Role::BioChemist, 0},
		                             {AgentType::Role::Physicist, 0},
		                             {AgentType::Role::Engineer, 0}};
	}
	if (this->weekly_rating_rules.empty())
	{
		this->weekly_rating_rules = {{-1600, -4}, {-800, -5}, {-400, -10}, {0, -15},  {12800, 4},
		                             {6400, 5},   {3200, 8},  {1600, 12},  {800, 16}, {400, 20}};
	}
	backfillVehicleAIRules();
	// A save from before the brainsucker host flags were saved: take them from the game data
	// (doc/brainsucker-attack-spec.md section 1; every alien type is immune in the data)
	auto sucker = this->agent_types.find("AGENTTYPE_BRAINSUCKER");
	if (sucker != this->agent_types.end() && !sucker->second->immuneToBrainsuckers)
	{
		auto base = loadGameData();
		for (auto &t : this->agent_types)
		{
			auto it = base->agent_types.find(t.first);
			if (it != base->agent_types.end())
			{
				t.second->immuneToBrainsuckers = it->second->immuneToBrainsuckers;
			}
		}
	}
	// A save from before the weapons' eye shifts were saved: take them from the game data
	// (doc/battle-vision-spec.md 6.1)
	auto lawpistol = this->agent_equipment.find("AEQUIPMENTTYPE_MEGAPOL_LAWPISTOL");
	if (lawpistol != this->agent_equipment.end() && lawpistol->second->eyeOffsets.empty())
	{
		auto base = loadGameData();
		for (auto &t : this->agent_equipment)
		{
			auto it = base->agent_equipment.find(t.first);
			if (it != base->agent_equipment.end())
			{
				t.second->eyeOffsets = it->second->eyeOffsets;
			}
		}
	}

	if (newGame)
	{
		// Initialize organization funding by running throught two-week funding
		// This lets workers to move around
		updateOrgFinances();
		updateOrgFinances();
	}

	// Run necessary methods for different types
	research.updateTopicList();
	// Apply mods (Stub until we actually have mods)
	applyMods();
	// Validate
	validate();

	skipTurboCalculations = config().getBool("OpenApoc.NewFeature.SkipTurboMovement");
}

void GameState::backfillVehicleAIRules()
{
	if (this->vehicle_ai_profiles.empty())
	{
		backfillVehicleAIProfileTable();
	}
	// A save from before the Overspawn was extracted (doc/vehicle-ai-spec.md section 11)
	if (this->vehicle_types.find(VehicleAI::OVERSPAWN_TYPE_ID) == this->vehicle_types.end())
	{
		auto base = loadGameData();
		auto it = base->vehicle_types.find(VehicleAI::OVERSPAWN_TYPE_ID);
		if (it != base->vehicle_types.end())
		{
			LogWarning("Taking the Overspawn from the game data (older save)");
			this->vehicle_types[it->first] = it->second;
		}
	}
	// Vehicles from a save before the profiles
	for (auto &pair : this->vehicles)
	{
		auto &v = *pair.second;
		if (v.aiProfile >= 0)
		{
			continue;
		}
		if (v.owner == this->getPlayer())
		{
			v.setAttackMode(*this, v.attackMode);
		}
		else if (v.owner == this->getAliens())
		{
			int profile = VehicleAIProfile::ORGANISATION_FIGHTER;
			for (const auto &m : v.missions)
			{
				if (m.type == VehicleMission::MissionType::AttackBuilding)
				{
					profile = VehicleAIProfile::UFO_BUILDING_ATTACK;
				}
				else if (m.type == VehicleMission::MissionType::InfiltrateSubvert)
				{
					profile = m.subvert ? VehicleAIProfile::UFO_BASE_ATTACK
					                    : VehicleAIProfile::UFO_INFILTRATION;
				}
				else if (m.type == VehicleMission::MissionType::FollowVehicle)
				{
					profile = VehicleAIProfile::UFO_ESCORT;
				}
			}
			v.setAIProfile(*this, profile);
		}
		else
		{
			// Organisations' vehicles are their purchases, except the taxis, transports and cars
			// that start Evasive
			const int profile = VehicleAIProfile::defaultFor(*v.type);
			v.setAIProfile(*this, profile == VehicleAIProfile::EVASIVE
			                          ? profile
			                          : VehicleAIProfile::ORGANISATION_FIGHTER);
		}
	}
}

sp<GameState> GameState::loadGameData()
{
	auto base = mksp<GameState>();
	for (const auto &modString : split(Options::modList.get(), ":"))
	{
		auto modPath = Options::modPath.get() + "/" + modString;
		auto modInfo = ModInfo::getInfo(modPath);
		if (modInfo && modInfo->getStatePath() != "")
		{
			base->loadGame(modPath + "/" + modInfo->getStatePath());
		}
	}
	return base;
}

void GameState::backfillVehicleAIProfileTable()
{
	// A save from before the original's vehicle AI: take the profiles and the vehicle types'
	// indices from the game data. (A type that still has no index, a mod's, gets the profiles'
	// defaults: no distance, no fire, no chase, no evasion.)
	LogWarning("Taking the vehicle AI profiles from the game data (older save)");
	auto base = loadGameData();
	this->vehicle_ai_profiles = base->vehicle_ai_profiles;
	for (auto &t : this->vehicle_types)
	{
		auto it = base->vehicle_types.find(t.first);
		if (t.second->aiTypeIndex < 0 && it != base->vehicle_types.end())
		{
			t.second->aiTypeIndex = it->second->aiTypeIndex;
		}
	}
}

void GameState::applyMods() {}

void GameState::setCurrentCity(StateRef<City> city)
{
	current_city = city;
	for (auto &u : current_city->researchUnlock)
	{
		u->forceComplete();
	}
	if (city.id == "CITYMAP_ALIEN")
	{
		remakeAlienFleet();
	}
}

void GameState::remakeAlienFleet()
{
	// The original deletes the alien dimension's craft when it is left and makes as many again,
	// new, when it is entered (UFO2P 0x70710, 0x6DE50); restoring and moving each craft is the
	// same
	StateRef<City> alienCity = {this, "CITYMAP_ALIEN"};
	if (!alienCity->map)
	{
		return;
	}
	auto &map = *alienCity->map;
	for (auto &pair : vehicles)
	{
		auto &v = pair.second;
		if (v->owner != getAliens() || v->city != alienCity || v->isDead() ||
		    v->betweenDimensions || !v->tileObject || v->crashed || v->falling || v->sliding)
		{
			continue;
		}
		v->clearMissions(*this, true);
		v->aiTarget.clear();
		v->lastAttacker.clear();
		v->givingUp = false;
		v->equipDefaultEquipment(*this);
		v->setAIProfile(*this, VehicleAIProfile::ORGANISATION_FIGHTER);
		// A random place whose tiles hold no scenery and no other craft (0x60140)
		const auto size = v->type->size.begin()->second;
		for (int attempt = 0; attempt < 1000; attempt++)
		{
			const Vec3<int> pos = {20 + randBoundsInclusive(rng, 0, 99),
			                       20 + randBoundsInclusive(rng, 0, 99),
			                       2 + randBoundsInclusive(rng, 0, 8)};
			bool free = true;
			for (int x = pos.x; free && x < pos.x + size.x; x++)
			{
				for (int y = pos.y; free && y < pos.y + size.y; y++)
				{
					for (int z = pos.z; free && z < pos.z + size.z; z++)
					{
						if (!map.tileIsValid({x, y, z}))
						{
							continue;
						}
						auto tile = map.getTile(x, y, z);
						if (tile->presentScenery)
						{
							free = false;
						}
						for (auto &o : tile->ownedObjects)
						{
							if (o->getType() == TileObject::Type::Vehicle && o != v->tileObject)
							{
								free = false;
							}
						}
					}
				}
			}
			if (free)
			{
				v->setPosition(Vec3<float>{pos} + Vec3<float>{0.5f, 0.5f, 0.5f});
				v->goalPosition = v->position;
				break;
			}
		}
	}
}

void GameState::validate()
{
	LogWarning("Validating GameState");
	validateResearch();
	validateScenery();
	LogWarning("Validated GameState");
}

void GameState::validateResearch()
{
	for (auto &t : research.topics)
	{
		if (t.second->type == ResearchTopic::Type::Engineering)
		{
			if (t.second->itemId.length() == 0)
			{
				LogError("EMPTY REFERENCE resulting item for {0}", t.first);
			}
			else
			{
				bool fail = false;
				switch (t.second->item_type)
				{
					case ResearchTopic::ItemType::VehicleEquipment:
						if (vehicle_equipment.find(t.second->itemId) == vehicle_equipment.end())
						{
							fail = true;
						}
						break;
					case ResearchTopic::ItemType::VehicleEquipmentAmmo:
						if (vehicle_ammo.find(t.second->itemId) == vehicle_ammo.end())
						{
							fail = true;
						}
						break;
					case ResearchTopic::ItemType::AgentEquipment:
						if (agent_equipment.find(t.second->itemId) == agent_equipment.end())
						{
							fail = true;
						}
						break;
					case ResearchTopic::ItemType::Craft:
						if (vehicle_types.find(t.second->itemId) == vehicle_types.end())
						{
							fail = true;
						}
						break;
				}
				if (fail)
				{
					LogError("{0} DOES NOT EXIST: referenced as manufactured by {1}",
					         t.second->itemId, t.first);
				}
			}
		}
		for (auto &rd : t.second->dependencies.research)
		{
			for (auto &topic : rd.topics)
			{
				if (topic.id.length() == 0)
				{
					LogError("EMPTY REFERENCE required topic for {0}", t.first);
				}
				else if (research.topics.find(topic.id) == research.topics.end())
				{
					LogError("{0} DOES NOT EXIST: referenced as required topic for {1}", topic.id,
					         t.first);
				}
			}
		}
		for (auto &entry : t.second->dependencies.items.agentItemsRequired)
		{
			if (entry.first.id.length() == 0)
			{
				LogError("EMPTY REFERENCE required item for {0}", t.first);
			}
			else if (agent_equipment.find(entry.first.id) == agent_equipment.end())
			{
				LogError("{0} DOES NOT EXIST: referenced as required item for {1}", entry.first.id,
				         t.first);
			}
		}
		for (auto &entry : t.second->dependencies.items.agentItemsConsumed)
		{
			if (entry.first.id.length() == 0)
			{
				LogError("EMPTY REFERENCE consumed item for {0}", t.first);
			}
			else if (agent_equipment.find(entry.first.id) == agent_equipment.end())
			{
				LogError("{0} DOES NOT EXIST: referenced as consumed item for {1}", entry.first.id,
				         t.first);
			}
		}
		for (auto &entry : t.second->dependencies.items.vehicleItemsRequired)
		{
			if (entry.first.id.length() == 0)
			{
				LogError("EMPTY REFERENCE required item for {0}", t.first);
			}
			else if (vehicle_equipment.find(entry.first.id) == vehicle_equipment.end())
			{
				LogError("{0} DOES NOT EXIST: referenced as required item for {1}", entry.first.id,
				         t.first);
			}
		}
		for (auto &entry : t.second->dependencies.items.vehicleItemsConsumed)
		{
			if (entry.first.id.length() == 0)
			{
				LogError("EMPTY REFERENCE consumed item for {0}", t.first);
			}
			else if (vehicle_equipment.find(entry.first.id) == vehicle_equipment.end())
			{
				LogError("{0} DOES NOT EXIST: referenced as consumed item for {1}", entry.first.id,
				         t.first);
			}
		}
		for (auto &entry : t.second->dependencies.items.agentItemsConsumed)
		{
			if (t.second->dependencies.items.agentItemsRequired.find(entry.first) ==
			    t.second->dependencies.items.agentItemsRequired.end())
			{
				LogError("Consumed agent item {0} not in required list for topic {1}",
				         entry.first.id, t.first);
			}
			else if (t.second->dependencies.items.agentItemsRequired.at(entry.first) < entry.second)
			{
				LogError("Consumed agent items {0} has bigger count than required for topic {1}",
				         entry.first.id, t.first);
			}
		}
		for (auto &entry : t.second->dependencies.items.vehicleItemsConsumed)
		{
			if (t.second->dependencies.items.vehicleItemsRequired.find(entry.first) ==
			    t.second->dependencies.items.vehicleItemsRequired.end())
			{
				LogError("Consumed vehicle item {0} not in required list for topic {1}",
				         entry.first.id, t.first);
			}
			else if (t.second->dependencies.items.vehicleItemsRequired.at(entry.first) <
			         entry.second)
			{
				LogError("Consumed vehicle item {0} has bigger count than required for topic {1}",
				         entry.first.id, t.first);
			}
		}
	}
}

void GameState::validateScenery()
{
	for (auto &sc : scenery_tile_types)
	{
		auto thisSc = StateRef<SceneryTileType>{this, sc.first};
		std::set<StateRef<SceneryTileType>> seenTypes;
		while (thisSc->damagedTile)
		{
			seenTypes.insert(thisSc);
			bool roadAlive = false;
			bool roadDead = false;
			bool newRoad = false;
			if (thisSc->tile_type != SceneryTileType::TileType::Road &&
			    thisSc->damagedTile->tile_type == SceneryTileType::TileType::Road)
			{
				newRoad = true;
			}
			else
			{
				for (int i = 0; i < 4; i++)
				{
					if (thisSc->connection[i] &&
					    thisSc->connection[i] == thisSc->damagedTile->connection[i])
					{
						roadAlive = true;
					}
					if (thisSc->connection[i] &&
					    thisSc->connection[i] != thisSc->damagedTile->connection[i])
					{
						roadDead = true;
					}
					if (!thisSc->connection[i] &&
					    thisSc->connection[i] != thisSc->damagedTile->connection[i])
					{
						newRoad = true;
					}
				}
			}
			if (newRoad || (roadAlive && roadDead))
			{
				LogError("ROAD MUTATION: In {0} when damaged from {1} to {2} roads go "
				         "[{3}{4}{5}{6}] "
				         "to [{7}{8}{9}{10}]",
				         sc.first, thisSc.id, thisSc->damagedTile.id, (int)thisSc->connection[0],
				         (int)thisSc->connection[1], (int)thisSc->connection[2],
				         (int)thisSc->connection[3], (int)thisSc->damagedTile->connection[0],
				         (int)thisSc->damagedTile->connection[1],
				         (int)thisSc->damagedTile->connection[2],
				         (int)thisSc->damagedTile->connection[3]);
			}
			if (seenTypes.find(thisSc->damagedTile) != seenTypes.end())
			{
				break;
			}
			thisSc = thisSc->damagedTile;
		}
	}
}

void GameState::validateAgentEquipment()
{
	for (auto &ae : agent_equipment)
	{
		if (ae.second->type == AEquipmentType::Type::Ammo)
		{
			if (ae.second->max_ammo == 0)
			{
				LogError(
				    "{0} ZERO MAX AMMO: equipment of type ammo must always have non-zero max ammo",
				    ae.first);
			}
			if (ae.second->max_ammo != 1 && ae.second->bioStorage)
			{
				LogError("{0} BIO AMMO CLIP: equipment stored in alien containment must never have "
				         "max ammo other than 1",
				         ae.first);
			}
		}
	}
}

void GameState::fillOrgStartingProperty()
{
	for (auto &o : this->organisations)
	{
		o.second->updateVehicleAgentPark(*this);
		for (auto &m : o.second->recurring_missions[{this, "CITYMAP_HUMAN"}])
		{
			m.time +=
			    gameTime.getTicks() +
			    randBoundsInclusive(rng, (uint64_t)0,
			                        m.pattern.maxIntervalRepeat - m.pattern.minIntervalRepeat) -
			    m.pattern.minIntervalRepeat / 2;
		}
	}

	// The original's starting fleets, then two rounds of purchases and of police replacement
	// (doc/organisations-spec.md 6, 7)
	const std::map<UString, std::map<UString, int>> startingFleets = {
	    {"ORG_MEGAPOL", {{"VEHICLETYPE_POLICE_HOVERCAR", 5}, {"VEHICLETYPE_POLICE_CAR", 5}}},
	    {"ORG_PSYKE", {{"VEHICLETYPE_STORMDOG", 3}, {"VEHICLETYPE_VALKYRIE_INTERCEPTOR", 1}}},
	    {"ORG_DIABLO", {{"VEHICLETYPE_STORMDOG", 3}, {"VEHICLETYPE_VALKYRIE_INTERCEPTOR", 1}}},
	    {"ORG_OSIRON", {{"VEHICLETYPE_STORMDOG", 3}, {"VEHICLETYPE_VALKYRIE_INTERCEPTOR", 1}}}};
	for (const auto &[orgId, fleet] : startingFleets)
	{
		auto org = organisations.find(orgId);
		if (org == organisations.end())
		{
			continue;
		}
		for (const auto &[typeId, count] : fleet)
		{
			for (int i = 0; i < count; i++)
			{
				org->second->addVehicle(*this, {this, typeId});
			}
		}
	}
	for (int i = 0; i < 2; i++)
	{
		for (auto &o : this->organisations)
		{
			o.second->purchaseVehicles(*this);
		}
	}
	policeHovercarsPending += 3;
	policeCarsPending += 3;
	updatePoliceReplacement();
	updateApplicants();
}

namespace
{
// The original's staff kinds and pool caps (doc/organisations-spec.md 8): agents (humans, hybrids
// and androids together), then the three kinds of scientist
struct ApplicantKind
{
	std::vector<UString> types;
	int cap;
};
const std::vector<ApplicantKind> applicantKinds = {
    {{"AGENTTYPE_X-COM_AGENT_HUMAN", "AGENTTYPE_X-COM_AGENT_HYBRID",
      "AGENTTYPE_X-COM_AGENT_ANDROID"},
     100},
    {{"AGENTTYPE_X-COM_BIOCHEMIST"}, 50},
    {{"AGENTTYPE_X-COM_QUANTUM_PHYSICIST"}, 50},
    {{"AGENTTYPE_X-COM_MECHANIC"}, 50}};
// Applicants come from organisations 2..22 of the original's order
const std::vector<UString> applicantOrigins = {
    "ORG_GOVERNMENT",    "ORG_MEGAPOL",          "ORG_CULT_OF_SIRIUS", "ORG_MARSEC",
    "ORG_SUPERDYNAMICS", "ORG_GENERAL_METRO",    "ORG_CYBERWEB",       "ORG_TRANSTELLAR",
    "ORG_SOLMINE",       "ORG_SENSOVISION",      "ORG_LIFETREE",       "ORG_NUTRIVEND",
    "ORG_EVONET",        "ORG_SANCTUARY_CLINIC", "ORG_NANOTECH",       "ORG_ENERGEN",
    "ORG_SYNTHEMESH",    "ORG_GRAVBALL_LEAGUE",  "ORG_PSYKE",          "ORG_DIABLO",
    "ORG_OSIRON"};
} // namespace

bool GameState::isApplicantType(const StateRef<AgentType> &type)
{
	for (const auto &kind : applicantKinds)
	{
		if (std::find(kind.types.begin(), kind.types.end(), type.id) != kind.types.end())
		{
			return true;
		}
	}
	return false;
}

void GameState::addApplicant(const UString &typeId, const UString &orgId)
{
	auto org = organisations.find(orgId);
	if (org == organisations.end())
	{
		return;
	}
	StateRef<City> humanCity = {this, "CITYMAP_HUMAN"};
	auto location = org->second->pickRandomBuilding(*this, humanCity);
	if (!location)
	{
		std::vector<StateRef<Building>> buildingsWithoutBases;
		for (auto &b : humanCity->buildings)
		{
			if (!b->base_layout)
			{
				buildingsWithoutBases.push_back(b);
			}
		}
		if (buildingsWithoutBases.empty())
		{
			return;
		}
		location = pickRandom(rng, buildingsWithoutBases);
	}
	auto a = agent_generator.createAgent(*this, {this, orgId}, {this, typeId});
	// Strip them of default equipment
	while (!a->equipment.empty())
	{
		a->removeEquipment(*this, a->equipment.front());
	}
	a->homeBuilding = location;
	a->city = location->city;
	a->enterBuilding(*this, location);
}

JukeBox::PlayList GameState::getCityMusic()
{
	if (current_city.id == "CITYMAP_ALIEN")
	{
		alienMusicHeld = true;
		return JukeBox::PlayList::Alien;
	}
	int ufos = 0;
	for (auto &v : vehicles)
	{
		if (v.second->owner == getAliens() && v.second->city.id == "CITYMAP_HUMAN" &&
		    !v.second->isDead())
		{
			ufos++;
		}
	}
	if (ufos == 0)
	{
		return alienMusicHeld ? JukeBox::PlayList::Alien : JukeBox::PlayList::City;
	}
	return ufos <= 5 ? JukeBox::PlayList::Tactical : JukeBox::PlayList::Action;
}

void GameState::updateApplicants()
{
	// The original's daily pool (doc/organisations-spec.md 8): up to a third of each kind's
	// applicants leave, up to 3 new ones of each kind arrive within the kind's cap, plus a hybrid
	// or an android when the Mutant Alliance or S.E.L.F. is not negative towards X-COM
	int agentTotal = 0;
	for (size_t kind = 0; kind < applicantKinds.size(); kind++)
	{
		const auto &types = applicantKinds[kind].types;
		std::vector<sp<Agent>> applicants;
		int staff = 0;
		for (auto &[id, agent] : agents)
		{
			if (agent->isDead() ||
			    std::find(types.begin(), types.end(), agent->type.id) == types.end())
			{
				continue;
			}
			if (agent->owner == player)
			{
				staff++;
			}
			else
			{
				applicants.push_back(agent);
			}
		}
		const int leaving = std::min((int)applicants.size(),
		                             randBoundsInclusive(rng, 0, (int)applicants.size() / 3 + 1));
		for (int i = 0; i < leaving; i++)
		{
			applicants[i]->die(*this, true);
			applicants[i]->handleDeath(*this);
		}
		const int remaining = (int)applicants.size() - leaving;
		const int arriving = std::min(randBoundsInclusive(rng, 0, 3),
		                              applicantKinds[kind].cap - (staff + remaining));
		for (int i = 0; i < arriving; i++)
		{
			addApplicant(
			    types.front(),
			    applicantOrigins[randBoundsInclusive(rng, 0, (int)applicantOrigins.size() - 1)]);
		}
		if (kind == 0)
		{
			agentTotal = staff + remaining + std::max(0, arriving);
		}
	}
	const std::vector<std::pair<UString, UString>> specials = {
	    {"ORG_MUTANT_ALLIANCE", "AGENTTYPE_X-COM_AGENT_HYBRID"},
	    {"ORG_S_E_L_F_", "AGENTTYPE_X-COM_AGENT_ANDROID"}};
	for (const auto &[orgId, typeId] : specials)
	{
		auto org = organisations.find(orgId);
		if (org == organisations.end() || org->second->getRelationTo(player) < 0)
		{
			continue;
		}
		const int arriving = std::min(randBoundsInclusive(rng, 0, 1), 100 - agentTotal);
		for (int i = 0; i < arriving; i++)
		{
			addApplicant(typeId, orgId);
			agentTotal++;
		}
	}
}

void GameState::updatePoliceReplacement()
{
	// The original relaunches Megapol's police lost from the city, one per pending loss, from its
	// stock, unless more than 10 Megapol vehicles of the kind are already out; then the pending
	// count is cleared (doc/organisations-spec.md 7)
	auto megapol = organisations.find("ORG_MEGAPOL");
	if (megapol == organisations.end())
	{
		return;
	}
	StateRef<Organisation> megapolRef = {this, megapol->first};
	StateRef<City> humanCity = {this, "CITYMAP_HUMAN"};
	auto replace = [&](int &pending, const UString &typeId, bool flying)
	{
		int launched = 0;
		for (int i = 0; i < pending; i++)
		{
			int out = 0;
			sp<Vehicle> parked;
			for (auto &[id, v] : vehicles)
			{
				if (v->owner != megapolRef || v->city != humanCity || v->crashed)
				{
					continue;
				}
				const bool isFlying = v->type->type != VehicleType::Type::Road &&
				                      v->type->type != VehicleType::Type::ATV;
				if (!v->currentBuilding && isFlying == flying)
				{
					out++;
				}
				else if (v->currentBuilding && v->type.id == typeId && !parked)
				{
					parked = v;
				}
			}
			if (out > 10)
			{
				pending = 0;
				return;
			}
			if (!parked)
			{
				break;
			}
			auto target = megapol->second->pickRandomBuilding(*this, humanCity);
			if (target)
			{
				parked->setMission(*this, VehicleMission::gotoBuilding(*this, *parked, target));
			}
			launched++;
		}
		pending -= launched;
	};
	replace(policeHovercarsPending, "VEHICLETYPE_POLICE_HOVERCAR", true);
	replace(policeCarsPending, "VEHICLETYPE_POLICE_CAR", false);
}

void GameState::startGame()
{
	fuelInPoints = true;
	if (config().getBool("OpenApoc.NewFeature.SeedRng"))
	{
		const auto seed = static_cast<uint64_t>(std::time(nullptr));
		LogInfo("Seeding game RNG with {0}", seed);
		rng.seed(seed);
	}

	agentEquipmentTemplates.resize(10);

	// Setup orgs
	for (auto &pair : this->organisations)
	{
		// Initial relationship randomiser
		// Not for player or civilians
		if (pair.first == player.id || pair.first == civilian.id)
		{
			continue;
		}
		for (auto &entry : pair.second->current_relations)
		{
			// Not for civilians or perfect relationships
			if (entry.second == 100.0f || entry.first == civilian)
			{
				continue;
			}
			// The original (doc/organisations-spec.md 5): first a random +- 10, then the
			// difficulty's sway on the result
			entry.second += randBoundsInclusive(rng, -10, 10);
			if (difficulty > 0)
			{
				// Relationship vs player is adjusted by flat 5/0/-5/-10
				if (entry.first == player)
				{
					entry.second += 10 - 5 * difficulty;
				}
				// Positive relationship is improved randomly
				else if (entry.second > 0.0f)
				{
					entry.second += randBoundsInclusive(rng, 0, 3 * difficulty);
				}
				// Negative or zero relationship with non-aliens is worsened randomly
				else if (entry.first != aliens)
				{
					entry.second -= randBoundsInclusive(rng, 0, 5 * difficulty);
				}
			}

			// Finally stay in bounds
			entry.second = clamp(entry.second, -100.0f, 100.0f);
			// Sync up long-term value for initial relationships
			pair.second->long_term_relations[entry.first] = entry.second;

			// Set player reverse relationships
			if (entry.first == getPlayer())
			{
				getPlayer()->current_relations[{this, pair.first}] = entry.second;
			}
		}
	}

	// Setup scenery
	for (auto &pair : this->cities)
	{
		auto &city = pair.second;
		// Start the game with all buildings whole
		for (auto &tilePair : city->initial_tiles)
		{
			auto s = mksp<Scenery>();

			s->type = tilePair.second;
			s->initialPosition = tilePair.first;
			s->currentPosition = s->initialPosition;

			city->scenery.push_back(s);
		}
	}

	gameTime = GameTime::midday();

	// The original runs the organisations' weekly economy twice, silently, and makes the first
	// UFOs. X-COM gets no grant: its funds come from the difficulty's data
	// (doc/game-sequence-spec.md 3).
	for (int i = 0; i < 2; i++)
	{
		updateOrgFinances();
		updateItemMarket();
	}
	updateUfoGrowth();
	// The market then starts over: base prices and one restock (doc/organisations-spec.md 9)
	for (auto &entry : economy)
	{
		entry.second.reset(*this);
	}

	newGame = true;
	nextInvasion = gameTime.getTicks() + 10 * TICKS_PER_HOUR +
	               randBoundsInclusive(rng, 0, (int)(2 * TICKS_PER_HOUR));
}

// Fills out initial player property
void GameState::fillPlayerStartingProperty()
{
	// Create the initial starting base
	sp<City> humanCity = this->cities["CITYMAP_HUMAN"];
	setCurrentCity({this, humanCity});

	// As the original: pick a random building, take the first site for sale from there on
	// (wrapping round), and try again until that site is large enough (doc/bases-spec.md,
	// "The first base")
	sp<Building> bld;
	bool anySite = false;
	bool anySuitable = false;
	for (auto &b : humanCity->buildings)
	{
		anySite = anySite || b->base_layout;
		anySuitable = anySuitable || Base::canBeFirstBase(*b);
	}
	if (!anySite)
	{
		LogError("City map has no buildings with valid base layouts");
		return;
	}
	if (!anySuitable)
	{
		LogError("City map has no building large enough for the first base");
	}
	const int buildingCount = (int)humanCity->buildings.size();
	while (!bld)
	{
		int i = randBoundsExclusive(this->rng, 0, buildingCount);
		while (!humanCity->buildings[i]->base_layout)
		{
			i = (i + 1) % buildingCount;
		}
		auto candidate = humanCity->buildings[i].getSp();
		if (!anySuitable || Base::canBeFirstBase(*candidate))
		{
			bld = candidate;
		}
	}

	auto base = mksp<Base>(*this, StateRef<Building>{this, bld});
	base->startingBase(*this);
	base->name = "Base " + Strings::fromInteger(this->player_bases.size() + 1);
	this->player_bases[Base::getPrefix() + Strings::fromInteger(this->player_bases.size() + 1)] =
	    base;
	bld->owner = this->getPlayer();
	updateOrganisationBuildings();
	bld->base = {this, base};
	this->current_base = {this, base};

	// Give the player one of each equipable vehicle
	/*for (auto &it : this->vehicle_types)
	{
	    auto &type = it.second;
	    if (!type->equipment_screen)
	        continue;
	    auto v = current_city->placeVehicle(*this, {this, type}, this->getPlayer(), {this, bld});
	    v->homeBuilding = v->currentBuilding;
	}*/
	for (auto &pair : this->initial_vehicles)
	{
		auto v = current_city->createVehicle(*this, pair.first, this->getPlayer(), {this, bld});
		v->homeBuilding = v->currentBuilding;
		for (auto &eq : pair.second)
		{
			auto device = v->addEquipment(*this, eq);
			// Engines hold fuel in points (1000 per stores unit), not in units
			device->ammo = device->getMaxAmmo();
		}
	}
	// Give the player initial vehicle equipment
	for (auto &pair : this->initial_vehicle_equipment)
	{
		base->inventoryVehicleEquipment[pair.first.id] = pair.second;
	}
	// Give the player initial vehicle ammo
	for (auto &pair : this->initial_vehicle_ammo)
	{
		base->inventoryVehicleAmmo[pair.first.id] = pair.second;
	}
	// Give base starting agent equipment
	for (auto &pair : this->initial_base_agent_equipment)
	{
		auto &equipmentID = pair.first;
		base->inventoryAgentEquipment[equipmentID] = pair.second;
	}
	// Give starting agents and their equipment
	for (auto &agentTypePair : this->initial_agents)
	{
		auto type = agentTypePair.first;
		auto count = agentTypePair.second;
		auto it = initial_agent_equipment.begin();
		while (count > 0)
		{
			auto agent = this->agent_generator.createInitAgent(*this, this->getPlayer(), type);
			if (agent->type->canTrain)
			{
				agent->trainingAssignment = agent->initial_stats.psi_energy > 30
				                                ? TrainingAssignment::Psi
				                                : TrainingAssignment::Physical;
			}
			agent->homeBuilding = base->building;
			agent->city = agent->homeBuilding->city;
			agent->enterBuilding(*this, agent->homeBuilding);
			count--;
			if (type == AgentType::Role::Soldier && it != initial_agent_equipment.end())
			{
				for (auto &t : *it)
				{
					if (t->type == AEquipmentType::Type::Armor)
					{
						EquipmentSlotType slotType = EquipmentSlotType::General;
						switch (t->body_part)
						{
							case BodyPart::Body:
								slotType = EquipmentSlotType::ArmorBody;
								break;
							case BodyPart::Legs:
								slotType = EquipmentSlotType::ArmorLegs;
								break;
							case BodyPart::Helmet:
								slotType = EquipmentSlotType::ArmorHelmet;
								break;
							case BodyPart::LeftArm:
								slotType = EquipmentSlotType::ArmorLeftHand;
								break;
							case BodyPart::RightArm:
								slotType = EquipmentSlotType::ArmorRightHand;
								break;
						}
						agent->addEquipmentByType(*this, {this, t->id}, slotType, false);
					}
					else if (t->type == AEquipmentType::Type::Ammo ||
					         t->type == AEquipmentType::Type::MediKit ||
					         t->type == AEquipmentType::Type::Grenade)
					{
						agent->addEquipmentByType(*this, {this, t->id}, EquipmentSlotType::General,
						                          false);
					}
					else
					{
						agent->addEquipmentByType(*this, {this, t->id}, false);
					}
				}
				it++;
			}
		}
	}

	// Start player centered on base
	auto bldBounds = bld->bounds;

	Vec2<int> buildingCenter = (bldBounds.p0 + bldBounds.p1) / 2;
	bld->city->cityViewScreenCenter = {buildingCenter.x, buildingCenter.y, 1.0f};

	// The original seeds the first infested building right after placing the first base
	seedFirstAliens();
}

// The original's new game seeds one building with brainsuckers and anthropods: a random
// building whose owner's relation to X-COM is not negative gets 1..difficulty/2+2
// brainsuckers and 1..difficulty/2+3 anthropods (doc/first-infestation-spec.md section 1).
// This building is the first mission.
void GameState::seedFirstAliens()
{
	auto city = cities["CITYMAP_HUMAN"];
	std::vector<sp<Building>> buildings;
	for (auto &b : city->buildings)
	{
		buildings.push_back(b.getSp());
	}
	if (buildings.empty())
	{
		return;
	}
	sp<Building> target;
	for (int attempt = 0; attempt < 1000 && !target; attempt++)
	{
		auto b = buildings[randBoundsExclusive(rng, 0, (int)buildings.size())];
		if (b->owner->getRelationTo(getPlayer()) >= 0.0f)
		{
			target = b;
		}
	}
	if (!target)
	{
		LogError("No building to seed the first aliens into");
		return;
	}
	target->current_crew[{this, "AGENTTYPE_BRAINSUCKER"}] =
	    randBoundsInclusive(rng, 0, difficulty / 2 + 1) + 1;
	target->current_crew[{this, "AGENTTYPE_ANTHROPOD"}] =
	    randBoundsInclusive(rng, 0, difficulty / 2 + 2) + 1;
	LogInfo("First aliens seeded into {0}", target->name);
}

void GameState::invasion()
{
	auto invadedCity = StateRef<City>{this, "CITYMAP_HUMAN"};
	if (current_city != invadedCity)
	{
		nextInvasion += TICKS_PER_MINUTE;
		return;
	}
	// 24 h + random(2820) minutes + random(3600) seconds (doc/first-infestation-spec.md 3)
	nextInvasion = gameTime.getTicks() + 24 * TICKS_PER_HOUR +
	               randBoundsInclusive(rng, 0, 2820) * TICKS_PER_MINUTE +
	               randBoundsInclusive(rng, 0, 3600) * TICKS_PER_SECOND;
	chooseIncursion(invadedCity);
	// The human city's gates move with every incursion, after the wave is chosen: the UFOs come
	// out where the gates move to, but the attack buildings are scored from where they were
	// (doc/game-sequence-spec.md 4, doc/wave-targets-spec.md 3.1)
	invadedCity->generatePortals(*this);
}

void GameState::chooseIncursion(StateRef<City> invadedCity)
{
	auto invadingCity = StateRef<City>{this, "CITYMAP_ALIEN"};
	auto invadingOrg = StateRef<Organisation>{this, "ORG_ALIEN"};

	if (alienAllOutAttack && allOutAttack(invadedCity, invadingCity, invadingOrg))
	{
		return;
	}

	// Set a list of possible participants
	std::map<UString, int> vehicleLimits;
	std::map<UString, std::list<sp<Vehicle>>> invaders;
	for (auto &v : vehicles)
	{
		if (v.second->owner == invadingOrg && v.second->city == invadingCity)
		{
			vehicleLimits[v.second->type.id]++;
			invaders[v.second->type.id].push_back(v.second);
		}
	}
	// Select a random mission type
	int week = this->gameTime.getWeek();
	auto preference = this->ufo_mission_preference.find(
	    format("{0}{1}", UFOMissionPreference::getPrefix(), week));
	if (preference == this->ufo_mission_preference.end())
	{
		preference = this->ufo_mission_preference.find(
		    format("{0}{1}", UFOMissionPreference::getPrefix(), "DEFAULT"));
	}
	auto missionType = pickRandom(rng, preference->second->missionList);
	// Compile list of missions rated by priority
	std::map<int, sp<UFOIncursion>> incursions;
	for (auto &e : ufo_incursions)
	{
		if (e.second->primaryMission == missionType)
		{
			incursions[e.second->priority] = e.second;
		}
	}
	// Find first incursion by type that fits
	sp<UFOIncursion> currentIncursion;
	for (auto &inc : incursions)
	{
		auto limits = vehicleLimits;
		for (auto &v : inc.second->primaryList)
		{
			limits[v.first] -= v.second;
		}
		for (auto &v : inc.second->attackList)
		{
			limits[v.first] -= v.second;
		}
		for (auto &v : inc.second->escortList)
		{
			limits[v.first] -= v.second;
		}
		bool enoughVehicles = true;
		for (auto &v : limits)
		{
			if (v.second < 0)
			{
				enoughVehicles = false;
				break;
			}
		}
		if (enoughVehicles)
		{
			currentIncursion = inc.second;
			break;
		}
	}
	if (!currentIncursion)
	{
		return;
	}
	// A new wave: none of its attack-base UFOs has gone for a known base yet (`0x6D1CB`)
	alienWaveTookKnownBase = false;
	// A wave with an attack slot scores a building for each gate now (`0x6D000`)
	if (missionType == UFOIncursion::PrimaryMission::Attack ||
	    !currentIncursion->attackList.empty())
	{
		alienGateTargets.clear();
		for (auto &gate : invadedCity->portals)
		{
			alienGateTargets.push_back(scoreAlienAttackTarget(
			    *invadedCity, {(int)gate->position.x, (int)gate->position.y}));
		}
	}

	// Each slot of the wave gives its UFOs their legs and retreat percent (doc/vehicle-ai-spec.md
	// section 8, `0x6DC18`), applied after the profile
	unsigned slot = 0;
	auto applySlot = [&currentIncursion](const sp<Vehicle> &invader, unsigned slot)
	{
		if (slot < currentIncursion->legs.size())
		{
			invader->legs = currentIncursion->legs[slot];
		}
		if (slot < currentIncursion->retreatPercent.size())
		{
			invader->retreatThreshold =
			    invader->health * currentIncursion->retreatPercent[slot] / 100;
		}
		if (slot < currentIncursion->flightRadius.size())
		{
			invader->flightRadius = currentIncursion->flightRadius[slot];
		}
		if (slot < currentIncursion->flightArea.size())
		{
			invader->flightArea = currentIncursion->flightArea[slot];
		}
		invader->givingUp = false;
	};
	std::set<StateRef<Vehicle>> escorted;
	for (auto &v : currentIncursion->primaryList)
	{
		for (int i = 0; i < v.second; i++)
		{
			auto invader = invaders[v.first].front();
			invaders[v.first].pop_front();

			invader->enterDimensionGate(*this);
			invader->equipDefaultEquipment(*this);
			invader->city = invadedCity;
			invader->setMission(*this, VehicleMission::arriveFromDimensionGate(*this, *invader));
			// Each UFO gets the profile of its wave's mission (doc/vehicle-ai-spec.md section 1)
			switch (missionType)
			{
				case UFOIncursion::PrimaryMission::Attack:
					invader->setAIProfile(*this, VehicleAIProfile::UFO_BUILDING_ATTACK);
					invader->addMission(*this, VehicleMission::attackBuilding(*this, *invader),
					                    true);
					break;
				case UFOIncursion::PrimaryMission::Infiltration:
					invader->setAIProfile(*this, VehicleAIProfile::UFO_INFILTRATION);
					invader->addMission(
					    *this, VehicleMission::infiltrateOrSubvertBuilding(*this, *invader, false),
					    true);
					break;
				case UFOIncursion::PrimaryMission::Subversion:
					invader->setAIProfile(*this, VehicleAIProfile::UFO_BASE_ATTACK);
					invader->addMission(
					    *this, VehicleMission::infiltrateOrSubvertBuilding(*this, *invader, true),
					    true);
					break;
				case UFOIncursion::PrimaryMission::Overspawn:
					// Drops the Overspawn (doc/vehicle-ai-spec.md section 11)
					invader->setAIProfile(*this, VehicleAIProfile::UFO_OVERSPAWN);
					invader->addMission(*this, VehicleMission::overspawnDrop(*this, *invader),
					                    true);
					break;
			}
			escorted.emplace(this, invader);
			applySlot(invader, slot);
		}
		slot++;
	}
	for (auto &v : currentIncursion->escortList)
	{
		for (int i = 0; i < v.second; i++)
		{
			auto invader = invaders[v.first].front();
			invaders[v.first].pop_front();

			invader->enterDimensionGate(*this);
			invader->city = invadedCity;
			invader->setMission(*this, VehicleMission::arriveFromDimensionGate(*this, *invader));
			invader->setAIProfile(*this, VehicleAIProfile::UFO_ESCORT);
			// This creates a copy of escorted list in randomised order
			auto escortedCopy = escorted;
			std::list<StateRef<Vehicle>> escortedRandomized;
			while (!escortedCopy.empty())
			{
				auto item = pickRandom(rng, escortedCopy);
				escortedCopy.erase(item);
				escortedRandomized.push_back(item);
			}
			invader->addMission(
			    *this, VehicleMission::followVehicle(*this, *invader, escortedRandomized), true);
			applySlot(invader, slot);
		}
		slot++;
	}
	for (auto &v : currentIncursion->attackList)
	{
		for (int i = 0; i < v.second; i++)
		{
			auto invader = invaders[v.first].front();
			invaders[v.first].pop_front();

			invader->enterDimensionGate(*this);
			invader->city = invadedCity;
			invader->setMission(*this, VehicleMission::arriveFromDimensionGate(*this, *invader));
			invader->setAIProfile(*this, VehicleAIProfile::UFO_BUILDING_ATTACK);
			invader->addMission(*this, VehicleMission::attackBuilding(*this, *invader), true);
			applySlot(invader, slot);
		}
		slot++;
	}
}

StateRef<Building> GameState::scoreAlienAttackTarget(const City &city, Vec2<int> gate)
{
	// Each building whose owner the aliens are neither allied with nor hold scores 200 - the
	// distance from the gate to its corner - the aliens' attitude to the owner + random(100). The
	// first with the highest score above 0 that is not destroyed wins; building 0 if none. The
	// original keeps the best score from one gate to the next: a bug, not copied
	// (doc/wave-targets-spec.md 3.1)
	if (city.buildings.empty())
	{
		return {};
	}
	StateRef<Building> best = city.buildings.front();
	int bestScore = 0;
	for (auto b : city.buildings)
	{
		if (!b->owner)
		{
			continue;
		}
		const float attitude = getAliens()->getRelationTo(b->owner);
		if (attitude >= 75.0f || b->owner->takenOver)
		{
			continue;
		}
		const int dx = std::abs(b->bounds.p0.x - gate.x);
		const int dy = std::abs(b->bounds.p0.y - gate.y);
		const int distance = 2 * std::max(dx, dy) + std::min(dx, dy);
		const int score =
		    200 - distance - static_cast<int>(attitude) + randBoundsInclusive(rng, 0, 100);
		if (score > bestScore && !b->checkDestroyed())
		{
			best = b;
			bestScore = score;
		}
	}
	return best;
}

StateRef<Building> GameState::alienAttackTarget(const City &city, unsigned gate)
{
	if (gate < alienGateTargets.size() && alienGateTargets[gate])
	{
		return alienGateTargets[gate];
	}
	// Not scored (a game saved before the targets were saved, loaded while a wave's UFOs were
	// still in the gates): scored from where the gate is now
	if (gate >= city.portals.size())
	{
		return {};
	}
	const auto &position = city.portals[gate]->position;
	return scoreAlienAttackTarget(city, {(int)position.x, (int)position.y});
}

void GameState::queueBaseRaid(StateRef<Building> building, StateRef<Organisation> attacker)
{
	// One raid at a time: a later one replaces it. Started by the next minute's step
	queuedBaseRaidBuilding = building;
	queuedBaseRaidAttacker = attacker;
	queuedBaseRaidTicks = (gameTime.getTicks() / TICKS_PER_MINUTE + 1) * TICKS_PER_MINUTE;
}

// The original's all-out attack after the Control Chamber (doc/organisations-spec.md 10.1,
// `0x709D0`, `0x6D3F0`, `0x6DAA0`, `0x70AD0`)
bool GameState::allOutAttack(StateRef<City> invadedCity, StateRef<City> invadingCity,
                             StateRef<Organisation> invadingOrg)
{
	// Deal up to 20 UFOs round robin over the original's UFO types 1 to 9 (never the probe), each
	// type only while its count stays below the alien dimension's stock of it
	static constexpr int FIRST_TYPE = 1;
	static constexpr int TYPES = 9;
	std::map<int, StateRef<VehicleType>> types;
	for (auto &t : vehicle_types)
	{
		if (t.second->type == VehicleType::Type::UFO && t.second->aiTypeIndex >= FIRST_TYPE &&
		    t.second->aiTypeIndex < FIRST_TYPE + TYPES)
		{
			types[t.second->aiTypeIndex] = {this, t.first};
		}
	}
	std::map<int, int> stock;
	for (auto &v : vehicles)
	{
		if (v.second->owner == invadingOrg && v.second->city == invadingCity &&
		    !v.second->isDead() && v.second->type->type == VehicleType::Type::UFO)
		{
			stock[v.second->type->aiTypeIndex]++;
		}
	}
	std::map<int, int> dealt;
	int total = 0;
	int type = FIRST_TYPE;
	for (int round = 0; round < 20 && total < 20; round++)
	{
		bool found = false;
		for (int tries = 0; tries < TYPES && !found; tries++)
		{
			if (types.find(type) != types.end() && dealt[type] < stock[type])
			{
				dealt[type]++;
				total++;
				found = true;
			}
			type = type == FIRST_TYPE + TYPES - 1 ? FIRST_TYPE : type + 1;
		}
		if (!found)
		{
			break;
		}
	}
	// With fewer than 10 the attack is called off and a normal wave comes instead
	alienAllOutAttack = false;
	if (total < 10)
	{
		LogInfo("All-out alien attack called off: only {0} UFOs", total);
		return false;
	}

	// The UFOs come on top of the stock, which is not lowered
	LogInfo("All-out alien attack: {0} UFOs", total);
	for (auto &d : dealt)
	{
		for (int i = 0; i < d.second; i++)
		{
			auto invader = invadingCity->placeVehicle(*this, types[d.first], invadingOrg);
			invader->enterDimensionGate(*this);
			invader->city = invadedCity;
			invader->setMission(*this, VehicleMission::arriveFromDimensionGate(*this, *invader));
			// The largest UFOs drop the Overspawn instead half the time
			if (d.first == 9 && randBoundsInclusive(rng, 0, 100) > 50)
			{
				invader->setAIProfile(*this, VehicleAIProfile::UFO_OVERSPAWN);
				invader->addMission(*this, VehicleMission::overspawnDrop(*this, *invader), true);
			}
			else
			{
				invader->setAIProfile(*this, VehicleAIProfile::UFO_ALL_OUT_ATTACK);
				auto target = VehicleAI::alienTargetBuilding(*this, *invadedCity);
				if (target)
				{
					invader->addMission(
					    *this, VehicleMission::attackBuilding(*this, *invader, target), true);
				}
				else
				{
					invader->givingUp = true;
				}
			}
			// 20 legs, a flight radius of 50 around the city centre and the profile's retreat
			// threshold
			invader->legs = 20;
			invader->flightRadius = 50;
			invader->flightArea = 2;
		}
	}
	return true;
}

bool GameState::canTurbo() const
{
	// Fights between organisations that involve neither X-COM nor the aliens do not stop turbo:
	// with the original's AI, Megapol's fighters chase hostile gang vehicles all the time
	// (doc/vehicle-ai-spec.md section 4) and turbo would hardly ever be available otherwise
	auto concernsPlayer = [this](const StateRef<Organisation> &owner)
	{ return !owner || owner == this->getPlayer() || owner == this->getAliens(); };
	for (auto &p : this->current_city->projectiles)
	{
		if (!p->firerVehicle || concernsPlayer(p->firerVehicle->owner) ||
		    (p->trackedVehicle && concernsPlayer(p->trackedVehicle->owner)))
		{
			return false;
		}
	}
	for (auto &v : this->vehicles)
	{
		if (!v.second->isDead() && v.second->city == this->current_city &&
		    v.second->tileObject != nullptr)
		{
			if (v.second->type->aggressiveness > 0 &&
			    v.second->owner->isRelatedTo(this->getPlayer()) ==
			        Organisation::Relation::Hostile &&
			    !v.second->crashed)
			{
				return false;
			}
			for (auto &m : v.second->missions)
			{
				if (m.type == VehicleMission::MissionType::AttackVehicle &&
				    (concernsPlayer(v.second->owner) || !m.targetVehicle ||
				     concernsPlayer(m.targetVehicle->owner)))
				{
					return false;
				}
				if (m.type == VehicleMission::MissionType::AttackBuilding &&
				    (concernsPlayer(v.second->owner) || !m.targetBuilding ||
				     concernsPlayer(m.targetBuilding->owner)))
				{
					return false;
				}
			}
		}
	}
	return true;
}

void GameState::updateOrganisationBuildings()
{
	for (auto &o : organisations)
	{
		o.second->buildings.clear();
	}
	for (auto &c : cities)
	{
		for (auto &b : c.second->buildings)
		{
			b->owner->buildings.emplace_back(this, b.id);
		}
	}
}

/**
 * Immediately remove all dead objects.
 */
void OpenApoc::GameState::cleanUpDeathNote()
{
	// Any additional death notes should processed here.
	if (!vehiclesDeathNote.empty())
	{
		for (auto &name : this->vehiclesDeathNote)
		{
			vehicles.erase(name);

			// Remove vehicle from selection
			for (const auto &[cityId, city] : cities)
			{
				for (auto it = city->cityViewSelectedOwnedVehicles.begin();
				     it != city->cityViewSelectedOwnedVehicles.end();)
				{
					if (it->id == name)
					{
						it = city->cityViewSelectedOwnedVehicles.erase(it);
					}
					else
					{
						++it;
					}
				}
				for (auto it = city->cityViewSelectedOtherVehicles.begin();
				     it != city->cityViewSelectedOtherVehicles.end();)
				{
					if (it->id == name)
					{
						it = city->cityViewSelectedOtherVehicles.erase(it);
					}
					else
					{
						++it;
					}
				}
			}
		}
		vehiclesDeathNote.clear();
	}

	if (!agentsDeathNote.empty())
	{
		for (auto &name : this->agentsDeathNote)
		{
			agents.erase(name);

			// Remove from selection
			for (const auto &[cityId, city] : cities)
			{
				for (auto it = city->cityViewSelectedBios.begin();
				     it != city->cityViewSelectedBios.end();)
				{
					if (it->id == name)
					{
						it = city->cityViewSelectedBios.erase(it);
					}
					else
					{
						++it;
					}
				}
				for (auto it = city->cityViewSelectedPhysics.begin();
				     it != city->cityViewSelectedPhysics.end();)
				{
					if (it->id == name)
					{
						it = city->cityViewSelectedPhysics.erase(it);
					}
					else
					{
						++it;
					}
				}
				for (auto it = city->cityViewSelectedEngineers.begin();
				     it != city->cityViewSelectedEngineers.end();)
				{
					if (it->id == name)
					{
						it = city->cityViewSelectedEngineers.erase(it);
					}
					else
					{
						++it;
					}
				}
			}
		}
		agentsDeathNote.clear();
	}
}

void GameState::update(unsigned int ticks)
{
	if (this->current_battle)
	{
		this->current_battle->update(*this, ticks);
		gameTime.addTicks(ticks);
	}
	else
	{
		// Roll back to time before battle and stuff
		if (gameTimeBeforeBattle.getTicks() != 0)
		{
			updateAfterBattle();
		}

		current_city->update(*this, ticks);

		for (auto &o : this->organisations)
		{
			o.second->updateMissions(*this);
		}

		for (auto &v : this->vehicles)
		{
			if (v.second->city == current_city)
			{
				auto vehicleMission = v.second->missions;
				if (!vehicleMission.empty() &&
				    vehicleMission.back().type == VehicleMission::MissionType::AttackVehicle &&
				    (vehicleMission.back().targetVehicle == nullptr ||
				     vehicleMission.back().targetVehicle->city != current_city))
				{
					v.second->clearMissions(*this);
					v.second->addMission(*this, VehicleMission::gotoBuilding(
					                                *this, *v.second, v.second->homeBuilding));
				}
				v.second->update(*this, ticks);
			}
		}

		for (auto &a : this->agents)
		{
			if (a.second->city == current_city)
			{
				a.second->update(*this, ticks);
			}
		}

		cleanUpDeathNote();

		gameTime.addTicks(ticks);

		// The original runs the human city's periodic steps only while the human city is the
		// current one; the time spent in the alien dimension is not the human city's
		// (doc/game-sequence-spec.md 4, setCityClock)
		const bool inHumanCity = current_city.id == "CITYMAP_HUMAN";
		if (inHumanCity && gameTime.getTicks() > nextInvasion)
		{
			invasion();
		}
		// A queued raid on an X-COM base starts at the next minute (`0x9A420`)
		if (inHumanCity && queuedBaseRaidBuilding && gameTime.getTicks() >= queuedBaseRaidTicks)
		{
			auto building = queuedBaseRaidBuilding;
			queuedBaseRaidBuilding.clear();
			if (building->base)
			{
				building->base->startDefence(*this, queuedBaseRaidAttacker);
			}
			queuedBaseRaidAttacker.clear();
		}
		if (gameTime.secondPassed())
		{
			this->updateEndOfSecond();
		}
		if (gameTime.fiveMinutesPassed() && inHumanCity)
		{
			this->updateEndOfFiveMinutes();
		}
		if (gameTime.hourPassed() && inHumanCity)
		{
			this->updateEndOfHour();
		}
		if (gameTime.dayPassed() && inHumanCity)
		{
			this->updateEndOfDay();
		}
		if (gameTime.weekPassed() && inHumanCity)
		{
			this->updateEndOfWeek();
		}
		gameTime.clearFlags();

		// Call again in case any of periodic updates added items to death note list
		// TBD: unify mark-and-sweep StateObject into singe system
		cleanUpDeathNote();
	}
}

void GameState::updateEndOfSecond()
{
	for (auto &b : current_city->buildings)
	{
		b->updateCargo(*this);
	}
	for (auto &v : vehicles)
	{
		if (v.second->city == current_city)
		{
			v.second->updateEachSecond(*this);
		}
	}
	for (auto &a : this->agents)
	{
		if (a.second->city == current_city)
		{
			a.second->updateEachSecond(*this);
		}
	}
}

void GameState::updateEndOfFiveMinutes()
{
	updateTakeOverCheck();
	if (gameTime.getMinutes() % 30 == 0)
	{
		updateAgentFacilities();
	}

	// X-COM craft out in the current city burn fuel (city-rules-spec.md 1)
	for (auto &v : vehicles)
	{
		if (v.second->city == current_city)
		{
			v.second->burnFuel(*this);
		}
	}

	for (auto &b : current_city->buildings)
	{
		if (!b->base || b->owner != getPlayer())
		{
			continue;
		}

		auto base = b->base;
		for (auto it = b->currentVehicles.begin(); it != b->currentVehicles.end();)
		{
			auto v = *it;
			if (this->vehicles.find(v.id) == this->vehicles.end())
			{
				LogWarning("{0} not found, but removal was successful..", v.id);
				v.clear();
				it = b->currentVehicles.erase(it);
				continue;
			}

			for (auto &e : v->equipment)
			{
				// We only can reload VehicleWeapon and VehicleEngine(?)
				if (e->type->type != EquipmentSlotType::VehicleWeapon &&
				    e->type->type != EquipmentSlotType::VehicleEngine) //  e->type->max_ammo == 0
				{
					continue;
				}
				// Only show events for vehicles owned by current player
				if (v->owner->name == getPlayer()->name)
				{
					if (e->type->type == EquipmentSlotType::VehicleEngine)
					{
						e->refuel(*this, base);
						continue;
					}
					if (e->reload(*this, base))
					{
						switch (e->type->type)
						{
							case EquipmentSlotType::VehicleEngine:
								fw().pushEvent(
								    new GameVehicleEvent(GameEventType::VehicleRefuelled, v));
								break;
							case EquipmentSlotType::VehicleWeapon:
								fw().pushEvent(
								    new GameVehicleEvent(GameEventType::VehicleRearmed, v));
								break;
							default:
								LogInfo("Implement the remaining messages for vehicle rearmed / "
								        "reloaded / refueled / whatever");
								break;
						}
					}
				}
			}

			++it;
		}
	}

	updateAgentRearm();
	updateAlienDetection();
}

void GameState::updateAgentRearm()
{
	// The original tops up X-COM agents' clips from their base's stores every 5 minutes, and says
	// so once per base (doc/game-sequence-spec.md 6)
	std::set<UString> rearmedBases;
	for (auto &[id, agent] : agents)
	{
		if (agent->owner != player || !agent->currentBuilding || !agent->currentBuilding->base)
		{
			continue;
		}
		auto base = agent->currentBuilding->base;
		for (auto &item : agent->equipment)
		{
			StateRef<AEquipmentType> ammoType;
			if (item->type->type == AEquipmentType::Type::Ammo)
			{
				ammoType = item->type;
			}
			else if (item->type->type == AEquipmentType::Type::Weapon)
			{
				if (item->payloadType)
				{
					ammoType = item->payloadType;
				}
				else
				{
					for (auto it = item->type->ammo_types.rbegin();
					     it != item->type->ammo_types.rend(); ++it)
					{
						if (base->inventoryAgentEquipment[it->id] > 0)
						{
							ammoType = *it;
							break;
						}
					}
				}
			}
			if (!ammoType || item->ammo >= ammoType->max_ammo)
			{
				continue;
			}
			// The clip's rounds go back to the stores, and it takes as many as it holds
			auto &stored = base->inventoryAgentEquipment[ammoType.id];
			const int before = item->ammo;
			stored += before;
			const int after = std::min<int>(stored, ammoType->max_ammo);
			stored -= after;
			item->ammo = after;
			if (after > before)
			{
				if (item->type->type == AEquipmentType::Type::Weapon)
				{
					item->payloadType = ammoType;
				}
				rearmedBases.insert(base.id);
			}
		}
	}
	for (const auto &baseId : rearmedBases)
	{
		fw().pushEvent(new GameBaseEvent(GameEventType::AgentRearmed, {this, baseId}));
	}
}

void GameState::updateTakeOverCheck()
{
	// The original game (doc/first-infestation-spec.md section 8) checks one slot of a 2..61 cycle
	// every 5 minutes, only in the human city. Slots 2..26 are these organisations, in this order,
	// so each is checked once every 5 hours.
	static const std::vector<UString> slotOrganisations = {
	    "ORG_GOVERNMENT",    "ORG_MEGAPOL",          "ORG_CULT_OF_SIRIUS",  "ORG_MARSEC",
	    "ORG_SUPERDYNAMICS", "ORG_GENERAL_METRO",    "ORG_CYBERWEB",        "ORG_TRANSTELLAR",
	    "ORG_SOLMINE",       "ORG_SENSOVISION",      "ORG_LIFETREE",        "ORG_NUTRIVEND",
	    "ORG_EVONET",        "ORG_SANCTUARY_CLINIC", "ORG_NANOTECH",        "ORG_ENERGEN",
	    "ORG_SYNTHEMESH",    "ORG_GRAVBALL_LEAGUE",  "ORG_PSYKE",           "ORG_DIABLO",
	    "ORG_OSIRON",        "ORG_S_E_L_F_",         "ORG_MUTANT_ALLIANCE", "ORG_EXTROPIANS",
	    "ORG_TECHNOCRATS"};
	if (current_city != StateRef<City>{this, "CITYMAP_HUMAN"})
	{
		return;
	}
	if (takeOverCheckSlot < FIRST_TAKEOVER_SLOT || takeOverCheckSlot > LAST_TAKEOVER_SLOT)
	{
		takeOverCheckSlot = FIRST_TAKEOVER_SLOT;
	}
	const unsigned index = takeOverCheckSlot - FIRST_TAKEOVER_SLOT;
	takeOverCheckSlot =
	    takeOverCheckSlot == LAST_TAKEOVER_SLOT ? FIRST_TAKEOVER_SLOT : takeOverCheckSlot + 1;
	if (index >= slotOrganisations.size())
	{
		return;
	}
	auto it = organisations.find(slotOrganisations[index]);
	if (it != organisations.end() && !it->second->takenOver)
	{
		it->second->takeOver(*this);
	}
}

void GameState::updateAlienDetection()
{
	// The original game's detection (doc/first-infestation-spec.md section 9): only in the human
	// city, the next buildings in turn, stopping after a detection
	StateRef<City> humanCity{this, "CITYMAP_HUMAN"};
	if (current_city != humanCity || humanCity->buildings.empty())
	{
		return;
	}
	for (auto &b : humanCity->buildings)
	{
		b->countDownDetectionTimeOut(TICKS_PER_MINUTE * 5);
	}
	auto &buildings = humanCity->buildings;
	for (int i = 0; i < BUILDINGS_PER_DETECTION_RUN; i++)
	{
		if (detectionCursor >= buildings.size())
		{
			detectionCursor = 0;
		}
		auto &b = buildings[detectionCursor++];
		if (b->ticksDetectionTimeOut > 0)
		{
			continue;
		}
		if (b->detect(*this))
		{
			break;
		}
	}
}

void GameState::updateAgentFacilities()
{
	// The original adds healing and training progress every half hour to X-COM staff at their home
	// base: a full share is 10, shared among the occupants by each facility's capacity, and it is
	// added twice (doc/game-sequence-spec.md 5)
	struct Occupants
	{
		int medical = 0;
		int physical = 0;
		int psi = 0;
	};
	std::map<UString, Occupants> occupants;
	for (auto &[id, agent] : agents)
	{
		if (agent->owner != player)
		{
			continue;
		}
		auto base = agent->getHomeBaseIfThere();
		if (!base)
		{
			continue;
		}
		auto &count = occupants[base.id];
		if (agent->isWounded())
		{
			count.medical++;
		}
		else if (agent->trainingAssignment == TrainingAssignment::Physical)
		{
			count.physical++;
		}
		else if (agent->trainingAssignment == TrainingAssignment::Psi)
		{
			count.psi++;
		}
	}
	const float growth = config().getFloat("OpenApoc.Cheat.StatGrowthMultiplier");
	auto share = [](int capacity, int occupants)
	{ return occupants > 0 ? std::min(10, 10 * capacity / occupants) : 0; };
	for (auto &[id, agent] : agents)
	{
		if (agent->owner != player)
		{
			continue;
		}
		auto base = agent->getHomeBaseIfThere();
		if (!base)
		{
			continue;
		}
		const auto &count = occupants[base.id];
		if (agent->isWounded())
		{
			agent->healingProgress +=
			    2 * share(base->getCapacityTotal(FacilityType::Capacity::Medical), count.medical);
		}
		else if (agent->trainingAssignment == TrainingAssignment::Physical)
		{
			agent->physicalTrainingProgress += static_cast<int>(
			    2 *
			    share(base->getCapacityTotal(FacilityType::Capacity::Training), count.physical) *
			    growth);
		}
		else if (agent->trainingAssignment == TrainingAssignment::Psi)
		{
			agent->psiTrainingProgress += static_cast<int>(
			    2 * share(base->getCapacityTotal(FacilityType::Capacity::Psi), count.psi) * growth);
		}
	}
}

void GameState::updateDiplomacyCheck()
{
	// The original checks one organisation an hour, in turn: when its attitude to X-COM has
	// fallen by more than 15 since its last check, it may ask for compensation; then the check
	// remembers the attitude (doc/organisations-spec.md 3.1)
	std::vector<StateRef<Organisation>> checked;
	for (auto &[id, org] : organisations)
	{
		if (id != civilian.id)
		{
			checked.emplace_back(this, id);
		}
	}
	if (checked.empty())
	{
		return;
	}
	diplomacyCheckIndex %= checked.size();
	auto org = checked[diplomacyCheckIndex++];
	if (org == player)
	{
		return;
	}
	const float relation = org->getRelationTo(player);
	const float lastCheck = org->long_term_relations[player];
	if (org->initiatesDiplomacy && !org->takenOver && lastCheck - relation > 15 && relation < 25 &&
	    randBoundsInclusive(rng, 0, 100) > (difficulty + 1) * 10)
	{
		fw().pushEvent(new GameOrganisationEvent(GameEventType::OrganisationRequestBribe, org));
	}
	org->long_term_relations[player] = relation;
}

void GameState::updateEndOfHour()
{
	updateDiplomacyCheck();
	for (auto &o : this->organisations)
	{
		o.second->purchaseVehicles(*this);
	}
	updatePoliceReplacement();
	for (auto &lab : this->research.labs)
	{
		Lab::update(TICKS_PER_HOUR, {this, lab.second}, shared_from_this());
	}
	for (auto &c : this->cities)
	{
		c.second->hourlyLoop(*this);
	}
	for (auto &o : this->organisations)
	{
		o.second->updateInfiltration(*this);
	}
}

void GameState::updateEndOfDay()
{
	for (auto &b : this->player_bases)
	{
		for (auto &f : b.second->facilities)
		{
			if (f->buildTime > 0)
			{
				f->buildTime--;
				if (f->buildTime == 0)
				{
					fw().pushEvent(
					    new GameFacilityEvent(GameEventType::FacilityCompleted, b.second, f));
				}
			}
		}
	}
	for (auto &o : this->organisations)
	{
		o.second->updateVehicleAgentPark(*this);
		o.second->updateDailyInfiltrationHistory();
		if (o.second->initiatesDiplomacy)
		{
			o.second->setRaidMissions(*this, current_city);
		}
	}
	updateApplicants();
	for (auto &a : this->agents)
	{
		a.second->updateDaily(*this);
	}
	for (auto &c : this->cities)
	{
		c.second->dailyLoop(*this);
	}

	// The score screen shows every day; on Mondays it comes after the weekly screens, which are
	// raised later and so open on top of it
	fw().pushEvent(new GameEvent(GameEventType::DailyReport));
}

// Spawns alien reinforcements in CITYMAP_ALIEN based on the weekly UFO_GROWTH_<week> list,
// capped by UFO_GROWTH_LIMIT minus the alien fleet already present.
void GameState::updateUfoGrowth()
{
	// The original makes no more UFOs once X-COM has won the Control Chamber (its "won" topic is
	// open); no other alien building matters (doc/first-infestation-spec.md 2)
	{
		StateRef<City> alienCity = {this, "CITYMAP_ALIEN"};
		for (auto &b : alienCity->buildings)
		{
			if (b->function.id != "BUILDINGFUNCTION_CONTROL_CHAMBER")
			{
				continue;
			}
			for (auto &topic : b->researchUnlock)
			{
				if (topic->isComplete())
				{
					return;
				}
			}
		}
	}

	const int week = static_cast<int>(this->gameTime.getWeek());

	// TODO: Make this query the UFOGrowth::week value?
	auto growthIt = this->ufo_growth_lists.find(format("UFO_GROWTH_{0}", week));
	if (growthIt == this->ufo_growth_lists.end())
	{
		growthIt = this->ufo_growth_lists.find("UFO_GROWTH_DEFAULT");
	}
	if (growthIt == this->ufo_growth_lists.end())
	{
		LogWarning("No valid UFO growth lists found");
		return;
	}
	const auto &growth = growthIt->second;

	const auto limitIt = this->ufo_growth_lists.find("UFO_GROWTH_LIMIT");
	if (limitIt == this->ufo_growth_lists.end())
	{
		return;
	}
	const auto &limit = limitIt->second;

	StateRef<City> alienCity = {this, "CITYMAP_ALIEN"};
	if (!alienCity)
	{
		LogError("updateUfoGrowth: CITYMAP_ALIEN not found");
		return;
	}
	StateRef<Organisation> alienOrg = {this, "ORG_ALIEN"};

	// Start with the per-type cap from UFO_GROWTH_LIMIT, then subtract the alien fleet
	// already present in CITYMAP_ALIEN to get the remaining spawn allowance.
	std::map<UString, int> vehicleAllowance;
	for (const auto &entry : limit->vehicleTypeList)
	{
		vehicleAllowance[entry.first] += entry.second;
	}
	for (const auto &vp : this->vehicles)
	{
		const auto &v = vp.second;
		if (v->owner == alienOrg && v->city == alienCity)
		{
			vehicleAllowance[v->type.id] -= 1;
		}
	}

	for (const auto &entry : growth->vehicleTypeList)
	{
		const UString &vtId = entry.first;
		const int requested = entry.second;

		if (this->vehicle_types.find(vtId) == this->vehicle_types.end())
		{
			continue;
		}
		const int toAdd = std::min(requested, vehicleAllowance[vtId]);
		if (toAdd <= 0)
		{
			continue;
		}

		StateRef<VehicleType> vt = {this, vtId};
		for (int i = 0; i < toAdd; i++)
		{
			const Vec3<float> pos = {
			    static_cast<float>(randBoundsExclusive(rng, 20, 120)),
			    static_cast<float>(randBoundsExclusive(rng, 20, 120)),
			    static_cast<float>(alienCity->size.z - 1),
			};
			auto v = alienCity->placeVehicle(*this, vt, alienOrg, pos, 0.0f);
			// The alien dimension's defenders (doc/vehicle-ai-spec.md section 1)
			v->setAIProfile(*this, VehicleAIProfile::ORGANISATION_FIGHTER);
		}
	}
}

// Runs the weekly market simulation across vehicle_types, vehicle_equipment, vehicle_ammo
// and agent_equipment, updating stock and price per item via EconomyInfo::update.
void GameState::updateItemMarket()
{
	for (auto &entry : economy)
	{
		entry.second.update(*this);
	}
}

std::vector<UString> GameState::getMarketAnnouncement()
{
	// The original lists the agent equipment (bar clips), vehicle equipment and vehicles that come
	// on the market this week; vehicle ammunition is never announced
	// (doc/organisations-spec.md 9)
	std::vector<UString> items;
	const int week = static_cast<int>(gameTime.getWeek());
	auto announced = [&](const UString &id)
	{
		auto it = economy.find(id);
		return it != economy.end() && it->second.weekAvailable == week && it->second.maxStock > 0 &&
		       it->second.minStock <= it->second.maxStock;
	};
	for (auto &[id, item] : agent_equipment)
	{
		if (item->type != AEquipmentType::Type::Ammo && announced(id))
		{
			items.push_back(format("{0} ({1})", item->name, item->manufacturer->name));
		}
	}
	for (auto &[id, item] : vehicle_equipment)
	{
		if (announced(id))
		{
			items.push_back(format("{0} ({1})", item->name, item->manufacturer->name));
		}
	}
	for (auto &[id, item] : vehicle_types)
	{
		if (announced(id))
		{
			items.push_back(format("{0} ({1})", item->name, item->manufacturer->name));
		}
	}
	return items;
}

void GameState::updateEndOfWeek()
{
	updateOrgFinances();

	updateUfoGrowth();
	updateItemMarket();
	auto announcement = getMarketAnnouncement();
	if (!announcement.empty())
	{
		auto event = new GameMarketEvent();
		event->items = announcement;
		fw().pushEvent(event);
	}

	weeklyPlayerUpdate();
	// Bad debts end the game after the weekly overheads (doc/game-sequence-spec.md 9). The event
	// goes first so that its screen sits under the weekly screens and shows after them.
	if (hasBadDebts())
	{
		fw().pushEvent(new GameEvent(GameEventType::GameLostBadDebts));
	}
	fw().pushEvent(new GameEvent(GameEventType::WeeklyReport));

	int maxOrgTechLevel = 1;
	for (auto &es : equipment_sets)
	{
		if (es.second->type == EquipmentSet::Type::Human)
		{
			maxOrgTechLevel = std::max(maxOrgTechLevel, es.second->min_score);
		}
	}
	for (auto &[id, org] : organisations)
	{
		if (id != player.id && id != aliens.id && id != civilian.id)
		{
			org->tech_level = std::min(org->tech_level + 1, maxOrgTechLevel);
		}
	}

	for (auto &c : this->cities)
	{
		c.second->weeklyLoop(*this);
	}

	// After the assessment, the week's score starts again (its values are already in the
	// totals)
	weekScore.reset();
}

void GameState::weeklyPlayerUpdate()
{
	// This week's grant, paid by the government at the last assessment
	// (doc/game-sequence-spec.md 5.1)
	const int grant = player->income;
	player->balance += grant;

	// Assessment of next week's grant
	if (!fundingTerminated)
	{
		previousWeekIncome = grant;
		const int totalBeforeThisWeek = totalScore.getTotal() - weekScore.getTotal();
		if (government->isRelatedTo(player) == Organisation::Relation::Hostile ||
		    totalBeforeThisWeek < -2400)
		{
			// Funding stops for good, and this week's grant is taken back
			fundingTerminated = true;
			player->balance -= grant;
			player->income = 0;
			fundingAdjustment = 0;
			fundingCut = false;
		}
		else
		{
			const int modifier = calculateFundingModifier();
			fundingAdjustment = (modifier == 0) ? 0 : grant / modifier;
			int newGrant = grant + fundingAdjustment;

			// The government pays at most half its balance
			const int availableGovFunds = government->balance / 2;
			fundingCut = newGrant > availableGovFunds;
			if (fundingCut)
			{
				newGrant = std::max(availableGovFunds, 0);
			}
			if (availableGovFunds <= 0)
			{
				fundingAdjustment = 0;
			}
			government->balance -= newGrant;
			player->income = newGrant;
		}
	}

	// Player overheads: salary and base upkeep
	int totalSalary = 0;
	for (const auto &a : agents)
	{
		if (a.second->owner == player)
		{
			auto it = agent_salary.find(a.second->type->role);
			if (it != agent_salary.end())
			{
				totalSalary += it->second;
			}
		}
	}

	int basesCosts = 0;
	for (const auto &b : player_bases)
	{
		for (const auto &f : b.second->facilities)
		{
			// Facilities under construction cost nothing (doc/game-sequence-spec.md 5.2)
			if (f->buildTime == 0)
			{
				basesCosts += f->type->weeklyCost;
			}
		}
	}
	player->balance = player->balance - totalSalary - basesCosts;
}

// Recalculates AI organization and civilian finances, updating budgets and salaries
void GameState::updateOrgFinances()
{
	// TODO: remove hardcoded references
	auto humanCity = cities["CITYMAP_HUMAN"];

	humanCity->populationWorking = 0;
	// Game resets only Government income, it's not right logically but will keep it to match OG
	government->income = 0;

	// Step 1. Everybody gets paid according to the current rates
	int totalCivilianIncome = 0;
	for (auto &[id, org] : organisations)
	{
		if (id != player.id && id != aliens.id)
		{
			for (auto &b : org->buildings)
			{
				// validate the original data
				if (b->currentWage < 0)
					b->currentWage = 0;

				org->income += b->calculateIncome();
				humanCity->populationWorking += b->currentWorkforce;
				totalCivilianIncome += b->currentWage * b->currentWorkforce;
			}
			org->balance += org->income;
		}
	}
	humanCity->averageWage =
	    (humanCity->populationWorking) ? totalCivilianIncome / humanCity->populationWorking : 1;

	// Step 2. Government additionally gets 10% of civilian income as taxes
	government->balance += totalCivilianIncome / 10;

	// Step 3. Calculate civilians leaving work because of the low wage
	const int minimumWage = std::max(humanCity->averageWage, 30);
	for (auto &b : humanCity->buildings)
	{
		if (b->currentWage < minimumWage)
		{
			const int satisfiedWorkers = b->currentWorkforce * b->currentWage / minimumWage;
			const int workersLeaving = b->currentWorkforce - satisfiedWorkers;
			b->currentWorkforce = satisfiedWorkers;
			humanCity->populationWorking -= workersLeaving;
			humanCity->populationUnemployed += workersLeaving;
		}
	}

	// Step 4. Civilians will try to apply for a new job (up to 5 times)
	// Workforce initially expect 20% higher wages to be re-hired, but will reduce demands
	int expectedWage = humanCity->averageWage * 12 / 10;
	const int defaultSalary = humanCity->civilianSalary;
	for (int attempt = 0; attempt < 5; ++attempt)
	{
		// Check if there's still civilians without work
		if (humanCity->populationUnemployed <= 0)
			break;

		for (auto &b : humanCity->buildings)
		{
			if (b->currentWage > expectedWage)
			{
				int workersJoining = humanCity->populationUnemployed;
				if (b->currentWage < defaultSalary * 30 / 100)
				{
					workersJoining = 0;
				}
				else if (b->currentWage < defaultSalary * 75 / 100)
				{
					// std::min so we can't overflow here
					workersJoining = workersJoining * std::min(b->currentWage, 100) / 100;
					// fall-through was intended
					if (b->currentWage < defaultSalary * 60 / 100)
						workersJoining /= 10;
					if (b->currentWage < defaultSalary * 45 / 100)
						workersJoining /= 20;
				}

				// make sure there's room for everybody
				workersJoining =
				    std::min(workersJoining, b->maximumWorkforce - b->currentWorkforce);

				if (workersJoining)
				{
					b->currentWorkforce += workersJoining;
					humanCity->populationWorking += workersJoining;
					humanCity->populationUnemployed -= workersJoining;
				}
			}
		}
		// Reduce demands by 10%
		expectedWage -= humanCity->averageWage / 10;
	}

	// Step 5. Adjust the building wages to attract new workers
	for (auto &b : humanCity->buildings)
	{
		// Skip calculations if building has no space for workers (e.g. destroyed)
		if (b->maximumWorkforce == 0)
		{
			continue;
		}

		const int maximum = b->maximumWorkforce;
		const int current = b->currentWorkforce;
		const int profitabilityLimit = b->incomePerCapita - b->maintenanceCosts / maximum;
		double wage = b->currentWage;

		if (current < maximum * 60 / 100)
		{
			// severely understaffed, biggest salary bump
			wage *= 1.2;
		}
		else if (current < maximum * 80 / 100)
		{
			wage *= 1.1;
		}
		else if (current < maximum * 90 / 100)
		{
			wage *= 1.05;
		}
		else if (current == maximum)
		{
			// if we're at 100% capacity reduce the salary
			wage *= 0.95;
		}

		// make sure we're not losing money
		b->currentWage = (wage < profitabilityLimit) ? wage : profitabilityLimit;
	}
}

bool GameState::hasBadDebts() const { return player->balance < BAD_DEBTS_LIMIT; }

void GameState::setCityClock(bool toAlienDimension, bool dayEnded)
{
	uint64_t dayStart = gameTime.getTicks() / TICKS_PER_DAY * TICKS_PER_DAY;
	if (toAlienDimension)
	{
		// Entered at midnight: the alien dimension starts at a random time of the new date
		gameTime = GameTime(dayStart + randBoundsInclusive(rng, 0, 11) * TICKS_PER_HOUR +
		                    randBoundsInclusive(rng, 0, 59) * TICKS_PER_MINUTE +
		                    randBoundsInclusive(rng, 0, 59) * TICKS_PER_SECOND);
		return;
	}
	// Back to the human city at the start of the date the alien dimension played, whether it
	// played to midnight or ended early
	if (dayEnded && dayStart >= TICKS_PER_DAY)
	{
		dayStart -= TICKS_PER_DAY;
	}
	gameTime = GameTime(dayStart);
	for (auto &v : vehicles)
	{
		v.second->ticksAutoActionAvailable =
		    std::min(v.second->ticksAutoActionAvailable, gameTime.getTicks());
	}
}

int GameState::calculateFundingModifier() const
{
	// The tier of the furthest threshold the week's score passes: a threshold of 0 or below is
	// passed by a lower score (-2400 uses -1600), a positive one by a higher score (10000 uses
	// 6400). The rules are not sorted, so compare distances instead of taking the last match
	// (doc/game-sequence-spec.md section 5.1).
	int fundingModifier = 0;
	int furthestThreshold = -1;
	const int totalRating = weekScore.getTotal();
	for (const auto &[scoreThreshold, modifier] : weekly_rating_rules)
	{
		const bool passed =
		    (scoreThreshold <= 0) ? totalRating < scoreThreshold : totalRating > scoreThreshold;
		if (passed && std::abs(scoreThreshold) > furthestThreshold)
		{
			furthestThreshold = std::abs(scoreThreshold);
			fundingModifier = modifier;
		}
	}
	return fundingModifier;
}

void GameState::updateTurbo()
{
	if (!this->canTurbo())
	{
		LogError("Called when canTurbo() is false");
	}
	// At the top speed vehicles on their way to a building in the human city arrive at once,
	// whoever owns them: road vehicles always, flyers when the building has a standing pad
	// (doc/city-rules-spec.md 10)
	if (current_city.id == "CITYMAP_HUMAN")
	{
		for (auto &pair : vehicles)
		{
			auto &v = pair.second;
			if (v->city != current_city || !v->tileObject || v->currentBuilding || v->isDead() ||
			    v->crashed || v->falling || v->sliding || v->carriedByVehicle)
			{
				continue;
			}
			// The building order, behind only the steps it is made of
			auto order = v->missions.begin();
			while (order != v->missions.end() &&
			       (order->type == VehicleMission::MissionType::GotoLocation ||
			        order->type == VehicleMission::MissionType::TakeOff ||
			        order->type == VehicleMission::MissionType::Land ||
			        order->type == VehicleMission::MissionType::Snooze ||
			        order->type == VehicleMission::MissionType::RestartNextMission))
			{
				++order;
			}
			if (order == v->missions.end() ||
			    (order->type != VehicleMission::MissionType::GotoBuilding &&
			     order->type != VehicleMission::MissionType::InvestigateBuilding) ||
			    !order->targetBuilding || order->targetBuilding->city != current_city)
			{
				continue;
			}
			auto target = order->targetBuilding;
			if (!v->type->isGround() && !target->hasIntactLandingPad())
			{
				continue;
			}
			v->missions.erase(v->missions.begin(), order);
			v->enterBuilding(*this, target);
			v->popFinishedMissions(*this);
		}
	}
	// At the top speed people walking or waiting in the human city arrive at once, stuck ones too
	// (doc/city-rules-spec.md 10)
	if (current_city.id == "CITYMAP_HUMAN")
	{
		for (auto &pair : agents)
		{
			auto &a = pair.second;
			if (a->city != current_city || a->currentVehicle || a->isDead() || a->missions.empty())
			{
				continue;
			}
			auto &m = a->missions.front();
			if ((m.type != AgentMission::MissionType::GotoBuilding &&
			     m.type != AgentMission::MissionType::InvestigateBuilding &&
			     m.type != AgentMission::MissionType::AwaitPickup) ||
			    !m.targetBuilding || m.targetBuilding == a->currentBuilding)
			{
				continue;
			}
			a->enterBuilding(*this, m.targetBuilding);
			a->popFinishedMissions(*this);
		}
	}
	unsigned ticksToUpdate = TURBO_TICKS;
	// Turbo always re-aligns to TURBO_TICKS (5 minutes)
	unsigned int align = this->gameTime.getTicks() % TURBO_TICKS;
	if (align != 0)
	{
		ticksToUpdate -= align;
	}
	this->update(ticksToUpdate);
	this->updateAfterTurbo();
}

void GameState::updateAfterTurbo()
{
	for (auto &v : this->vehicles)
	{
		if (v.second->city != current_city)
		{
			continue;
		}
		if (v.second->type->aggressiveness > 0)
		{
			continue;
		}
		v.second->update(*this, randBoundsExclusive(rng, (unsigned)0, 20 * TICKS_PER_SECOND));
	}
}

void GameState::updateBeforeBattle()
{
	// Save time to roll back to
	gameTimeBeforeBattle = GameTime(gameTime.getTicks());
	// Some useless event just to know if something was reported
	eventFromBattle = GameEventType::None;
}

void GameState::updateAfterBattle()
{
	gameTime = GameTime(gameTimeBeforeBattle.getTicks());
	gameTimeBeforeBattle = GameTime(0);

	switch (eventFromBattle)
	{
		case GameEventType::MissionCompletedBuildingAlien:
		{
			fw().pushEvent(new GameEvent(eventFromBattle));
			break;
		}
		case GameEventType::MissionCompletedBuildingNormal:
		{
			fw().pushEvent(new GameBuildingEvent(eventFromBattle, missionLocationBattleBuilding));
			break;
		}
		case GameEventType::MissionCompletedBase:
		{
			fw().pushEvent(new GameBaseEvent(eventFromBattle, missionLocationBattleBuilding->base));
			break;
		}
		case GameEventType::BaseDestroyed:
		{
			auto building = missionLocationBattleBuilding;
			fw().pushEvent(new GameSomethingDiedEvent(eventFromBattle, eventFromBattleText,
			                                          "bySomeone", building->crewQuarters));
			break;
		}
		case GameEventType::MissionCompletedBuildingRaid:
		{
			fw().pushEvent(new GameBuildingEvent(eventFromBattle, missionLocationBattleBuilding));
			break;
		}
		case GameEventType::MissionCompletedVehicle:
		case GameEventType::GameWon:
		case GameEventType::GameLost:
		{
			fw().pushEvent(new GameEvent(eventFromBattle));
			break;
		}
		default:
			break;
	}
}

std::vector<EventMessage> GameState::logEvent(GameEvent *ev)
{
	Vec3<int> location = EventMessage::NO_LOCATION;
	UString vehicle;
	if (GameVehicleEvent *gve = dynamic_cast<GameVehicleEvent *>(ev))
	{
		location = gve->vehicle->position;
		vehicle = gve->vehicle.id;
	}
	else if (GameBuildingEvent *gve = dynamic_cast<GameBuildingEvent *>(ev))
	{
		location = {gve->building->bounds.p0.x, gve->building->bounds.p0.y, 1};
	}
	else if (GameAgentEvent *gae = dynamic_cast<GameAgentEvent *>(ev))
	{
		if (gae->agent->unit)
		{
			location = gae->agent->unit->position;
		}
		else
		{
			location = gae->agent->position;
		}
	}
	else if (GameBaseEvent *gbe = dynamic_cast<GameBaseEvent *>(ev))
	{
		location =
		    Vec3<int>(gbe->base->building->bounds.p0.x + gbe->base->building->bounds.p1.x,
		              gbe->base->building->bounds.p0.y + gbe->base->building->bounds.p1.y, 1) /
		    2;
	}
	else if (GameSomethingDiedEvent *gsde = dynamic_cast<GameSomethingDiedEvent *>(ev))
	{
		location = gsde->location;
	}
	// TODO: Other event types
	return logMessage(ev->message(), location, vehicle);
}

std::vector<EventMessage> GameState::logMessage(const UString &text, Vec3<int> location,
                                                const UString &vehicle)
{
	std::vector<EventMessage> added;
	for (const auto &line : EventMessage::split(text))
	{
		while (messages.size() >= MAX_MESSAGES)
		{
			messages.pop_front();
		}
		EventMessage message{gameTime, line, location};
		message.city = current_city.id;
		message.vehicle = vehicle;
		message.id = ++lastMessageId;
		messages.push_back(message);
		added.push_back(message);
	}
	return added;
}

uint64_t getNextObjectID(GameState &state, const UString &objectPrefix)
{
	std::lock_guard<std::mutex> l(state.objectIdCountLock);
	return state.objectIdCount[objectPrefix]++;
}

int GameScore::getTotal() const
{
	return tacticalMissions + researchCompleted + alienIncidents + craftShotDownUFO +
	       craftShotDownXCom + incursions + cityDamage + alienBuildingsDestroyed;
}

void GameScore::reset()
{
	tacticalMissions = 0;
	researchCompleted = 0;
	alienIncidents = 0;
	craftShotDownUFO = 0;
	craftShotDownXCom = 0;
	incursions = 0;
	cityDamage = 0;
	alienBuildingsDestroyed = 0;
}

void GameState::loadMods()
{
	auto mods = split(Options::modList.get(), ":");
	for (const auto &modString : mods)
	{
		LogWarning("loading mod \"{0}\"", modString);
		auto modPath = Options::modPath.get() + "/" + modString;
		auto _modInfo = ModInfo::getInfo(modPath);
		if (!_modInfo)
		{
			LogError("Failed to load ModInfo for mod \"{0}\"", modString);
			continue;
		}
		const auto &modInfo = *_modInfo;
		LogInfo("Loaded modinfo for mod ID \"{0}\"", modInfo.getID());
		if (modInfo.getStatePath() != "")
		{
			auto modStatePath = modPath + "/" + modInfo.getStatePath();
			LogInfo("Loading mod gamestate \"{0}\"", modStatePath);

			if (!this->loadGame(modStatePath))
			{
				LogError("Failed to load mod ID \"{0}\"", modInfo.getID());
			}
		}

		const auto &difficultySubmods = modInfo.getDifficultySubmods();
		const auto difficultySubmodIt = difficultySubmods.find(this->difficulty);
		if (difficultySubmodIt != difficultySubmods.end())
		{
			const auto &difficultySubmodPath = difficultySubmodIt->second;
			LogInfo("Loading difficulty-{0} submod \"{1}\" for mod \"{2}\"", this->difficulty,
			        difficultySubmodPath, modInfo.getID());
			if (!this->appendGameState(difficultySubmodPath))
			{
				LogError("Failed to load difficulty-{0} submod \"{1}\" for mod \"{2}\"",
				         this->difficulty, difficultySubmodPath, modInfo.getID());
			}
		}
	}
}

bool GameState::appendGameState(const UString &gamestatePath)
{
	LogInfo("Appending gamestate \"{0}\"", gamestatePath);
	auto systemPath = fw().data->fs.resolvePath(gamestatePath);
	return this->loadGame(systemPath);
}
}; // namespace OpenApoc
