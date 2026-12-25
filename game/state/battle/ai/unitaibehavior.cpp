#include "game/state/battle/ai/unitaibehavior.h"
#include "game/state/battle/ai/aidecision.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include <algorithm>
#include <cmath>

namespace OpenApoc
{

namespace
{
static const std::tuple<AIDecision, bool> NULLTUPLE2 = std::make_tuple(AIDecision(), false);

// The original's eight directions, clockwise from -y (table 0x1B2468)
static const Vec2<int> DIRECTIONS[8] = {{0, -1}, {1, -1}, {1, 0},  {1, 1},
                                        {0, 1},  {-1, 1}, {-1, 0}, {-1, -1}};
// One original tick is 4 OpenApoc ticks; the positioning runs every 18 of them per unit
static const uint64_t POSITIONING_INTERVAL = 18 * 4;
static const Vec3<int> NO_TILE = {-1, -1, -1};

bool inMap(GameState &state, Vec3<int> p)
{
	auto &size = state.current_battle->size;
	return p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < size.x && p.y < size.y && p.z < size.z;
}

// The wall part's height when it blocks movement (impassable, or a closed door)
int blockingWallHeight(GameState &state, Vec3<int> pos, int part)
{
	if (!inMap(state, pos))
	{
		return 0;
	}
	auto mp = BattleHazardMap::getPart(state, pos, part);
	if (!mp)
	{
		return 0;
	}
	const bool closedDoor = mp->type->door && mp->door && !mp->door->open;
	return (mp->type->movement_cost == 255 || closedDoor) ? mp->type->height : 0;
}

bool hostileEitherWay(const BattleUnit &a, const BattleUnit &b)
{
	return a.owner->isRelatedTo(b.owner) == Organisation::Relation::Hostile ||
	       b.owner->isRelatedTo(a.owner) == Organisation::Relation::Hostile;
}

bool seenBySide(GameState &state, const StateRef<Organisation> &side, const BattleUnit &v)
{
	auto &battle = *state.current_battle;
	auto it = battle.visibleUnits.find(side);
	return it != battle.visibleUnits.end() && it->second.find({&state, v.id}) != it->second.end();
}

// Relation weight of the original's table 0x1D3428
int relationWeight(const StateRef<Organisation> &org, const StateRef<Organisation> &other)
{
	if (org == other)
	{
		return 100;
	}
	switch (org->isRelatedTo(other))
	{
		case Organisation::Relation::Allied:
			return 100;
		case Organisation::Relation::Unfriendly:
			return -45;
		case Organisation::Relation::Hostile:
			return -100;
		default:
			return 0;
	}
}

void countRelation(UnitAIBehavior::FireLine &line, int relation)
{
	line.sum -= relation;
	if (relation > 50)
	{
		line.friends++;
	}
	else if (relation < -50)
	{
		line.enemies++;
	}
	else
	{
		line.others++;
	}
}

// 16 + 2 x the largest + the middle + the smallest difference in tiles (0x49B00)
int sortedDistance(Vec3<int> a, Vec3<int> b)
{
	int d[3] = {std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)};
	std::sort(d, d + 3);
	return 16 + 2 * d[2] + d[1] + d[0];
}

Vec3<int> fine(Vec3<float> p) { return {(int)(p.x * 24), (int)(p.y * 24), (int)(p.z * 40)}; }

int fullHeight(const BattleUnit &u) { return u.agent->type->bodyType->maxHeight; }

int stanceHeight(const BattleUnit &u)
{
	return BattleUnit::getStanceHeight(fullHeight(u), u.current_body_state);
}

int eyeZ(const BattleUnit &u)
{
	return (int)u.position.z * 40 + BattleUnit::getEyeHeight(fullHeight(u), u.current_body_state);
}

bool canMoveAtAll(const BattleUnit &u)
{
	return u.agent->type->bodyType->allowed_movement_states.size() > 1;
}

bool holdsWeapon(const BattleUnit &u)
{
	for (auto &e : {u.agent->rightHandItem, u.agent->leftHandItem})
	{
		if (e && e->type->type == AEquipmentType::Type::Weapon)
		{
			return true;
		}
	}
	return false;
}

// Whether a unit is in contact (0x69750): it sees a conscious enemy, has a target or holds cover
bool inContact(BattleUnit &u)
{
	if ((u.targetUnit && u.targetUnit->isConscious()) || u.coverTimer > 0)
	{
		return true;
	}
	for (auto &v : u.visibleUnits)
	{
		if (v->isConscious() && hostileEitherWay(u, *v))
		{
			return true;
		}
	}
	return false;
}

// An explosive payload's blast at the point, as the line of fire counts (0x7DC50): the known
// units within its reach that it can harm
UnitAIBehavior::FireLine blastLine(GameState &state, BattleUnit &u, const AEquipmentType &payload,
                                   Vec3<int> point)
{
	UnitAIBehavior::FireLine line;
	const int kind =
	    payload.damage_type ? BattleHazardMap::damageTypeKind(payload.damage_type) : -1;
	const int reach = std::max(1, payload.damage / std::max(1, payload.explosion_depletion_rate));
	for (auto &e : state.current_battle->units)
	{
		auto &v = *e.second;
		if (v.isDead() || v.retreated || !v.tileObject)
		{
			continue;
		}
		const auto d = (Vec3<int>)v.position - point;
		if (std::abs(d.x) > std::min(11, reach) || std::abs(d.y) > std::min(11, reach) ||
		    std::abs(d.z) > std::min(7, reach))
		{
			continue;
		}
		if (v.owner != u.owner && !seenBySide(state, u.owner, v))
		{
			continue;
		}
		if (kind >= 0 && kind <= 3 &&
		    !(UnitAIBehavior::hazardVulnerability(state, v) & (1u << kind)))
		{
			continue;
		}
		countRelation(line, relationWeight(u.owner, v.owner));
	}
	return line;
}

// Whether an explosive weapon may fire at the point for the unit's behaviour (0x613D0)
bool explosiveAllowed(GameState &state, BattleUnit &u, AEquipment &weapon, Vec3<int> point)
{
	auto payload = weapon.getPayloadType();
	if (!payload || payload->explosion_depletion_rate == 0)
	{
		return true;
	}
	const auto line = blastLine(state, u, *payload, point);
	if (line.friends == 0)
	{
		return true;
	}
	switch (UnitAIBehavior::behaviourOf(u))
	{
		case 1:
			return line.sum > 19;
		case 2:
			return line.sum >= 0;
		default:
			return false;
	}
}

void goToCover(GameState &state, BattleUnit &u, int behaviour)
{
	// 0x66FD0: hold the cover 4 steps when safe, 3 when cautious; a cautious unit goes on with
	// its move afterwards, a safe one stays
	u.coverTimer = behaviour == 0 ? 4 : 3;
	u.coverResume = NO_TILE;
	if (behaviour == 1)
	{
		for (auto &m : u.missions)
		{
			if (m->type == BattleUnitMission::Type::GotoLocation)
			{
				u.coverResume = m->targetLocation;
				break;
			}
		}
	}
	u.setMission(state, BattleUnitMission::gotoLocation(u, u.coverTarget));
}

void resumeAfterCover(GameState &state, BattleUnit &u)
{
	// 0x66E10: back on the way to where it was going
	auto resume = u.coverResume;
	u.coverResume = NO_TILE;
	if (resume.z >= 0 && resume != (Vec3<int>)u.position)
	{
		u.setMission(state, BattleUnitMission::gotoLocation(u, resume));
	}
}
} // namespace

UnitAIBehavior::UnitAIBehavior() { type = Type::Behavior; }

void UnitAIBehavior::reset(GameState &, BattleUnit &) {}

int UnitAIBehavior::tileDistance(Vec3<int> a, Vec3<int> b)
{
	const int dx = std::abs(a.x - b.x);
	const int dy = std::abs(a.y - b.y);
	return 2 * std::max(dx, dy) + std::min(dx, dy);
}

int UnitAIBehavior::mapDistance(Vec3<int> a, Vec3<int> b)
{
	const int h = tileDistance(a, b);
	const int v = 2 * std::abs(a.z - b.z);
	return (2 * std::max(h, v) + std::min(h, v)) / 2;
}

int UnitAIBehavior::coverWindow(bool turnBased, bool cautious, int nearestEnemy)
{
	if (turnBased)
	{
		return 9;
	}
	if (cautious)
	{
		return 3;
	}
	// Thresholds 5, 9 and 14 (0x292E58)
	return nearestEnemy <= 5 ? 3 : nearestEnemy <= 9 ? 5 : nearestEnemy <= 14 ? 7 : 9;
}

std::vector<Vec3<int>> UnitAIBehavior::tileLine(Vec3<int> from, Vec3<int> to)
{
	// 0x1ED10 / 0x1EF90: a horizontal line whose major axis steps every time, and a height line
	// against the horizontal length; the longer of the two drives the steps
	std::vector<Vec3<int>> line;
	const int sx = to.x >= from.x ? 1 : -1;
	const int sy = to.y >= from.y ? 1 : -1;
	const int sz = to.z >= from.z ? 1 : -1;
	const int dx = std::abs(to.x - from.x);
	const int dy = std::abs(to.y - from.y);
	const int dz = std::abs(to.z - from.z);
	const bool yMajor = dx < dy;
	const Vec2<int> straight = yMajor ? Vec2<int>{0, sy} : Vec2<int>{sx, 0};
	const int hMajor = std::max(dx, dy);
	const int hMinor = std::min(dx, dy);
	int hError = hMajor;
	const bool horizontalMajor = dz < hMajor;
	const int zMajor = horizontalMajor ? hMajor : dz;
	const int zMinor = horizontalMajor ? dz : hMajor;
	int zError = zMajor;
	auto cur = from;
	for (int guard = 0; cur != to && guard < 1000; guard++)
	{
		zError -= 2 * zMinor;
		bool minorStep = false;
		if (zError < 1)
		{
			zError += 2 * zMajor;
			minorStep = true;
		}
		// The height steps on a minor step, or every time when it is the longer
		if (minorStep || !horizontalMajor)
		{
			cur.z += sz;
		}
		// The horizontal steps every time when it is the longer, else on a minor step
		if (minorStep || horizontalMajor)
		{
			const int e = hError - 2 * hMinor;
			if (e < 1)
			{
				cur.x += sx;
				cur.y += sy;
				hError = e + 2 * hMajor;
			}
			else
			{
				cur.x += straight.x;
				cur.y += straight.y;
				hError = e;
			}
		}
		line.push_back(cur);
	}
	return line;
}

int UnitAIBehavior::wallBetween(Vec3<int> prev, Vec3<int> cur, int z, const WallHeight &wall)
{
	// 0x68BD0: the walls crossed between neighbours, the first that blocks counting
	const int x1 = prev.x, y1 = prev.y;
	const int dx = cur.x - prev.x, dy = cur.y - prev.y;
	std::vector<std::tuple<int, int, int>> parts;
	if (dx == 0 && dy == -1)
	{
		parts = {{x1, y1, 2}};
	}
	else if (dx == 1 && dy == -1)
	{
		parts = {{x1, y1, 2}, {x1 + 1, y1, 1}, {x1 + 1, y1, 2}, {cur.x, cur.y, 1}};
	}
	else if (dx == 1 && dy == 0)
	{
		parts = {{cur.x, cur.y, 1}};
	}
	else if (dx == 1 && dy == 1)
	{
		parts = {{x1, y1 + 1, 2}, {x1 + 1, y1, 1}, {cur.x, cur.y, 1}, {cur.x, cur.y, 2}};
	}
	else if (dx == 0 && dy == 1)
	{
		parts = {{cur.x, cur.y, 2}};
	}
	else if (dx == -1 && dy == 1)
	{
		parts = {{x1, y1, 1}, {x1, y1 + 1, 1}, {x1, y1 + 1, 2}, {cur.x, cur.y, 2}};
	}
	else if (dx == -1 && dy == 0)
	{
		parts = {{x1, y1, 1}};
	}
	else if (dx == -1 && dy == -1)
	{
		parts = {{x1, y1, 1}, {x1, y1, 2}, {x1 - 1, y1, 2}, {x1, y1 - 1, 1}};
	}
	for (auto &[x, y, part] : parts)
	{
		const int h = wall({x, y, z}, part);
		if (h != 0)
		{
			return h;
		}
	}
	return 0;
}

int UnitAIBehavior::coverFrom(Vec3<int> from, Vec3<int> to, const WallHeight &wall,
                              const std::function<int(Vec3<int>)> &featureHeight,
                              const std::function<bool(Vec3<int>)> &floor)
{
	// 0x214E0: walks the line from the viewer to the tile; the cover is what stands right next
	// to the tile, and anything full (39) further away hides the tile
	int cover = 0;
	bool found = false;
	auto prev = from;
	for (auto &cur : tileLine(from, to))
	{
		if (cur.z == to.z)
		{
			const int w = wallBetween(prev, cur, cur.z, wall);
			found = w != 0;
			if (w != 0)
			{
				cover = w;
			}
			if (cur == to)
			{
				return cover;
			}
			if (!found && featureHeight(cur) >= 8)
			{
				cover = featureHeight(cur);
				found = true;
			}
		}
		else
		{
			const int level = cur.z < to.z ? cur.z : prev.z;
			if (floor({cur.x, cur.y, level}))
			{
				cover = 39;
				found = true;
			}
		}
		if (cur == to)
		{
			return cover;
		}
		const bool near = std::abs(cur.x - to.x) <= 1 && std::abs(cur.y - to.y) <= 1 &&
		                  std::abs(cur.z - to.z) <= 1;
		if (!near)
		{
			if (cover > 38)
			{
				return -1;
			}
			cover = 0;
			found = false;
		}
		else if (found)
		{
			return cover;
		}
		prev = cur;
	}
	return cover;
}

int UnitAIBehavior::coverScore(int cover, int unitHeight, int distUnit, int near, int distStep,
                               bool heldTarget)
{
	// 0x673A0
	if (cover <= 0)
	{
		return 0;
	}
	int score = 2 * (cover > unitHeight ? 39 : cover) + 5 * (20 - distUnit) + 2 * near +
	            2 * (30 - 2 * distStep);
	if (heldTarget)
	{
		score = score * 130 / 100;
	}
	return score;
}

int UnitAIBehavior::hazardDanger(uint8_t hazard, unsigned vulnerable)
{
	// 0x49E10
	if (hazard == 0)
	{
		return 0;
	}
	const int kind = BattleHazardMap::kind(hazard);
	const int strength = BattleHazardMap::strength(hazard);
	if (!(vulnerable & (1u << kind)))
	{
		return 0;
	}
	switch (kind)
	{
		case BattleHazard::KIND_SMOKE:
			return strength / 12;
		case BattleHazard::KIND_FIRE:
			return BattleHazardMap::fireIntensity(strength) / 2;
		default:
			return strength / 3;
	}
}

bool UnitAIBehavior::fireLineAllows(int behaviour, const FireLine &line)
{
	// 0xBD6B0 on the counts of 0x635E0
	switch (behaviour)
	{
		case 0:
			return line.friends == 0;
		case 1:
			return line.sum >= 0 || line.friends == 0;
		default:
			return line.sum >= -100;
	}
}

int UnitAIBehavior::targetScore(int fineDistance, bool targetsUnit, bool shotAtUnit, bool lastSeen,
                                bool currentTarget, bool orderTarget)
{
	// 0x67B60
	const int closeness = 2000 - fineDistance;
	int score = closeness * closeness / 1000;
	if (targetsUnit)
	{
		score = score * 120 / 100;
	}
	if (shotAtUnit)
	{
		score = score * 130 / 100;
	}
	if (lastSeen)
	{
		score = score * 120 / 100;
	}
	if (currentTarget)
	{
		score = score * 130 / 100;
	}
	if (orderTarget)
	{
		score = score * 175 / 100;
	}
	return score;
}

bool UnitAIBehavior::coverWorthIt(int distTarget, int distCover, int behaviour)
{
	// 0x691B0
	return distTarget - 2 * distCover - 2 * behaviour >= 10;
}

int UnitAIBehavior::reactionChoice(int behaviour, bool canFire, bool canMove, int timeUnits,
                                   int moveCost, int fireCost)
{
	// 0xBD3E0
	switch (behaviour)
	{
		case 0:
			return canMove ? 2 : 0;
		case 1:
			if (canFire)
			{
				return (canMove && moveCost > 0 && timeUnits < moveCost + fireCost) ? 2 : 1;
			}
			return canMove ? 2 : 0;
		default:
			return canFire ? 1 : 0;
	}
}

int UnitAIBehavior::behaviourOf(const BattleUnit &u)
{
	switch (u.behavior_mode)
	{
		case BattleUnit::BehaviorMode::Evasive:
			return 0;
		case BattleUnit::BehaviorMode::Normal:
			return 1;
		case BattleUnit::BehaviorMode::Aggressive:
			return 2;
	}
	return 1;
}

unsigned UnitAIBehavior::hazardVulnerability(GameState &state, BattleUnit &u)
{
	// 0x49EC0: a kind harms a unit whose body it can harm, unless a human's armour stops it (the
	// helmet for smoke, every armour part for the others)
	unsigned result = 0;
	static const EquipmentSlotType ARMOUR[] = {
	    EquipmentSlotType::ArmorHelmet, EquipmentSlotType::ArmorBody,
	    EquipmentSlotType::ArmorLeftHand, EquipmentSlotType::ArmorRightHand,
	    EquipmentSlotType::ArmorLegs};
	for (int kind = 0; kind < 4; kind++)
	{
		auto dt = BattleHazardMap::kindDamageType(state, kind);
		if (!dt)
		{
			continue;
		}
		auto harms = [&](const StateRef<DamageModifier> &modifier)
		{
			auto it = dt->modifiers.find(modifier);
			return it == dt->modifiers.end() || it->second != 0;
		};
		bool armourLets = true;
		if (u.agent->type->bodyKind == 0)
		{
			armourLets = false;
			const int parts = kind == BattleHazard::KIND_SMOKE ? 1 : 5;
			for (int i = 0; i < parts; i++)
			{
				auto a = u.agent->getFirstItemInSlot(ARMOUR[i]);
				if (!a || harms(a->type->damage_modifier))
				{
					armourLets = true;
					break;
				}
			}
		}
		if (armourLets && harms(u.agent->type->damage_modifier))
		{
			result |= 1u << kind;
		}
	}
	return result;
}

bool UnitAIBehavior::tileHasCover(GameState &state, Vec3<int> pos)
{
	// 0x67930: an impassable wall on one of its four sides, or a feature higher than 5 on one of
	// the eight tiles around; never an exit tile
	auto impassable = [&](Vec3<int> p, int part)
	{
		if (!inMap(state, p))
		{
			return false;
		}
		auto mp = BattleHazardMap::getPart(state, p, part);
		return mp && mp->type->movement_cost == 255;
	};
	bool cover = impassable(pos, 1) || impassable(pos, 2) ||
	             impassable({pos.x + 1, pos.y, pos.z}, 1) ||
	             impassable({pos.x, pos.y + 1, pos.z}, 2);
	for (int i = 0; i < 8 && !cover; i++)
	{
		const Vec3<int> n = {pos.x + DIRECTIONS[i].x, pos.y + DIRECTIONS[i].y, pos.z};
		if (!inMap(state, n))
		{
			continue;
		}
		auto mp = BattleHazardMap::getPart(state, n, 3);
		if (mp && mp->type->height > 5)
		{
			cover = true;
		}
	}
	if (cover)
	{
		auto ground = BattleHazardMap::getPart(state, pos, 0);
		if (ground && ground->type->exit)
		{
			cover = false;
		}
	}
	return cover;
}

bool UnitAIBehavior::canWalkTo(GameState &state, BattleUnit &u, Vec3<int> pos)
{
	// 0x217E0: from the unit, step each time to the passable neighbour that is nearest to the
	// tile (map distance, strictly nearer, the first in the original's order on a tie); on the
	// same level only the eight horizontal neighbours
	auto &map = *state.current_battle->map;
	BattleUnitTileHelper helper{map, u};
	Vec3<int> cur = u.position;
	int best = mapDistance(cur, pos);
	const bool sameLevel = cur.z == pos.z;
	for (int guard = 0; cur != pos && guard < 200; guard++)
	{
		Vec3<int> next = NO_TILE;
		for (int i = 0; i < 26; i++)
		{
			if (sameLevel && i > 7)
			{
				break;
			}
			Vec3<int> n = cur;
			if (i < 24)
			{
				n.x += DIRECTIONS[i % 8].x;
				n.y += DIRECTIONS[i % 8].y;
				n.z += i / 8 == 1 ? 1 : i / 8 == 2 ? -1 : 0;
			}
			else
			{
				n.z += i == 24 ? 1 : -1;
			}
			if (!inMap(state, n))
			{
				continue;
			}
			const int d = mapDistance(n, pos);
			if (d < best && helper.canEnterTile(map.getTile(cur), map.getTile(n)))
			{
				best = d;
				next = n;
			}
		}
		if (next.z < 0)
		{
			return false;
		}
		cur = next;
	}
	return cur == pos;
}

Vec3<int> UnitAIBehavior::findCoverTile(GameState &state, BattleUnit &u)
{
	auto &battle = *state.current_battle;
	auto &map = *battle.map;
	const Vec3<int> self = u.position;
	const int behaviour = behaviourOf(u);
	const unsigned vulnerable = hazardVulnerability(state, u);

	// Nearest known enemy (0x677E0): the target, else the side's seen enemies, map distance / 2
	int nearest = 20;
	if (u.targetUnit && u.targetUnit->isConscious())
	{
		nearest = mapDistance(self, u.targetUnit->position) / 2;
	}
	if (nearest > 19)
	{
		for (auto &e : battle.units)
		{
			auto &v = *e.second;
			if (!v.isConscious() || !hostileEitherWay(u, v) || !seenBySide(state, u.owner, v))
			{
				continue;
			}
			nearest = std::min(nearest, mapDistance(self, v.position) / 2);
		}
	}
	const int size = coverWindow(battle.mode == Battle::Mode::TurnBased, behaviour == 1, nearest);

	// The enemies the score looks at (0x67760, 0x63100): known, conscious, hostile either way,
	// facing the unit and within 44
	struct Watcher
	{
		Vec3<int> tile;
		int distance;
	};
	std::vector<Watcher> watchers;
	for (auto &e : battle.units)
	{
		auto &v = *e.second;
		if (&v == &u || !v.isConscious() || !hostileEitherWay(u, v))
		{
			continue;
		}
		const bool known = (u.targetUnit && u.targetUnit.id == e.first) ||
		                   (u.focusUnit && u.focusUnit.id == e.first) ||
		                   seenBySide(state, u.owner, v);
		if (!known || !BattleUnit::isInViewCone(v.facing, v.position, u.position))
		{
			continue;
		}
		const int d = tileDistance(v.position, self);
		if (d <= 44)
		{
			watchers.push_back({(Vec3<int>)v.position, d});
		}
	}

	WallHeight wall = [&](Vec3<int> p, int part) { return blockingWallHeight(state, p, part); };
	auto feature = [&](Vec3<int> p)
	{
		auto mp = inMap(state, p) ? BattleHazardMap::getPart(state, p, 3) : nullptr;
		return mp ? mp->type->height : 0;
	};
	auto floor = [&](Vec3<int> p)
	{
		auto mp = inMap(state, p) ? BattleHazardMap::getPart(state, p, 0) : nullptr;
		return mp && mp->type->floor;
	};
	const Vec3<int> step = u.isMoving() ? (Vec3<int>)u.goalPosition : self;

	struct Candidate
	{
		Vec3<int> tile;
		int score;
	};
	std::vector<Candidate> candidates;
	const int x0 = self.x - size / 2;
	const int y0 = self.y - size / 2;
	for (int x = x0; x < x0 + size; x++)
	{
		for (int y = y0; y < y0 + size; y++)
		{
			const Vec3<int> c = {x, y, self.z};
			if (!inMap(state, c) || !map.getTile(c)->getCanStand(u.isLarge()))
			{
				continue;
			}
			if (!tileHasCover(state, c) ||
			    hazardDanger(BattleHazardMap::get(state, c), vulnerable) >= 2)
			{
				continue;
			}
			// Not taken by another unit, nor its destination or cover tile (0x67AB0)
			bool taken = false;
			for (auto &e : battle.units)
			{
				auto &v = *e.second;
				if (&v == &u || !v.isConscious())
				{
					continue;
				}
				if ((Vec3<int>)v.position == c || v.coverTarget == c ||
				    (v.isMoving() && (Vec3<int>)v.goalPosition == c))
				{
					taken = true;
				}
				for (auto &m : v.missions)
				{
					if (m->type == BattleUnitMission::Type::GotoLocation && m->targetLocation == c)
					{
						taken = true;
					}
				}
				if (taken)
				{
					break;
				}
			}
			if (taken)
			{
				continue;
			}
			int minCover = 39;
			int near = 0;
			bool found = false;
			for (auto &w : watchers)
			{
				found = true;
				near = w.distance / 3;
				const int cover = coverFrom(w.tile, c, wall, feature, floor);
				if (cover != -1)
				{
					minCover = std::min(minCover, cover);
					if (minCover == 0)
					{
						break;
					}
				}
			}
			if (!found)
			{
				continue;
			}
			const int score =
			    coverScore(minCover, stanceHeight(u), tileDistance(c, self), near,
			               tileDistance(c, step), u.coverTimer > 0 && c == u.coverTarget);
			if (score > 0)
			{
				candidates.push_back({c, score});
			}
		}
	}
	// The best tile that the straight walk reaches (the original filters first, then takes the
	// first best in its order)
	std::stable_sort(candidates.begin(), candidates.end(),
	                 [](const Candidate &a, const Candidate &b) { return a.score > b.score; });
	for (auto &c : candidates)
	{
		if (c.tile == self || canWalkTo(state, u, c.tile))
		{
			return c.tile;
		}
	}
	return NO_TILE;
}

UnitAIBehavior::FireLine UnitAIBehavior::getFireLine(GameState &state, BattleUnit &u,
                                                     BattleUnit &target)
{
	// 0x635E0: the known units in front of the shooter, closer than twice the target's distance,
	// in sight and within the aiming error of the line to the target's eye
	FireLine line;
	int aim = 100;
	for (auto &e : {u.agent->rightHandItem, u.agent->leftHandItem})
	{
		if (e && e->type->type == AEquipmentType::Type::Weapon)
		{
			aim = std::max(0, 100 - e->getAccuracy(u.current_body_state, u.current_movement_state,
			                                       u.getFireMode()));
			break;
		}
	}
	const float tolerance = aim * 0.001f;
	const auto shooter = fine(u.position);
	const int shooterZ = eyeZ(u);
	const auto t = fine(target.position);
	const int tz = eyeZ(target);
	const int tdx = t.x - shooter.x, tdy = t.y - shooter.y;
	const float tlen = std::sqrt((float)(tdx * tdx + tdy * tdy));
	if (tlen <= 0.0f)
	{
		return line;
	}
	const int limit = 2 * sortedDistance(u.position, target.position);
	for (auto &e : state.current_battle->units)
	{
		auto &v = *e.second;
		if (&v == &u || v.isDead() || !v.tileObject)
		{
			continue;
		}
		if (v.owner != u.owner && !seenBySide(state, u.owner, v))
		{
			continue;
		}
		if (sortedDistance(u.position, v.position) >= limit ||
		    !u.hasLineToUnit(v.shared_from_this(), true))
		{
			continue;
		}
		const auto p = fine(v.position);
		const int vdx = p.x - shooter.x, vdy = p.y - shooter.y;
		if (tdx * vdx + tdy * vdy <= 0)
		{
			continue;
		}
		const float vlen = std::sqrt((float)(vdx * vdx + vdy * vdy));
		const int width = v.isLarge() ? 48 : 24;
		const float across = std::abs((float)(tdx * vdy - tdy * vdx)) / (vlen * tlen);
		if (across >= width * 0.5f / vlen + tolerance)
		{
			continue;
		}
		const int vh = stanceHeight(v);
		const int vz = (int)v.position.z * 40 + vh / 2;
		if (std::abs((float)(tz - shooterZ) / tlen - (float)(vz - shooterZ) / vlen) >=
		    vh * 0.5f / vlen + tolerance)
		{
			continue;
		}
		countRelation(line, relationWeight(u.owner, v.owner));
	}
	return line;
}

bool UnitAIBehavior::canFireAt(GameState &state, BattleUnit &u, BattleUnit &target, int *fireCost)
{
	// 0xBD6B0: a hand weapon that can fire, costs no more than the TUs left and may fire at the
	// target (explosives, 0x613D0); the left hand when both can; then the line of fire for the
	// behaviour, the range and a line to the target
	if (!target.isConscious())
	{
		return false;
	}
	sp<AEquipment> weapon;
	int cost = 0;
	for (auto &e : {u.agent->rightHandItem, u.agent->leftHandItem})
	{
		if (!e || e->type->type != AEquipmentType::Type::Weapon || !e->canFire(state))
		{
			continue;
		}
		const int c = e->getFireCost(u.getFireMode(), u.agent->current_stats.time_units);
		if (c <= u.agent->modified_stats.time_units &&
		    explosiveAllowed(state, u, *e, target.position))
		{
			weapon = e;
			cost = c;
		}
	}
	if (!weapon || !fireLineAllows(behaviourOf(u), getFireLine(state, u, target)) ||
	    !weapon->canFire(state, target.position) || !u.hasLineToUnit(target.shared_from_this()))
	{
		return false;
	}
	if (fireCost)
	{
		*fireCost = cost;
	}
	return true;
}

sp<BattleUnit> UnitAIBehavior::chooseTarget(GameState &state, BattleUnit &u,
                                            const BattleUnit *orderTarget)
{
	// 0x67B60: the enemies its side sees within 150, scored by eye distance with bonuses; the
	// best one in line of sight. The weapon is the first usable one, right hand first (0x614C0);
	// the choice is made without one too, with no explosive test
	sp<AEquipment> weapon;
	for (auto &e : {u.agent->rightHandItem, u.agent->leftHandItem})
	{
		if (e && e->canFire(state))
		{
			weapon = e;
			break;
		}
	}
	auto payload = weapon ? weapon->getPayloadType() : nullptr;
	const bool explosive = payload && payload->explosion_depletion_rate != 0;
	// A Brainsucker Launcher (general item 45) only takes hosts a brainsucker can take, and only
	// in the aliens' hands (0x67D1A..0x67D47, 0x6BEE0)
	const bool launcher = weapon && weapon->type.id == "AEQUIPMENTTYPE_BRAINSUCKER_LAUNCHER";
	StateRef<DamageType> brainsucker = {&state, "DAMAGETYPE_BRAINSUCKER"};
	auto eye = fine(u.position);
	eye.z = eyeZ(u);
	const bool alien = u.owner == state.getAliens();
	sp<BattleUnit> best;
	int bestScore = 0;
	for (auto &e : state.current_battle->units)
	{
		auto &v = *e.second;
		if (&v == &u || !v.isConscious() || (alien && v.brainSucker) ||
		    (launcher && (!alien || v.agent->type->immuneToBrainsuckers ||
		                  brainsucker->dealDamage(100, v.agent->type->damage_modifier) == 0)) ||
		    u.owner->isRelatedTo(v.owner) != Organisation::Relation::Hostile ||
		    !seenBySide(state, u.owner, v) || tileDistance(u.position, v.position) >= 150)
		{
			continue;
		}
		auto p = fine(v.position);
		p.z = eyeZ(v);
		const int c =
		    std::max({std::abs(eye.x - p.x), std::abs(eye.y - p.y), std::abs(eye.z - p.z)});
		int score = targetScore(c, v.targetUnit && v.targetUnit->id == u.id, false, false,
		                        u.targetUnit && u.targetUnit->id == v.id, &v == orderTarget);
		if (explosive && !explosiveAllowed(state, u, *weapon, v.position))
		{
			score = score * 5 / 100;
		}
		if ((best && score <= bestScore) || !u.hasLineToUnit(v.shared_from_this(), true))
		{
			continue;
		}
		best = v.shared_from_this();
		bestScore = score;
	}
	// With none, a unit holding its cover tile keeps its automatic target while its side still
	// sees it within 25 (0x6828C..0x682DF, 0x68371..0x683AD)
	if (!best && !u.autoTarget.id.empty() && u.coverTimer > 0 &&
	    (Vec3<int>)u.position == u.coverTarget)
	{
		auto it = state.current_battle->units.find(u.autoTarget.id);
		if (it != state.current_battle->units.end())
		{
			auto &t = it->second;
			if (t->isConscious() && !t->retreated && seenBySide(state, u.owner, *t) &&
			    tileDistance(u.position, t->position) < 25)
			{
				return t;
			}
		}
	}
	return best;
}

int UnitAIBehavior::moveCost(GameState &state, BattleUnit &u, Vec3<int> pos)
{
	auto &map = *state.current_battle->map;
	BattleUnitTileHelper helper{map, u};
	float cost = 0.0f;
	auto path = map.findShortestPath(u.position, pos, 100, helper, false, false, true, false, &cost,
	                                 (float)u.agent->modified_stats.time_units * 2);
	if (path.empty() || path.back() != pos)
	{
		return -1;
	}
	return (int)cost;
}

void UnitAIBehavior::positioningStep(GameState &state, BattleUnit &u)
{
	// The cover part of 0x65D70 with the cover search of the per-tick loop (0x64B60)
	if (!inContact(u))
	{
		u.coverTarget = NO_TILE;
		u.coverTimer = 0;
		return;
	}
	u.coverTarget = findCoverTile(state, u);
	const int behaviour = behaviourOf(u);
	if (behaviour == 2)
	{
		u.coverTimer = 0;
		return;
	}
	const bool moving = u.isMoving();
	// 0x66D30: holding the cover counts down while standing, then the unit goes on
	if (u.coverTimer > 0)
	{
		if (!moving && --u.coverTimer == 0)
		{
			resumeAfterCover(state, u);
		}
		return;
	}
	if (u.coverTarget.z < 0 || u.coverTarget == (Vec3<int>)u.position)
	{
		return;
	}
	bool worth = u.current_body_state != BodyState::Prone;
	if (worth && u.targetUnit && u.targetUnit->isConscious())
	{
		worth = coverWorthIt(mapDistance(u.position, u.targetUnit->position),
		                     mapDistance(u.position, u.coverTarget), behaviour);
	}
	if (behaviour == 0)
	{
		if (worth || (!holdsWeapon(u) && !moving))
		{
			goToCover(state, u, behaviour);
		}
	}
	else if (moving && worth)
	{
		goToCover(state, u, behaviour);
	}
}

bool UnitAIBehavior::positioningDue(GameState &state, BattleUnit &u)
{
	const auto now = state.gameTime.getTicks();
	if (now < u.coverStepTicks || !u.isConscious() || !canMoveAtAll(u))
	{
		return false;
	}
	u.coverStepTicks = now + POSITIONING_INTERVAL;
	positioningStep(state, u);
	return true;
}

std::tuple<AIDecision, bool> UnitAIBehavior::think(GameState &state, BattleUnit &u, bool interrupt)
{
	auto &battle = *state.current_battle;
	// The pace of a reaction move is given back once it is over
	if (u.reactionPaceSaved && !u.isMoving() && u.missions.empty())
	{
		u.reactionPaceSaved = false;
		u.setMovementMode(u.reactionSavedPace);
	}
	if (!interrupt)
	{
		// The positioning runs in real time, and in turn-based play for the player's side in
		// its turn (0x64B60)
		active = false;
		if (u.moraleState == MoraleState::Normal &&
		    (battle.mode == Battle::Mode::RealTime ||
		     (u.owner == battle.currentActiveOrganisation && u.owner == state.getPlayer())))
		{
			positioningDue(state, u);
		}
		return NULLTUPLE2;
	}
	// The turn-based reaction (doc/battle-behaviour-spec.md 2): the unit reacts to the unit in
	// focus, which gave it the chance; units that cannot move neither turn nor move away
	active = battle.mode == Battle::Mode::TurnBased &&
	         u.owner != battle.currentActiveOrganisation && u.focusUnit && u.isConscious() &&
	         canMoveAtAll(u);
	if (!active)
	{
		return NULLTUPLE2;
	}
	auto &threat = *u.focusUnit;
	// A threat within sight range that it has a line to but is not facing: turn to it, with more
	// than 4 TUs
	if (u.visibleUnits.find(u.focusUnit) == u.visibleUnits.end())
	{
		const auto diff = (Vec3<int>)threat.position - (Vec3<int>)u.position;
		const auto facing = BattleUnitMission::getFacing(u, (Vec3<int>)threat.position);
		if (u.agent->modified_stats.time_units <= 4 || u.facing == facing ||
		    u.goalFacing == facing || BattleUnit::getSightBudgetLeft(threat, diff) <= 0 ||
		    !u.hasLineToUnit(u.focusUnit.getSp(), true))
		{
			return std::make_tuple(AIDecision(), true);
		}
		auto movement = mksp<AIMovement>();
		movement->type = AIMovement::Type::Turn;
		movement->targetLocation = threat.position;
		return std::make_tuple(AIDecision(nullptr, movement), true);
	}
	// 0xBCDC0: the decision is made running with stamina 21 or more (210 on OpenApoc's scale)
	const bool run = u.agent->modified_stats.stamina >= 210;
	const auto pace = u.movement_mode;
	u.movement_mode = run ? MovementMode::Running : MovementMode::Walking;
	// Moving away (0xBD540): to the cover tile when its path costs no more than the TUs left
	bool canMove = false;
	int cost = 0;
	u.coverTarget = findCoverTile(state, u);
	if (u.coverTarget.z >= 0 && u.coverTarget != (Vec3<int>)u.position)
	{
		cost = moveCost(state, u, u.coverTarget);
		canMove = cost > 0 && cost <= u.agent->modified_stats.time_units;
	}
	u.movement_mode = pace;
	// Firing (0xBD6B0) at the engine's target choice
	int fireCost = 0;
	auto target = chooseTarget(state, u);
	u.setAutoTarget(state, target);
	const bool canFire = u.fire_permission_mode != BattleUnit::FirePermissionMode::CeaseFire &&
	                     target && canFireAt(state, u, *target, &fireCost);
	const int choice = reactionChoice(behaviourOf(u), canFire, canMove,
	                                  u.agent->modified_stats.time_units, cost, fireCost);
	if (choice == 1)
	{
		auto decision = AIDecision();
		decision.action = mksp<AIAction>();
		decision.action->type = AIAction::Type::AttackWeaponUnit;
		decision.action->targetUnit = {&state, target->id};
		decision.action->weaponStatus = WeaponStatus::FiringBothHands;
		return std::make_tuple(decision, true);
	}
	if (choice == 2)
	{
		if (!u.reactionPaceSaved)
		{
			u.reactionPaceSaved = true;
			u.reactionSavedPace = pace;
		}
		auto movement = mksp<AIMovement>();
		movement->type = AIMovement::Type::TakeCover;
		movement->targetLocation = u.coverTarget;
		movement->movementMode = run ? MovementMode::Running : MovementMode::Walking;
		return std::make_tuple(AIDecision(nullptr, movement), true);
	}
	return std::make_tuple(AIDecision(), true);
}
} // namespace OpenApoc
