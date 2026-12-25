#include "game/state/battle/battlehazard.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/rules/doodadtype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battlehazard.h"
#include "game/state/tilemap/tileobject_battlemappart.h"

namespace OpenApoc
{

namespace
{
// Fire intensity by age (spec 3.1)
const int FIRE_INTENSITY[] = {5,  10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70,
                              75, 70, 75, 70, 75, 70, 65, 55, 45, 35, 25, 15, 5,  0};
// Smoke and gas spread to one of six neighbours, fire to one of five (spec 3.3, 3.5)
const Vec3<int> GAS_DIRECTIONS[] = {{1, 0, 0},  {0, 1, 0}, {-1, 0, 0},
                                    {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
const Vec3<int> FIRE_DIRECTIONS[] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}, {0, 0, 1}};
// Block column by kind: smoke, alien gas, incendiary, stun gas, explosive, stun, psionic (spec 1)
const int BLOCK_COLUMN[] = {1, 1, 2, 1, 0, 0, 3};
const char *const KIND_DAMAGE_TYPES[] = {"DAMAGETYPE_SMOKE",        "DAMAGETYPE_ANTI-ALIEN_GAS",
                                         "DAMAGETYPE_INCENDIARY",   "DAMAGETYPE_STUN_GAS",
                                         "DAMAGETYPE_EXPLOSIVE",    "DAMAGETYPE_STUN",
                                         "DAMAGETYPE_PSIONIC_BLAST"};

bool inMap(const Battle &b, Vec3<int> pos)
{
	return pos.x >= 0 && pos.y >= 0 && pos.z >= 0 && pos.x < b.size.x && pos.y < b.size.y &&
	       pos.z < b.size.z;
}

int gridIndex(const Battle &b, Vec3<int> pos)
{
	return pos.x + pos.y * b.size.x + pos.z * b.size.x * b.size.y;
}

sp<BattleMapPart> partAt(GameState &state, Vec3<int> pos, TileObject::Type type)
{
	auto &b = *state.current_battle;
	if (!b.map || !inMap(b, pos))
	{
		return nullptr;
	}
	for (auto &obj : b.map->getTile(pos)->ownedObjects)
	{
		if (obj->getType() != type)
		{
			continue;
		}
		auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(obj)->getOwner();
		if (mp->isAlive() && !mp->falling && !mp->isOpenDoorWithoutPart())
		{
			return mp;
		}
	}
	return nullptr;
}

int blockOf(const sp<BattleMapPart> &mp, int column)
{
	static const DamageType::BlockType COLUMNS[] = {
	    DamageType::BlockType::Physical, DamageType::BlockType::Gas, DamageType::BlockType::Fire,
	    DamageType::BlockType::Psionic};
	if (!mp)
	{
		return 0;
	}
	auto it = mp->type->block.find(COLUMNS[column]);
	return it == mp->type->block.end() ? 0 : it->second;
}

// Fire resistance of a part; no part counts as fire-proof (spec 1)
int fireResistOf(const sp<BattleMapPart> &mp) { return mp ? mp->type->fire_resist : 255; }

} // anonymous namespace

sp<BattleMapPart> BattleHazardMap::getPart(GameState &state, Vec3<int> pos, int part)
{
	static const TileObject::Type TYPES[] = {TileObject::Type::Ground, TileObject::Type::LeftWall,
	                                         TileObject::Type::RightWall,
	                                         TileObject::Type::Feature};
	return partAt(state, pos, TYPES[part]);
}

int BattleHazardMap::partBlock(GameState &state, Vec3<int> pos, int part, int column)
{
	return blockOf(getPart(state, pos, part), column);
}

int BattleHazardMap::blockColumn(int kind)
{
	return (kind < 0 || kind > 6) ? 0 : BLOCK_COLUMN[kind];
}

int BattleHazard::getKind() const
{
	return std::max(0, BattleHazardMap::damageTypeKind(damageType));
}

uint8_t BattleHazard::getByte() const { return BattleHazardMap::make(getKind(), power); }

int BattleHazard::getIntensity() const
{
	return getKind() == KIND_FIRE ? BattleHazardMap::fireIntensity(power) : power;
}

int64_t BattleHazard::flickerPeriod = -1;

// Spec 3.7: smoke and gas frame 7 - strength / 8, fire frame 11 - min(intensity / 8, 11); in
// turn-based play a frame above 0 is one lower half of the time, chosen per tile and period
sp<Image> BattleHazard::getFrame() const
{
	if (!hazardType || !hazardType->doodadType || hazardType->doodadType->frames.empty())
	{
		return nullptr;
	}
	auto &frames = hazardType->doodadType->frames;
	int frame = getKind() == KIND_FIRE ? 11 - std::min(getIntensity() / 8, 11) : 7 - power / 8;
	int count = getKind() == KIND_FIRE ? 12 : 8;
	if (flickerPeriod >= 0 && frame > 0)
	{
		// A hash of the tile and the period, so drawing does not use the game's random numbers
		Vec3<int> tile = position;
		uint32_t h = (uint32_t)tile.x * 73856093u ^ (uint32_t)tile.y * 19349663u ^
		             (uint32_t)tile.z * 83492791u ^ (uint32_t)flickerPeriod * 2654435761u;
		h ^= h >> 15;
		h *= 0x2C1B3C6Du;
		h ^= h >> 12;
		if (h & 1)
		{
			frame--;
		}
	}
	frame = clamp(frame * (int)frames.size() / count, 0, (int)frames.size() - 1);
	return frames[frame].image;
}

// Spec 3.7: smoke costs 8 x strength of the 1200 sight budget, gas 4 x strength, fire nothing.
// OpenApoc counts the cost in tiles of its VIEW_DISTANCE.
void BattleHazard::updateTileVisionBlock(GameState &state)
{
	if (!tileObject)
	{
		return;
	}
	int kind = getKind();
	int cost = kind == KIND_SMOKE ? 8 * power : (kind == KIND_FIRE ? 0 : 4 * power);
	int visionBlock = cost * VIEW_DISTANCE / 1200;
	if (tileObject->getOwningTile()->updateVisionBlockage(visionBlock))
	{
		state.current_battle->queueVisionRefresh(position);
	}
}

int BattleHazardMap::fireIntensity(int age)
{
	return (age < 0 || age > 27) ? 0 : FIRE_INTENSITY[age];
}

uint8_t BattleHazardMap::make(int kind, int strength)
{
	strength = clamp(strength, 0, 63);
	if (strength == 0 && kind != BattleHazard::KIND_FIRE)
	{
		return 0;
	}
	return (uint8_t)((kind << 6) | strength);
}

int BattleHazardMap::damageTypeKind(const StateRef<DamageType> &damageType)
{
	if (!damageType)
	{
		return -1;
	}
	for (int i = 0; i < 7; i++)
	{
		if (damageType.id == KIND_DAMAGE_TYPES[i])
		{
			return i;
		}
	}
	return -1;
}

StateRef<DamageType> BattleHazardMap::kindDamageType(GameState &state, int kind)
{
	return {&state, KIND_DAMAGE_TYPES[kind]};
}

void BattleHazardMap::init(GameState &state)
{
	auto &b = *state.current_battle;
	b.hazardGrid.clear();
	b.hazardGrid.resize(b.size.x * b.size.y * b.size.z);
	auto oldHazards = b.hazards;
	for (auto &h : oldHazards)
	{
		Vec3<int> pos = h->position;
		if (!inMap(b, pos) || b.hazardGrid[gridIndex(b, pos)])
		{
			b.hazards.erase(h);
			if (h->tileObject)
			{
				h->tileObject->removeFromMap();
				h->tileObject.reset();
			}
			continue;
		}
		// Hazards of saves made before the original's model: fire in its middle age, smoke and
		// gas at half strength
		if (b.hazardModel == 0)
		{
			h->power = h->getKind() == BattleHazard::KIND_FIRE ? 10 : 32;
		}
		h->hazardType = h->damageType->hazardType;
		b.hazardGrid[gridIndex(b, pos)] = h;
		if (!h->tileObject && b.map)
		{
			b.map->addObjectToMap(h);
		}
		h->updateTileVisionBlock(state);
	}
	b.hazardModel = 1;
}

uint8_t BattleHazardMap::get(GameState &state, Vec3<int> pos)
{
	auto &b = *state.current_battle;
	if (!inMap(b, pos) || b.hazardGrid.empty())
	{
		return 0;
	}
	auto &h = b.hazardGrid[gridIndex(b, pos)];
	return h ? h->getByte() : 0;
}

void BattleHazardMap::set(GameState &state, Vec3<int> pos, uint8_t value)
{
	auto &b = *state.current_battle;
	if (!inMap(b, pos))
	{
		return;
	}
	if (b.hazardGrid.empty())
	{
		b.hazardGrid.resize(b.size.x * b.size.y * b.size.z);
	}
	auto &h = b.hazardGrid[gridIndex(b, pos)];
	if (value == 0)
	{
		if (h)
		{
			if (h->tileObject)
			{
				if (h->tileObject->getOwningTile()->updateVisionBlockage(0))
				{
					b.queueVisionRefresh(pos);
				}
				h->tileObject->removeFromMap();
				h->tileObject.reset();
			}
			b.hazards.erase(h);
			h.reset();
		}
		return;
	}
	auto dt = kindDamageType(state, kind(value));
	if (!h)
	{
		h = mksp<BattleHazard>();
		h->position = Vec3<float>{pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f};
		h->damageType = dt;
		h->hazardType = dt->hazardType;
		b.hazards.insert(h);
		if (b.map)
		{
			b.map->addObjectToMap(h);
		}
	}
	else if (h->damageType != dt)
	{
		h->damageType = dt;
		h->hazardType = dt->hazardType;
	}
	h->power = strength(value);
	h->updateTileVisionBlock(state);
}

void BattleHazardMap::addSmoke(GameState &state, Vec3<int> pos, int amount)
{
	uint8_t value = get(state, pos);
	if (kind(value) == BattleHazard::KIND_FIRE)
	{
		return;
	}
	int smoke = kind(value) == BattleHazard::KIND_SMOKE ? strength(value) : 0;
	set(state, pos, make(BattleHazard::KIND_SMOKE, std::min(63, smoke + amount)));
}

int BattleHazardMap::wallBlock(GameState &state, Vec3<int> from, Vec3<int> to, int column)
{
	if (to.x != from.x)
	{
		// Left wall of the tile on the +x side
		return blockOf(partAt(state, to.x > from.x ? to : from, TileObject::Type::LeftWall),
		               column);
	}
	if (to.y != from.y)
	{
		// Right wall of the tile on the +y side
		return blockOf(partAt(state, to.y > from.y ? to : from, TileObject::Type::RightWall),
		               column);
	}
	return 0;
}

int BattleHazardMap::floorBlock(GameState &state, Vec3<int> from, Vec3<int> to, int column)
{
	if (to.z == from.z)
	{
		return 0;
	}
	// The ground of the upper tile
	return blockOf(partAt(state, to.z > from.z ? to : from, TileObject::Type::Ground), column);
}

// Spec 3.3
int BattleHazardMap::spreadGas(GameState &state, Vec3<int> pos, int strength, int kind)
{
	auto &b = *state.current_battle;
	auto to = pos + GAS_DIRECTIONS[randBoundsInclusive(state.rng, 0, 5)];
	if (!inMap(b, to))
	{
		return strength;
	}
	uint8_t target = get(state, to);
	if (target != 0 && BattleHazardMap::kind(target) != kind)
	{
		return strength;
	}
	int column = BLOCK_COLUMN[kind];
	if (wallBlock(state, pos, to, column) >= strength ||
	    floorBlock(state, pos, to, column) >= strength)
	{
		return strength;
	}
	// The neighbour is read as smoke, so gas into gas averages with 0 (spec 8.4)
	int t = BattleHazardMap::kind(target) == BattleHazard::KIND_SMOKE
	            ? BattleHazardMap::strength(target)
	            : 0;
	int value = (strength + t) / 2;
	if (kind != BattleHazard::KIND_FIRE)
	{
		set(state, to, make(kind, value));
	}
	return value;
}

// Spec 3.5
void BattleHazardMap::spreadFire(GameState &state, Vec3<int> pos, int strength)
{
	auto &b = *state.current_battle;
	int p = strength + randBoundsInclusive(state.rng, 0, 10);
	auto to = pos + FIRE_DIRECTIONS[randBoundsInclusive(state.rng, 0, 4)];
	if (!inMap(b, to))
	{
		return;
	}
	uint8_t target = get(state, to);
	if (kind(target) == BattleHazard::KIND_FIRE && BattleHazardMap::strength(target) != 0)
	{
		return;
	}
	if (wallBlock(state, pos, to, BLOCK_COLUMN[BattleHazard::KIND_FIRE]) >= p)
	{
		return;
	}
	int groundResist = fireResistOf(partAt(state, to, TileObject::Type::Ground));
	int featureResist = fireResistOf(partAt(state, to, TileObject::Type::Feature));
	if (groundResist == 255 && featureResist == 255)
	{
		return;
	}
	if (p > std::min(groundResist, featureResist))
	{
		set(state, to, make(BattleHazard::KIND_FIRE, 1));
	}
}

// Spec 3.4
void BattleHazardMap::updateFire(GameState &state, Vec3<int> pos, uint8_t value)
{
	auto &b = *state.current_battle;
	int age = strength(value);
	int intensity = fireIntensity(age);
	if (intensity == 0)
	{
		return;
	}
	bool topLevel = pos.z >= b.size.z - 1;
	if (pos.x > 0 && pos.x < b.size.x - 1 && pos.y > 0 && pos.y < b.size.y - 1 && !topLevel)
	{
		spreadFire(state, pos, intensity);
	}
	auto feature = partAt(state, pos, TileObject::Type::Feature);
	if (fireIntensity(age + 1) == 0 ||
	    (feature && feature->type->height == 39 && feature->type->fire_resist == 255))
	{
		set(state, pos, 0);
	}
	else
	{
		set(state, pos, make(BattleHazard::KIND_FIRE, age + 1));
		if (!topLevel)
		{
			spreadGas(state, pos, 32, BattleHazard::KIND_SMOKE);
		}
	}
	// Parts burn by their burn time
	auto ground = partAt(state, pos, TileObject::Type::Ground);
	if (feature)
	{
		if (feature->type->fire_burn_time <= age)
		{
			feature->die(state);
		}
	}
	else if (ground)
	{
		if (ground->type->fire_burn_time <= age)
		{
			ground->die(state);
		}
	}
	else
	{
		set(state, pos, 0);
	}
}

void BattleHazardMap::updateRow(GameState &state, int y, int z)
{
	auto &b = *state.current_battle;
	for (int x = 0; x < b.size.x; x++)
	{
		Vec3<int> pos = {x, y, z};
		uint8_t value = get(state, pos);
		if (value == 0)
		{
			continue;
		}
		int k = kind(value);
		if (k == BattleHazard::KIND_FIRE)
		{
			updateFire(state, pos, value);
		}
		else
		{
			set(state, pos, make(k, spreadGas(state, pos, strength(value), k)));
		}
	}
}

void BattleHazardMap::runTicks(GameState &state, int count, bool unitEffects)
{
	auto &b = *state.current_battle;
	if (b.hazardGrid.empty())
	{
		init(state);
	}
	int rows = b.size.y * b.size.z;
	// At least one row a tick (spec 7.9)
	int rowsPerTick = std::max(1, rows / 72);
	for (int i = 0; i < count; i++)
	{
		for (int r = 0; r < rowsPerTick; r++)
		{
			b.hazardRowCursor %= rows;
			updateRow(state, b.hazardRowCursor % b.size.y, b.hazardRowCursor / b.size.y);
			b.hazardRowCursor++;
		}
		if (++b.hazardTickCounter >= 36)
		{
			b.hazardTickCounter = 0;
			if (unitEffects)
			{
				for (auto &u : b.units)
				{
					u.second->applyHazardEffect(state);
				}
			}
			damageItemsInFire(state);
		}
	}
}

void BattleHazardMap::update(GameState &state, unsigned int ticks)
{
	auto &b = *state.current_battle;
	b.hazardTicksAccumulated += ticks;
	int count = b.hazardTicksAccumulated / TICKS_MULTIPLIER;
	b.hazardTicksAccumulated %= TICKS_MULTIPLIER;
	if (count > 0)
	{
		runTicks(state, count, true);
	}
}

// Spec 3.6
void BattleHazardMap::battleStart(GameState &state)
{
	auto &b = *state.current_battle;
	if (b.mission_type != Battle::MissionType::UfoRecovery || !b.battle_map)
	{
		return;
	}
	auto &rubble = b.battle_map->rubble_feature;
	std::list<Vec3<int>> puffs;
	for (auto &mp : b.map_parts)
	{
		if (!mp->isAlive() || mp->falling ||
		    std::find(rubble.begin(), rubble.end(), mp->type) == rubble.end())
		{
			continue;
		}
		puffs.push_back(mp->position);
	}
	for (auto &pos : puffs)
	{
		spreadGas(state, pos, 63, BattleHazard::KIND_SMOKE);
		spreadGas(state, pos, 63, BattleHazard::KIND_SMOKE);
	}
}

// Spec 5: items on fire lose d - d x resistance / 100, never less than 0 (spec 7.7)
void BattleHazardMap::damageItemsInFire(GameState &state)
{
	auto &b = *state.current_battle;
	std::list<sp<BattleItem>> burnt;
	for (auto &item : b.items)
	{
		uint8_t value = get(state, item->position);
		if (value == 0 || kind(value) != BattleHazard::KIND_FIRE)
		{
			continue;
		}
		int d = (fireIntensity(strength(value)) + 19) / 20;
		int loss = std::max(0, d - d * item->item->type->fire_resist / 100);
		if (loss == 0)
		{
			continue;
		}
		item->item->armor -= loss;
		if (item->item->armor <= 0)
		{
			item->item->armor = 0;
			burnt.push_back(item);
		}
	}
	for (auto &item : burnt)
	{
		item->destroyByDamage(state);
	}
}

} // namespace OpenApoc
