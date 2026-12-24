#include "game/state/battle/battleexplosion.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/rules/doodadtype.h"
#include "game/state/shared/aequipment.h"
#include "library/strings_format.h"
#include <cmath>

namespace OpenApoc
{

namespace
{
// Power lost per step by direction, x depletion / 16; index (dx+1) + 3(dy+1) + 9(dz+1) (spec 2.4)
const int STEP_WEIGHT[27] = {34, 30, 34, 30, 26, 30, 34, 30, 34, 22, 16, 22, 16, 0,
                             16, 22, 16, 22, 34, 30, 34, 30, 26, 30, 34, 30, 34};

constexpr int PART_GROUND = 0;
constexpr int PART_LEFT_WALL = 1;
constexpr int PART_RIGHT_WALL = 2;
constexpr int PART_FEATURE = 3;

constexpr int KIND_INCENDIARY = 2;
constexpr int KIND_EXPLOSIVE = 4;
constexpr int KIND_STUN = 5;

// The original's hazard and blast hits land on a random body part; which of its part numbers is
// which of OpenApoc's is not mapped (doc/damage-spec.md question 2)
BodyPart randomBodyPart(GameState &state)
{
	static const BodyPart PARTS[] = {BodyPart::Body, BodyPart::Legs, BodyPart::Helmet,
	                                 BodyPart::LeftArm, BodyPart::RightArm};
	return PARTS[randBoundsInclusive(state.rng, 0, 4)];
}

// Damage a part as high explosive (spec 6.1); true when it was destroyed
bool damagePart(GameState &state, Vec3<int> pos, int part, int damage)
{
	auto mp = BattleHazardMap::getPart(state, pos, part);
	if (!mp)
	{
		return false;
	}
	return mp->applyDamageDirect(state,
	                             StateRef<DamageType>(&state, "DAMAGETYPE_EXPLOSIVE")
	                                 ->dealDamage(damage, mp->type->damageModifier),
	                             true);
}
} // anonymous namespace

Vec3<int> BattleExplosionGrid::tileOf(Vec3<int> cell) const
{
	return centre + cell - Vec3<int>{CENTRE_X, CENTRE_Y, CENTRE_Z};
}

int &BattleExplosionGrid::at(Vec3<int> cell)
{
	return values[cell.x + cell.y * SIZE_X + cell.z * SIZE_X * SIZE_Y];
}

int BattleExplosionGrid::get(Vec3<int> tile) const
{
	auto cell = tile - centre + Vec3<int>{CENTRE_X, CENTRE_Y, CENTRE_Z};
	if (cell.x < min.x || cell.y < min.y || cell.z < min.z || cell.x >= max.x || cell.y >= max.y ||
	    cell.z >= max.z)
	{
		return 0;
	}
	return values[cell.x + cell.y * SIZE_X + cell.z * SIZE_X * SIZE_Y];
}

// One move of a ray from prev to next (spec 2.4)
void BattleExplosionGrid::step(GameState &state, Vec3<int> &prev, Vec3<int> next, int &power,
                               int depletion, int kind)
{
	auto d = next - prev;
	auto oldTile = tileOf(prev);
	auto newTile = tileOf(next);
	int column = BattleHazardMap::blockColumn(kind);
	auto block = [&](Vec3<int> tile, int part)
	{ return BattleHazardMap::partBlock(state, tile, part, column); };

	int &cell = at(next);
	if (cell != 0)
	{
		power = cell;
	}
	else
	{
		// Not cut to a byte (spec 7.3)
		int loss = STEP_WEIGHT[(d.x + 1) + 3 * (d.y + 1) + 9 * (d.z + 1)] * depletion / 16;
		power = std::max(0, power - loss);
	}

	int blocked = 0;
	if (d.z != 0)
	{
		blocked += block(d.z > 0 ? newTile : oldTile, PART_GROUND);
	}
	if (d.x == 0 || d.y == 0)
	{
		if (d.x != 0)
		{
			blocked += block(d.x > 0 ? newTile : oldTile, PART_LEFT_WALL);
		}
		else if (d.y != 0)
		{
			blocked += block(d.y > 0 ? newTile : oldTile, PART_RIGHT_WALL);
		}
	}
	else
	{
		// Two side paths, each costs its stronger wall, at most half the power each
		const Vec3<int> X = {1, 0, 0};
		int a1, a2, b1, b2;
		if (d.x > 0 && d.y > 0)
		{
			a1 = block(oldTile + X, PART_LEFT_WALL);
			a2 = block(newTile, PART_RIGHT_WALL);
			b1 = block(newTile - X, PART_RIGHT_WALL);
			// The original reads this left wall from the right wall table (spec 7.1)
			b2 = block(newTile, PART_LEFT_WALL);
		}
		else if (d.x > 0)
		{
			a1 = block(oldTile, PART_RIGHT_WALL);
			a2 = block(newTile, PART_LEFT_WALL);
			b1 = block(oldTile + X, PART_LEFT_WALL);
			b2 = block(oldTile + X, PART_RIGHT_WALL);
		}
		else if (d.y > 0)
		{
			a1 = block(oldTile, PART_LEFT_WALL);
			a2 = block(newTile, PART_RIGHT_WALL);
			b1 = block(newTile + X, PART_LEFT_WALL);
			b2 = block(newTile + X, PART_RIGHT_WALL);
		}
		else
		{
			a1 = block(oldTile, PART_RIGHT_WALL);
			a2 = block(newTile + X, PART_LEFT_WALL);
			b1 = block(oldTile, PART_LEFT_WALL);
			b2 = block(oldTile - X, PART_RIGHT_WALL);
		}
		int half = power / 2;
		blocked += std::min(std::max(a1, a2), half) + std::min(std::max(b1, b2), power - half);
	}
	auto feature = BattleHazardMap::getPart(state, newTile, PART_FEATURE);
	int featureBlock = block(newTile, PART_FEATURE);
	if (kind != KIND_EXPLOSIVE)
	{
		blocked += featureBlock;
	}
	// The original keeps this total in a byte that wraps round (spec 7.2)
	blocked = std::min(blocked, 255);
	power = std::max(0, power - blocked);
	if (feature && featureBlock == 255)
	{
		power = 0;
	}
	cell = power;
	if (kind == KIND_EXPLOSIVE)
	{
		// Only the feature block; the original takes off the walls again in a tile with no
		// feature (spec 7.4)
		power = std::max(0, power - featureBlock);
	}
	prev = next;
}

// A 3-D line from the centre to the target cell (spec 2.3)
void BattleExplosionGrid::castRay(GameState &state, Vec3<int> target, int power, int depletion,
                                  int kind)
{
	Vec3<int> prev = {CENTRE_X, CENTRE_Y, CENTRE_Z};
	Vec3<int> p = prev;
	int adx = std::abs(target.x - p.x), ady = std::abs(target.y - p.y),
	    adz = std::abs(target.z - p.z);
	int sx = target.x < p.x ? -1 : 1, sy = target.y < p.y ? -1 : 1, sz = target.z < p.z ? -1 : 1;
	auto move = [&]() { step(state, prev, p, power, depletion, kind); };

	if (ady < adx && adz < adx)
	{
		// Along x; a z step is a move of its own after the flat move
		int ey = 0, ez = 0;
		while (p.x != target.x)
		{
			move();
			ey += 2 * ady;
			p.x += sx;
			if (ey > adx)
			{
				p.y += sy;
				ey -= 2 * adx;
			}
			ez += 2 * adz;
			if (ez > adx)
			{
				move();
				ez -= 2 * adx;
				p.z += sz;
			}
		}
	}
	else if (ady >= adx && adz < ady)
	{
		// Along y
		int ex = 0, ez = 0;
		while (p.y != target.y)
		{
			move();
			p.y += sy;
			ex += 2 * adx;
			if (ex > ady)
			{
				ex -= 2 * ady;
				p.x += sx;
			}
			ez += 2 * adz;
			if (ez > ady)
			{
				move();
				ez -= 2 * ady;
				p.z += sz;
			}
		}
	}
	else
	{
		// Along z; the y error is compared with the x distance (spec 2.3, 8.3)
		int ey = 0, ex = 0;
		while (p.z != target.z)
		{
			move();
			ey += 2 * ady;
			p.z += sz;
			if (ey > adx)
			{
				p.y += sy;
				ey -= 2 * adz;
			}
			ex += 2 * adx;
			if (ex > adz)
			{
				p.x += sx;
				ex -= 2 * adz;
			}
		}
	}
	move();
}

BattleExplosionGrid BattleExplosionGrid::compute(GameState &state, Vec3<int> position, int power,
                                                 int depletion, int kind)
{
	auto &b = *state.current_battle;
	BattleExplosionGrid grid;
	grid.values.resize(SIZE_X * SIZE_Y * SIZE_Z, 0);

	// Spec 2.1
	power = clamp(power, 0, 255);
	depletion = std::max(depletion, 0);
	if (depletion * 10 < power)
	{
		depletion = power / 10 + 1;
	}

	// Spec 2.2: a blast on top of tall scenery starts a level up
	grid.centre = position;
	if (position.z + 1 < b.size.z)
	{
		auto feature = BattleHazardMap::getPart(state, position, PART_FEATURE);
		auto above = position + Vec3<int>{0, 0, 1};
		auto groundAbove = BattleHazardMap::getPart(state, above, PART_GROUND);
		if (feature && feature->type->height > 10 &&
		    !BattleHazardMap::getPart(state, above, PART_FEATURE) &&
		    (!groundAbove || !groundAbove->type->floor))
		{
			grid.centre = above;
		}
	}
	auto &c = grid.centre;
	grid.min = {std::max(0, CENTRE_X - c.x), std::max(0, CENTRE_Y - c.y),
	            std::max(0, CENTRE_Z - c.z)};
	grid.max = {std::min(SIZE_X, b.size.x + CENTRE_X - c.x),
	            std::min(SIZE_Y, b.size.y + CENTRE_Y - c.y),
	            std::min(SIZE_Z, b.size.z + CENTRE_Z - c.z)};

	for (int z = grid.min.z; z < grid.max.z; z++)
	{
		for (int y = grid.min.y; y < grid.max.y; y++)
		{
			for (int x = grid.min.x; x < grid.max.x; x++)
			{
				if (grid.at({x, y, z}) == 0)
				{
					grid.castRay(state, {x, y, z}, power, depletion, kind);
				}
			}
		}
	}
	return grid;
}

int BattleExplosion::delayTicks(int kind, int power, int depletion)
{
	if (kind != KIND_EXPLOSIVE && kind != KIND_INCENDIARY)
	{
		return TICKS_MULTIPLIER;
	}
	return (power / std::max(1, depletion) / 2 * 2 + 11) * TICKS_MULTIPLIER;
}

BattleExplosion::BattleExplosion(Vec3<int> position, StateRef<DamageType> damageType, int power,
                                 int depletionRate, bool instant, StateRef<Organisation> ownerOrg,
                                 StateRef<BattleUnit> ownerUnit)
    : position(position), power(power), depletionRate(depletionRate), damageType(damageType),
      ownerUnit(ownerUnit), ownerOrganisation(ownerOrg)
{
	ticksUntilEffect =
	    instant ? 0 : delayTicks(BattleHazardMap::damageTypeKind(damageType), power, depletionRate);
}

void BattleExplosion::update(GameState &state, unsigned int ticks)
{
	ticksUntilEffect -= ticks;
	if (ticksUntilEffect > 0)
	{
		return;
	}
	auto self = shared_from_this();
	state.current_battle->explosions.erase(self);
	applyEffect(state);
}

void BattleExplosion::placeDoodads(GameState &state)
{
	int kind = BattleHazardMap::damageTypeKind(damageType);
	if (kind < 0 || kind > KIND_STUN)
	{
		return;
	}
	auto grid = BattleExplosionGrid::compute(state, position, power, depletionRate, kind);
	for (int z = grid.min.z; z < grid.max.z; z++)
	{
		for (int y = grid.min.y; y < grid.max.y; y++)
		{
			for (int x = grid.min.x; x < grid.max.x; x++)
			{
				auto tile = grid.tileOf({x, y, z});
				if (grid.get(tile) <= 24)
				{
					continue;
				}
				auto doodadType = damageType->explosionDoodad;
				if (!doodadType)
				{
					// Sprite by direction: four-directional within 22.5 degrees of an axis
					auto velocity = tile - position;
					auto absx = std::abs(velocity.x);
					velocity.x /= std::max(1, absx);
					auto absy = std::abs(velocity.y);
					velocity.y /= std::max(1, absy);
					if (velocity.x != 0 && velocity.y != 0 &&
					    (float)std::min(absx, absy) / std::max(absx, absy) < 0.414)
					{
						if (absx > absy)
							velocity.y = 0;
						else
							velocity.x = 0;
					}
					doodadType = {&state, format("DOODAD_BATTLE_EXPLOSION_{0}{1}", velocity.x + 1,
					                             velocity.y + 1)};
				}
				state.current_battle->placeDoodad(
				    doodadType, Vec3<float>{tile.x + 0.5f, tile.y + 0.5f, tile.z + 0.5f});
			}
		}
	}
}

// Spec 2.5
void BattleExplosion::applyEffect(GameState &state)
{
	auto &b = *state.current_battle;
	b.notifyAction(position);
	int kind = BattleHazardMap::damageTypeKind(damageType);
	if (kind < 0 || kind > KIND_STUN)
	{
		return;
	}
	auto grid = BattleExplosionGrid::compute(state, position, power, depletionRate, kind);
	StateRef<DamageType> dtExplosive = {&state, "DAMAGETYPE_EXPLOSIVE"};
	StateRef<DamageType> dtStun = {&state, "DAMAGETYPE_STUN"};

	// Map tiles and hazards
	for (int z = grid.min.z; z < grid.max.z; z++)
	{
		for (int y = grid.min.y; y < grid.max.y; y++)
		{
			for (int x = grid.min.x; x < grid.max.x; x++)
			{
				auto tile = grid.tileOf({x, y, z});
				int v = grid.get(tile);
				if (kind == KIND_EXPLOSIVE && v > 0)
				{
					// The tile's parts, the walls on its +x and +y sides and the ground above
					std::list<std::pair<Vec3<int>, int>> parts = {{tile, PART_GROUND},
					                                              {tile, PART_LEFT_WALL},
					                                              {tile, PART_RIGHT_WALL},
					                                              {tile, PART_FEATURE}};
					if (tile.x < b.size.x - 1)
						parts.emplace_back(tile + Vec3<int>{1, 0, 0}, PART_LEFT_WALL);
					if (tile.y < b.size.y - 1)
						parts.emplace_back(tile + Vec3<int>{0, 1, 0}, PART_RIGHT_WALL);
					if (tile.z < b.size.z - 1)
						parts.emplace_back(tile + Vec3<int>{0, 0, 1}, PART_GROUND);
					for (auto &p : parts)
					{
						if (damagePart(state, p.first, p.second, v))
						{
							// 15 more smoke, at most 63 (spec 7.5)
							uint8_t h = BattleHazardMap::get(state, p.first);
							int smoke = BattleHazardMap::kind(h) == BattleHazard::KIND_SMOKE
							                ? BattleHazardMap::strength(h)
							                : 0;
							BattleHazardMap::set(state, p.first,
							                     BattleHazardMap::make(BattleHazard::KIND_SMOKE,
							                                           std::min(smoke + 15, 63)));
						}
					}
				}
				else if (kind == KIND_INCENDIARY && v > 24)
				{
					for (int part = PART_GROUND; part <= PART_FEATURE; part++)
					{
						damagePart(state, tile, part, v / 2);
					}
					if (BattleHazardMap::getPart(state, tile, PART_GROUND) ||
					    BattleHazardMap::getPart(state, tile, PART_FEATURE))
					{
						BattleHazardMap::set(
						    state, tile,
						    BattleHazardMap::make(BattleHazard::KIND_FIRE,
						                          randBoundsInclusive(state.rng, 0, 4) + 1));
					}
				}
				else if (kind != KIND_EXPLOSIVE && kind != KIND_INCENDIARY && kind != KIND_STUN &&
				         v > 24)
				{
					BattleHazardMap::set(state, tile, BattleHazardMap::make(kind, std::min(v, 63)));
				}
			}
		}
	}

	// Units, one test each at the unit's own tile
	if (kind == KIND_EXPLOSIVE || kind == KIND_INCENDIARY || kind == KIND_STUN)
	{
		std::list<sp<BattleUnit>> units;
		for (auto &u : b.units)
		{
			if (!u.second->isDead() && !u.second->retreated && u.second->tileObject)
			{
				units.push_back(u.second);
			}
		}
		for (auto &u : units)
		{
			int v = grid.get(u->position);
			if (v == 0 || u->isDead())
			{
				continue;
			}
			if (kind == KIND_EXPLOSIVE)
			{
				u->applyDamage(state, v, dtExplosive, randomBodyPart(state), DamageSource::Hazard,
				               ownerUnit);
				if (v > 8 && !u->isDead())
				{
					u->applyDamage(state, v / 8, dtStun, randomBodyPart(state),
					               DamageSource::Hazard, ownerUnit);
				}
			}
			else if (kind == KIND_INCENDIARY && v > 24)
			{
				u->burning = v;
				u->burningAttacker = ownerUnit;
				u->applyBurnHit(state, v);
				if (!u->isDead())
				{
					u->applyDamage(state, v / 8, dtStun, randomBodyPart(state),
					               DamageSource::Hazard, ownerUnit);
				}
			}
			else if (kind == KIND_STUN)
			{
				u->applyDamage(state, v, dtStun, randomBodyPart(state), DamageSource::Hazard,
				               ownerUnit);
			}
		}
	}

	// Items on the ground lose the value from their armour points
	if (kind == KIND_EXPLOSIVE)
	{
		std::list<sp<BattleItem>> destroyed;
		for (auto &i : b.items)
		{
			int v = grid.get(i->position);
			if (v == 0)
			{
				continue;
			}
			i->item->armor -= v;
			if (i->item->armor < 1)
			{
				i->item->armor = 0;
				destroyed.push_back(i);
			}
		}
		for (auto &i : destroyed)
		{
			i->destroyByDamage(state);
		}
	}
}

} // namespace OpenApoc
