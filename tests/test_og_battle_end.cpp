// How a battle ends, as in the original (doc/battle-end-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/facility.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/collision.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

UString commonName;
UString gamestateName;
bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

sp<GameState> prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->rng.seed(4242ULL);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

// A battle at a building with the player's soldiers, a few aliens and civilians; by default a
// building of the human city, else the alien building of the given function
sp<Battle> startBattle(GameState &state, int civilians = 4, int guards = 0,
                       const UString &alienFunction = "",
                       std::map<StateRef<AgentType>, int> aliens = {})
{
	StateRef<Building> building;
	for (auto &b :
	     state.cities[alienFunction.empty() ? "CITYMAP_HUMAN" : "CITYMAP_ALIEN"]->buildings)
	{
		if (!b->base && b->battle_map && !building &&
		    (alienFunction.empty() || b->function.id == alienFunction))
		{
			building = b;
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state.agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state.getPlayer())
		{
			agents.emplace_back(&state, a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer() && !craft)
		{
			craft = {&state, v.first};
		}
	}
	if (aliens.empty())
	{
		aliens = {{{&state, "AGENTTYPE_ANTHROPOD"}, 3}};
	}
	Battle::beginBattle(state, false, state.getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state.current_battle)
	{
		LogError("Battle did not start");
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(state);
	return state.current_battle;
}

std::vector<sp<BattleUnit>> unitsOf(Battle &battle, StateRef<Organisation> org)
{
	std::vector<sp<BattleUnit>> list;
	for (auto &u : battle.units)
	{
		if (u.second->owner == org)
		{
			list.push_back(u.second);
		}
	}
	return list;
}

void knockOut(BattleUnit &u) { u.stunDamage = u.agent->getHealth(); }

// Agents killed in a battle are noted for removal when the battle is left
bool agentExists(GameState &state, const UString &id)
{
	auto it = state.agents.find(id);
	return it != state.agents.end() && !it->second->isDead() &&
	       state.agentsDeathNote.find(id) == state.agentsDeathNote.end();
}

// Section 1: unless the player won, an unconscious agent is lost; after a win it comes home
void checkUnconsciousAgents(bool won)
{
	auto state = prepare();
	auto battle = startBattle(*state);
	auto agents = unitsOf(*battle, state->getPlayer());
	check(agents.size() >= 2, "the player has at least two units");
	knockOut(*agents[0]);
	const UString downed = agents[0]->agent.id, standing = agents[1]->agent.id;
	battle->playerWon = won;
	Battle::finishBattle(*state);
	state->current_battle.reset();
	check(agentExists(*state, downed) == won,
	      format("an unconscious agent {0} after a {1}", won ? "comes home" : "is lost",
	             won ? "win" : "loss"));
	check(agentExists(*state, standing), "a conscious agent comes home");
}

// Clears what a unit sees and targets, so only the rules under test decide
void blind(Battle &battle, BattleUnit &u)
{
	u.visibleUnits.clear();
	u.visibleEnemies.clear();
	u.targetUnit.clear();
	u.focusUnit.clear();
	u.stopAttacking();
	battle.visibleUnits[u.owner].clear();
	battle.visibleEnemies[u.owner].clear();
}

// Section 2: an unconscious agent is lost; with every enemy down the others get away; an agent in
// a conscious enemy's line of sight is lost even when the enemy does not see it
void checkAbort()
{
	auto state = prepare();
	auto battle = startBattle(*state);
	auto agents = unitsOf(*battle, state->getPlayer());
	auto aliens = unitsOf(*battle, state->getAliens());
	check(agents.size() >= 3 && !aliens.empty(), "agents and aliens in the battle");
	for (auto &a : aliens)
	{
		knockOut(*a);
		blind(*battle, *a);
	}
	for (auto &a : agents)
	{
		blind(*battle, *a);
	}
	knockOut(*agents[0]);
	check(battle->killStrandedUnits(*state, state->getPlayer(), true) == 1,
	      "with every enemy down only the unconscious agent would be lost");
	// One alien wakes up where the second agent stands, facing any way, seeing nothing
	auto &alien = *aliens[0];
	alien.stunDamage = 0;
	alien.setPosition(*state, agents[1]->position);
	blind(*battle, alien);
	check(battle->killStrandedUnits(*state, state->getPlayer(), true) >= 2,
	      "an agent in a conscious enemy's line of sight would be lost");
	const UString downed = agents[0]->agent.id, sighted = agents[1]->agent.id;
	battle->abortMission(*state);
	Battle::finishBattle(*state);
	state->current_battle.reset();
	check(!agentExists(*state, downed), "the unconscious agent is lost on abort");
	check(!agentExists(*state, sighted), "the agent in sight of an enemy is lost on abort");
}

// Section 3: on a win, what the other sides' units still on the map carry is recovered, whether
// they stand or are down; after a loss it is not
void checkRecovery(bool won)
{
	auto state = prepare();
	auto battle = startBattle(*state, 4, 3);
	StateRef<AEquipmentType> medikit = {state.get(), "AEQUIPMENTTYPE_MEDI-KIT"};
	int given = 0;
	for (auto &org : {battle->locationOwner, state->getAliens()})
	{
		for (auto &u : unitsOf(*battle, org))
		{
			if (!u->agent->type->inventory)
			{
				continue;
			}
			if (u->agent->addEquipmentByType(*state, medikit, true))
			{
				given++;
				if (org == state->getAliens())
				{
					knockOut(*u);
				}
				break;
			}
		}
	}
	check(given == 2, format("a guard and an alien carry a medikit ({0})", given));
	for (auto &u : unitsOf(*battle, state->getAliens()))
	{
		knockOut(*u);
	}
	int before = 0;
	for (auto &u : unitsOf(*battle, state->getPlayer()))
	{
		for (auto &e : u->agent->equipment)
		{
			before += e->type == medikit ? 1 : 0;
		}
	}
	battle->playerWon = won;
	Battle::finishBattle(*state);
	const int recovered = battle->cargoLoot[medikit];
	state->current_battle.reset();
	check(recovered == (won ? given : 0),
	      format("{0} medikits recovered from the other sides after a {1} ({2} carried by the "
	             "player's units)",
	             recovered, won ? "win" : "loss", before));
}

int partNumber(const BattleMapPart &mp)
{
	const auto &id = mp.type.id;
	return std::stoi(id.substr(id.rfind('_') + 1));
}

// Section 4: an alien building's objectives are the features of the original's table; the battle
// does not end while they stand, and ends as a win once they are destroyed
void checkAlienBuilding()
{
	auto state = prepare();
	auto battle = startBattle(*state, 0, 0, "BUILDINGFUNCTION_MEGAPOD_CHAMBER");
	check(battle->buildingCanBeDisabled, "the Megapod Chamber can be disabled");
	const std::set<int> listed = {213, 214, 215, 216, 223, 224, 225, 226};
	int objectives = 0;
	for (auto &mp : battle->map_parts)
	{
		if (mp->type->missionObjective)
		{
			objectives++;
			check(listed.count(partNumber(*mp)) == 1,
			      format("{0} is not an objective of the Megapod Chamber", mp->type.id));
		}
	}
	check(objectives > 0, "the Megapod Chamber has objectives");
	for (auto &a : unitsOf(*battle, state->getAliens()))
	{
		knockOut(*a);
	}
	battle->checkMissionEnd(*state, false, true);
	check(battle->missionEndTimer == 0, "no win while the objectives stand");
	for (int round = 0; round < 5; round++)
	{
		for (auto &mp : battle->map_parts)
		{
			if (mp->type->missionObjective && !mp->destroyed)
			{
				mp->die(*state, false, false);
			}
		}
	}
	check(battle->buildingDisabled, "destroying the objectives disables the building");
	check(battle->missionEndTimer > 0 && battle->playerWon,
	      "the battle ends as a win once the building is disabled");
	// The player's units all leave: still a win, as the building is disabled
	for (auto &a : unitsOf(*battle, state->getPlayer()))
	{
		a->retreat(*state);
	}
	check(battle->playerWon, "leaving a disabled building is a win");
	Battle::finishBattle(*state);
	StateRef<AgentType> anthropod = {state.get(), "AGENTTYPE_ANTHROPOD"};
	check(battle->bioLoot[anthropod->liveSpeciesItem] == 0 &&
	          battle->bioLoot[anthropod->deadSpeciesItem] == 0,
	      "no aliens are recovered after a win by the building alone");
	state->current_battle.reset();
}

// Section 4: in the Spawning Chamber the Queenspawn and the eggs are the objective; once they are
// down the building is disabled and they do not wake up again
void checkSpawningChamber()
{
	auto state = prepare();
	auto battle = startBattle(*state, 0, 0, "BUILDINGFUNCTION_SPAWNING_CHAMBER",
	                          {{{state.get(), "AGENTTYPE_QUEENSPAWN"}, 1},
	                           {{state.get(), "AGENTTYPE_MULTIWORM_EGG"}, 4},
	                           {{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}});
	std::vector<sp<BattleUnit>> objectives;
	for (auto &a : unitsOf(*battle, state->getAliens()))
	{
		if (a->agent->type->missionObjective)
		{
			objectives.push_back(a);
		}
	}
	bool egg = false;
	for (auto &o : objectives)
	{
		egg = egg || o->agent->type.id == "AGENTTYPE_MULTIWORM_EGG";
	}
	check(egg, "the Spawning Chamber's eggs are objectives");
	check(battle->buildingCanBeDisabled, "the Spawning Chamber can be disabled");
	if (objectives.empty())
	{
		state->current_battle.reset();
		return;
	}
	for (auto &o : objectives)
	{
		knockOut(*o);
	}
	battle->checkIfBuildingDisabled(*state);
	check(battle->buildingDisabled, "the Spawning Chamber is disabled with its objectives down");
	const int stun = objectives.front()->stunDamage;
	battle->missionEndTimer = 0;
	objectives.front()->updateRegen(*state, TICKS_PER_SECOND * 5);
	check(objectives.front()->stunDamage == stun, "a downed objective does not recover");
	state->current_battle.reset();
}

// Section 7: once the outcome is decided nobody recovers from stun (#1772)
void checkNoRecoveryAfterOutcome()
{
	auto state = prepare();
	auto battle = startBattle(*state);
	auto agent = unitsOf(*battle, state->getPlayer()).front();
	agent->stunDamage = agent->agent->getHealth() + 2;
	battle->missionEndTimer = 1;
	agent->updateRegen(*state, TICKS_PER_SECOND * 3);
	check(agent->stunDamage == agent->agent->getHealth() + 2,
	      "no stun recovery once the outcome is decided");
	battle->missionEndTimer = 0;
	agent->updateRegen(*state, TICKS_PER_SECOND * 3);
	check(agent->stunDamage < agent->agent->getHealth() + 2, "stun recovers while undecided");
	state->current_battle.reset();
}

// Section 7: taking control of the last enemy ends the battle (#1736)
void checkMindControlEnd()
{
	auto state = prepare();
	auto battle = startBattle(*state, 0);
	auto aliens = unitsOf(*battle, state->getAliens());
	for (size_t i = 1; i < aliens.size(); i++)
	{
		knockOut(*aliens[i]);
	}
	battle->checkMissionEnd(*state, false, true);
	check(battle->missionEndTimer == 0, "the battle goes on while one alien stands");
	aliens[0]->changeOwner(*state, state->getPlayer());
	check(battle->missionEndTimer > 0 && battle->playerWon,
	      "controlling the last alien ends the battle as a win");
	state->current_battle.reset();
}

// Section 7: a stunned unit keeps its items but a primed one in a hand; a dead unit drops all but
// its armour (#739)
void checkDownedUnitsItems()
{
	auto state = prepare();
	auto battle = startBattle(*state, 0);
	auto agents = unitsOf(*battle, state->getPlayer());
	auto stunned = agents[0], dead = agents[1];
	const size_t carried = stunned->agent->equipment.size();
	const size_t groundBefore = battle->items.size();
	stunned->stunDamage = stunned->agent->getHealth();
	stunned->fallUnconscious(*state);
	for (int i = 0; i < 200; i++)
	{
		battle->update(*state, 4);
	}
	check(stunned->agent->equipment.size() == carried,
	      format("a stunned unit keeps its items ({0} of {1})", stunned->agent->equipment.size(),
	             carried));
	check(battle->items.size() == groundBefore, "a stunned unit drops nothing unprimed");
	int armour = 0;
	for (auto &e : dead->agent->equipment)
	{
		armour += e->type->type == AEquipmentType::Type::Armor ? 1 : 0;
	}
	dead->agent->modified_stats.health = 0;
	dead->die(*state);
	for (int i = 0; i < 400; i++)
	{
		battle->update(*state, 4);
	}
	check((int)dead->agent->equipment.size() == armour,
	      format("a dead unit keeps only its armour ({0} items, {1} armour)",
	             dead->agent->equipment.size(), armour));
	state->current_battle.reset();
}

// Section 6: armour worn down in a battle is whole again after it
void checkArmourRestored()
{
	auto state = prepare();
	auto battle = startBattle(*state);
	sp<AEquipment> armour;
	for (auto &u : unitsOf(*battle, state->getPlayer()))
	{
		for (auto &e : u->agent->equipment)
		{
			if (!armour && e->type->type == AEquipmentType::Type::Armor && e->type->armor > 1)
			{
				armour = e;
			}
		}
	}
	check(armour != nullptr, "an agent wears armour");
	if (!armour)
	{
		return;
	}
	armour->armor = 1;
	battle->playerWon = true;
	Battle::finishBattle(*state);
	state->current_battle.reset();
	check(armour->armor == armour->type->armor, "worn armour is whole after the battle");
}

// Section 8: one reinforcement at a time, of a kind already in the battle, on a pad; turn-based
// rounds run 400 of the original's ticks of the clock
void checkReinforcements()
{
	auto state = prepare();
	auto battle = startBattle(*state, 0, 0, "BUILDINGFUNCTION_MEGAPOD_CHAMBER",
	                          {{{state.get(), "AGENTTYPE_SPITTER"}, 2}});
	auto count = [&]() { return (int)unitsOf(*battle, state->getAliens()).size(); };
	const int before = count();
	battle->spawnReinforcements(*state);
	check(count() == before + 1, "one reinforcement at a time");
	for (auto &u : unitsOf(*battle, state->getAliens()))
	{
		check(u->agent->type.id == "AGENTTYPE_SPITTER",
		      format("reinforcements are of the battle's kinds ({0})", u->agent->type.id));
	}
	auto newest = unitsOf(*battle, state->getAliens()).back();
	bool onPad = false;
	for (auto &mp : battle->map_parts)
	{
		onPad = onPad || (mp->type->reinforcementSpawner &&
		                  Vec3<int>(mp->position) == Vec3<int>(newest->position));
	}
	check(onPad, "a reinforcement appears on a pad's first tile");
	int pads = 0;
	for (auto &mp : battle->map_parts)
	{
		pads += mp->type->reinforcementSpawner ? 1 : 0;
	}
	check(pads > 0 && pads <= 16, format("pads are counted once each ({0})", pads));
	// The Megapod Chamber's interval is 10 s: one round of 400 original ticks (11 s) brings one
	battle->ticksUntilNextReinforcement = battle->reinforcementsInterval;
	battle->currentActiveOrganisation = state->getAliens();
	const int beforeRound = count();
	battle->updateTBBegin(*state);
	check(count() == beforeRound + 1,
	      format("a turn-based round brings a reinforcement ({0} -> {1})", beforeRound, count()));
	state->current_battle.reset();
}

// Section 10: a kill changes relations by the victim's value; killing a civilian leaves the
// civilians' own attitude alone
void checkKillRelations()
{
	auto state = prepare();
	auto battle = startBattle(*state, 4, 3);
	auto player = state->getPlayer();
	auto killer = unitsOf(*battle, player).front();
	auto guards = unitsOf(*battle, battle->locationOwner);
	auto civilians = unitsOf(*battle, state->getCivilian());
	check(!guards.empty() && !civilians.empty(), "guards and civilians in the battle");
	if (guards.empty() || civilians.empty())
	{
		return;
	}
	auto guardOrg = battle->locationOwner;
	guardOrg->current_relations[player] = 0;
	guards.front()->agent->type->score = 20;
	guards.front()->agent->modified_stats.health = 0;
	guards.front()->die(*state, {state.get(), killer->id});
	check(guardOrg->getRelationTo(player) == -60,
	      format("the victim's organisation loses 3 x its value towards the killer's ({0})",
	             guardOrg->getRelationTo(player)));
	auto civ = state->getCivilian();
	const float civBefore = civ->getRelationTo(player);
	civilians.front()->agent->modified_stats.health = 0;
	civilians.front()->die(*state, {state.get(), killer->id});
	check(civ->getRelationTo(player) == civBefore,
	      "killing a civilian leaves the civilians' attitude alone");
	// A guard shooting an X-COM unit makes its organisation X-COM's enemy
	auto shooter = guards.back();
	player->current_relations[guardOrg] = 0;
	auto projectile = mksp<Projectile>();
	projectile->firerUnit = {state.get(), shooter->id};
	// A stray shot aimed elsewhere changes nothing
	projectile->trackedUnit = {state.get(), unitsOf(*battle, player).back()->id};
	projectile->damageType = {state.get(), "DAMAGETYPE_STUN"};
	projectile->velocity = {1.0f, 0.0f, 0.0f};
	{
		Collision stray;
		stray.projectile = projectile;
		stray.position = killer->position;
		killer->handleCollision(*state, stray);
	}
	check(player->getRelationTo(guardOrg) == 0, "a stray shot does not make the side hostile");
	projectile->trackedUnit = {state.get(), killer->id};
	projectile->damageType = {state.get(), "DAMAGETYPE_STUN"};
	projectile->velocity = {1.0f, 0.0f, 0.0f};
	projectile->damage = 1;
	Collision c;
	c.projectile = projectile;
	c.position = killer->position;
	killer->handleCollision(*state, c);
	check(player->getRelationTo(guardOrg) == -50,
	      "shooting X-COM makes the shooter's side hostile");
	state->current_battle.reset();
}

// Section 3: at a building every craft of the player's there takes loot
void checkLootCraft()
{
	auto state = prepare();
	config().set("OpenApoc.NewFeature.AllowNearbyVehicleLootPickup", false);
	auto battle = startBattle(*state);
	StateRef<Vehicle> other;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer() && v.first != battle->player_craft.id && !other)
		{
			other = {state.get(), v.first};
		}
	}
	check((bool)other, "the player has a second craft");
	if (other)
	{
		battle->mission_location_building->currentVehicles.insert(other);
		auto vehicles = Battle::getPlayerVehicles(*state);
		check(std::find(vehicles.begin(), vehicles.end(), other) != vehicles.end(),
		      "a craft of the player's at the building takes loot");
	}
	config().set("OpenApoc.NewFeature.AllowNearbyVehicleLootPickup", true);
	state->current_battle.reset();
}

// Section 4: in a base defence, aliens in the alien containment do not keep the battle going
void checkContainmentAliens()
{
	auto state = prepare();
	auto base = state->player_bases.begin()->second;
	StateRef<FacilityType> containment = {state.get(), "FACILITYTYPE_ALIEN_CONTAINMENT"};
	bool built = false;
	for (int x = 0; x < Base::SIZE && !built; x++)
	{
		for (int y = 0; y < Base::SIZE && !built; y++)
		{
			if (base->canBuildFacility(containment, {x, y}, true) == Base::BuildError::NoError)
			{
				base->buildFacility(*state, containment, {x, y}, true);
				built = true;
			}
		}
	}
	check(built, "an alien containment can be built");
	for (auto &f : base->facilities)
	{
		f->buildTime = 0;
	}
	StateRef<Building> building = base->building;
	building->current_crew.clear();
	building->current_crew[{state.get(), "AGENTTYPE_ANTHROPOD"}] = 2;
	std::list<StateRef<Agent>> agents;
	StateRef<Vehicle> noCraft;
	Battle::beginBattle(*state, false, state->getAliens(), agents, nullptr, nullptr, nullptr,
	                    noCraft, building);
	auto battle = state->current_battle;
	check(battle && battle->mission_type == Battle::MissionType::BaseDefense,
	      "a base defence starts");
	Battle::enterBattle(*state);
	sp<BattleMapSector::LineOfSightBlock> cell;
	for (auto &b : battle->losBlocks)
	{
		if (b->alien_containment)
		{
			cell = b;
		}
	}
	check((bool)cell, "the base map has an alien containment block");
	auto aliens = unitsOf(*battle, state->getAliens());
	check(aliens.size() >= 2, "the aliens are there");
	for (size_t i = 1; i < aliens.size(); i++)
	{
		knockOut(*aliens[i]);
	}
	auto last = aliens.front();
	const Vec3<int> outside = last->position;
	if (cell->contains(outside))
	{
		LogError("The alien starts in the containment");
		exit(EXIT_FAILURE);
	}
	battle->checkMissionEnd(*state, false, true);
	check(battle->missionEndTimer == 0, "an alien outside the containment keeps the battle going");
	last->position = Vec3<float>{cell->start} + Vec3<float>{0.5f, 0.5f, 0.0f};
	battle->checkMissionEnd(*state, false, true);
	check(battle->missionEndTimer > 0 && battle->playerWon,
	      "an alien in the containment does not keep the battle going");
	last->position = Vec3<float>{outside} + Vec3<float>{0.5f, 0.5f, 0.0f};
	state->current_battle.reset();
}

// Section 9: each rank adds 2 to what a unit is worth as a loss
void checkRankValue()
{
	auto state = prepare();
	auto battle = startBattle(*state);
	auto agent = unitsOf(*battle, state->getPlayer()).front();
	agent->agent->rank = Rank::Sergeant;
	const int before = battle->score.casualtyPenalty;
	agent->agent->modified_stats.health = 0;
	agent->die(*state);
	check(battle->score.casualtyPenalty == before - (agent->agent->type->score + 6),
	      format("a sergeant's loss counts its value + 6 ({0})",
	             before - battle->score.casualtyPenalty));
	state->current_battle.reset();
}

} // namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	commonName = config().getString("common");
	gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}
	Framework fw("OpenApoc", false);
	config().set("OpenApoc.NewFeature.SeedRng", false);

	checkUnconsciousAgents(false);
	checkUnconsciousAgents(true);
	checkAbort();
	checkRecovery(true);
	checkRecovery(false);
	checkAlienBuilding();
	checkSpawningChamber();
	checkNoRecoveryAfterOutcome();
	checkMindControlEnd();
	checkDownedUnitsItems();
	checkArmourRestored();
	checkReinforcements();
	checkKillRelations();
	checkLootCraft();
	checkRankValue();
	checkContainmentAliens();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_battle_end success");
	return EXIT_SUCCESS;
}
