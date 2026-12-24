// Fire, smoke and gas as in the original (doc/explosions-and-hazards-spec.md 3 to 6)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battleexplosion.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/rules/doodadtype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battlemappart.h"
#include "game/state/tilemap/tileobject_projectile.h"
#include <iostream>
#include <set>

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

void checkEqual(int value, int expected, const UString &what)
{
	check(value == expected, format("{0}: {1}, expected {2}", what, value, expected));
}

// The battle must go before the rest of the state
struct BattleState : public sp<GameState>
{
	BattleState(sp<GameState> s) : sp<GameState>(s) {}
	~BattleState()
	{
		if (*this)
		{
			(*this)->current_battle.reset();
		}
	}
};

BattleState prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	return state;
}

StateRef<BattleMapPartType> partType(GameState &state, const UString &name,
                                     BattleMapPartType::Type type, int fireResist, int burnTime,
                                     int gas = 0, int fire = 0)
{
	auto t = mksp<BattleMapPartType>();
	t->type = type;
	t->constitution = 255;
	t->block[DamageType::BlockType::Physical] = 0;
	t->block[DamageType::BlockType::Gas] = gas;
	t->block[DamageType::BlockType::Fire] = fire;
	t->block[DamageType::BlockType::Psionic] = 0;
	t->fire_resist = fireResist;
	t->fire_burn_time = burnTime;
	t->floor = type == BattleMapPartType::Type::Ground;
	t->damageModifier = {&state, "DAMAGEMODIFIER_TERRAIN_1_"};
	UString id = format("{0}TEST_{1}", BattleMapPartType::getPrefix(), name);
	state.battleMapTiles[id] = t;
	return {&state, id};
}

void newBattle(GameState &state, Vec3<int> size)
{
	state.current_battle = mksp<Battle>();
	state.current_battle->size = size;
	state.current_battle->hazardModel = 1;
	state.current_battle->tileToLosBlock.assign(size.x * size.y * size.z, 0);
	state.current_battle->blockNeedsUpdate.assign(1, false);
	state.current_battle->initMap();
	BattleHazardMap::init(state);
}

sp<BattleMapPart> addPart(GameState &state, StateRef<BattleMapPartType> type, Vec3<int> tile)
{
	auto &b = *state.current_battle;
	auto mp = mksp<BattleMapPart>();
	mp->type = type;
	mp->position = Vec3<float>{tile.x + 0.5f, tile.y + 0.5f, (float)tile.z};
	b.map_parts.push_back(mp);
	b.map->addObjectToMap(mp);
	return mp;
}

// One full pass over the map's rows
void pass(GameState &state)
{
	auto &b = *state.current_battle;
	int rows = b.size.y * b.size.z;
	BattleHazardMap::runTicks(state, (rows + std::max(1, rows / 72) - 1) / std::max(1, rows / 72),
	                          false);
}

const int SMOKE = BattleHazard::KIND_SMOKE;
const int STUN_GAS = BattleHazard::KIND_STUN_GAS;
const int FIRE = BattleHazard::KIND_FIRE;

// Spec 3.1
void checkTables()
{
	const int expected[] = {5,  10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70,
	                        75, 70, 75, 70, 75, 70, 65, 55, 45, 35, 25, 15, 5,  0};
	for (int age = 0; age < 28; age++)
	{
		checkEqual(BattleHazardMap::fireIntensity(age), expected[age],
		           format("fire intensity at age {0}", age));
	}
	auto v = BattleHazardMap::make(STUN_GAS, 40);
	check(BattleHazardMap::kind(v) == STUN_GAS && BattleHazardMap::strength(v) == 40,
	      "kind in the top two bits, strength in the low six");
}

// Spec 3.3: on a 2 x 1 x 1 map the only way out of tile 0 is +x
void checkGasSpread()
{
	auto state = prepare();
	newBattle(*state, {2, 1, 1});
	Vec3<int> from = {0, 0, 0}, to = {1, 0, 0};
	auto spreadOnce = [&](int strength, int kind)
	{
		int result = strength;
		for (int i = 0; i < 200 && result == strength; i++)
		{
			result = BattleHazardMap::spreadGas(*state, from, strength, kind);
		}
		return result;
	};
	checkEqual(spreadOnce(40, SMOKE), 20, "smoke into an empty tile keeps half");
	checkEqual(BattleHazardMap::get(*state, to), BattleHazardMap::make(SMOKE, 20),
	           "the empty tile gets the same half");
	checkEqual(spreadOnce(41, SMOKE), 30, "smoke averages with the smoke there");
	BattleHazardMap::set(*state, to, BattleHazardMap::make(STUN_GAS, 30));
	checkEqual(spreadOnce(40, STUN_GAS), 20,
	           "gas reads the gas there as 0, so gas into gas halves (spec 8.4)");
	BattleHazardMap::set(*state, to, BattleHazardMap::make(STUN_GAS, 30));
	for (int i = 0; i < 50; i++)
	{
		BattleHazardMap::spreadGas(*state, from, 40, SMOKE);
	}
	checkEqual(BattleHazardMap::get(*state, to), BattleHazardMap::make(STUN_GAS, 30),
	           "smoke does not go into gas");

	// A wall stops gas weaker than or as strong as its gas block
	BattleHazardMap::set(*state, to, 0);
	auto wall = partType(*state, "GASWALL", BattleMapPartType::Type::LeftWall, 255, 255, 20);
	addPart(*state, wall, to);
	for (int i = 0; i < 50; i++)
	{
		BattleHazardMap::spreadGas(*state, from, 20, SMOKE);
	}
	checkEqual(BattleHazardMap::get(*state, to), 0, "the wall's block of 20 stops 20");
	checkEqual(spreadOnce(21, SMOKE), 10, "21 gets past it");

	// A floor stops gas going up
	auto state2 = prepare();
	newBattle(*state2, {1, 1, 2});
	auto floor = partType(*state2, "GASFLOOR", BattleMapPartType::Type::Ground, 255, 255, 30);
	addPart(*state2, floor, {0, 0, 1});
	for (int i = 0; i < 50; i++)
	{
		BattleHazardMap::spreadGas(*state2, {0, 0, 0}, 30, SMOKE);
	}
	checkEqual(BattleHazardMap::get(*state2, {0, 0, 1}), 0, "the floor's block of 30 stops 30");
}

// Spec 3.4, 3.5
void checkFire()
{
	auto state = prepare();
	newBattle(*state, {3, 3, 3});
	auto stone = partType(*state, "STONE", BattleMapPartType::Type::Ground, 255, 255);
	for (int x = 0; x < 3; x++)
	{
		for (int y = 0; y < 3; y++)
		{
			addPart(*state, stone, {x, y, 1});
		}
	}
	Vec3<int> c = {1, 1, 1};
	BattleHazardMap::set(*state, c, BattleHazardMap::make(FIRE, 1));
	pass(*state);
	checkEqual(BattleHazardMap::get(*state, c), BattleHazardMap::make(FIRE, 2),
	           "a fire ages by one each pass");
	for (int i = 0; i < 24; i++)
	{
		pass(*state);
	}
	checkEqual(BattleHazardMap::get(*state, c), BattleHazardMap::make(FIRE, 26),
	           "the fire reaches age 26");
	pass(*state);
	check(BattleHazardMap::kind(BattleHazardMap::get(*state, c)) != FIRE,
	      "and goes out when the next intensity is 0");
	int fires = 0;
	for (auto &h : state->current_battle->hazards)
	{
		fires += h->getKind() == FIRE ? 1 : 0;
	}
	checkEqual(fires, 0, "fire does not spread to fire-proof tiles");
	int smokes = 0;
	for (auto &h : state->current_battle->hazards)
	{
		smokes += h->getKind() == SMOKE ? 1 : 0;
	}
	check(smokes > 0, "the fire gave off smoke");

	// Spread: p = intensity + random(10) must be above the lowest resistance
	auto state2 = prepare();
	newBattle(*state2, {3, 3, 3});
	auto hard = partType(*state2, "HARD", BattleMapPartType::Type::Ground, 35, 255);
	auto soft = partType(*state2, "SOFT", BattleMapPartType::Type::Ground, 34, 255);
	for (int x = 0; x < 3; x++)
	{
		for (int y = 0; y < 3; y++)
		{
			if (x != 2 || y != 1)
			{
				addPart(*state2, x == 1 && y == 1 ? stone : hard, {x, y, 1});
			}
		}
	}
	for (int i = 0; i < 300; i++)
	{
		BattleHazardMap::spreadFire(*state2, c, 25);
	}
	check(state2->current_battle->hazards.empty(), "25 + 10 is not above 35");
	addPart(*state2, soft, c + Vec3<int>{1, 0, 0});
	for (int i = 0; i < 300; i++)
	{
		BattleHazardMap::spreadFire(*state2, c, 25);
	}
	checkEqual(BattleHazardMap::get(*state2, c + Vec3<int>{1, 0, 0}),
	           BattleHazardMap::make(FIRE, 1), "25 + 10 sets 34 alight at age 1");

	// A fire wall in the way
	auto state3 = prepare();
	newBattle(*state3, {3, 3, 3});
	auto paper = partType(*state3, "PAPER", BattleMapPartType::Type::Ground, 0, 255);
	auto fireWall =
	    partType(*state3, "FIREWALL", BattleMapPartType::Type::LeftWall, 255, 255, 0, 40);
	addPart(*state3, paper, c + Vec3<int>{1, 0, 0});
	addPart(*state3, fireWall, c + Vec3<int>{1, 0, 0});
	for (int i = 0; i < 300; i++)
	{
		BattleHazardMap::spreadFire(*state3, c, 30);
	}
	checkEqual(BattleHazardMap::get(*state3, c + Vec3<int>{1, 0, 0}), 0,
	           "a fire block of 40 stops 30 + 10");

	// Burn time: the ground burns away once the age reaches it, and the fire with it
	auto state4 = prepare();
	newBattle(*state4, {3, 3, 3});
	auto wood = partType(*state4, "WOOD", BattleMapPartType::Type::Ground, 255, 5);
	auto ground = addPart(*state4, wood, c);
	BattleHazardMap::set(*state4, c, BattleHazardMap::make(FIRE, 4));
	pass(*state4);
	check(ground->isAlive(), "age 4 does not burn a burn time of 5");
	pass(*state4);
	check(!ground->isAlive(), "age 5 burns it");
	checkEqual(BattleHazardMap::get(*state4, c), 0,
	           "a tile with no ground and no feature has no hazard (spec 6.2)");
}

// Spec 3.2: rows per tick and the once a second effects
void checkRates()
{
	auto state = prepare();
	newBattle(*state, {4, 36, 4});
	auto &b = *state->current_battle;
	b.hazardRowCursor = 0;
	BattleHazardMap::runTicks(*state, 1, false);
	checkEqual(b.hazardRowCursor, 2, "144 rows: 2 a tick");
	BattleHazardMap::update(*state, TICKS_MULTIPLIER * 3 - 1);
	checkEqual(b.hazardRowCursor, 6, "one tick for every 4 of OpenApoc's");
	checkEqual((int)b.hazardTicksAccumulated, TICKS_MULTIPLIER - 1, "the rest is kept");
}

// Spec 5
void checkItemsInFire()
{
	auto state = prepare();
	newBattle(*state, {3, 3, 3});
	auto stone = partType(*state, "STONE2", BattleMapPartType::Type::Ground, 255, 255);
	auto place = [&](const UString &type, Vec3<int> tile, int armor)
	{
		addPart(*state, stone, tile);
		auto e = mksp<AEquipment>();
		e->type = {state.get(), type};
		e->armor = armor;
		auto item = state->current_battle->placeItem(
		    *state, e, Vec3<float>{tile.x + 0.5f, tile.y + 0.5f, tile.z + 0.1f});
		// Fire of age 13, intensity 70: d = (70 + 19) / 20 = 4
		BattleHazardMap::set(*state, tile, BattleHazardMap::make(FIRE, 13));
		return item;
	};
	auto megapol = place("AEQUIPMENTTYPE_MEGAPOL_BODY_ARMOR", {0, 0, 1}, 40);
	auto marsec = place("AEQUIPMENTTYPE_MARSEC_BODY_UNIT", {1, 0, 1}, 30);
	auto xcom = place("AEQUIPMENTTYPE_X-COM_BODY_SHIELD", {2, 0, 1}, 70);
	auto shield = place("AEQUIPMENTTYPE_PERSONAL_DISRUPTOR_SHIELD", {0, 1, 1}, 20);
	auto weak = place("AEQUIPMENTTYPE_MEGAPOL_HELMET", {1, 1, 1}, 4);
	checkEqual(megapol->item->type->fire_resist, 0, "Megapol armour has no fire resistance");
	checkEqual(marsec->item->type->fire_resist, 50, "Marsec armour resists half");
	checkEqual(xcom->item->type->fire_resist, 100, "X-COM armour resists all");
	checkEqual(shield->item->type->fire_resist, 200, "the disruptor shield's resistance is 200");
	BattleHazardMap::damageItemsInFire(*state);
	checkEqual(megapol->item->armor, 36, "resistance 0 loses 4");
	checkEqual(marsec->item->armor, 28, "resistance 50 loses 2");
	checkEqual(xcom->item->armor, 70, "resistance 100 loses nothing");
	checkEqual(shield->item->armor, 20, "resistance 200 is not healed (spec 7.7)");
	auto &items = state->current_battle->items;
	check(std::find(items.begin(), items.end(), weak) == items.end(),
	      "an item brought to 0 is destroyed");
}

// Spec 6.3: debris
void checkDebris()
{
	auto state = prepare();
	newBattle(*state, {3, 3, 4});
	auto block = partType(*state, "BLOCK", BattleMapPartType::Type::Feature, 255, 255);
	block->size = 3;
	auto mp = addPart(*state, block, {1, 1, 2});
	// 20 original ticks of falling: a speed of round(0.242 x 20) = 5
	mp->falling = true;
	mp->fallingSpeed = 0.0f;
	mp->position.z = 3.95f;
	mp->tileObject->setPosition(mp->position);
	auto start = mp->position;
	mp->updateFalling(*state, 20 * TICKS_MULTIPLIER);
	float drop = (start.z - mp->position.z) * 40.0f;
	check(drop > 23.5f && drop < 25.5f,
	      format("20 ticks drop 124 x 400 / 2048 = 24.2 voxels: {0}", drop));
	std::set<int> seen;
	for (int i = 0; i < 2000; i++)
	{
		seen.insert(mp->getDebrisDamage(*state));
	}
	checkEqual(*seen.begin(), 48, "lowest debris damage 5 x 3 x 4 x 80%");
	checkEqual(*seen.rbegin(), 72, "highest debris damage 5 x 3 x 4 x 120%");
	mp->fallingSpeed = 0.0f;
	check(mp->getDebrisDamage(*state) >= 9, "a speed of 0 counts as 1");
	mp->position = Vec3<float>{1.5f, 1.5f, 2.0f};
	mp->tileObject->setPosition(mp->position);

	// Landing: the ground below takes the damage, other debris leaves smoke of 5 x size + 0..10
	auto stone = partType(*state, "LANDING", BattleMapPartType::Type::Ground, 255, 255);
	addPart(*state, stone, {1, 1, 2});
	mp->falling = true;
	mp->fallingSpeed = 0.0f;
	mp->updateFalling(*state, 1);
	check(!mp->tileObject, "the debris is gone after landing");
	auto smoke = BattleHazardMap::get(*state, {1, 1, 2});
	check(BattleHazardMap::kind(smoke) == SMOKE && BattleHazardMap::strength(smoke) >= 15 &&
	          BattleHazardMap::strength(smoke) <= 25,
	      format("landing smoke 15 to 25: {0}", BattleHazardMap::strength(smoke)));

	BattleHazardMap::set(*state, {1, 1, 1}, BattleHazardMap::make(SMOKE, 60));
	BattleHazardMap::addSmoke(*state, {1, 1, 1}, 10);
	checkEqual(BattleHazardMap::get(*state, {1, 1, 1}), BattleHazardMap::make(SMOKE, 63),
	           "smoke is capped at 63");
	BattleHazardMap::set(*state, {1, 1, 1}, BattleHazardMap::make(FIRE, 3));
	BattleHazardMap::addSmoke(*state, {1, 1, 1}, 10);
	checkEqual(BattleHazardMap::get(*state, {1, 1, 1}), BattleHazardMap::make(FIRE, 3),
	           "no smoke goes on a fire");
}

// Spec 3.6: on crash sites each rubble feature puffs smoke of 63 twice
void checkCrashSite()
{
	auto state = prepare();
	newBattle(*state, {3, 3, 1});
	auto &b = *state->current_battle;
	auto rubble = partType(*state, "RUBBLE", BattleMapPartType::Type::Feature, 255, 255);
	auto map = mksp<BattleMap>();
	map->rubble_feature.push_back(rubble);
	UString mapId = format("{0}TEST", BattleMap::getPrefix());
	state->battle_maps[mapId] = map;
	b.battle_map = {state.get(), mapId};
	addPart(*state, rubble, {1, 1, 0});
	b.mission_type = Battle::MissionType::AlienExtermination;
	BattleHazardMap::battleStart(*state);
	check(b.hazards.empty(), "no smoke outside crash sites");
	b.mission_type = Battle::MissionType::UfoRecovery;
	BattleHazardMap::battleStart(*state);
	std::set<int> values;
	for (auto &h : b.hazards)
	{
		values.insert(h->power);
	}
	check(!values.empty() && BattleHazardMap::get(*state, {1, 1, 0}) == 0,
	      "the smoke goes next to the rubble, not on it");
	for (int v : values)
	{
		check(v == 31 || v == 47, format("63 spread into empty tiles gives 31, then 47: {0}", v));
	}
}

// Spec 4.4: natural armour in the original's body part order
void checkBodyParts()
{
	auto state = prepare();
	StateRef<AgentType> mega = {state.get(), "AGENTTYPE_MEGASPAWN"};
	checkEqual(mega->armor[BodyPart::Legs], 28, "megaspawn legs");
	checkEqual(mega->armor[BodyPart::Body], 37, "megaspawn body");
	checkEqual(mega->armor[BodyPart::Helmet], 34, "megaspawn head");
	StateRef<AgentType> worm = {state.get(), "AGENTTYPE_MULTIWORM"};
	checkEqual(worm->armor[BodyPart::Legs], 3, "multiworm legs");
	checkEqual(worm->armor[BodyPart::Helmet], 7, "multiworm head");
	StateRef<AgentType> skeletoid = {state.get(), "AGENTTYPE_SKELETOID"};
	checkEqual(skeletoid->armor[BodyPart::Legs], 14, "skeletoid legs");
	checkEqual(skeletoid->armor[BodyPart::Helmet], 15, "skeletoid head");
}

// Spec 3.7: in turn-based play a frame above 0 is one lower half of the time
void checkFlicker()
{
	auto state = prepare();
	newBattle(*state, {3, 3, 1});
	auto &b = *state->current_battle;
	BattleHazardMap::set(*state, {1, 1, 0}, BattleHazardMap::make(SMOKE, 40));
	BattleHazardMap::set(*state, {0, 1, 0}, BattleHazardMap::make(SMOKE, 63));
	sp<BattleHazard> thin, thick;
	for (auto &h : b.hazards)
	{
		(h->power == 40 ? thin : thick) = h;
	}
	check(thin && thick && thin->hazardType && thin->hazardType->doodadType &&
	          thin->hazardType->doodadType->frames.size() == 8,
	      "smoke has 8 frames");
	if (!thin || !thick || !thin->hazardType || !thin->hazardType->doodadType ||
	    thin->hazardType->doodadType->frames.size() != 8)
	{
		return;
	}
	auto &frames = thin->hazardType->doodadType->frames;
	BattleHazard::flickerPeriod = -1;
	check(thin->getFrame() == frames[2].image, "real time: strength 40 is frame 7 - 5 = 2");
	int lower = 0;
	for (int period = 0; period < 200; period++)
	{
		BattleHazard::flickerPeriod = period;
		auto image = thin->getFrame();
		check(image == frames[2].image || image == frames[1].image, "turn-based: frame 2 or 1");
		lower += image == frames[1].image ? 1 : 0;
		check(thick->getFrame() == frames[0].image, "frame 0 does not flicker");
	}
	check(lower > 60 && lower < 140, format("about half the periods are one lower: {0}", lower));
	BattleHazard::flickerPeriod = -1;
}

// Spec 5.1: what items destroyed by damage do
void checkDestroyedItems()
{
	auto state = prepare();
	newBattle(*state, {9, 9, 3});
	auto &b = *state->current_battle;
	auto make = [&](const UString &id, int ammo)
	{
		auto e = mksp<AEquipment>();
		e->type = {state.get(), id};
		e->ammo = ammo;
		return e;
	};
	const Vec3<float> at = {4.5f, 4.5f, 1.0f};
	auto clear = [&]()
	{
		b.explosions.clear();
		for (auto &p : b.projectiles)
		{
			p->tileObject->removeFromMap();
			p->tileObject.reset();
		}
		b.projectiles.clear();
	};
	config().set("OpenApoc.NewFeature.PayloadExplosion", true);

	// A grenade: one in three nothing, the blast, or the blast with doubled falloff
	auto grenade = make("AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE", 1);
	const int depletion = grenade->type->explosion_depletion_rate;
	std::map<int, int> outcomes;
	for (int i = 0; i < 900; i++)
	{
		clear();
		grenade->destroyedByDamage(*state, at);
		int result = b.explosions.empty() ? 0 : (*b.explosions.begin())->depletionRate;
		check(b.explosions.size() <= 1, "at most one blast");
		check(result == 0 || result == depletion || result == 2 * depletion,
		      format("grenade falloff {0}", result));
		outcomes[result]++;
	}
	for (int result : {0, depletion, 2 * depletion})
	{
		check(outcomes[result] > 240 && outcomes[result] < 360,
		      format("each grenade outcome about a third: {0} for {1}", outcomes[result], result));
	}

	// A full clip: each round fires with a chance of 1 in 9, no blast
	auto pod = make("AEQUIPMENTTYPE_ENERGY_POD", 18);
	int shots = 0;
	for (int i = 0; i < 300; i++)
	{
		clear();
		pod->destroyedByDamage(*state, at);
		check(b.explosions.empty(), "a clip with rounds does not blow up");
		shots += (int)b.projectiles.size();
	}
	check(shots > 480 && shots < 720,
	      format("18 rounds fire 2 shots on average: {0} / 300", shots));

	// An empty one blows up with the item table's power and falloff
	clear();
	auto empty = make("AEQUIPMENTTYPE_ENERGY_POD", 0);
	empty->destroyedByDamage(*state, at);
	check(b.explosions.size() == 1 && (*b.explosions.begin())->power == 40 &&
	          (*b.explosions.begin())->depletionRate == 10 &&
	          (*b.explosions.begin())->damageType.id == "DAMAGETYPE_EXPLOSIVE",
	      "an empty energy pod blows up with power 40 and falloff 10");

	// Plain items do nothing
	clear();
	make("AEQUIPMENTTYPE_MEGAPOL_BODY_ARMOR", 0)->destroyedByDamage(*state, at);
	check(b.explosions.empty() && b.projectiles.empty(), "armour does nothing");

	// Without the option: grenades go off at full, nothing else does
	config().set("OpenApoc.NewFeature.PayloadExplosion", false);
	for (int i = 0; i < 20; i++)
	{
		clear();
		grenade->destroyedByDamage(*state, at);
		check(b.explosions.size() == 1 && (*b.explosions.begin())->depletionRate == depletion,
		      "option off: the grenade goes off as thrown");
	}
	clear();
	empty->destroyedByDamage(*state, at);
	pod->destroyedByDamage(*state, at);
	check(b.explosions.empty() && b.projectiles.empty(), "option off: clips do nothing");
	config().set("OpenApoc.NewFeature.PayloadExplosion", true);
	clear();
}

// A real battle for the unit effects
BattleState startBattle()
{
	auto state = prepare();
	config().set("OpenApoc.NewFeature.SeedRng", false);
	state->rng.seed(4242ULL);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	StateRef<Building> building;
	for (auto &c : state->cities)
	{
		for (auto &b : c.second->buildings)
		{
			if (!b->base && b->battle_map && !building)
			{
				building = b;
			}
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state->getPlayer())
		{
			agents.emplace_back(state.get(), a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer() && !craft)
		{
			craft = {state.get(), v.first};
		}
	}
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	Battle::enterBattle(*state);
	return state;
}

sp<BattleUnit> findUnit(GameState &state, StateRef<Organisation> owner)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == owner && !u.second->isDead())
		{
			return u.second;
		}
	}
	return nullptr;
}

// Strips armour and resets a unit, so a hit lands exactly
void bare(GameState &state, BattleUnit &u)
{
	std::list<sp<AEquipment>> armour;
	for (auto &e : u.agent->equipment)
	{
		if (e->type->type == AEquipmentType::Type::Armor)
		{
			armour.push_back(e);
		}
	}
	for (auto &e : armour)
	{
		u.agent->removeEquipment(state, e);
	}
	u.agent->modified_stats.health = u.agent->current_stats.health;
	u.stunDamage = 0;
	u.burning = 0;
	u.burningAttacker.clear();
}

// The possible outcomes of a hit of the given type, over the body parts it may land on
std::set<int> outcomes(GameState &state, BattleUnit &u, int power, const UString &type)
{
	StateRef<DamageType> dt = {&state, type};
	std::set<int> result;
	for (auto part :
	     {BodyPart::Body, BodyPart::Legs, BodyPart::Helmet, BodyPart::LeftArm, BodyPart::RightArm})
	{
		int armour = dt->ignoresArmorValue() ? 0 : u.agent->getNaturalArmor(state, part);
		result.insert(std::max(0, dt->dealDamage(power, u.agent->type->damage_modifier) - armour));
	}
	return result;
}

// Spec 4.1, 4.2
void checkUnits()
{
	auto state = startBattle();
	if (!state->current_battle)
	{
		check(false, "the battle started");
		return;
	}
	auto &s = *state;
	auto u = findUnit(s, s.getPlayer());
	check(u != nullptr, "a soldier is in the battle");
	if (!u)
	{
		return;
	}
	Vec3<int> tile = u->position;
	const int health = u->agent->current_stats.health;

	// Stun gas of 40: a stun hit of 72
	bare(s, *u);
	BattleHazardMap::set(s, tile, BattleHazardMap::make(STUN_GAS, 40));
	u->applyHazardEffect(s);
	auto stun = outcomes(s, *u, 72, "DAMAGETYPE_STUN_GAS");
	check(stun.count(u->stunDamage) == 1, format("stun gas 40 stuns 72: {0}", u->stunDamage));

	// Smoke of 40: a stun hit of 40 / 16 + 1 = 3, and burning cools by 8
	bare(s, *u);
	u->burning = 20;
	BattleHazardMap::set(s, tile, BattleHazardMap::make(SMOKE, 40));
	u->applyHazardEffect(s);
	auto smoke = outcomes(s, *u, 3, "DAMAGETYPE_SMOKE");
	check(smoke.count(u->stunDamage) == 1, format("smoke 40 stuns 3: {0}", u->stunDamage));
	checkEqual(u->burning, 8, "burning 20 cools by 4 for itself and 8 in smoke");

	// Burning of 20 on clean ground: a burn hit of (20 + 19) / 20 = 1, then 4 less
	bare(s, *u);
	BattleHazardMap::set(s, tile, 0);
	u->burning = 20;
	u->applyHazardEffect(s);
	auto burn = outcomes(s, *u, 1, "DAMAGETYPE_INCENDIARY");
	check(burn.count(health - u->agent->modified_stats.health) == 1,
	      format("burning 20 hits for 1: {0}", health - u->agent->modified_stats.health));
	checkEqual(u->burning, 16, "burning cools by 4");
	u->burning = 4;
	u->applyHazardEffect(s);
	checkEqual(u->burning, 0, "4 or less goes out");
	// The burning picture: frame 3 - burning / 25, 0 to 3
	for (auto pair :
	     std::vector<std::pair<int, int>>{{1, 3}, {24, 3}, {25, 2}, {74, 1}, {75, 0}, {200, 0}})
	{
		u->burning = pair.first;
		checkEqual(u->getBurningFrame(), pair.second, format("burning {0} frame", pair.first));
	}
	u->burning = 0;

	// Fire of age 13 (intensity 70): a burn hit of 4; a unit that is hurt burns at 70
	bare(s, *u);
	BattleHazardMap::set(s, tile, BattleHazardMap::make(FIRE, 13));
	u->applyHazardEffect(s);
	auto fire = outcomes(s, *u, 4, "DAMAGETYPE_INCENDIARY");
	int lost = health - u->agent->modified_stats.health;
	check(fire.count(lost) == 1, format("fire 70 hits for 4: {0}", lost));
	checkEqual(u->burning, lost > 0 ? 70 : 0, "a hurt unit catches fire at the intensity");
	BattleHazardMap::set(s, tile, 0);

	// Turn-based: (time units x 400 / full time units) / 16 applications
	bare(s, *u);
	s.current_battle->mode = Battle::Mode::TurnBased;
	u->initialTU = 50;
	BattleHazardMap::set(s, tile, BattleHazardMap::make(SMOKE, 1));
	u->applyHazardTurnBased(s, 20);
	auto one = outcomes(s, *u, 1, "DAMAGETYPE_SMOKE");
	checkEqual(u->stunDamage, 10 * *one.begin(), "20 of 50 time units: 10 applications");
	s.current_battle->mode = Battle::Mode::RealTime;
	BattleHazardMap::set(s, tile, 0);

	// Anti-alien gas on an alien: health damage of strength + 16
	auto alien = findUnit(s, s.getAliens());
	check(alien != nullptr, "an alien is in the battle");
	if (alien)
	{
		bare(s, *alien);
		Vec3<int> at = alien->position;
		const int alienHealth = alien->agent->current_stats.health;
		BattleHazardMap::set(s, at, BattleHazardMap::make(BattleHazard::KIND_ALIEN_GAS, 10));
		alien->applyHazardEffect(s);
		auto ag = outcomes(s, *alien, 26, "DAMAGETYPE_ANTI-ALIEN_GAS");
		int alienLost = alienHealth - alien->agent->modified_stats.health;
		check(ag.count(alienLost) == 1 && alienLost > 0,
		      format("anti-alien gas 10 hurts an anthropod by 26: {0}", alienLost));
		BattleHazardMap::set(s, at, 0);
	}

	// Spec 3.8: the popper's trail, 3 x speed + random(10) where the player sees the unit
	auto trail = [&](BattleUnit &unit, Vec3<int> left)
	{
		BattleHazardMap::set(s, left, 0);
		BattleHazardMap::set(s, unit.position, 0);
		unit.leaveSmokeTrail(s, left);
		return BattleHazardMap::strength(BattleHazardMap::get(s, left));
	};
	Vec3<int> left = {tile.x, tile.y, tile.z};
	left.x = left.x > 0 ? left.x - 1 : left.x + 1;
	u->agent->current_stats.speed = 110;
	u->movement_mode = MovementMode::Running;
	std::set<int> runs, walks, crawls;
	for (int i = 0; i < 300; i++)
	{
		runs.insert(trail(*u, left));
	}
	u->movement_mode = MovementMode::Walking;
	for (int i = 0; i < 300; i++)
	{
		walks.insert(trail(*u, left));
	}
	u->movement_mode = MovementMode::Prone;
	for (int i = 0; i < 300; i++)
	{
		crawls.insert(trail(*u, left));
	}
	checkEqual(*runs.begin(), 42, "speed 110 runs at 14: at least 42");
	checkEqual(*runs.rbegin(), 52, "speed 110 runs at 14: at most 52");
	checkEqual(*walks.begin(), 21, "walking at 7: at least 21");
	checkEqual(*crawls.begin(), 12, "prone at 4: at least 12");
	u->agent->current_stats.speed = 20;
	u->movement_mode = MovementMode::Running;
	std::set<int> slow;
	for (int i = 0; i < 300; i++)
	{
		slow.insert(trail(*u, left));
	}
	checkEqual(*slow.begin(), 15, "speed 20 rounds to 3, held at 5: at least 15");
	s.current_battle->mode = Battle::Mode::TurnBased;
	BattleHazardMap::set(s, left, 0);
	BattleHazardMap::set(s, tile, 0);
	u->leaveSmokeTrail(s, left);
	check(BattleHazardMap::get(s, left) == 0 && BattleHazardMap::get(s, tile) != 0,
	      "turn-based: the smoke goes on the tile entered");
	s.current_battle->mode = Battle::Mode::RealTime;
	BattleHazardMap::set(s, tile, 0);
	if (alien)
	{
		Vec3<int> at = alien->position;
		Vec3<int> from = {at.x > 0 ? at.x - 1 : at.x + 1, at.y, at.z};
		StateRef<BattleUnit> ref = {&s, alien->id};
		s.current_battle->visibleUnits[s.getPlayer()].erase(ref);
		checkEqual(trail(*alien, from), 0, "no trail where the player does not see the unit");
		s.current_battle->visibleUnits[s.getPlayer()].insert(ref);
		check(trail(*alien, from) > 0, "a trail where the player sees the unit");
		BattleHazardMap::set(s, from, 0);
	}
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
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	checkTables();
	checkGasSpread();
	checkFire();
	checkRates();
	checkItemsInFire();
	checkDebris();
	checkCrashSite();
	checkFlicker();
	checkBodyParts();
	checkDestroyedItems();
	checkUnits();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_hazards passed");
	return EXIT_SUCCESS;
}
