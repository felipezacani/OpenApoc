#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include "game/state/battle/battleunit.h"
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/sound.h"
#include "game/state/battle/ai/aitype.h"
#include "game/state/battle/ai/battleaioriginal.h"
#include "game/state/battle/ai/unitaibehavior.h"
#include "game/state/battle/ai/unitaihelper.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/gameevent.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlecommonsamplelist.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/battleunitanimationpack.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tileobject_battlemappart.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include "game/state/tilemap/tileobject_shadow.h"
#include "library/strings_format.h"
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtx/vector_angle.hpp>

namespace OpenApoc
{

static int getPsiCost(PsiStatus status, bool isAttack)
{
	switch (status)
	{
		case PsiStatus::NotEngaged:
			LogError("Invalid value NotEngaged for psiStatus in getPsiCost()");
			return 0;
		case PsiStatus::Control:
			return isAttack ? 32 : 4;
		case PsiStatus::Panic:
			return isAttack ? 10 : 3;
		case PsiStatus::Stun:
			return isAttack ? 16 : 5;
		case PsiStatus::Probe:
			return isAttack ? 8 : 3;
	}
	LogError("Unexpected Psi Status in getPsiCost()");
	return 0;
}

static int getPsiAttackChance(int psiAttack, int psiDefense, PsiStatus status, bool isAttack)
{
	// Psi chance as per Wong's Guide, confirmed by Mell
	/*
	                     100*attack*(100-defense)
	success rate = --------------------------------------
	                 attack*(100-defense) + 100*defense

	           psiattack rating * 40
	attack = ---------------------------
	          initiation cost of action

	Note: As tested by Mell, Probe is min 20%
	*/
	int cost = getPsiCost(status, isAttack);
	int attack = psiAttack * 40 / cost;
	int defense = psiDefense;
	int chance = 0;
	if (attack != 0 || defense != 0)
	{
		chance = (100 * attack * (100 - defense)) / (attack * (100 - defense) + 100 * defense);
	}
	if (status == PsiStatus::Probe && attack != 0)
	{
		chance = std::max(20, chance);
	}
	return chance;
}

namespace
{
static const std::set<TileObject::Type> mapPartSet = {
    TileObject::Type::Ground, TileObject::Type::LeftWall, TileObject::Type::RightWall,
    TileObject::Type::Feature};
static const std::set<TileObject::Type> lineOfFireSet = {
    TileObject::Type::Ground, TileObject::Type::LeftWall, TileObject::Type::RightWall,
    TileObject::Type::Feature, TileObject::Type::Unit};
} // namespace

namespace
{
static const std::map<Vec2<int>, int> facing_dir_map = {{{0, -1}, 0}, {{1, -1}, 1}, {{1, 0}, 2},
                                                        {{1, 1}, 3},  {{0, 1}, 4},  {{-1, 1}, 5},
                                                        {{-1, 0}, 6}, {{-1, -1}, 7}};
static const std::map<int, Vec2<int>> dir_facing_map = {{0, {0, -1}}, {1, {1, -1}}, {2, {1, 0}},
                                                        {3, {1, 1}},  {4, {0, 1}},  {5, {-1, 1}},
                                                        {6, {-1, 0}}, {7, {-1, -1}}};
} // namespace

template <> sp<BattleUnit> StateObject<BattleUnit>::get(const GameState &state, const UString &id)
{
	auto it = state.current_battle->units.find(id);
	if (it == state.current_battle->units.end())
	{
		LogError("No agent_type matching ID \"{0}\"", id);
		return nullptr;
	}
	return it->second;
}

template <> const UString &StateObject<BattleUnit>::getPrefix()
{
	static UString prefix = "BATTLEUNIT_";
	return prefix;
}
template <> const UString &StateObject<BattleUnit>::getTypeName()
{
	static UString name = "BattleUnit";
	return name;
}
template <>
const UString &StateObject<BattleUnit>::getId(const GameState &state, const sp<BattleUnit> ptr)
{
	static const UString emptyString = "";
	for (auto &a : state.current_battle->units)
	{
		if (a.second == ptr)
			return a.first;
	}
	LogError("No battleUnit matching pointer {0:p}", static_cast<void *>(ptr.get()));
	return emptyString;
}

void BattleUnit::init(GameState &state)
{
	owner = agent->owner;
	agent->unit = {&state, id};
	aiList.init(state, *this);
	// Disruptor shields start every battle fully charged (doc/damage-spec.md, "Shield")
	for (auto &e : agent->equipment)
	{
		if (e->type->type == AEquipmentType::Type::DisruptorShield)
		{
			e->ammo = e->type->max_ammo;
		}
	}
}

int BattleUnit::getShieldPoints(GameState &state) const
{
	int points = 0;
	for (auto &e : agent->equipment)
	{
		if (e->type->type == AEquipmentType::Type::DisruptorShield && e->canBeUsed(state))
		{
			points += std::max(0, e->ammo);
		}
	}
	return points;
}

void BattleUnit::drainShields(GameState &state, int damage)
{
	// Taken from the shields in order; a drained shield is destroyed
	auto equipmentCopy = agent->equipment;
	for (auto &e : equipmentCopy)
	{
		if (e->type->type != AEquipmentType::Type::DisruptorShield || !e->canBeUsed(state))
		{
			continue;
		}
		if (damage < e->ammo)
		{
			e->ammo -= damage;
			return;
		}
		damage -= e->ammo;
		// Shield destroyed (doc/explosions-and-hazards-spec.md 5.1)
		e->ownerUnit = {&state, id};
		agent->removeEquipment(state, e);
		e->destroyedByDamage(state, position);
	}
}

void BattleUnit::rechargeShields(GameState &state)
{
	// One point a second for the first shield that is not full
	for (auto &e : agent->equipment)
	{
		if (e->type->type == AEquipmentType::Type::DisruptorShield && e->canBeUsed(state) &&
		    e->ammo < e->type->max_ammo)
		{
			e->ammo++;
			return;
		}
	}
}

void BattleUnit::destroy()
{
	targetUnit.clear();
	focusUnit.clear();
	focusedByUnits.clear();
	psiTarget.clear();
	brainSucker.clear();

	if (agent)
	{
		agent->unit.clear();
	}
	visibleUnits.clear();
	visibleEnemies.clear();
	aiList.aiList.clear();

	for (auto &m : missions)
	{
		m->targetUnit.clear();
	}
}

void BattleUnit::removeFromSquad(Battle &battle)
{
	if (squadNumber != -1)
	{
		battle.forces[owner].removeAt(squadNumber, squadPosition);
	}
}

bool BattleUnit::assignToSquad(Battle &battle, int squadNumber, int squadPosition)
{
	if (squadNumber == -1)
	{
		for (int i = 0; i < (int)battle.forces[owner].squads.size(); i++)
		{
			auto &squad = battle.forces[owner].squads[i];
			if (squad.getNumUnits() < 6)
			{
				if (squadPosition == -1)
				{
					return battle.forces[owner].insert(i, shared_from_this());
				}
				else
				{
					return battle.forces[owner].insertAt(i, squadPosition, shared_from_this());
				}
			}
		}
		return false;
	}
	else
	{
		if (squadPosition == -1)
		{
			return battle.forces[owner].insert(squadNumber, shared_from_this());
		}
		else
		{
			return battle.forces[owner].insertAt(squadNumber, squadPosition, shared_from_this());
		}
	}
}

bool BattleUnit::isFatallyWounded()
{
	for (auto &e : fatalWounds)
	{
		if (e.second > 0)
		{
			return true;
		}
	}
	return false;
}

void BattleUnit::reloadWeapons(GameState &state)
{
	// FIXME: Only reload player agents?
	if (agent->owner == state.getPlayer())
	{
		auto weaponRight = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
		auto weaponLeft = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
		if (weaponRight)
		{

			if (weaponRight->needsReload())
			{
				weaponRight->loadAmmo(state);
			}
			else
			{
				weaponRight->lastLoadedAmmoType = weaponRight->payloadType;
			}
		}
		if (weaponLeft)
		{
			if (weaponLeft->needsReload())
			{
				weaponLeft->loadAmmo(state);
			}
			else
			{
				weaponLeft->lastLoadedAmmoType = weaponLeft->payloadType;
			}
		}
	}
}

void BattleUnit::setPosition(GameState &state, const Vec3<float> &pos, bool goal)
{
	auto oldPosition = position;
	position = pos;
	if (!tileObject)
	{
		LogError("setPosition called on unit with no tile object");
		return;
	}

	tileObject->setPosition(pos);
	if (shadowObject)
	{
		shadowObject->setPosition(tileObject->getCenter());
	}

	if (oldPosition != position)
	{
		// Notify battle that there's action going on at this position
		state.current_battle->notifyAction(position, {&state, id});
		if ((Vec3<int>)oldPosition != (Vec3<int>)position)
		{
			tilesMoved++;
			// The popper's smoke trail (doc/explosions-and-hazards-spec.md 3.8). Entropy gas comes
			// from the Entropy steps, not from moving (doc/entropy-spec.md section 2)
			if (agent->type->spreadHazardDamageType)
			{
				leaveSmokeTrail(state, oldPosition);
			}
		}
	}

	if (goal)
	{
		onReachGoal(state);
	}
}

Vec3<float> BattleUnit::getVelocity() const
{
	Vec3<float> targetVelocity = velocity;
	// If moving instead use movement speed
	if (!atGoal && isMoving())
	{
		// Normalized Vector towards target position
		targetVelocity = goalPosition - position;
		if (targetVelocity.x != 0.0f || targetVelocity.y != 0.0f || targetVelocity.z != 0.0f)
		{
			targetVelocity = glm::normalize(targetVelocity);
			// Account for unit speed and movement state
			float speedMult = agent->modified_stats.getMovementSpeed();
			if (current_movement_state == MovementState::Running)
			{
				speedMult *= 2.0f;
			}
			else if (current_body_state == BodyState::Prone)
			{
				speedMult *= 0.666f;
			}
			targetVelocity *= speedMult;
			targetVelocity *= (float)TICK_SCALE / (float)TICKS_PER_UNIT_TRAVELLED_BATTLEUNIT;
		}
	}
	return targetVelocity;
}

void BattleUnit::refreshUnitVisibility(GameState &state)
{
	for (auto &entry : state.current_battle->units)
	{
		auto unit = entry.second;
		if (!unit->isConscious())
		{
			continue;
		}
		unit->refreshUnitVision(state, !unit->isWithinVision(position), {&state, id});
	}
}

int BattleUnit::getSightDistance(Vec3<int> diff)
{
	return getSightDistanceFine({diff.x * 24, diff.y * 24, diff.z * 40});
}

int BattleUnit::getSightDistanceFine(Vec3<int> fineDiff)
{
	const int dx = std::abs(fineDiff.x);
	const int dy = std::abs(fineDiff.y);
	const int dz = std::abs(fineDiff.z);
	const int across = 2 * std::max(dx, dy) + std::min(dx, dy);
	const int up = 2 * dz;
	return std::max(across, up) + std::min(across, up) / 2;
}

int BattleUnit::getSightBudgetLeft(const BattleUnit &target, Vec3<int> diff)
{
	// A psimorph is seen with a larger budget, a cloaked unit with half of it spent at once
	int budget =
	    target.agent->type.id == "AGENTTYPE_PSIMORPH" ? SIGHT_BUDGET_PSIMORPH : SIGHT_BUDGET;
	if (target.isCloaked())
	{
		budget -= SIGHT_COST_CLOAKED;
	}
	return budget - getSightDistance(diff);
}

int BattleUnit::getDirectionSector(int dx, int dy)
{
	// Boundaries at the slopes 1:4, 2:3, 3:2 and 4:1 of each quadrant
	if (4 * dx - dy < 1)
	{
		if (dx + 4 * dy > 0)
		{
			if (3 * dx + 2 * dy < 1)
			{
				return 2 * dx + 3 * dy > 0 ? 10 : 11;
			}
			return 4 * dx + dy > 0 ? 8 : 9;
		}
		if (2 * dx - 3 * dy > 0)
		{
			return (3 * dx != 2 * dy && 3 * dx - 2 * dy >= 0) ? 15 : 14;
		}
		return dx - 4 * dy > 0 ? 13 : 12;
	}
	if (dx + 4 * dy < 1)
	{
		if (3 * dx + 2 * dy < 1)
		{
			return 4 * dx + dy > 0 ? 1 : 0;
		}
		return 2 * dx + 3 * dy > 0 ? 3 : 2;
	}
	if (2 * dx - 3 * dy < 1)
	{
		return 3 * dx - 2 * dy < 1 ? 7 : 6;
	}
	return dx - 4 * dy < 1 ? 5 : 4;
}

bool BattleUnit::isInViewCone(Vec2<int> facing, Vec3<float> from, Vec3<float> to)
{
	// Facing in eighths of a turn clockwise from -y
	static const int FACINGS[3][3] = {{7, 6, 5}, {0, 0, 4}, {1, 2, 3}};
	const int f = FACINGS[clamp(facing.x, -1, 1) + 1][clamp(facing.y, -1, 1) + 1];
	const int sector = getDirectionSector((int)(to.x * 24) - (int)(from.x * 24),
	                                      (int)(to.y * 24) - (int)(from.y * 24));
	int diff = std::abs(f * 2 - sector);
	if (diff > 8)
	{
		diff = 16 - diff;
	}
	// The vertical test always passes: every elevation is within four steps of level
	return diff <= 3;
}

int BattleUnit::getEyeHeight(int fullHeight, BodyState bodyState)
{
	return getStanceHeight(fullHeight, bodyState) * 4 / 5;
}

int BattleUnit::getStanceHeight(int fullHeight, BodyState bodyState)
{
	int height = fullHeight;
	switch (bodyState)
	{
		case BodyState::Kneeling:
			height = fullHeight * 18 / 32;
			break;
		case BodyState::Prone:
		case BodyState::Downed:
		case BodyState::Dead:
			height = fullHeight * 6 / 32;
			break;
		default:
			break;
	}
	return height;
}

bool BattleUnit::isWithinVision(Vec3<int> pos)
{
	return isWithinVision(Vec3<float>{pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f});
}

bool BattleUnit::isWithinVision(Vec3<float> pos)
{
	auto diff = (Vec3<int>)pos - (Vec3<int>)position;
	// Distance quick check (the original's 1200, whatever the target)
	if (getSightDistance(diff) >= SIGHT_BUDGET)
	{
		return false;
	}
	// The view cone, for every unit (doc/battle-vision-spec.md 2)
	return isInViewCone(facing, position, pos);
}

void BattleUnit::revealLosBlock(GameState &state, int idx)
{
	auto &battle = *state.current_battle;
	if (!battle.revealsMapFor(state, owner))
	{
		return;
	}
	auto &visibleBlocks = battle.visibleBlocks.at(owner);
	if (visibleBlocks.at(idx))
	{
		return;
	}
	visibleBlocks.at(idx) = true;
	auto &l = *battle.losBlocks.at(idx);
	for (int x = l.start.x; x < l.end.x; x++)
	{
		for (int y = l.start.y; y < l.end.y; y++)
		{
			for (int z = l.start.z; z < l.end.z; z++)
			{
				battle.setVisible(owner, x, y, z);
			}
		}
	}
}

// The original's terrain pass (doc/battle-vision-spec.md 4)
void BattleUnit::calculateVisionToTerrain(GameState &state, bool allRound)
{
	auto &battle = *state.current_battle;
	auto &map = *battle.map;
	// Only the player's side reveals the map (`0x74050` returns for any other)
	if (!battle.revealsMapFor(state, owner))
	{
		return;
	}
	auto &visibleBlocks = battle.visibleBlocks.at(owner);
	if (position.x < 0 || position.y < 0 || position.z < 0 || position.x >= battle.size.x ||
	    position.y >= battle.size.y || position.z >= battle.size.z)
	{
		return;
	}

	// The block the unit stands in
	revealLosBlock(state, battle.getLosBlockID(position.x, position.y, position.z));

	const auto eyesPos = getEyeLocation();
	const int unitLevel = (int)position.z;
	// The level that every block is looked at from anywhere, one more every 1.5 seconds of the
	// sight clock
	const int scanLevel =
	    (int)((battle.sightClock / (54 * TICKS_MULTIPLIER)) % (uint64_t)battle.size.z);
	const Vec3<int> eyesFine = {(int)(eyesPos.x * 24), (int)(eyesPos.y * 24),
	                            (int)(eyesPos.z * 40)};
	for (int idx = 0; idx < (int)visibleBlocks.size(); idx++)
	{
		if (visibleBlocks.at(idx))
		{
			continue;
		}
		auto &l = *battle.losBlocks.at(idx);
		// Blocks from a level below to a level above the unit's, and the scan level's
		if ((unitLevel < l.start.z - 1 || unitLevel > l.end.z) &&
		    (scanLevel < l.start.z || scanLevel >= l.end.z))
		{
			continue;
		}
		// The middle of the target tile, 15 fine units above its floor
		const auto tile = l.getRevealTarget();
		const Vec3<float> target = {tile.x + 0.5f, tile.y + 0.5f, tile.z + 15.0f / 40.0f};
		const int distance =
		    getSightDistanceFine({tile.x * 24 + 12 - eyesFine.x, tile.y * 24 + 12 - eyesFine.y,
		                          tile.z * 40 + 15 - eyesFine.z});
		if (distance >= SIGHT_BUDGET)
		{
			continue;
		}
		if (allRound)
		{
			bool inCone = false;
			for (auto &dir :
			     {Vec2<int>{0, -1}, Vec2<int>{1, -1}, Vec2<int>{1, 0}, Vec2<int>{1, 1},
			      Vec2<int>{0, 1}, Vec2<int>{-1, 1}, Vec2<int>{-1, 0}, Vec2<int>{-1, -1}})
			{
				inCone = inCone || isInViewCone(dir, position, target);
			}
			if (!inCone)
			{
				continue;
			}
		}
		else if (!isInViewCone(facing, position, target))
		{
			continue;
		}
		// The ray pays the smoke on its way out of what the distance leaves of the budget
		const unsigned range =
		    (unsigned)glm::length(target - eyesPos) + (unsigned)(SIGHT_BUDGET - distance) / 48 + 1;
		auto c =
		    map.findCollision(eyesPos, target, mapPartSet, tileObject, true, false, range, true);
		auto &tiles = c.passedTiles;
		// A tile beyond the range, or whose wall or ground stops the ray where it comes in, is not
		// seen; a feature is seen
		if (!tiles.empty() && (c.outOfRange || (c && c.hitOnTileEntry &&
		                                        c.obj->getType() != TileObject::Type::Feature)))
		{
			tiles.pop_back();
		}
		for (auto &t : tiles)
		{
			revealLosBlock(state, battle.getLosBlockID(t.x, t.y, t.z));
		}
	}
}

bool BattleUnit::seesPoint(GameState &state, Vec3<float> target)
{
	// Within the sight distance, in the view cone and with no map part on the way (bodies and
	// items, `0x72AE0` and `0x74790`)
	auto eyesPos = getEyeLocation();
	const int distance = getSightDistanceFine({(int)(target.x * 24) - (int)(eyesPos.x * 24),
	                                           (int)(target.y * 24) - (int)(eyesPos.y * 24),
	                                           (int)(target.z * 40) - (int)(eyesPos.z * 40)});
	if (distance >= SIGHT_BUDGET || !isInViewCone(facing, position, target))
	{
		return false;
	}
	auto &map = *state.current_battle->map;
	auto c = map.findCollision(eyesPos, target, mapPartSet, tileObject, true, false,
	                           (unsigned)glm::length(target - eyesPos) + 1);
	return !c && !c.outOfRange;
}

int BattleUnit::sightSlot() const
{
	// The number in the unit's id: OpenApoc's stand-in for the original's unit slot
	int slot = 0;
	for (auto ch : id)
	{
		if (ch >= '0' && ch <= '9')
		{
			slot = (slot * 10 + (ch - '0')) % 100000;
		}
	}
	return slot;
}

bool BattleUnit::calculateVisionToUnit(GameState &state, BattleUnit &u)
{
	auto eyesPos = getEyeLocation();
	auto &map = *state.current_battle->map;

	// Unit unconscious, we own this unit or can't see it, skip
	if (!u.isConscious() || u.owner == owner || !isWithinVision(u.position))
	{
		return false;
	}
	// A spitter sees a unit closer than 33 fine units without the ray (vision spec 2)
	if (agent->type.id == "AGENTTYPE_SPITTER" &&
	    getSightDistanceFine({(int)(u.position.x * 24) - (int)(position.x * 24),
	                          (int)(u.position.y * 24) - (int)(position.y * 24),
	                          (int)(u.position.z * 40) - (int)(position.z * 40)}) < 33)
	{
		return true;
	}
	// The ray goes from the eye to the target's eye, which is not shifted
	auto target = u.tileObject->getVoxelCentrePosition();
	if (u.isLarge())
	{
		// Offset search for large units as they can get caught up in ground
		// that is supposed to allow units to go through it but blocks LOS
		auto targetvVectorDelta = glm::normalize(target - eyesPos) * 0.75f;
		target -= targetvVectorDelta;
	}
	// The budget left after the distance must pay for the smoke on the way; OpenApoc's ray counts
	// it in tiles of 48 on top of the straight distance
	const int budgetLeft = getSightBudgetLeft(u, (Vec3<int>)u.position - (Vec3<int>)position);
	if (budgetLeft <= 0)
	{
		return false;
	}
	const unsigned range = (unsigned)glm::length(target - eyesPos) + (unsigned)budgetLeft / 48 + 1;
	auto c = map.findCollision(eyesPos, target, mapPartSet, tileObject, true, false, range);
	if (c || c.outOfRange)
	{
		return false;
	}
	return true;
}

void BattleUnit::calculateVisionToUnits(GameState &state)
{
	auto &battle = *state.current_battle;
	for (auto &entry : battle.units)
	{
		if (calculateVisionToUnit(state, *entry.second))
		{
			visibleUnits.emplace(&state, entry.first);
			// The block of a unit seen is revealed (doc/battle-vision-spec.md 4)
			auto &pos = entry.second->position;
			revealLosBlock(state, battle.getLosBlockID(pos.x, pos.y, pos.z));
		}
	}
}

void BattleUnit::refreshUnitVision(GameState &state, bool forceBlind,
                                   StateRef<BattleUnit> targetUnit)
{
	auto &battle = *state.current_battle;
	auto lastVisibleUnits = visibleUnits;
	auto ticks = state.gameTime.getTicks();
	visibleUnits.clear();
	visibleEnemies.clear();

	// A unit outside the map (seen once in a Senate battle, cause not found) sees nothing rather
	// than stopping the game (doc/end-to-end-gaps.md, R5)
	const auto &mapSize = battle.size;
	const bool outsideMap = position.x < 0 || position.y < 0 || position.z < 0 ||
	                        position.x >= mapSize.x || position.y >= mapSize.y ||
	                        position.z >= mapSize.z;
	if (outsideMap)
	{
		LogError("Unit {0} ({1}) at {2} is outside the map {3}: falling {4}, launched {5}, "
		         "movement {6}, body {7}",
		         id, agent->type.id, position, mapSize, falling, launched,
		         (int)current_movement_state, (int)current_body_state);
	}

	// Vision is actually updated only if conscious, otherwise we clear visible units and that's it
	if (isConscious() && !outsideMap)
	{
		if (!targetUnit)
		{
			if (!forceBlind)
			{
				// The block the unit stands in is revealed when it enters it (`0x47650`); the
				// terrain pass runs on its schedule (Battle::updateSightJobs)
				if (tileObject)
				{
					revealLosBlock(state, battle.getLosBlockID(position.x, position.y, position.z));
				}
				calculateVisionToUnits(state);
			}
		}
		else
		{
			visibleUnits = lastVisibleUnits;
			if (!forceBlind && calculateVisionToUnit(state, *targetUnit))
			{
				auto &pos = targetUnit->position;
				revealLosBlock(state, battle.getLosBlockID(pos.x, pos.y, pos.z));
				if (visibleUnits.find(targetUnit) == visibleUnits.end())
				{
					visibleUnits.insert(targetUnit);
				}
			}
			else
			{
				if (visibleUnits.find(targetUnit) != visibleUnits.end())
				{
					visibleUnits.erase(targetUnit);
				}
			}
		}
	}

	// Add newly visible units to owner's list and enemy list
	for (auto &vu : visibleUnits)
	{
		// owner's visible units list
		if (lastVisibleUnits.find(vu) == lastVisibleUnits.end() &&
		    battle.visibleUnits[owner].find(vu) == battle.visibleUnits[owner].end())
		{
			battle.visibleUnits[owner].insert(vu);
			if (owner == state.current_battle->currentPlayer &&
			    owner->isRelatedTo(vu->owner) == Organisation::Relation::Hostile &&
			    vu->owner != state.getCivilian() &&
			    (battle.lastVisibleTime[owner].find(vu) == battle.lastVisibleTime[owner].end() ||
			     battle.lastVisibleTime[owner][vu] + TICKS_SUPPRESS_SPOTTED_MESSAGES <= ticks))
			{
				vu->sendAgentEvent(state, GameEventType::HostileSpotted);
				state.current_battle->notifyAction(vu->position, vu);
			}
		}
		// battle and units's visible enemies list (Do not count civilians as enemy)
		if (owner->isRelatedTo(vu->owner) == Organisation::Relation::Hostile &&
		    vu->owner != state.getCivilian())
		{
			visibleEnemies.insert(vu);
			battle.visibleEnemies[owner].insert(vu);
		}
	}

	// In turn-based mode during player turn spotted units remain visible until the end of the turn
	if ((battle.mode == Battle::Mode::RealTime) ||
	    (battle.currentActiveOrganisation != state.getPlayer()))
	{
		// See if someone else sees a unit we stopped seeing
		for (auto &lvu : lastVisibleUnits)
		{
			if (visibleUnits.find(lvu) == visibleUnits.end())
			{
				bool someoneElseSees = false;
				for (auto &u : state.current_battle->units)
				{
					if (u.second->owner != owner)
					{
						continue;
					}
					if (u.second->visibleUnits.find(lvu) != u.second->visibleUnits.end())
					{
						someoneElseSees = true;
						break;
					}
				}
				if (!someoneElseSees)
				{
					battle.visibleUnits[owner].erase(lvu);
					battle.visibleEnemies[owner].erase(lvu);
					battle.lastVisibleTime[owner][lvu] = ticks;
				}
			}
		}
	}
}

void BattleUnit::refreshUnitVisibilityAndVision(GameState &state)
{
	refreshUnitVision(state);
	refreshUnitVisibility(state);
}

void BattleUnit::resetGoal()
{
	goalPosition = position;
	goalFacing = facing;
	atGoal = true;
}

void BattleUnit::onReachGoal(GameState &state)
{
	refreshUnitVisibilityAndVision(state);
	// Entering a tile gives every unit whose side has seen us a chance to react, as in the
	// original (doc/battle-behaviour-spec.md 1)
	if (state.current_battle->mode == Battle::Mode::TurnBased)
	{
		state.current_battle->giveInterruptChanceToUnits(state, {&state, id},
		                                                 agent->getReactionValue());
	}
}

int BattleUnit::getAttackCost(GameState &state, AEquipment &item, Vec3<int> tile)
{
	std::ignore = state;
	int totalCost = 0;

	// Step 1: Turning cost
	auto targetFacing = BattleUnitMission::getFacing(*this, tile);
	bool turning = goalFacing != targetFacing;
	if (turning)
	{
		int curFacing = facing_dir_map.at(goalFacing);
		int tarFacing = facing_dir_map.at(targetFacing);
		if (tarFacing > 7)
			tarFacing -= 8;

		int clockwiseDistance = tarFacing - curFacing;
		if (clockwiseDistance < 0)
		{
			clockwiseDistance += 8;
		}
		int counterClockwiseDistance = curFacing - tarFacing;
		if (counterClockwiseDistance < 0)
		{
			counterClockwiseDistance += 8;
		}
		totalCost = std::min(clockwiseDistance, counterClockwiseDistance) * getTurnCost();
	}

	// Step 2: Body state change cost
	if (turning)
	{
		if (target_body_state == BodyState::Prone)
		{
			totalCost += getBodyStateChangeCost(BodyState::Prone, BodyState::Kneeling);
		}
		if (movement_mode == MovementMode::Prone && kneeling_mode == KneelingMode::None)
		{
			totalCost += getBodyStateChangeCost(BodyState::Kneeling, BodyState::Prone);
		}
	}

	// Step 3: Actual cost to fire the weapon
	totalCost += item.getFireCost(getFireMode(), initialTU);

	return totalCost;
}

void BattleUnit::setFocus(GameState &state, StateRef<BattleUnit> unit)
{
	StateRef<BattleUnit> sru = {&state, id};
	if (focusUnit)
	{
		auto it =
		    std::find(focusUnit->focusedByUnits.begin(), focusUnit->focusedByUnits.end(), sru);
		if (it != focusUnit->focusedByUnits.end())
		{
			focusUnit->focusedByUnits.erase(it);
		}
		else
		{
			LogError("Inconsistent focusUnit/focusBy!");
		}
	}
	focusUnit = unit;
	focusUnit->focusedByUnits.push_back(sru);
}

bool BattleUnit::startAttacking(GameState &state, WeaponStatus status)
{
	switch (state.current_battle->mode)
	{
		case Battle::Mode::TurnBased:
		{
			if (moraleState == MoraleState::Normal)
			{
				// In Turn based we cannot fire both hands (unless zerking)
				if (status == WeaponStatus::FiringBothHands)
				{
					// Right hand has priority
					auto rhItem = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
					if (rhItem && rhItem->canFire(state))
					{
						status = WeaponStatus::FiringRightHand;
					}
					else
					{
						// We don't care what's in the left hand,
						// we will just cancel firing in update() if there's nothing to fire
						status = WeaponStatus::FiringLeftHand;
					}
				}
				// Check TU
				auto weapon = (status == WeaponStatus::FiringRightHand)
				                  ? agent->getFirstItemInSlot(EquipmentSlotType::RightHand)
				                  : agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
				if (!weapon || !weapon->canFire(state, targetTile))
				{
					return false;
				}
				// A shot respects the reserves in the unit's own turn (doc/battle-rules-spec.md
				// 3.4)
				if (!canAfford(state, getAttackCost(state, *weapon, targetTile)))
				{
					notifyReserve(state, false, false);
					return false;
				}
			}
			break;
		}
		case Battle::Mode::RealTime:
		{
			// Start firing both hands if added one hand to another
			if ((weaponStatus == WeaponStatus::FiringLeftHand &&
			     status == WeaponStatus::FiringRightHand) ||
			    (weaponStatus == WeaponStatus::FiringRightHand &&
			     status == WeaponStatus::FiringLeftHand))
			{
				status = WeaponStatus::FiringBothHands;
			}

			// Do not start an attack if unit's weapon(s) can't fire
			auto const leftHandWeapon = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
			auto const rightHandWeapon = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
			if (status == WeaponStatus::FiringLeftHand &&
			    (!leftHandWeapon || !leftHandWeapon->canFire(state, targetTile)))
			{
				return false;
			}

			if (status == WeaponStatus::FiringRightHand &&
			    (!rightHandWeapon || !rightHandWeapon->canFire(state, targetTile)))
			{
				return false;
			}

			if (status == WeaponStatus::FiringBothHands &&
			    (!leftHandWeapon || !leftHandWeapon->canFire(state, targetTile)) &&
			    (!rightHandWeapon || !rightHandWeapon->canFire(state, targetTile)))
			{
				return false;
			}

			break;
		}
	}

	weaponStatus = status;
	ticksUntillNextTargetCheck = 0;
	timesTargetMIA = 0;
	return true;
}

bool BattleUnit::startAttacking(GameState &state, StateRef<BattleUnit> unit, WeaponStatus status)
{
	// Attack on a unit that is downed is replaced with an attack on the occupied tile's ground
	if (!unit->isConscious())
	{
		return startAttacking(state, (Vec3<int>)unit->position, status, true);
	}
	// Attack on a friendly unit is replaced with an attack on the occupied tile's center
	if (unit->owner == owner)
	{
		return startAttacking(state, (Vec3<int>)unit->position, status);
	}
	targetTile = unit->position;
	if (!startAttacking(state, status))
	{
		return false;
	}
	targetUnit = unit;
	targetingMode = TargetingMode::Unit;
	return true;
}

bool BattleUnit::startAttacking(GameState &state, Vec3<int> tile, WeaponStatus status,
                                bool atGround)
{
	targetTile = tile;
	if (!startAttacking(state, status))
	{
		return false;
	}
	targetingMode = atGround ? TargetingMode::TileGround : TargetingMode::TileCenter;
	return true;
}

bool BattleUnit::orderAttack(GameState &state, StateRef<BattleUnit> unit, WeaponStatus status)
{
	// In real time an order primes the hands when the weapon is not up and no order is pending
	// (0x64770, called by commands 6 and 12)
	const bool prime = state.current_battle->mode == Battle::Mode::RealTime &&
	                   target_hand_state == HandState::AtEase && !shotOrdered;
	if (!startAttacking(state, unit, status))
	{
		return false;
	}
	if (prime)
	{
		primeFireTicks();
	}
	shotOrdered = true;
	return true;
}

bool BattleUnit::orderAttack(GameState &state, Vec3<int> tile, WeaponStatus status, bool atGround)
{
	const bool prime = state.current_battle->mode == Battle::Mode::RealTime &&
	                   target_hand_state == HandState::AtEase && !shotOrdered;
	if (!startAttacking(state, tile, status, atGround))
	{
		return false;
	}
	if (prime)
	{
		primeFireTicks();
	}
	shotOrdered = true;
	return true;
}

void BattleUnit::primeFireTicks()
{
	// Each hand holding a loaded weapon waits the interval of the fire mode less 6 of the
	// original's time units, whatever it waited before
	for (auto hand : {EquipmentSlotType::RightHand, EquipmentSlotType::LeftHand})
	{
		auto weapon = agent->getFirstItemInSlot(hand);
		if (!weapon || weapon->type->type != AEquipmentType::Type::Weapon || weapon->ammo <= 0)
		{
			continue;
		}
		const unsigned int interval = weapon->getFireInterval(getFireMode());
		const unsigned int early = 6 * TICKS_MULTIPLIER;
		fireTicks(hand) = interval > early ? interval - early : 0;
	}
}

void BattleUnit::stopAttacking()
{
	weaponStatus = WeaponStatus::NotFiring;
	targetingMode = TargetingMode::NoTarget;
	targetUnit.clear();
	ticksUntillNextTargetCheck = 0;
	shotOrdered = false;
}

WeaponAimingMode BattleUnit::getFireMode() const
{
	// The original's "no shot" mode is priced, aimed and timed as a snap shot (0x61588, 0x63DDA,
	// 0x61EDC)
	return fire_permission_mode == FirePermissionMode::CeaseFire ? WeaponAimingMode::Snap
	                                                             : fire_aiming_mode;
}

unsigned int &BattleUnit::fireTicks(EquipmentSlotType hand)
{
	return hand == EquipmentSlotType::LeftHand ? fireTicksLeft : fireTicksRight;
}

bool BattleUnit::fireHandReady(GameState &state, EquipmentSlotType hand)
{
	// A turn-based reaction fires at once (0xBDC30 calls the fire routine directly)
	auto &battle = *state.current_battle;
	return fireTicks(hand) == 0 ||
	       (battle.mode == Battle::Mode::TurnBased && owner != battle.currentActiveOrganisation);
}

void BattleUnit::setAutoTarget(GameState &state, sp<BattleUnit> target)
{
	if (!target)
	{
		autoTarget.clear();
		return;
	}
	if (autoTarget.id == target->id)
	{
		return;
	}
	autoTarget = {&state, target->id};
	// A new target (0x680A8..0x681FC): each hand holding a weapon (a gun, grenade or popper: the
	// original's item class 1) waits at least (100 - reactions) / 3 of the original's time units,
	// half that for auto fire and twice for aimed shots, and adds one to the reaction experience
	// whatever the delay (0x68151, 0x681FC)
	int delay = (100 - agent->modified_stats.reactions) / 3;
	switch (getFireMode())
	{
		case WeaponAimingMode::Auto:
			delay /= 2;
			break;
		case WeaponAimingMode::Aimed:
			delay *= 2;
			break;
		default:
			break;
	}
	for (auto hand : {EquipmentSlotType::RightHand, EquipmentSlotType::LeftHand})
	{
		auto item = agent->getFirstItemInSlot(hand);
		if (!item || (item->type->type != AEquipmentType::Type::Weapon &&
		              item->type->type != AEquipmentType::Type::Grenade &&
		              item->type->type != AEquipmentType::Type::Popper))
		{
			continue;
		}
		experience.reactionHits++;
		if (delay > 0)
		{
			fireTicks(hand) = std::max(fireTicks(hand), (unsigned int)delay * TICKS_MULTIPLIER);
		}
	}
}

WeaponStatus BattleUnit::canAttackUnit(GameState &state, sp<BattleUnit> unit)
{
	return canAttackUnit(state, unit, agent->getFirstItemInSlot(EquipmentSlotType::RightHand),
	                     agent->getFirstItemInSlot(EquipmentSlotType::LeftHand));
}

WeaponStatus BattleUnit::canAttackUnit(GameState &state, sp<BattleUnit> unit,
                                       sp<AEquipment> rightHand, sp<AEquipment> leftHand)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;
	auto targetPosition = unit->tileObject->getVoxelCentrePosition();
	if (hasLineToUnit(unit))
	{
		// One of held weapons is in range
		bool rightCanFire =
		    rightHand && rightHand->canFire(state, targetPosition) &&
		    (realTime ||
		     canAfford(state, getAttackCost(state, *rightHand, unit->position), true, true));
		bool leftCanFire =
		    leftHand && leftHand->canFire(state, targetPosition) &&
		    (realTime ||
		     canAfford(state, getAttackCost(state, *leftHand, unit->position), true, true));
		if (rightCanFire && leftCanFire)
		{
			return WeaponStatus::FiringBothHands;
		}
		else if (rightCanFire)
		{
			return WeaponStatus::FiringRightHand;
		}
		else if (leftCanFire)
		{
			return WeaponStatus::FiringLeftHand;
		}
	}
	return WeaponStatus::NotFiring;
}

bool BattleUnit::hasLineToUnit(const sp<BattleUnit> unit, bool useLOS) const
{
	auto targetPosition = unit->tileObject->getVoxelCentrePosition();
	if (!useLOS)
	{
		return hasLineToPosition(targetPosition, false, unit);
	}
	// OpenApoc's sight-only variant (psionics, AI): map parts only
	auto muzzleLocation = getMuzzleLocation();
	if (unit->isLarge())
	{
		// Offset search for large units as they can get caught up in ground
		// that is supposed to allow units to go through it but blocks LOS
		auto targetvVectorDelta = glm::normalize(targetPosition - muzzleLocation) * 0.75f;
		targetPosition -= targetvVectorDelta;
	}
	return hasLineToPosition(targetPosition, true);
}

bool BattleUnit::hasLineToPosition(Vec3<float> targetPosition, bool useLOS,
                                   const sp<BattleUnit> targetUnit) const
{
	auto muzzleLocation = getMuzzleLocation();
	if (useLOS)
	{
		// OpenApoc's sight-only variant: no map part on the way, by their LOS voxel maps
		return !tileObject->map.findCollision(muzzleLocation, targetPosition, mapPartSet,
		                                      tileObject, true);
	}
	// The original's line of fire (doc/battle-vision-spec.md, "Aiming at a unit and the line of
	// fire"): the first thing on the line decides. Map parts are tested with their LOS voxel maps,
	// or with their LOF voxel maps for incendiary and explosive payloads.
	bool useLOFMaps = false;
	auto weapon = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
	if (!weapon || weapon->type->type != AEquipmentType::Type::Weapon)
	{
		weapon = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
	}
	if (weapon && weapon->type->type == AEquipmentType::Type::Weapon)
	{
		auto payload = weapon->getPayloadType();
		useLOFMaps = payload && payload->damage_type &&
		             (payload->damage_type.id == "DAMAGETYPE_INCENDIARY" ||
		              payload->damage_type.id == "DAMAGETYPE_EXPLOSIVE");
	}
	auto c = tileObject->map.findCollision(muzzleLocation, targetPosition, lineOfFireSet,
	                                       tileObject, !useLOFMaps);
	// Nothing on the way: the line reaches its end
	if (!c)
	{
		return true;
	}
	// A map part is in the way
	if (c.obj->getType() != TileObject::Type::Unit)
	{
		return false;
	}
	auto cUnit = std::static_pointer_cast<TileObjectBattleUnit>(c.obj)->getUnit();
	if (!cUnit)
	{
		return false;
	}
	// The line meets the target, or a unit of the target's side that overlaps it
	if (targetUnit)
	{
		if (cUnit == targetUnit)
		{
			return true;
		}
		if (cUnit->owner == targetUnit->owner)
		{
			for (auto &t : cUnit->tileObject->occupiedTiles)
			{
				if (targetUnit->tileObject->occupiedTiles.count(t))
				{
					return true;
				}
			}
		}
	}
	// OpenApoc's: if our head blocks brainsucker on it - no problem, hit will go versus
	// brainsucker anyway
	if (cUnit->brainSucker)
	{
		return true;
	}
	// Any other unit is in the way, friend or foe
	return false;
}

int BattleUnit::getPsiChanceForEquipment(StateRef<BattleUnit> target, PsiStatus status,
                                         StateRef<AEquipmentType> item)
{
	if (status == PsiStatus::NotEngaged)
	{
		LogError("Invalid value NotEngaged for psiStatus in getPsiChance()");
		return 0;
	}
	auto e1 = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
	auto e2 = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
	if (e1 && e1->type != item)
	{
		e1 = nullptr;
	}
	if (e2 && e2->type != item)
	{
		e2 = nullptr;
	}
	auto bender = e1 ? e1 : e2;

	auto cost = getPsiCost(status);
	if (!bender || agent->modified_stats.psi_energy < cost || !hasLineToUnit(target, true))
	{
		return 0;
	}

	return getPsiAttackChance(agent->modified_stats.psi_attack,
	                          target->agent->modified_stats.psi_defence, status);
}

bool BattleUnit::startAttackPsi(GameState &state, StateRef<BattleUnit> target, PsiStatus status,
                                StateRef<AEquipmentType> item)
{
	if (agent->modified_stats.psi_energy < getPsiCost(status))
	{
		return false;
	}
	bool success = startAttackPsiInternal(state, target, status, item);
	agent->modified_stats.psi_energy -= getPsiCost(status);
	if (success)
	{
		fw().soundBackend->playSample(pickRandom(state.rng, *psiSuccessSounds), position);
		return true;
	}
	else
	{
		fw().soundBackend->playSample(pickRandom(state.rng, *psiFailSounds), position);
		return false;
	}
}

bool BattleUnit::startAttackPsiInternal(GameState &state, StateRef<BattleUnit> target,
                                        PsiStatus status, StateRef<AEquipmentType> item)
{
	if (agent->getAnimationPack()->useFiringAnimationForPsi)
	{
		setHandState(HandState::Firing);
	}
	int chance = getPsiChanceForEquipment(target, status, item);
	int roll = randBoundsExclusive(state.rng, 0, 100);
	LogWarning("Psi Attack #{0} Roll {1} Chance {2} {3} Attacker {4} Target {5}", (int)status, roll,
	           chance, roll < chance ? (UString) "SUCCESS" : (UString) "FAILURE", id, target->id);
	if (roll >= chance)
	{
		return false;
	}

	// Attack hit, apply effects

	if (psiTarget)
	{
		stopAttackPsi(state);
	}
	psiTarget = target;
	psiStatus = status;
	psiItem = item;
	target->psiAttackers[id] = status;
	ticksAccumulatedToNextPsiCheck = 0;
	target->applyPsiAttack(state, *this, status, item, true);

	return true;
}

void BattleUnit::applyPsiAttack(GameState &state, BattleUnit &attacker, PsiStatus status,
                                StateRef<AEquipmentType> item, bool impact)
{
	std::ignore = item;
	if (impact)
	{
		sendAgentEvent(state,
		               status == PsiStatus::Control ? GameEventType::AgentPsiControlled
		                                            : GameEventType::AgentPsiAttacked,
		               true);
	}
	// A link acts once per step in both modes; in turn-based play the steps come between rounds
	// (doc/morale-spec.md section 5)
	{
		// Actually apply attack
		switch (status)
		{
			case PsiStatus::Panic:
				if (!impact)
				{
					agent->modified_stats.loseMorale(8);
					if (agent->modified_stats.morale == 0)
					{
						std::set<UString> panickers;
						for (auto attacker : psiAttackers)
						{
							if (attacker.second == PsiStatus::Panic)
							{
								panickers.emplace(attacker.first);
							}
						}
						for (auto s : panickers)
						{
							StateRef<BattleUnit>(&state, s)->stopAttackPsi(state);
						}
					}
				}
				break;
			case PsiStatus::Stun:
				if (!impact)
				{
					// doc/morale-spec.md section 5
					applyDamageDirect(state, 8, false, BodyPart::Body, 9001);
				}
				break;
			case PsiStatus::Control:
				if (impact)
				{
					changeOwner(state, attacker.owner);
				}
				break;
			case PsiStatus::Probe:
				if (impact)
				{
					if (attacker.owner == state.current_battle->currentPlayer &&
					    attacker.agent->type->allowsDirectControl)
					{
						sendAgentEvent(state, GameEventType::AgentPsiProbed);
					}
				}
				break;
			case PsiStatus::NotEngaged:
				LogError("Invalid value NotEngaged for psiStatus in applyPsiAttack()");
				return;
		}
	}
}

void BattleUnit::stopAttackPsi(GameState &state)
{
	switch (psiStatus)
	{
		case PsiStatus::Control:
			if (psiTarget->owner == psiTarget->agent->owner)
			{
				break;
			}
			psiTarget->changeOwner(state, psiTarget->agent->owner);
			psiTarget->sendAgentEvent(state, GameEventType::AgentPsiOver, true);
			break;
		case PsiStatus::Probe:
		case PsiStatus::Panic:
		case PsiStatus::Stun:
			// Nothing immediate to be done
			break;
		case PsiStatus::NotEngaged:
			return;
	}
	psiTarget->psiAttackers.erase(id);
	psiStatus = PsiStatus::NotEngaged;
	psiTarget.clear();
	psiItem.clear();
	ticksAccumulatedToNextPsiCheck = 0;
}

bool BattleUnit::changeOwner(GameState &state, StateRef<Organisation> newOwner)
{
	if (owner == newOwner)
	{
		return true;
	}
	// No room in the new side's six squads: the change is refused (doc/brainsucker-attack-spec.md
	// section 5.1, the control change mind control uses too)
	bool room = false;
	for (auto &squad : state.current_battle->forces[newOwner].squads)
	{
		room = room || squad.getNumUnits() < 6;
	}
	if (!room)
	{
		return false;
	}
	refreshUnitVision(state, true);
	stopAttacking();
	stopAttackPsi(state);
	cancelMissions(state);
	removeFromSquad(*state.current_battle);
	owner = newOwner;
	assignToSquad(*state.current_battle);
	refreshUnitVisibilityAndVision(state);
	// Changing sides resets low morale, keeps morale at 40 or more and halves the time units
	// (doc/morale-spec.md section 6)
	if (moraleState != MoraleState::Normal)
	{
		endLowMorale(state);
	}
	agent->modified_stats.morale = std::max(agent->modified_stats.morale, 40);
	agent->modified_stats.time_units /= 2;
	// Taking or losing control of a unit can end the battle (doc/battle-end-spec.md section 7)
	state.current_battle->checkMissionEnd(state, false, true);
	return true;
}

bool BattleUnit::canBeBrainsuckedBy(const BattleUnit &sucker) const
{
	return !agent->type->immuneToBrainsuckers && !brainsucked && !brainSucker && !isDead() &&
	       isConscious() && sucker.owner->isRelatedTo(owner) == Organisation::Relation::Hostile;
}

void BattleUnit::applyDeathMorale(GameState &state)
{
	// doc/morale-spec.md section 2.2
	auto isAlive = [this](const BattleUnit &u)
	{ return &u != this && !u.isDead() && !u.retreated && !u.destroyed; };
	const int share = (int)agent->rank + 4;
	int sum = share;
	for (auto &u : state.current_battle->units)
	{
		if (isAlive(*u.second) && u.second->owner == owner)
		{
			sum += (int)u.second->agent->rank + 4;
		}
	}
	for (auto &u : state.current_battle->units)
	{
		auto &unit = *u.second;
		const int bravery = unit.agent->modified_stats.bravery / 10;
		if (!isAlive(unit) || bravery <= 0)
		{
			continue;
		}
		if (unit.owner == owner)
		{
			int highestRank = (int)unit.agent->rank;
			for (auto &w : state.current_battle->units)
			{
				if (isAlive(*w.second) && w.second->owner == unit.owner &&
				    w.second->squadNumber == unit.squadNumber)
				{
					highestRank = std::max(highestRank, (int)w.second->agent->rank);
				}
			}
			unit.agent->modified_stats.loseMorale((12 - highestRank) *
			                                      ((15 - bravery) * (share * 100 / sum) / 10) / 10);
		}
		else if (unit.owner->isRelatedTo(owner) == Organisation::Relation::Hostile)
		{
			unit.agent->modified_stats.gainMorale(std::min(share, share * 15 / sum));
		}
	}
}

void BattleUnit::endLowMorale(GameState &state)
{
	// doc/morale-spec.md section 4.5: the saved settings come back; a berserk unit stops firing at
	// its random spot, a frozen one goes on to where it was heading
	const auto oldState = moraleState;
	moraleState = MoraleState::Normal;
	// +20 with no cap: a unit raised above 80 while in a state ends above 100, as in the original
	agent->modified_stats.morale += 20;
	sendAgentEvent(state, GameEventType::AgentPanicOver, true);
	behavior_mode = moraleSavedBehavior;
	fire_aiming_mode = moraleSavedAimingMode;
	fire_permission_mode = moraleSavedFirePermission;
	movement_mode = moraleSavedMovementMode;
	if (oldState == MoraleState::Berserk && isAttacking() && targetingMode != TargetingMode::Unit)
	{
		stopAttacking();
	}
	if (oldState == MoraleState::PanicFreeze && moraleHasGoal && (Vec3<int>)position != moraleGoal)
	{
		setMission(state, BattleUnitMission::gotoLocation(*this, moraleGoal));
	}
	moraleHasGoal = false;
	moraleActionPending = false;
	aiList.reset(state, *this);
}

void BattleUnit::setReserveShotMode(GameState &state, ReserveShotMode mode)
{
	reserve_shot_mode = mode;
	refreshReserveCost(state);
}

void BattleUnit::setReserveKneelMode(KneelingMode mode)
{
	if (!agent->isBodyStateAllowed(BodyState::Kneeling))
	{
		mode = KneelingMode::None;
	}
	reserve_kneel_mode = mode;
}

void BattleUnit::refreshReserveCost(GameState &state)
{
	reserveShotCost = getReserveCost(state, true, false);
}

int BattleUnit::getReserveCost(GameState &state, bool ignoreKneelReserve,
                               bool ignoreShootReserve) const
{
	// The original's reserve in quarter percent: three auto shots, a snap or an aimed shot plus
	// 4 TU, and 10% for kneeling, at least 1 (doc/battle-rules-spec.md 3.4)
	int quarterPercent = 0;
	int flat = 0;
	if (!ignoreShootReserve && reserve_shot_mode != ReserveShotMode::None)
	{
		auto e1 = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
		auto e2 = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
		auto weapon = e1 && e1->canFire(state) ? e1 : (e2 && e2->canFire(state) ? e2 : nullptr);
		if (weapon)
		{
			const int delay = weapon->getPayloadType()->fire_delay / TICKS_MULTIPLIER;
			switch (reserve_shot_mode)
			{
				case ReserveShotMode::Auto:
					quarterPercent = delay * 3;
					break;
				case ReserveShotMode::Snap:
					quarterPercent = delay * 2;
					break;
				default:
					quarterPercent = delay * 4;
					break;
			}
			flat = 4;
		}
	}
	if (!ignoreKneelReserve && reserve_kneel_mode != KneelingMode::None)
	{
		quarterPercent += 40;
	}
	int cost = initialTU * quarterPercent / 400 + flat;
	if (cost == 0 && quarterPercent > 0)
	{
		cost = 1;
	}
	return cost;
}

bool BattleUnit::canAfford(GameState &state, int cost, bool ignoreKneelReserve,
                           bool ignoreShootReserve) const
{
	if (state.current_battle->mode == Battle::Mode::RealTime || !isConscious())
	{
		return true;
	}
	// When not our turn we ignore reserve setting anyway
	ignoreKneelReserve =
	    ignoreKneelReserve || state.current_battle->currentActiveOrganisation != owner;
	ignoreShootReserve =
	    ignoreShootReserve || state.current_battle->currentActiveOrganisation != owner;
	cost += getReserveCost(state, ignoreKneelReserve, ignoreShootReserve);
	return agent->modified_stats.time_units >= cost;
}

void BattleUnit::notifyReserve(GameState &state, bool ignoreKneelReserve, bool ignoreShootReserve)
{
	auto &battle = *state.current_battle;
	if (battle.mode != Battle::Mode::TurnBased || reserveMessageShown ||
	    owner != battle.currentPlayer || battle.currentActiveOrganisation != owner)
	{
		return;
	}
	const int reserve = getReserveCost(state, ignoreKneelReserve, ignoreShootReserve);
	if (reserve == 0 || reserve > agent->modified_stats.time_units)
	{
		return;
	}
	const bool kneel = !ignoreKneelReserve && reserve_kneel_mode != KneelingMode::None;
	const bool shot = !ignoreShootReserve && reserve_shot_mode != ReserveShotMode::None &&
	                  reserve > (kneel ? getReserveCost(state, false, true) : 0);
	UString text;
	if (shot)
	{
		switch (reserve_shot_mode)
		{
			case ReserveShotMode::Aimed:
				text = kneel ? tr(": TUs reserved for kneeling and aimed shot")
				             : tr(": TUs reserved for aimed shot");
				break;
			case ReserveShotMode::Snap:
				text = kneel ? tr(": TUs reserved for kneeling and snap shot")
				             : tr(": TUs reserved for snap shot");
				break;
			default:
				text = kneel ? tr(": TUs reserved for kneeling and auto fire")
				             : tr(": TUs reserved for auto fire");
				break;
		}
	}
	else
	{
		text = tr(": TUs reserved for kneeling");
	}
	sendAgentMessage(state, agent->name + text);
	reserveMessageShown = true;
	// The fire mode switches to the reserved one
	if (!ignoreShootReserve && reserve_shot_mode != ReserveShotMode::None)
	{
		fire_aiming_mode = (WeaponAimingMode)reserve_shot_mode;
	}
}

bool BattleUnit::spendTU(GameState &state, int cost, bool ignoreKneelReserve,
                         bool ignoreShootReserve, bool allowInterrupt)
{
	if (state.current_battle->mode == Battle::Mode::RealTime || !isConscious() || cost == 0)
	{
		return true;
	}
	if (!canAfford(state, cost, ignoreKneelReserve, ignoreShootReserve))
	{
		notifyReserve(state, ignoreKneelReserve, ignoreShootReserve);
		return false;
	}
	agent->modified_stats.time_units -= cost;
	state.current_battle->notifyAction(position, {&state, id});
	applyHazardTurnBased(state, cost);
	// If doing any action other than moving that triggers reaction, we give interrupt chance here
	// If moving we do not give it here, and instead give interrupt chance when changing tiles
	if (allowInterrupt)
	{
		state.current_battle->giveInterruptChanceToUnits(state, {&state, id},
		                                                 agent->getReactionValue());
	}
	return true;
}

bool BattleUnit::checkActionTU(GameState &state, int cost, const UString &text)
{
	if (state.current_battle->mode != Battle::Mode::TurnBased || canAfford(state, cost))
	{
		return true;
	}
	notifyReserve(state, false, false);
	if (owner == state.current_battle->currentActiveOrganisation)
	{
		sendAgentMessage(state, format("{0}{1}", text, cost));
	}
	return false;
}

bool BattleUnit::orderPsiAttack(GameState &state, StateRef<BattleUnit> target, PsiStatus status,
                                StateRef<AEquipmentType> item)
{
	// Psi energy is checked first; a paid attempt is spent even if the attack fails
	if (agent->modified_stats.psi_energy < getPsiCost(status) ||
	    !checkActionTU(state, getPsiAttemptCost(), tr("Not enough TU's - TU cost per attempt: ")) ||
	    !spendTU(state, getPsiAttemptCost()))
	{
		return false;
	}
	return startAttackPsi(state, target, status, item);
}

void BattleUnit::spendRemainingTU(GameState &state, bool allowInterrupt)
{
	agent->modified_stats.time_units = 0;
	if (allowInterrupt)
	{
		state.current_battle->giveInterruptChanceToUnits(state, {&state, id},
		                                                 agent->getReactionValue());
	}
}

int BattleUnit::getPercentageCost(int quarterPercent) const
{
	// The original's percentage costs are in quarter percent of the turn's TUs, at least 1
	// (doc/battle-rules-spec.md 3.2)
	return std::max(1, initialTU * quarterPercent / 400);
}

int BattleUnit::getPickupCost() const { return getPercentageCost(40); }

int BattleUnit::getThrowCost() const { return getPercentageCost(80); }

int BattleUnit::getMedikitCost() const { return getPercentageCost(150); }

int BattleUnit::getMotionScannerCost() const { return getPercentageCost(40); }

int BattleUnit::getTeleporterCost() const { return getPercentageCost(220); }

int BattleUnit::getTeleporterCharge(Vec3<int> target) const
{
	// The pre-release beta's distance, in half tiles: the larger of the horizontal distance
	// (longer axis + half the shorter) and the vertical one, plus half the smaller; a jump uses
	// half of it (doc/battle-ai-beta-comparison.md)
	const Vec3<int> from = (Vec3<int>)position;
	const int dx = std::abs(target.x - from.x), dy = std::abs(target.y - from.y);
	const int horizontal = 2 * std::max(dx, dy) + std::min(dx, dy);
	const int vertical = 2 * std::abs(target.z - from.z);
	const int larger = std::max(horizontal, vertical), smaller = std::min(horizontal, vertical);
	return (larger + smaller / 2) / 2;
}

int BattleUnit::getPsiAttemptCost() const { return getPercentageCost(40); }

int BattleUnit::getTurnCost() const { return 1; }

int BattleUnit::getBodyStateChangeCost(BodyState from, BodyState to) const
{
	if (to == BodyState::Throwing)
	{
		return getThrowCost();
	}
	// Stance level: standing (flying is a separate flag in the original), kneeling, prone. Each
	// step costs 10% of the turn's TUs (doc/battle-rules-spec.md 3.3)
	auto level = [](BodyState state)
	{
		switch (state)
		{
			case BodyState::Standing:
			case BodyState::Flying:
				return 0;
			case BodyState::Kneeling:
				return 1;
			case BodyState::Prone:
				return 2;
			default:
				return -1;
		}
	};
	const int fromLevel = level(from);
	const int toLevel = level(to);
	if (fromLevel < 0 || toLevel < 0 || fromLevel == toLevel)
	{
		return 0;
	}
	return std::abs(fromLevel - toLevel) * getPercentageCost(40);
}

void BattleUnit::beginTurn(GameState &state)
{
	tilesMoved = 0;
	agent->modified_stats.restoreTU();
	// A humanoid with a fatal wound in the legs loses 10 TU, keeping at least 10
	// (doc/battle-rules-spec.md 3.6)
	if (agent->type->bodyKind < 2 && fatalWounds[BodyPart::Legs] > 0)
	{
		agent->modified_stats.time_units = std::max(10, agent->modified_stats.time_units - 10);
	}
	initialTU = agent->modified_stats.time_units;
	reserveMessageShown = false;
	refreshReserveCost(state);
	if (!missions.empty() && missions.front()->type == BattleUnitMission::Type::AcquireTU)
	{
		missions.front()->allowContinue = true;
	}
}

bool BattleUnit::isDead() const { return agent->isDead() || destroyed; }

int BattleUnit::getValue() const { return agent->type->score + 2 * (int)agent->rank; }

bool BattleUnit::isUnconscious() const { return !isDead() && stunDamage >= agent->getHealth(); }

bool BattleUnit::isConscious() const
{
	return !isDead() && !retreated && stunDamage < agent->getHealth() &&
	       (current_body_state != BodyState::Downed || target_body_state != BodyState::Downed) &&
	       target_body_state != BodyState::Dead;
}

bool BattleUnit::isStatic() const
{
	return !falling && current_movement_state == MovementState::None;
}

bool BattleUnit::isBusy() const
{
	return !missions.empty() || isAttacking() ||
	       (getAIType() != AIType::Civilian && getAIType() != AIType::None &&
	        !visibleEnemies.empty());
}

bool BattleUnit::isAttacking() const { return weaponStatus != WeaponStatus::NotFiring; }

bool BattleUnit::isThrowing() const { return isDoing(BattleUnitMission::Type::ThrowItem); }

bool BattleUnit::isMoving() const
{
	return isDoing(BattleUnitMission::Type::GotoLocation) ||
	       isDoing(BattleUnitMission::Type::ReachGoal);
}

bool BattleUnit::isDoing(BattleUnitMission::Type missionType) const
{
	bool found = false;
	for (auto &m : missions)
	{
		if (m->type == missionType)
		{
			found = true;
			break;
		}
	}
	return found;
}

BattleUnitType BattleUnit::getType() const
{
	if (isLarge())
	{
		if (canFly())
		{
			return BattleUnitType::LargeFlyer;
		}
		else
		{
			return BattleUnitType::LargeWalker;
		}
	}
	else
	{
		if (canFly())
		{
			return BattleUnitType::SmallFlyer;
		}
		else
		{
			return BattleUnitType::SmallWalker;
		}
	}
}

bool BattleUnit::isAIControlled(GameState &state) const
{
	return owner != state.current_battle->currentPlayer || state.current_battle->aiControlsPlayer;
}

bool BattleUnit::isCloaked() const { return cloakTicksAccumulated >= CLOAK_TICKS_REQUIRED_UNIT; }

AIType BattleUnit::getAIType() const
{
	switch (moraleState)
	{
		case MoraleState::Normal:
			return agent->type->aiType;
		case MoraleState::Panic:
		case MoraleState::PanicFreeze:
			return AIType::PanicFreeze;
		case MoraleState::PanicRun:
			return AIType::PanicRun;
		case MoraleState::Berserk:
			return AIType::Berserk;
	}
	LogError("Unhandled morale state in getAIType()");
	return AIType::None;
}

bool BattleUnit::canFly() const
{
	return isConscious() && agent->isBodyStateAllowed(BodyState::Flying);
}

bool BattleUnit::canMove() const
{
	// An overloaded unit still moves, only slowly (doc/agent-screens-spec.md, section 2)
	if (!isConscious())
	{
		return false;
	}
	if (agent->isMovementStateAllowed(MovementState::Normal) ||
	    agent->isMovementStateAllowed(MovementState::Running))
	{
		return true;
	}
	return false;
}

bool BattleUnit::canProne(Vec3<int> pos, Vec2<int> fac) const
{
	if (isLarge())
	{
		LogError("Large unit attempting to go prone? WTF? Should large units ever acces this?");
		return false;
	}
	// Check if agent can go prone and stand in its current tile
	if (!agent->isBodyStateAllowed(BodyState::Prone) || !tileObject->getOwningTile()->getCanStand())
		return false;
	// Check if agent can put legs in the tile behind. Conditions
	// 1) Target tile provides standing ability
	// 2) Target tile height is not too big compared to current tile
	// 3) Target tile is passable
	// 4) Target tile has no unit occupying it (other than us)
	Vec3<int> legsPos = pos - Vec3<int>{fac.x, fac.y, 0};
	if ((legsPos.x >= 0) && (legsPos.x < tileObject->map.size.x) && (legsPos.y >= 0) &&
	    (legsPos.y < tileObject->map.size.y) && (legsPos.z >= 0) &&
	    (legsPos.z < tileObject->map.size.z))
	{
		auto bodyTile = tileObject->map.getTile(pos);
		auto legsTile = tileObject->map.getTile(legsPos);
		if (legsTile->canStand && bodyTile->canStand &&
		    std::abs(legsTile->height - bodyTile->height) <= 0.25f &&
		    legsTile->getPassable(false, agent->type->bodyType->height.at(BodyState::Prone)) &&
		    (legsPos == (Vec3<int>)position || !legsTile->getUnitIfPresent(true, true)))
		{
			return true;
		}
	}
	return false;
}

bool BattleUnit::canKneel() const
{
	if (!agent->isBodyStateAllowed(BodyState::Kneeling) ||
	    !tileObject->getOwningTile()->getCanStand(isLarge()))
		return false;
	return true;
}

void BattleUnit::addFatalWound(BodyPart fatalWoundPart) { fatalWounds[fatalWoundPart]++; }

void BattleUnit::applyDamageDirect(GameState &state, int damage, bool generateFatalWounds,
                                   BodyPart fatalWoundPart, int stunPower,
                                   StateRef<BattleUnit> attacker, bool violent)
{

	// Just a blank value for checks (if equal to this means no event)
	static auto NO_EVENT = GameEventType::AgentArrived;

	if (isDead())
	{
		return;
	}
	if (generateFatalWounds && agent->type->immuneToFatalWounds)
	{
		generateFatalWounds = false;
	}

	bool wasConscious = isConscious();
	bool fatal = false;

	auto eventType = NO_EVENT;
	// Deal stun damage
	if (stunPower > 0)
	{
		// At most 255 (doc/damage-spec.md, "Stun")
		stunDamage = std::min(255, stunDamage + std::max(0, damage));
	}
	// Deal health damage
	else
	{
		bool lessThanOneThird = agent->modified_stats.health * 3 / agent->current_stats.health == 0;
		if (agent->owner == state.getPlayer())
		{
			agent->recordHealthLost(std::min(damage, std::max(0, agent->modified_stats.health)));
		}
		agent->modified_stats.health -= damage;
		// doc/morale-spec.md section 2.1
		agent->modified_stats.loseMorale((15 - agent->modified_stats.bravery / 10) *
		                                 (damage * 50 / agent->current_stats.health) / 10);
		eventType = (agent->modified_stats.health * 3 / agent->current_stats.health == 0) &&
		                    !lessThanOneThird
		                ? GameEventType::AgentBadlyInjured
		                : GameEventType::AgentInjured;
	}

	// The wound decided by the hit (0x5FA90): one on the part, except on the legs of a humanoid
	// whose movement speed is already down to 1
	if (generateFatalWounds && !isDead() &&
	    (agent->type->bodyKind >= 2 || fatalWoundPart != BodyPart::Legs || getMovementSpeed() > 1))
	{
		addFatalWound(fatalWoundPart);
		eventType = GameEventType::AgentCriticallyWounded;
		fatal = true;
	}

	// Die or go unconscious
	if (isDead())
	{
		eventType = NO_EVENT; // cancel event on death
		die(state, attacker, violent);
		return;
	}
	else if (!isConscious() && wasConscious)
	{
		eventType = NO_EVENT; // cancel event on falling down
		fallUnconscious(state);
	}

	if (eventType != NO_EVENT)
	{
		sendAgentEvent(state, eventType, true);
	}

	if (wasConscious)
	{
		// Emit sound fatal wound
		if (fatal)
		{
			if (agent->type->fatalWoundSfx.find(agent->gender) !=
			        agent->type->fatalWoundSfx.end() &&
			    !agent->type->fatalWoundSfx.at(agent->gender).empty())
			{
				fw().soundBackend->playSample(
				    pickRandom(state.rng, agent->type->fatalWoundSfx.at(agent->gender)), position);
			}
		}
		// Emit sound wound
		else if (stunPower == 0)
		{
			if (agent->type->damageSfx.find(agent->gender) != agent->type->damageSfx.end() &&
			    !agent->type->damageSfx.at(agent->gender).empty())
			{
				fw().soundBackend->playSample(
				    pickRandom(state.rng, agent->type->damageSfx.at(agent->gender)), position);
			}
		}
	}

	return;
}

bool BattleUnit::applyDamage(GameState &state, int power, StateRef<DamageType> damageType,
                             BodyPart bodyPart, DamageSource source, StateRef<BattleUnit> attacker)
{
	if (damageType->doesImpactDamage())
	{
		fw().soundBackend->playSample(pickRandom(state.rng, *genericHitSounds), position);
	}

	// Calculate damage
	int damage = 0;
	if (source == DamageSource::Hazard)
	{
		// Blasts, hazards, burning and debris deal exact damage
		// (doc/explosions-and-hazards-spec.md 2.5)
		damage = power;
	}
	else if (damageType->effectType == DamageType::EffectType::Smoke) // smoke deals 1-3 stun
	{
		power = 2;
		damage = randDamage050150(state.rng, power);
	}
	else if (damageType->effectType == DamageType::EffectType::Fire)
	{
		static const std::list<int> damageDistribution = {0, 5, 6, 7, 8, 9, 10};
		damage = pickRandom(state.rng, damageDistribution);
	}
	else if (damageType->explosive) // explosive deals 50-150% damage
	{
		damage = randDamage050150(state.rng, power);
	}
	else if (config().getBool("OpenApoc.NewFeature.UFODamageModel"))
	{
		damage = randDamage000200(state.rng, power);
	}
	else
	{
		damage = randDamage050150(state.rng, power);
	}

	// Hit shield if present (doc/damage-spec.md, "Shield")
	if (!damageType->ignore_shield)
	{
		auto shield = agent->getFirstShield(state);
		if (shield)
		{
			const int points = getShieldPoints(state);
			damage = damageType->dealDamage(damage, shield->type->damage_modifier);
			state.current_battle->placeDoodad(shield->type->shield_graphic,
			                                  tileObject->getCenter());
			if (damageType->effectType == DamageType::EffectType::Stun)
			{
				// Stun is reduced by the shield's points but does not drain it
				if (damage < points)
				{
					return true;
				}
				damage -= points;
			}
			else if (damage < points)
			{
				drainShields(state, damage);
				return true;
			}
			else
			{
				// The hit breaks every shield. Only what is left over goes on: the original lets
				// the whole hit through, which is not followed
				drainShields(state, points);
				damage -= points;
			}
		}
	}

	// Find out armor type
	auto armor = agent->getArmor(bodyPart);
	int armorValue = 0;
	StateRef<DamageModifier> damageModifier;
	// Natural armour wears like worn armour, except for the humanoids that wear armour
	// (body kind 0, doc/damage-spec.md step 4)
	bool naturalArmorWears = false;
	if (armor)
	{
		armorValue = armor->armor;
		damageModifier = armor->type->damage_modifier;
	}
	else
	{
		armorValue =
		    std::max(0, agent->getNaturalArmor(state, bodyPart) - naturalArmorLoss[bodyPart]);
		damageModifier = agent->type->damage_modifier;
		naturalArmorWears = agent->type->bodyKind != 0;
	}

	if (damageType->effectType == DamageType::EffectType::Psionic)
	{
		applyMoraleDamage(damage, power, state);
		// Deal only damage to morale
		damage = 0;
	}

	if (damageType->effectType == DamageType::EffectType::Stun)
	{
		// Stun: armour by its type's rating, then the unit's own modifier
		// (doc/damage-spec.md, "Stun")
		damage = damageType->dealDamage(damage, damageModifier) -
		         (armor ? armor->type->armor : armorValue);
		damage = damageType->dealDamage(std::max(0, damage), agent->type->damage_modifier);
		armorValue = 0;
	}
	else
	{
		damage = damageType->dealDamage(damage, damageModifier);
	}

	// Smoke, fire and stun damage does not damage armor.
	// Worn and natural armour lose damage x 3 / the armour value on every hit, whether or not the
	// hit gets through, so sustained fire wears them down (the original's damage routine)
	if (damageType->dealsArmorDamage() && armorValue > 0)
	{
		const int armorDamage = damage * 3 / armorValue;
		if (armor)
		{
			if (armorDamage < armorValue)
			{
				armor->armor -= armorDamage;
			}
			else
			{
				agent->removeEquipment(state, armor);
			}
		}
		else if (naturalArmorWears)
		{
			naturalArmorLoss[bodyPart] += std::min(armorDamage, armorValue);
		}
	}

	// Smoke ignores armor value but does not ignore damage modifier
	if (!damageType->ignoresArmorValue())
	{
		damage -= armorValue;
		// What gets through worn armour is scaled by the unit's own damage modifier (0x5F553)
		if (armor && damage > 0 && damageType->effectType != DamageType::EffectType::Stun)
		{
			damage = damageType->dealDamage(damage, agent->type->damage_modifier);
		}
	}

	if (this->owner == state.getPlayer())
	{
		damage = (double)damage * config().getFloat("OpenApoc.Cheat.DamageReceivedMultiplier");
	}
	if (attacker && attacker->owner == state.getPlayer())
	{
		damage = (double)damage * config().getFloat("OpenApoc.Cheat.DamageInflictedMultiplier");
	}

	// No damage
	if (damage <= 0)
	{
		return false;
	}

	// A hit over max health / 8 may wound a body part that has no wound yet, by the damage before
	// the cap (0x5F5A8..0x5F5F5, doc/aim-and-cap-spec.md B.4)
	const int maxHealth = agent->current_stats.health;
	const bool wound = damageType->dealsFatalWounds() && damage > maxHealth / 8 &&
	                   randBoundsInclusive(state.rng, 0, 100) < 100 * damage / maxHealth &&
	                   (!fatalWounds.count(bodyPart) || fatalWounds.at(bodyPart) == 0);

	// A hit on the legs or an arm of a humanoid takes at most a third of its max health; stun is
	// never capped (0x5F5F7..0x5F627, doc/aim-and-cap-spec.md B)
	if (!damageType->dealsStunDamage() && agent->type->bodyKind < 2 &&
	    (bodyPart == BodyPart::Legs || bodyPart == BodyPart::LeftArm ||
	     bodyPart == BodyPart::RightArm))
	{
		damage = std::min(damage, maxHealth / 3);
	}

	if (state.current_battle && state.current_battle->originalAI)
	{
		state.current_battle->originalAI->unitHit(state, *this, attacker, damageType, bodyPart,
		                                          damage, power);
	}

	// Apply damage according to type
	if (damageType->explosive && damageType->effectType == DamageType::EffectType::None &&
	    source != DamageSource::Hazard)
	{
		// Deal 1/8 of explosive damage as stun (blasts deal their stun hit apart)
		int stunDamage = damage / 8;
		applyDamageDirect(state, stunDamage, false, bodyPart, power, attacker);
		damage -= stunDamage;
	}

	// A Popper killed by a hit blows up only for these types (doc/alien-specials-spec.md
	// section 2)
	const bool popperBlast = damageType.id == "DAMAGETYPE_INCENDIARY" ||
	                         damageType.id == "DAMAGETYPE_EXPLOSIVE" ||
	                         damageType.id == "DAMAGETYPE_ARMOR_PIERCING" ||
	                         damageType.id == "DAMAGETYPE_FALLING_OBJECT";
	applyDamageDirect(state, damage, wound, bodyPart, damageType->dealsStunDamage() ? power : 0,
	                  attacker, popperBlast);

	return false;
}

void BattleUnit::applyMoraleDamage(int moraleDamage, int psiAttackPower, GameState &state)
{
	LogWarning("Psionic damageType");
	const int random = randBoundsExclusive(state.rng, 0, 100);
	const int chance =
	    getPsiAttackChance(psiAttackPower, agent->modified_stats.psi_defence, PsiStatus::Panic);

	LogWarning("Chance: {0}  Random: {1}", chance, random);

	if (random < chance)
	{
		LogWarning("Psionic damage passed the defence of {0}", agent->name);
		agent->modified_stats.loseMorale(moraleDamage);
		LogWarning("morale: {0}", agent->modified_stats.bravery);
	}
}

BodyPart BattleUnit::determineBodyPartHit(StateRef<DamageType> damageType, Vec3<float> cposition,
                                          Vec3<float> direction)
{
	BodyPart bodyPartHit = BodyPart::Body;

	// FIXME: Ensure body part determination is correct
	// Assume top 25% is head, lower 25% is legs, and middle 50% is body/left/right
	float altitude = (cposition.z - position.z) * 40.0f / (float)getCurrentHeight();
	if (damageType->alwaysImpactsHead()) // gas deals damage to the head
	{
		bodyPartHit = BodyPart::Helmet;
	}
	else if (altitude > 0.75f)
	{
		bodyPartHit = BodyPart::Helmet;
	}
	else if (altitude < 0.25f)
	{
		bodyPartHit = BodyPart::Legs;
	}
	else
	{
		auto unitDir = glm::normalize(Vec3<float>{facing.x, facing.y, 0.0f});
		auto projectileDir = glm::normalize(Vec3<float>{direction.x, direction.y, 0.0f});
		auto cross = glm::cross(unitDir, projectileDir);
		int angle =
		    (int)((cross.z >= 0 ? -1 : 1) * glm::angle(unitDir, -projectileDir) / M_PI * 180.0f);
		if (angle > 45 && angle < 135)
		{
			bodyPartHit = BodyPart::RightArm;
		}
		else if (angle < -45 && angle > -135)
		{
			bodyPartHit = BodyPart::LeftArm;
		}
	}
	return bodyPartHit;
}

bool BattleUnit::handleCollision(GameState &state, Collision &c)
{
	// Corpses do not handle collision
	if (isDead())
		return false;

	if (!this->tileObject)
	{
		LogError("It's possible multiple projectiles hit the same tile in the same tick (?)");
		return false;
	}

	auto projectile = c.projectile.get();
	if (projectile)
	{
		auto partHit =
		    determineBodyPartHit(projectile->damageType, c.position, projectile->velocity);
		// If hit in helmet with brainsucker attached -> hit brainsucker instead
		if (brainSucker && partHit == BodyPart::Helmet)
		{
			brainSucker->handleCollision(state, c);
			return false;
		}
		else
		{
			// The unit fired at had its chance to react when the shot was fired
			notifyHit(position - glm::normalize(projectile->velocity) * 1.41f);
			// Accuracy experience only for a hit on the unit fired at (0x5D90E)
			if (projectile->firerUnit && projectile->trackedUnit &&
			    projectile->trackedUnit.id == id)
			{
				projectile->firerUnit->experience.accuracyHits +=
				    getAccuracyExperience(*projectile);
			}
			// Shooting at X-COM makes a side X-COM's enemy for the battle; only a shot aimed at
			// this unit counts (doc/battle-end-spec.md section 10)
			auto player = state.getPlayer();
			if (projectile->firerUnit && owner == player && projectile->trackedUnit &&
			    projectile->trackedUnit.id == id && projectile->firerUnit->owner != player &&
			    player->isRelatedTo(projectile->firerUnit->owner) !=
			        Organisation::Relation::Hostile)
			{
				player->current_relations[projectile->firerUnit->owner] = -50;
			}
			const bool shielded = applyDamage(state, projectile->damage, projectile->damageType,
			                                  partHit, DamageSource::Impact, projectile->firerUnit);
			// An Entropy hit also infects the unit (doc/entropy-spec.md section 1)
			if (projectile->damageType->effectType == DamageType::EffectType::Enzyme && !isDead())
			{
				applyEntropyHit(state, projectile->damage);
			}
			return shielded;
		}
	}
	return false;
}

void BattleUnit::applyEntropyHit(GameState &state, int damage)
{
	// The shield takes it first, without its damage modifier. A hit that breaks the shield lets
	// only the excess through: the original lets all of it through, which is not followed
	const int points = getShieldPoints(state);
	if (points > 0)
	{
		const int taken = std::min(damage, points);
		drainShields(state, taken);
		damage -= taken;
	}
	if (damage > 0)
	{
		enzymeDebuffIntensity = std::min(255, enzymeDebuffIntensity + damage);
	}
}

void BattleUnit::update(GameState &state, unsigned int ticks)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;

	// Animate
	body_animation_ticks_static += ticks;

	// Destroyed or retreated units do not exist in the battlescape
	if (destroyed || retreated)
	{
		return;
	}

	// Update Items
	auto equipmentCopy = agent->equipment;
	for (auto &item : equipmentCopy)
	{
		item->update(state, ticks);
	}

	// The hands' fire timers run down all the time while the unit is conscious (0x63560)
	if (isConscious())
	{
		fireTicksRight = fireTicksRight > ticks ? fireTicksRight - ticks : 0;
		fireTicksLeft = fireTicksLeft > ticks ? fireTicksLeft - ticks : 0;
	}

	// Update Missions
	if (!this->missions.empty())
		this->missions.front()->update(state, *this, ticks);

	// [Update the Unit itself]

	if (realTime)
	{
		// Miscellaneous state updates, as well as unit's stats
		updateStateAndStats(state, ticks);
		// Unit regeneration
		updateRegen(state, ticks);
	}
	// Stamina is spent by time in both modes (doc/battle-rules-spec.md 6)
	updateStamina(state, ticks);
	// Unit cloak: cloaked while a cloaking field is in hand
	updateCloak(state, ticks);
	// Unit events - was under fire, was requested to give way etc.
	updateEvents(state);
	// Idling: Auto-movement, auto-body change when idling
	updateIdling(state);
	// Crying: Enemies emit sounds periodically
	updateCrying(state, ticks);
	// Main bulk - update movement, body, hands and turning
	{
		bool wasUsingLift = usingLift;
		usingLift = false;

		// If not running we will consume these twice as fast, if prone thrice as
		unsigned int moveTicksRemaining =
		    ticks * agent->modified_stats.getMovementSpeed() * BASE_MOVETICKS_CONSUMPTION_RATE;
		unsigned int bodyTicksRemaining = ticks;
		unsigned int handsTicksRemaining = ticks;
		unsigned int turnTicksRemaining = ticks;

		// Unconscious units cannot move their hands or turn, they can only animate body or fall
		if (!isConscious())
		{
			handsTicksRemaining = 0;
			turnTicksRemaining = 0;
		}

		unsigned int lastMoveTicksRemaining = 0;
		unsigned int lastBodyTicksRemaining = 0;
		unsigned int lastHandsTicksRemaining = 0;
		unsigned int lastTurnTicksRemaining = 0;

		while (lastMoveTicksRemaining != moveTicksRemaining ||
		       lastBodyTicksRemaining != bodyTicksRemaining ||
		       lastHandsTicksRemaining != handsTicksRemaining ||
		       lastTurnTicksRemaining != turnTicksRemaining)
		{
			lastMoveTicksRemaining = moveTicksRemaining;
			lastBodyTicksRemaining = bodyTicksRemaining;
			lastHandsTicksRemaining = handsTicksRemaining;
			lastTurnTicksRemaining = turnTicksRemaining;

			// A unit can also die before this loop is ever entered (e.g. bleeding
			// out from a fatal wound in updateStateAndStats(), called earlier in
			// update()). Bail before touching movement/body/hands state, which
			// assume a live tileObject with a non-null owningTile.
			if (destroyed || retreated)
			{
				break;
			}

			updateCheckBeginFalling(state);
			updateBody(state, bodyTicksRemaining);
			updateHands(state, handsTicksRemaining);
			updateMovement(state, moveTicksRemaining, wasUsingLift);
			updateTurning(state, turnTicksRemaining, handsTicksRemaining);
			updateDisplayedItem(state);

			if (destroyed || retreated)
			{
				break;
			}
		}
	}
	if (destroyed || retreated)
	{
		return;
	}
	// Unit's attacking state
	updateAttacking(state, ticks);
	// Unit's psi attack state
	updatePsi(state, ticks);
	// AI
	updateAI(state, ticks);
}

void BattleUnit::updateTB(GameState &state)
{
	// Destroyed or retreated units do not exist in the battlescape
	if (destroyed || retreated)
	{
		return;
	}

	// Update Items
	for (auto &item : agent->equipment)
	{
		item->updateTB(state);
	}

	// Psionic links act between rounds (doc/morale-spec.md section 5)
	updatePsi(state, TICKS_SIMULATED_PER_TB_ROUND);

	// Miscellaneous state updates, as well as unit's stats
	updateCloak(state, TICKS_PER_TURN);
	updateStateAndStats(state, TICKS_PER_TURN);
	updateRegen(state, TICKS_REGEN_PER_TURN);
}

void BattleUnit::updateCloak(GameState &state [[maybe_unused]], unsigned int ticks [[maybe_unused]])
{
	if (isConscious())
	{
		auto e1 = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
		auto e2 = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);

		// The original cloaks a unit at once while a hand holds a cloaking field, and firing
		// does not uncloak it (doc/battle-rules-spec.md 11)
		const bool held = (e1 && e1->type->type == AEquipmentType::Type::CloakingField) ||
		                  (e2 && e2->type->type == AEquipmentType::Type::CloakingField);
		cloakTicksAccumulated = held ? CLOAK_TICKS_REQUIRED_UNIT : 0;
	}
}

void BattleUnit::updateStateAndStats(GameState &state, unsigned int ticks)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;

	if (isDead())
	{
		return;
	}

	// Morale, whoever controls the unit (doc/morale-spec.md section 3)
	if ((realTime || owner == state.current_battle->currentActiveOrganisation) && isConscious())
	{
		updateMorale(state, ticks);
	}

	// Medikits heal in real time, bleeding goes on in both modes
	if (realTime && isConscious())
	{
		updateMedikitHealing(state, ticks);
	}
	if (isFatallyWounded() && !isDead())
	{
		updateWoundsAndHealing(state, realTime ? ticks : TICKS_SIMULATED_PER_TB_ROUND);
	}

	// Process enzyme (doc/entropy-spec.md section 2)
	if (enzymeDebuffIntensity > 0)
	{
		enzymeDebuffTicksAccumulated += realTime ? ticks : TICKS_SIMULATED_PER_TB_ROUND;
		while (enzymeDebuffTicksAccumulated >= TICKS_PER_ENZYME_EFFECT && enzymeDebuffIntensity > 0)
		{
			enzymeDebuffTicksAccumulated -= TICKS_PER_ENZYME_EFFECT;

			applyEnzymeEffect(state);
		}
	}
}

void BattleUnit::updateMorale(GameState &state, unsigned int ticks)
{
	// doc/morale-spec.md section 3: once a turn in turn-based play, every 100 original ticks in
	// real time
	if (state.current_battle->mode == Battle::Mode::TurnBased)
	{
		checkMorale(state, true);
		return;
	}
	moraleTicksAccumulated += ticks;
	while (moraleTicksAccumulated >= LOWMORALE_CHECK_INTERVAL)
	{
		moraleTicksAccumulated -= LOWMORALE_CHECK_INTERVAL;
		checkMorale(state, false);
	}
}

void BattleUnit::checkMorale(GameState &state, bool turnBased)
{
	auto &morale = agent->modified_stats.morale;
	if (morale > 30)
	{
		if (moraleState != MoraleState::Normal)
		{
			endLowMorale(state);
		}
		return;
	}
	if (moraleState != MoraleState::Normal)
	{
		agent->modified_stats.gainMorale(turnBased ? 20 : 5);
		if (morale > 30)
		{
			endLowMorale(state);
		}
		else
		{
			// The state runs again at every check it lasts (doc/morale-spec.md section 4)
			setMoraleState(state, moraleState);
		}
		return;
	}
	const bool breaks = randBoundsInclusive(state.rng, 0, turnBased ? 40 : 30) >= morale;
	if (breaks)
	{
		startLowMorale(state);
	}
	if (turnBased)
	{
		agent->modified_stats.gainMorale(10);
	}
}

void BattleUnit::startLowMorale(GameState &state)
{
	// doc/morale-spec.md section 3.1, step 2
	const int roll = randBoundsInclusive(state.rng, 0, 9) - agent->modified_stats.morale;
	setMoraleState(state, roll >= 6   ? MoraleState::PanicFreeze
	                      : roll >= 3 ? MoraleState::Berserk
	                      : roll >= 1 ? MoraleState::PanicRun
	                                  : MoraleState::Panic);
}

void BattleUnit::setMoraleState(GameState &state, MoraleState newState)
{
	// doc/morale-spec.md section 3.1, step 4: no weapon to fire, or no legs to run, means frozen
	auto e1 = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
	auto e2 = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
	if (newState == MoraleState::Berserk && !(e1 && e1->canFire(state)) &&
	    !(e2 && e2->canFire(state)))
	{
		newState = MoraleState::PanicFreeze;
	}
	if ((newState == MoraleState::Panic || newState == MoraleState::PanicRun) &&
	    !agent->isMovementStateAllowed(MovementState::Normal) &&
	    !agent->isMovementStateAllowed(MovementState::Running))
	{
		newState = MoraleState::PanicFreeze;
	}
	if (newState == MoraleState::Normal)
	{
		return;
	}
	const bool realTime = state.current_battle->mode == Battle::Mode::RealTime;
	const bool changed = newState != moraleState;
	if (moraleState == MoraleState::Normal)
	{
		moraleSavedBehavior = behavior_mode;
		moraleSavedAimingMode = fire_aiming_mode;
		moraleSavedFirePermission = fire_permission_mode;
		moraleSavedMovementMode = movement_mode;
		state.current_battle->battleViewSelectedUnits.remove({&state, id});
		aiList.reset(state, *this);
		// OpenApoc extra: a unit that panics or freezes may drop what it holds
		if (config().getBool("OpenApoc.NewFeature.PanicDropsItems") &&
		    newState != MoraleState::Berserk && randBool(state.rng))
		{
			if (e1)
			{
				addMission(state, BattleUnitMission::dropItem(*this, e1));
			}
			if (e2)
			{
				addMission(state, BattleUnitMission::dropItem(*this, e2));
			}
		}
	}
	moraleState = newState;
	// The message comes when the state changes, and in turn-based play at every turn it lasts
	if (changed || !realTime)
	{
		switch (moraleState)
		{
			case MoraleState::PanicFreeze:
				sendAgentEvent(state, GameEventType::AgentFrozen, true);
				break;
			case MoraleState::Panic:
			case MoraleState::PanicRun:
				sendAgentEvent(state, GameEventType::AgentPanicked, true);
				break;
			case MoraleState::Berserk:
				sendAgentEvent(state, GameEventType::AgentBerserk, true);
				break;
			default:
				break;
		}
	}
	applyMoraleState(state);
}

void BattleUnit::applyMoraleState(GameState &state)
{
	// doc/morale-spec.md section 4.1
	const bool realTime = state.current_battle->mode == Battle::Mode::RealTime;
	switch (moraleState)
	{
		case MoraleState::Panic:
			// Runs if it moves, behaviour safe; the fire mode is kept
			setMovementMode(MovementMode::Running);
			behavior_mode = BehaviorMode::Evasive;
			break;
		case MoraleState::PanicRun:
			setMovementMode(MovementMode::Running);
			behavior_mode = BehaviorMode::Evasive;
			fire_permission_mode = FirePermissionMode::CeaseFire;
			stopAttacking();
			if (realTime)
			{
				if (auto destination = getPanicRunDestination(state))
				{
					setMission(state, BattleUnitMission::gotoLocation(*this, *destination));
				}
			}
			break;
		case MoraleState::Berserk:
			behavior_mode = BehaviorMode::Aggressive;
			fire_permission_mode = FirePermissionMode::AtWill;
			fire_aiming_mode = WeaponAimingMode::Auto;
			// With no target it fires at a random spot
			if (realTime && !(isAttacking() && targetingMode == TargetingMode::Unit))
			{
				startAttacking(state, getBerserkTarget(state, false),
				               WeaponStatus::FiringBothHands);
			}
			break;
		case MoraleState::PanicFreeze:
			// Stops at the next tile and stays, keeping where it was going
			behavior_mode = BehaviorMode::Evasive;
			fire_permission_mode = FirePermissionMode::CeaseFire;
			stopAttacking();
			for (auto &m : missions)
			{
				if (m->type == BattleUnitMission::Type::GotoLocation)
				{
					if (!moraleHasGoal)
					{
						moraleHasGoal = true;
						moraleGoal = m->targetLocation;
					}
					m->targetLocation = goalPosition;
					m->currentPlannedPath.clear();
				}
			}
			break;
		default:
			break;
	}
	if (!realTime)
	{
		moraleActionPending = true;
	}
}

namespace
{
// The original's map distance (doc/morale-spec.md section 4.1)
int originalDistance(Vec3<int> a, Vec3<int> b)
{
	const int dx = std::abs(a.x - b.x);
	const int dy = std::abs(a.y - b.y);
	const int across = 2 * std::max(dx, dy) + std::min(dx, dy);
	const int up = 2 * std::abs(a.z - b.z);
	return (2 * std::max(across, up) + std::min(across, up)) / 2;
}
} // namespace

std::optional<Vec3<int>> BattleUnit::getPanicRunDestination(GameState &state)
{
	// doc/morale-spec.md section 4.1: up to 10 enemies the side sees; from the unit's block, step
	// 9 times to the linked block farthest from them in sum
	auto &battle = *state.current_battle;
	std::vector<Vec3<int>> enemies;
	for (auto &u : battle.units)
	{
		auto &e = *u.second;
		if (enemies.size() >= 10)
		{
			break;
		}
		if (e.isDead() || e.retreated || !e.tileObject ||
		    battle.visibleUnits[owner].find({&state, e.id}) == battle.visibleUnits[owner].end() ||
		    (owner->isRelatedTo(e.owner) != Organisation::Relation::Hostile &&
		     e.owner->isRelatedTo(owner) != Organisation::Relation::Hostile))
		{
			continue;
		}
		enemies.push_back((Vec3<int>)e.position);
	}
	// The links between blocks and their centres are the same for every unit, as in the
	// original's block table (0x136148); the unit heads for the tile nearest the centre that its
	// type can stand on
	const auto type = getType();
	const int count = (int)battle.losBlocks.size();
	const int start = battle.getLosBlockID(position.x, position.y, position.z);
	auto &links = battle.linkAvailable;
	std::vector<Vec3<int>> centres;
	for (auto &b : battle.losBlocks)
	{
		centres.push_back((b->start + b->end) / 2);
	}
	int current = -1;
	int next = start;
	for (int step = 0; step < 10 && next != current; step++)
	{
		current = next;
		int best = -1;
		int bestSum = 0;
		for (int i = 0; i < count; i++)
		{
			if (i == current || !links[current + i * count])
			{
				continue;
			}
			int sum = 0;
			for (auto &e : enemies)
			{
				sum += originalDistance(centres[i], e);
			}
			if (best == -1 || sum > bestSum)
			{
				best = i;
				bestSum = sum;
			}
		}
		if (best == -1)
		{
			break;
		}
		next = best;
	}
	if (current == -1 || current == start)
	{
		return std::nullopt;
	}
	return battle.blockAvailable[type][current] ? battle.blockCenterPos[type][current]
	                                            : centres[current];
}

Vec3<int> BattleUnit::getBerserkTarget(GameState &state, bool sameLevel)
{
	// doc/morale-spec.md section 4.1: up to 10 tiles away across, one level up or down in real
	// time, the unit's level in turn-based play
	auto &size = state.current_battle->size;
	Vec3<int> pos = position;
	Vec3<int> target = {pos.x + randBoundsInclusive(state.rng, 0, 20) - 10,
	                    pos.y + randBoundsInclusive(state.rng, 0, 20) - 10,
	                    sameLevel ? pos.z : pos.z + randBoundsInclusive(state.rng, 0, 2) - 1};
	target.x = std::clamp(target.x, 0, size.x - 1);
	target.y = std::clamp(target.y, 0, size.y - 1);
	target.z = std::clamp(target.z, 0, size.z - 1);
	return target;
}

void BattleUnit::applyFallDamage(GameState &state, int damage)
{
	// The landing passes the damage as it is (not rolled) to the damage routine for body part 1,
	// the body (0x856B9..0x856C8), so the limb cap does not apply
	applyDamage(state, damage, {&state, "DAMAGETYPE_FALLING_OBJECT"}, BodyPart::Body,
	            DamageSource::Hazard);
}

sp<BattleUnit> BattleUnit::getLowMoraleTarget(GameState &state)
{
	// The engine's target choice (0x67B60, doc/battle-behaviour-spec.md 5)
	auto target = UnitAIBehavior::chooseTarget(state, *this);
	setAutoTarget(state, target);
	return target;
}

void BattleUnit::actLowMoraleTurnBased(GameState &state)
{
	// doc/morale-spec.md section 4.2: the state acts once at the start of the unit's turn, then
	// the unit has no time units left
	if (isMoving() || isAttacking() || isThrowing() || !missions.empty())
	{
		return;
	}
	if (moraleActionPending)
	{
		switch (moraleState)
		{
			case MoraleState::Panic:
			{
				// Runs to the tile the engine's positioning picks (0xC0E10)
				moraleActionPending = false;
				coverTarget = UnitAIBehavior::findCoverTile(state, *this);
				if (coverTarget.z >= 0 && coverTarget != (Vec3<int>)position &&
				    setMission(state, BattleUnitMission::gotoLocation(*this, coverTarget)))
				{
					return;
				}
				break;
			}
			case MoraleState::PanicRun:
				moraleActionPending = false;
				if (auto destination = getPanicRunDestination(state))
				{
					if (setMission(state, BattleUnitMission::gotoLocation(*this, *destination)))
					{
						return;
					}
				}
				break;
			case MoraleState::Berserk:
			{
				// Fires at its target, or a random spot on its level, while it can afford a shot
				auto target = getLowMoraleTarget(state);
				Vec3<int> tile =
				    target ? (Vec3<int>)target->position : getBerserkTarget(state, true);
				bool affordable = false;
				for (auto slot : {EquipmentSlotType::RightHand, EquipmentSlotType::LeftHand})
				{
					auto weapon = agent->getFirstItemInSlot(slot);
					if (weapon && weapon->canFire(state, tile) &&
					    canAfford(state, getAttackCost(state, *weapon, tile), true, true))
					{
						affordable = true;
					}
				}
				if (affordable &&
				    (target ? startAttacking(state, {&state, target->id},
				                             WeaponStatus::FiringBothHands)
				            : startAttacking(state, tile, WeaponStatus::FiringBothHands)))
				{
					return;
				}
				moraleActionPending = false;
				break;
			}
			default:
				moraleActionPending = false;
				break;
		}
	}
	if (agent->modified_stats.time_units > 0)
	{
		spendRemainingTU(state);
	}
}

void BattleUnit::updateWoundsAndHealing(GameState &state, unsigned int ticks)
{
	// doc/wounds-spec.md section 1
	bool unconscious = isUnconscious();
	woundTicksAccumulated += ticks;
	while (woundTicksAccumulated >= TICKS_PER_WOUND_EFFECT)
	{
		woundTicksAccumulated -= TICKS_PER_WOUND_EFFECT;
		for (auto &w : fatalWounds)
		{
			if (w.second > 0)
			{
				if (agent->owner == state.getPlayer())
				{
					agent->recordHealthLost(
					    std::min(w.second, std::max(0, agent->modified_stats.health)));
				}
				agent->modified_stats.health -= w.second;
			}
		}
	}
	// If died or went unconscious due to wounds
	if (isDead())
	{
		// FIXME: Should units dying to fatal wounds go out violently or non-violently?
		die(state);
	}
	if (!unconscious && isUnconscious())
	{
		fallUnconscious(state);
	}
}

void BattleUnit::updateMedikitHealing(GameState &state [[maybe_unused]], unsigned int ticks)
{
	// doc/wounds-spec.md section 2
	auto heal = [&](bool right)
	{
		auto &healing = right ? isHealing : isHealingLeft;
		auto &part = right ? healingBodyPart : healingBodyPartLeft;
		auto &remaining = right ? healingTicksRemaining : healingTicksRemainingLeft;
		auto item = agent->getFirstItemInSlot(right ? EquipmentSlotType::RightHand
		                                            : EquipmentSlotType::LeftHand);
		if (healing &&
		    (fatalWounds[part] == 0 || !item || item->type->type != AEquipmentType::Type::MediKit ||
		     (!right && isHealing && healingBodyPart == part)))
		{
			healing = false;
		}
		if (!healing)
		{
			return;
		}
		if (isMoving() || isAttacking() || isThrowing())
		{
			remaining = TICKS_PER_MEDIKIT_HEAL;
			return;
		}
		if (remaining > ticks)
		{
			remaining -= ticks;
			return;
		}
		fatalWounds[part]--;
		agent->modified_stats.health =
		    std::min(agent->modified_stats.health + 5, agent->current_stats.health);
		remaining = TICKS_PER_MEDIKIT_HEAL;
		healing = fatalWounds[part] > 0;
	};
	heal(true);
	heal(false);
}

void BattleUnit::updateRegen(GameState &state, unsigned int ticks)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;

	regenTicksAccumulated += ticks;
	while (regenTicksAccumulated >= TICKS_PER_SECOND)
	{
		regenTicksAccumulated -= TICKS_PER_SECOND;
		// Stun removal: none once the battle's outcome is decided, and the Spawning Chamber's
		// objectives stay down once it is disabled (doc/battle-end-spec.md sections 4 and 7)
		const bool outcomeDecided = state.current_battle->missionEndTimer > 0;
		const bool objectiveDown =
		    state.current_battle->buildingDisabled && agent->type->missionObjective;
		if (stunDamage > 0 && !outcomeDecided && !objectiveDown)
		{
			stunDamage--;
		}
		if (!isConscious() && !isUnconscious() && !isDead() && !outcomeDecided)
		{
			tryToRiseUp(state);
		}
		// Psi regen
		if (agent->modified_stats.psi_energy < agent->current_stats.psi_energy)
		{
			agent->modified_stats.psi_energy++;
		}
		agent->updateMindShield();
		rechargeShields(state);
	}
	// Sta regen TB
	if (!realTime)
	{
		agent->modified_stats.stamina = std::min(
		    agent->modified_stats.stamina + getTurnStaminaRecovery(), agent->current_stats.stamina);
	}
}

int BattleUnit::getTurnStaminaRecovery() const
{
	// max(1, max / 64) for every 9% of the TUs left, on the original's scale (internal / 10)
	const int maxTU = std::max(1, agent->current_stats.time_units);
	const int perStep = std::max(1, agent->current_stats.stamina / 10 / 64);
	return 10 * perStep * (agent->modified_stats.time_units * 400 / maxTU / 36);
}

void BattleUnit::updateStamina(GameState &state, unsigned int ticks)
{
	const bool realTime = state.current_battle->mode == Battle::Mode::RealTime;
	staminaTicksAccumulated += ticks;
	while (staminaTicksAccumulated >= TICKS_PER_SECOND)
	{
		staminaTicksAccumulated -= TICKS_PER_SECOND;
		const bool moving = current_movement_state != MovementState::None &&
		                    current_movement_state != MovementState::Brainsuck;
		if (!moving)
		{
			// Rest recovers max(1, max / 64) in real time only
			if (realTime)
			{
				agent->modified_stats.stamina =
				    std::min(agent->modified_stats.stamina +
				                 10 * std::max(1, agent->current_stats.stamina / 10 / 64),
				             agent->current_stats.stamina);
			}
		}
		else
		{
			// Firing while moving -1, moving prone -1, running (not flying) -3
			int drain = exertion ? 10 : 0;
			if (current_body_state == BodyState::Prone)
			{
				drain += 10;
			}
			if (current_movement_state == MovementState::Running &&
			    current_body_state != BodyState::Flying)
			{
				drain += 30;
			}
			drain = std::min(drain, agent->modified_stats.stamina);
			agent->modified_stats.stamina -= drain;
			experience.staminaSpent += drain;
		}
		exertion = false;
	}
}

int BattleUnit::getMovementSpeed() const
{
	// Base speed TU / 8 rounded, 5..14, slowed by encumbrance like the TUs and by a leg wound
	int base = agent->current_stats.speed / 8 + (agent->current_stats.speed % 8 > 4 ? 1 : 0);
	base = clamp(base, 5, 14);
	int weight = 0;
	for (auto &item : agent->equipment)
	{
		weight += item->getWeight();
	}
	const int s2 = 16 * agent->current_stats.strength * agent->current_stats.strength;
	const int w2 = weight * weight;
	int speed = std::max(0, (2 * base * (s2 - w2) + s2 + w2) / (2 * (s2 + w2)));
	if (agent->type->bodyKind < 2 && fatalWounds.count(BodyPart::Legs) &&
	    fatalWounds.at(BodyPart::Legs) > 0)
	{
		speed--;
	}
	return speed > 0 ? speed : 1;
}

void BattleUnit::updateEvents(GameState &state)
{
	updateGiveWay(state);

	// Process spotting an enemy
	if (!visibleEnemies.empty())
	{
		// our target has a priority over others if enemy
		auto lastSeenEnemyPosition =
		    (targetUnit && state.current_battle->visibleEnemies[owner].find(targetUnit) !=
		                       state.current_battle->visibleEnemies[owner].end())
		        ? targetUnit->position
		        : (*visibleEnemies.begin())->position;

		aiList.notifyEnemySpotted(lastSeenEnemyPosition);
	}
}

void BattleUnit::updateGiveWay(GameState &state)
{
	// Try giving way if asked to
	// FIXME: Ensure we're not in a firefight before giving way!
	if (giveWayRequestData.size() > 0)
	{
		if (!missions.empty() || !isConscious())
		{
			giveWayRequestData.clear();
		}
		else
		{
			// If we're given a giveWay request 0, 0 it means we're asked to kneel temporarily
			if (giveWayRequestData.size() == 1 && giveWayRequestData.front().x == 0 &&
			    giveWayRequestData.front().y == 0 &&
			    canAfford(state, getBodyStateChangeCost(target_body_state, BodyState::Kneeling)))
			{
				// Give way
				setMission(state, BattleUnitMission::changeStance(*this, BodyState::Kneeling));
				// Give time for that unit to pass
				addMission(state, BattleUnitMission::snooze(*this, TICKS_PER_SECOND), true);
			}
			else
			{
				auto from = tileObject->getOwningTile();
				auto helper = BattleUnitTileHelper{tileObject->map, *this};
				for (auto &newHeading : giveWayRequestData)
				{
					for (int z = -1; z <= 1; z++)
					{
						if (z < 0 || z >= tileObject->map.size.z)
						{
							continue;
						}
						// Try the new heading
						Vec3<int> pos = {position.x + newHeading.x, position.y + newHeading.y,
						                 position.z + z};

						if (!tileObject->map.isTileInBounds(pos))
							continue;

						auto to = tileObject->map.getTile(pos);
						// Check if heading on our level is acceptable
						bool acceptable =
						    helper.canEnterTile(from, to) && helper.canEnterTile(to, from);
						// If not, check if we can go down one tile
						if (!acceptable && pos.z - 1 >= 0)
						{
							pos -= Vec3<int>{0, 0, 1};
							to = tileObject->map.getTile(pos);
							acceptable =
							    helper.canEnterTile(from, to) && helper.canEnterTile(to, from);
						}
						// If not, check if we can go up one tile
						if (!acceptable && pos.z + 2 < tileObject->map.size.z)
						{
							pos += Vec3<int>{0, 0, 2};
							to = tileObject->map.getTile(pos);
							acceptable =
							    helper.canEnterTile(from, to) && helper.canEnterTile(to, from);
						}
						if (acceptable)
						{
							// 01: Give way (move 1 tile away)
							setMission(state, BattleUnitMission::gotoLocation(*this, pos, 0));
							// 02: Turn to previous facing
							addMission(state, BattleUnitMission::turn(*this, facing), true);
							// 03: Give time for that unit to pass
							addMission(state, BattleUnitMission::snooze(*this, 60), true);
							// 04: Return to our position after we're done
							addMission(state, BattleUnitMission::gotoLocation(*this, position, 0),
							           true);
							// 05: Turn to previous facing
							addMission(state, BattleUnitMission::turn(*this, facing), true);
						}
						if (!missions.empty())
						{
							break;
						}
					}
					if (!missions.empty())
					{
						break;
					}
				}
			}
			giveWayRequestData.clear();
		}
	}
}

void BattleUnit::updateIdling(GameState &state)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;

	if (missions.empty() && isConscious())
	{
		// Sanity checks
		if (goalFacing != facing)
		{
			LogError("Unit {0} ({1}) turning without a mission, wtf?", id, agent->type->id);
		}
		if (target_body_state != current_body_state)
		{
			LogError("Unit {0} ({1}) changing body state without a mission, wtf?", id,
			         agent->type->id);
		}

		// Reach goal before everything else
		if (!atGoal)
		{
			// The only way unit can suddenly become not at goal when idling is if either
			// map part died under him, or dirt fell from above on him
			// Either way, moving to goal is not the correct way to solve this
			startFalling(state);
		}
		else if (realTime || (state.current_battle->interruptQueue.empty() &&
		                      (owner == state.current_battle->currentActiveOrganisation ||
		                       state.current_battle->interruptUnits.find({&state, id}) !=
		                           state.current_battle->interruptUnits.end())))
		{
			// Kneel if not kneeling and should kneel
			if (kneeling_mode == KneelingMode::Kneeling &&
			    current_body_state != BodyState::Kneeling && canKneel() &&
			    canAfford(state, getBodyStateChangeCost(target_body_state, BodyState::Kneeling),
			              true))
			{
				setMission(state, BattleUnitMission::changeStance(*this, BodyState::Kneeling));
			}
			// Go prone if not prone and should stay prone
			else if (movement_mode == MovementMode::Prone &&
			         current_body_state != BodyState::Prone &&
			         kneeling_mode != KneelingMode::Kneeling && canProne(position, facing) &&
			         canAfford(state, getBodyStateChangeCost(target_body_state, BodyState::Prone)))
			{
				setMission(state, BattleUnitMission::changeStance(*this, BodyState::Prone));
			}
			// Stand up if not standing up and should stand up
			else if ((movement_mode == MovementMode::Walking ||
			          movement_mode == MovementMode::Running) &&
			         kneeling_mode != KneelingMode::Kneeling &&
			         current_body_state != BodyState::Standing &&
			         current_body_state != BodyState::Flying)
			{
				if (agent->isBodyStateAllowed(BodyState::Standing))
				{
					if (canAfford(state,
					              getBodyStateChangeCost(target_body_state, BodyState::Standing)))
					{
						setMission(state,
						           BattleUnitMission::changeStance(*this, BodyState::Standing));
					}
				}
				else if (agent->isBodyStateAllowed(BodyState::Flying))
				{
					if (canAfford(state,
					              getBodyStateChangeCost(target_body_state, BodyState::Flying)))
					{
						setMission(state,
						           BattleUnitMission::changeStance(*this, BodyState::Flying));
					}
				}
				else
				{
					LogError("Hmm? Agent ordered to move walking without a standing/flying valid "
					         "body state?");
				}
			}
			// Stop flying if we can stand
			else if (current_body_state == BodyState::Flying &&
			         tileObject->getOwningTile()->getCanStand(isLarge()) &&
			         agent->isBodyStateAllowed(BodyState::Standing) &&
			         canAfford(state,
			                   getBodyStateChangeCost(target_body_state, BodyState::Standing)))
			{
				setMission(state, BattleUnitMission::changeStance(*this, BodyState::Standing));
			}
			// Stop being prone if legs are no longer supported and we haven't taken a mission yet
			if (current_body_state == BodyState::Prone && missions.empty() &&
			    agent->isBodyStateAllowed(BodyState::Kneeling))
			{
				bool hasSupport = true;
				for (auto &t : tileObject->occupiedTiles)
				{
					auto *supportTile =
					    tileObject->map.isTileInBounds(t) ? tileObject->map.getTile(t) : nullptr;
					if (!supportTile || !supportTile->getCanStand())
					{
						hasSupport = false;
						break;
					}
				}
				if (!hasSupport && canAfford(state, getBodyStateChangeCost(target_body_state,
				                                                           BodyState::Kneeling)))
				{
					setMission(state, BattleUnitMission::changeStance(*this, BodyState::Kneeling));
				}
			}
		}
	}
}

// The original checks each live, conscious unit every 18 of its ticks, half a second of game
// time; in turn-based play only on its side's turn. A unit with cries then cries 1 time in 151,
// one of its cries at random (doc/music-spec.md 3)
void BattleUnit::updateCrying(GameState &state, unsigned int ticks)
{
	if (!isConscious() || agent->type->crySfx.empty())
	{
		return;
	}
	if (state.current_battle->mode == Battle::Mode::TurnBased &&
	    owner != state.current_battle->currentActiveOrganisation)
	{
		return;
	}
	ticksUntillNextCry -= (int)ticks;
	while (ticksUntillNextCry <= 0)
	{
		ticksUntillNextCry += CRY_CHECK_TICKS;
		if (randBoundsInclusive(state.rng, 0, 150) == 0)
		{
			fw().soundBackend->playSample(pickRandom(state.rng, agent->type->crySfx),
			                              getPosition());
		}
	}
}

void BattleUnit::updateCheckBeginFalling(GameState &state)
{
	if (destroyed || retreated)
	{
		return;
	}
	if (current_movement_state == MovementState::Brainsuck)
	{
		return;
	}
	if (!falling)
	{
		// Check if should fall or start flying
		if (!canFly() || current_body_state != BodyState::Flying)
		{
			bool hasSupport = false;
			bool fullySupported = true;
			if (tileObject->getOwningTile()->getCanStand(isLarge()))
			{
				hasSupport = true;
			}
			else
			{
				fullySupported = false;
			}
			if (!atGoal)
			{
				if (tileObject->map.getTile(goalPosition)->getCanStand(isLarge()))
				{
					hasSupport = true;
				}
				else
				{
					fullySupported = false;
				}
			}
			// If not flying and has no support - fall!
			if (!hasSupport && !canFly())
			{
				startFalling(state);
			}
			// If flying and not supported both on current and goal locations - start flying
			// Note: Throwing units can "hover" in standing body state
			if (!fullySupported && canFly() &&
			    (missions.empty() || missions.front()->type != BattleUnitMission::Type::ThrowItem))
			{
				if (current_body_state == target_body_state)
				{
					setBodyState(state, BodyState::Flying);
					if (!missions.empty())
					{
						missions.front()->targetBodyState = current_body_state;
					}
				}
			}
		}
	}
}

void BattleUnit::updateBody(GameState &state, unsigned int &bodyTicksRemaining)
{
	if (retreated)
	{
		return;
	}
	if (bodyTicksRemaining > 0)
	{
		if (body_animation_ticks_remaining > bodyTicksRemaining)
		{
			body_animation_ticks_remaining -= bodyTicksRemaining;
			bodyTicksRemaining = 0;
		}
		else
		{
			if (body_animation_ticks_remaining > 0)
			{
				bodyTicksRemaining -= body_animation_ticks_remaining;
				setBodyState(state, target_body_state);
			}
			// Pop finished missions if present
			popFinishedMissions(state);
			if (retreated)
			{
				return;
			}
			// Try to get new body state change
			// If hand state is changing, we can only interrupt "begin aiming"
			// Also, we cannot interrupt firing animation
			if (firing_animation_ticks_remaining == 0 &&
			    (hand_animation_ticks_remaining == 0 || target_hand_state == HandState::Aiming))
			{
				BodyState nextState = BodyState::Downed;
				if (getNextBodyState(state, nextState))
				{
					beginBodyStateChange(state, nextState);
				}
			}
		}
	}
}

void BattleUnit::updateMovementFalling(GameState &state, unsigned int &moveTicksRemaining, bool &)
{
	// Falling consumes remaining move ticks
	auto fallTicksRemaining = moveTicksRemaining / (agent->modified_stats.getMovementSpeed() *
	                                                BASE_MOVETICKS_CONSUMPTION_RATE);
	moveTicksRemaining = 0;

	if (collisionIgnoredTicks > 0)
	{
		if (collisionIgnoredTicks > fallTicksRemaining)
		{
			collisionIgnoredTicks -= fallTicksRemaining;
		}
		else
		{
			collisionIgnoredTicks = 0;
		}
	}

	auto previousPosition = position;
	auto newPosition = position;

	while (fallTicksRemaining-- > 0)
	{
		velocity.z -= FALLING_ACCELERATION_UNIT;
		newPosition += this->velocity / (float)TICK_SCALE / VELOCITY_SCALE_BATTLE;
	}

	// Check if new position is valid
	auto c = (collisionIgnoredTicks > 0 || isConscious())
	             ? Collision()
	             : tileObject->map.findCollision(previousPosition, newPosition, {}, tileObject);
	if (c)
	{
		// If colliding with anything but ground, bounce back once
		switch (c.obj->getType())
		{
			case TileObject::Type::Unit:
			case TileObject::Type::LeftWall:
			case TileObject::Type::RightWall:
			case TileObject::Type::Feature:
				if (!bounced)
				{
					if (velocity.x != 0.0f || velocity.y != 0.0f)
					{
						// If bounced do not try to find support this time
						bounced = true;
						newPosition = previousPosition;
						velocity.x = -velocity.x / 4;
						velocity.y = -velocity.y / 4;
						velocity.z = std::abs(velocity.z / 4);
					}
					else
					{
						bounced = true;
					}
					break;
				}
			// Intentional fall-through
			case TileObject::Type::Ground:
				// Let item fall so that it can collide with scenery or ground if falling on top of
				// it
				newPosition = {previousPosition.x, previousPosition.y,
				               std::min(newPosition.z, previousPosition.z)};
				break;
			default:
				LogError("What the hell is this unit colliding with? Type is {0}",
				         (int)c.obj->getType());
				break;
		}
	}

	auto &map = tileObject->map;
	bool descending = newPosition.z < previousPosition.z;
	bool landedOnFloor = false;
	bool inGoalColumn = launched && descending && (int)newPosition.x == (int)launchGoal.x &&
	                    (int)newPosition.y == (int)launchGoal.y;
	if (descending && (collisionIgnoredTicks == 0 || inGoalColumn) && newPosition.x >= 0.0f &&
	    newPosition.x < map.size.x && newPosition.y >= 0.0f && newPosition.y < map.size.y)
	{
		int topZ = std::min((int)previousPosition.z, map.size.z - 1);
		int bottomZ = std::max((int)std::floor(newPosition.z), 0);
		for (int z = topZ; z >= bottomZ && !landedOnFloor; z--)
		{
			auto *t = map.getTile((int)newPosition.x, (int)newPosition.y, z);
			if (!t->getCanStand(isLarge()))
			{
				continue;
			}
			float surfaceZ = t->getRestingPosition(isLarge()).z;
			if (surfaceZ <= previousPosition.z && surfaceZ > newPosition.z)
			{
				newPosition.z = surfaceZ;
				landedOnFloor = true;
			}
		}
	}

	// Fell into a unit
	if (isConscious())
	{
		auto *newTile = map.getTile(newPosition);
		if (newTile)
		{
			auto presentUnit = newTile->getUnitIfPresent(true, true, false, tileObject);
			if (presentUnit)
			{
				updateFallingIntoUnit(state, *presentUnit->getUnit());
			}
		}
	}

	// If moved but did not find support - check if within level bounds and set position
	if (newPosition != previousPosition)
	{
		auto mapSize = this->tileObject->map.size;

		// Collision with ceiling
		if (newPosition.z >= mapSize.z)
		{
			newPosition.z = mapSize.z - 0.01f;
			velocity = {0.0f, 0.0f, 0.0f};
		}
		// Collision with map edge
		if (newPosition.x < 0 || newPosition.x >= mapSize.x || newPosition.y < 0 ||
		    newPosition.y >= mapSize.y)
		{
			velocity.x = -velocity.x / 4;
			velocity.y = -velocity.y / 4;
			velocity.z = 0;
			newPosition.x = glm::clamp(newPosition.x, 0.0f, mapSize.x - 0.01f);
			newPosition.y = glm::clamp(newPosition.y, 0.0f, mapSize.y - 0.01f);
			newPosition.z = glm::clamp(newPosition.z, 0.0f, mapSize.z - 0.01f);
		}
		if (isLarge())
		{
			newPosition.x = glm::clamp(newPosition.x, 1.0f, mapSize.x - 0.01f);
			newPosition.y = glm::clamp(newPosition.y, 1.0f, mapSize.y - 0.01f);
			newPosition.z = glm::clamp(newPosition.z, 0.0f, mapSize.z - 1.01f);
		}
		// The bottom of the map holds a unit that falls through a hole in the lowest level
		if (newPosition.z < 0.0f)
		{
			newPosition.z = 0.0f;
			landedOnFloor = true;
		}
		// Jump goal reached
		if (launched)
		{
			auto newGoalDist = newPosition - launchGoal;
			auto prevGoalDist = previousPosition - launchGoal;
			newGoalDist.z = 0.0f;
			prevGoalDist.z = 0.0f;
			if (glm::length(newGoalDist) > glm::length(prevGoalDist))
			{
				float extraVelocity = sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
				velocity.x = 0.0f;
				velocity.y = 0.0f;
				velocity.z -= extraVelocity / 2.0f / (float)VELOCITY_SCALE_BATTLE.x *
				              (float)VELOCITY_SCALE_BATTLE.z;
				launched = false;
			}
		}
		bool movedTiles = (Vec3<int>)position != (Vec3<int>)newPosition;
		setPosition(state, newPosition, movedTiles);
		triggerProximity(state);
	}

	// Falling units can always turn
	goalPosition = position;
	atGoal = true;

	// Check if reached ground
	if (collisionIgnoredTicks == 0 || landedOnFloor || inGoalColumn)
	{
		auto restingPosition = tileObject->getOwningTile()->getRestingPosition(isLarge());
		if (landedOnFloor || position.z < restingPosition.z)
		{
			// Stopped falling
			falling = false;
			bounced = false;
			launched = false;
			collisionIgnoredTicks = 0;
			if (!isConscious())
			{
				// Bodies drop to the exact spot they fell upon
				setPosition(state, {position.x, position.y, restingPosition.z}, true);
			}
			else
			{
				// Conscious units drop to resting position
				setPosition(state, restingPosition, true);
			}
			resetGoal();
			velocity = {0.0f, 0.0f, 0.0f};
			// Fall damage to the body as a falling object, through armour; brainsuckers take
			// none (doc/battle-rules-spec.md 8)
			const int fallDamage = getFallDamage(fallStartZ - position.z);
			fallStartZ = position.z;
			if (fallDamage > 0 && !agent->isBrainsucker)
			{
				applyFallDamage(state, fallDamage);
			}
		}
	}
}

void BattleUnit::updateFallingIntoUnit(GameState &state, BattleUnit &unit)
{
	if (agent->isBrainsucker)
	{
		// Must fall from above (almost)
		if (velocity.z < 0.1f)
		{
			// Where it strikes the unit (doc/brainsucker-attack-spec.md section 3.4): a standing
			// unit only on the head (above 4/5 of its height), a kneeling one anywhere from 2/5
			// of its height up, a prone one anywhere
			const float strikeHeight = (position.z - unit.position.z) * 40.0f;
			const float height = (float)unit.getCurrentHeight();
			bool onHold = true;
			switch (unit.current_body_state)
			{
				case BodyState::Kneeling:
					onHold = strikeHeight * 5.0f >= height * 2.0f;
					break;
				case BodyState::Prone:
					break;
				default:
					onHold = strikeHeight * 5.0f >= height * 4.0f;
					break;
			}
			if (!isConscious() || !unit.canBeBrainsuckedBy(*this) || !onHold)
			{
				// Cannot suck this head, get stunned (the original drops it unharmed; OpenApoc
				// needs the stun to get it off the unit, spec section 9)
				applyDamageDirect(state, 9001, false, BodyPart::Body,
				                  agent->current_stats.health + TICKS_PER_TURN);
			}
			else
			{
				// Can suck this head, attach! Taking hold costs nothing (spec section 3.2)
				int facingDelta = BattleUnitMission::getFacingDelta(facing, unit.facing);
				cancelMissions(state, true);
				setMission(state,
				           BattleUnitMission::brainsuck(*this, {&state, unit.id}, facingDelta));
			}
		}
	}
	else
	{
		// Get stunned
		applyDamageDirect(state, 9001, false, BodyPart::Body, agent->current_stats.health * 3 / 2);
	}
}

void BattleUnit::updateMovementNormal(GameState &state, unsigned int &moveTicksRemaining,
                                      bool &wasUsingLift)
{
	// We are not moving and not falling
	if (current_movement_state == MovementState::None)
	{
		// Check if we should adjust our current position
		if (goalPosition == getPosition())
		{
			goalPosition = tileObject->getOwningTile()->getRestingPosition(isLarge());
		}
		atGoal = goalPosition == getPosition();
		if (atGoal)
		{
			getNewGoal(state);
			if (retreated)
			{
				return;
			}
		}
	}
	// We are moving and not falling
	else
	{
		unsigned int speedModifier = 100;
		if (current_body_state == BodyState::Flying)
		{
			speedModifier = std::max((unsigned)1, flyingSpeedModifier);
		}
		Vec3<float> vectorToGoal = goalPosition - getPosition();
		unsigned int distanceToGoal = (unsigned)ceilf(glm::length(
		    vectorToGoal * VELOCITY_SCALE_BATTLE * (float)TICKS_PER_UNIT_TRAVELLED_BATTLEUNIT));
		unsigned int moveTicksConsumeRate = BASE_MOVETICKS_CONSUMPTION_RATE;
		// Bring all jumpers to constant speed so that we can align leg animation with the edge
		if (target_body_state == BodyState::Jumping)
		{
			moveTicksConsumeRate =
			    agent->modified_stats.getMovementSpeed() * BASE_MOVETICKS_CONSUMPTION_RATE / 15;
		}
		// Running is twice as fast
		else if (current_movement_state == MovementState::Running)
		{
			moveTicksConsumeRate = BASE_MOVETICKS_CONSUMPTION_RATE / 2;
		}
		// Crawling is at 66% speed
		else if (current_body_state == BodyState::Prone)
		{
			moveTicksConsumeRate = BASE_MOVETICKS_CONSUMPTION_RATE * 3 / 2;
		}

		// Quick check, if moving strictly vertical without falling or flying
		// then we must be using a lift.
		if (distanceToGoal > 0 && current_body_state != BodyState::Flying &&
		    current_movement_state != MovementState::Brainsuck && vectorToGoal.x == 0 &&
		    vectorToGoal.y == 0 && tileObject->getOwningTile()->hasLift)
		{
			// FIXME: Actually read set option
			if (config().getBool("OpenApoc.NewFeature.GravliftSounds") && !wasUsingLift)
			{
				playDistantSound(state, agent->type->gravLiftSfx, 0.25f);
			}
			usingLift = true;
			movement_ticks_passed = 0;
		}
		unsigned int movementTicksAccumulated = 0;
		// Cannot reach in one go
		if (distanceToGoal * moveTicksConsumeRate * 100 / speedModifier > moveTicksRemaining)
		{
			if (flyingSpeedModifier != 100)
			{
				flyingSpeedModifier = std::min(
				    (unsigned)100, flyingSpeedModifier + moveTicksRemaining / moveTicksConsumeRate /
				                                             FLYING_ACCELERATION_DIVISOR);
			}
			movementTicksAccumulated = moveTicksRemaining / moveTicksConsumeRate;
			auto dir = glm::normalize(vectorToGoal);
			Vec3<float> newPosition = (float)(moveTicksRemaining / moveTicksConsumeRate) *
			                          (float)(speedModifier / 100) * dir;
			newPosition /= VELOCITY_SCALE_BATTLE;
			newPosition /= (float)TICKS_PER_UNIT_TRAVELLED_BATTLEUNIT;
			newPosition += getPosition();
			setPosition(state, newPosition);
			triggerProximity(state);
			moveTicksRemaining = moveTicksRemaining % moveTicksConsumeRate;
			atGoal = false;
		}
		// Can reach in one go
		else
		{
			if (distanceToGoal > 0)
			{
				movementTicksAccumulated = distanceToGoal;
				if (flyingSpeedModifier != 100)
				{
					flyingSpeedModifier =
					    std::min((unsigned)100, flyingSpeedModifier +
					                                distanceToGoal / FLYING_ACCELERATION_DIVISOR);
				}
				moveTicksRemaining -= distanceToGoal * moveTicksConsumeRate;
				setPosition(state, goalPosition, true);
				triggerProximity(state);
				goalPosition = position;
			}
			getNewGoal(state);
			if (retreated)
			{
				return;
			}
		}

		// Scale ticks so that animations look proper on isometric screen
		// facing down or up on screen
		if (facing.x == facing.y)
		{
			movement_ticks_passed += movementTicksAccumulated * 100 / 150;
		}
		// facing left or right on screen
		else if (facing.x == -facing.y)
		{
			movement_ticks_passed += movementTicksAccumulated * 141 / 150;
		}
		else
		{
			movement_ticks_passed += movementTicksAccumulated;
		}
		// Footsteps sound
		if (shouldPlaySoundNow() && current_body_state != BodyState::Flying &&
		    current_movement_state != MovementState::Brainsuck)
		{
			playWalkSound(state);
		}
	}
}

void BattleUnit::updateMovementBrainsucker(GameState &state, unsigned int &moveTicksRemaining,
                                           bool &wasUsingLift)
{
	std::ignore = wasUsingLift;
	if (!missions.empty() && missions.front()->type == BattleUnitMission::Type::Brainsuck &&
	    getNextDestination(state, goalPosition))
	{
		// Just increment ticks passed to play animation
		movement_ticks_passed += moveTicksRemaining / BASE_MOVETICKS_CONSUMPTION_RATE;
		moveTicksRemaining = 0;
		bool movedTiles = (Vec3<int>)position != (Vec3<int>)goalPosition;
		setPosition(state, goalPosition, movedTiles);
		atGoal = true;
	}
	else
	{
		resetGoal();
		startFalling(state);
	}
}

void BattleUnit::updateMovementJumping(GameState &state, unsigned int &moveTicksRemaining,
                                       bool &wasUsingLift)
{
	std::ignore = wasUsingLift;
	// Check if jump is complete
	if (launched)
	{
		// Jump complete, await body state change
		if (position.z <= goalPosition.z && velocity.z < 0.0f)
		{
			getNewGoal(state);
			return;
		}
	}
	// Launch us in the air
	else
	{
		launched = true;
		Vec3<float> targetVector = goalPosition - position;
		Vec3<float> targetVectorXY = {targetVector.x, targetVector.y, 0.0f};
		float distance = glm::length(targetVectorXY);
		float velocityXY;
		float velocityZ;
		// The jump takes at least the time of half a tile: a unit almost over its goal would
		// otherwise need a huge upward speed to rise to it in no time, and flew far above the map
		const float timedDistance = std::max(distance, 0.5f);
		calculateVelocityForJump(timedDistance, position.z - goalPosition.z, velocityXY, velocityZ,
		                         distance > 1.0f);
		velocityXY *= distance / timedDistance;
		const Vec3<float> direction =
		    distance > 0.0f ? targetVectorXY / distance : Vec3<float>{0.0f, 0.0f, 0.0f};
		velocity =
		    (direction * velocityXY + Vec3<float>{0.0f, 0.0f, velocityZ}) * VELOCITY_SCALE_BATTLE;
	}

	auto jumpTicksRemaining = moveTicksRemaining / (agent->modified_stats.getMovementSpeed() *
	                                                BASE_MOVETICKS_CONSUMPTION_RATE);
	moveTicksRemaining = 0;
	auto newPosition = position;
	while (jumpTicksRemaining-- > 0)
	{
		velocity.z -= FALLING_ACCELERATION_UNIT;
		newPosition += this->velocity / (float)TICK_SCALE / VELOCITY_SCALE_BATTLE;
		// Coming down past the goal's height the jump is complete: a long update must not carry
		// the unit on below it (or below the map)
		if (velocity.z < 0.0f && newPosition.z <= goalPosition.z)
		{
			newPosition.z = goalPosition.z;
			break;
		}
	}
	// The arc of a jump near the top level is cut at the top of the map
	newPosition.z = glm::clamp(newPosition.z, 0.0f, (float)tileObject->map.size.z - 0.01f);
	setPosition(state, newPosition);
}

void BattleUnit::updateMovement(GameState &state, unsigned int &moveTicksRemaining,
                                bool &wasUsingLift)
{
	if (retreated)
	{
		return;
	}
	if (moveTicksRemaining > 0)
	{
		// Turn off Jetpacks
		if (current_body_state != BodyState::Flying)
		{
			flyingSpeedModifier = 0;
		}

		// If falling then process falling
		if (falling)
		{
			return updateMovementFalling(state, moveTicksRemaining, wasUsingLift);
		}
		// If brainsucking simply stay on head
		else if (current_movement_state == MovementState::Brainsuck)
		{
			return updateMovementBrainsucker(state, moveTicksRemaining, wasUsingLift);
		}
		else if (current_movement_state != MovementState::None &&
		         (current_body_state == BodyState::Jumping &&
		          target_body_state == BodyState::Jumping))
		{
			return updateMovementJumping(state, moveTicksRemaining, wasUsingLift);
		}
		else
		{
			return updateMovementNormal(state, moveTicksRemaining, wasUsingLift);
		}
	}
}

void BattleUnit::updateHands(GameState &, unsigned int &handsTicksRemaining)
{
	if (retreated)
	{
		return;
	}
	if (handsTicksRemaining > 0)
	{
		if (firing_animation_ticks_remaining > 0)
		{
			if (firing_animation_ticks_remaining > handsTicksRemaining)
			{
				firing_animation_ticks_remaining -= handsTicksRemaining;
				handsTicksRemaining = 0;
			}
			else
			{
				handsTicksRemaining -= firing_animation_ticks_remaining;
				firing_animation_ticks_remaining = 0;
				if (canHandStateChange(HandState::Aiming))
				{
					setHandState(HandState::Aiming);
				}
				else
				{
					setHandState(HandState::AtEase);
				}
			}
		}
		else
		{
			if (hand_animation_ticks_remaining > handsTicksRemaining)
			{
				hand_animation_ticks_remaining -= handsTicksRemaining;
				handsTicksRemaining = 0;
			}
			else
			{
				if (hand_animation_ticks_remaining > 0)
				{
					handsTicksRemaining -= hand_animation_ticks_remaining;
					hand_animation_ticks_remaining = 0;
					setHandState(target_hand_state);
				}
			}
		}
	}
}

void BattleUnit::updateTurning(GameState &state, unsigned int &turnTicksRemaining,
                               unsigned int const handsTicksRemaining)
{
	if (retreated)
	{
		return;
	}
	if (turnTicksRemaining > 0)
	{
		// If firing then consume turning ticks since we can't turn while firing
		if (firing_animation_ticks_remaining > 0)
		{
			// If firing animation will be finished this time, then subtract
			// the amount of ticks required to finish it
			// Otherwise subtract all ticks
			turnTicksRemaining -= handsTicksRemaining >= firing_animation_ticks_remaining
			                          ? firing_animation_ticks_remaining
			                          : turnTicksRemaining;
		}
		if (turning_animation_ticks_remaining > turnTicksRemaining)
		{
			turning_animation_ticks_remaining -= turnTicksRemaining;
			turnTicksRemaining = 0;
		}
		else
		{
			if (turning_animation_ticks_remaining > 0)
			{
				turnTicksRemaining -= turning_animation_ticks_remaining;
				setFacing(state, goalFacing);
			}
			// Pop finished missions if present
			popFinishedMissions(state);
			if (retreated)
			{
				return;
			}
			// Try to get new facing change
			Vec2<int> nextFacing;
			if (getNextFacing(state, nextFacing))
			{
				if (current_movement_state == MovementState::Brainsuck)
				{
					setFacing(state, nextFacing);
				}
				else
				{
					beginTurning(state, nextFacing);
				}
			}
		}
	}
}

void BattleUnit::updateDisplayedItem(GameState &state)
{
	if (!agent->type->inventory)
	{
		return;
	}
	auto lastDisplayedItem = displayedItem;
	bool foundThrownItem = false;
	if (missions.size() > 0)
	{
		for (auto &m : missions)
		{
			if (m->type != BattleUnitMission::Type::ThrowItem || !m->item)
			{
				continue;
			}
			displayedItem = m->item->type;
			foundThrownItem = true;
			break;
		}
	}
	if (!foundThrownItem)
	{
		// If we're firing - try to keep last displayed item same, even if not dominant
		displayedItem = agent->getDominantItemInHands(
		    state, firing_animation_ticks_remaining > 0 ? lastDisplayedItem : nullptr);
	}
	// If displayed item changed or we are throwing - bring hands into "AtEase" state immediately
	if (foundThrownItem || displayedItem != lastDisplayedItem)
	{
		if (hand_animation_ticks_remaining > 0 || current_hand_state != HandState::AtEase)
		{
			setHandState(HandState::AtEase);
		}
	}
	if (displayedItem != lastDisplayedItem)
	{
		refreshReserveCost(state);
	}
}

bool BattleUnit::updateAttackingRunCanFireChecks(GameState &state, unsigned int ticks,
                                                 sp<AEquipment> &weaponRight,
                                                 sp<AEquipment> &weaponLeft,
                                                 Vec3<float> &targetPosition)
{
	// Decrement target check timer if we aim at a unit
	if (targetingMode == TargetingMode::Unit)
	{
		if (ticksUntillNextTargetCheck > ticks)
		{
			ticksUntillNextTargetCheck -= ticks;
		}
		else
		{
			ticksUntillNextTargetCheck = 0;
		}
	}

	// We cannot fire if we have no weapon capable of firing
	if (!weaponLeft && !weaponRight)
	{
		return false;
	}

	// We cannot fire if it's time to check target unit and it fell unconscious or died
	// or is unavailable (not in sight or no LOF) for a long time
	// Also, at this point we will turn to target tile if targeting tile
	// and track (turn to) target unit if it's visible

	// Note:
	// - If target is a unit, this check is done regularly
	// - If target is a tile, this check will only be done once after start,
	//   and again once each time this unit stops moving
	if (ticksUntillNextTargetCheck == 0)
	{
		ticksUntillNextTargetCheck = LOS_CHECK_INTERVAL_TRACKING;
		// If targeting unit check if up and track it if we see it
		if (targetingMode == TargetingMode::Unit)
		{
			// Stop firing if target went unconscious
			if (!targetUnit->isConscious()
			    // Stop firing if target became friendly and we're not berserk
			    || (moraleState != MoraleState::Berserk &&
			        owner->isRelatedTo(targetUnit->owner) != Organisation::Relation::Hostile))
			{
				return false;
			}
			// "timesTargetMIA" is set to 1 when ready to fire but target is not in sight or no LOF
			// If it was then here we will check if target is still MIA
			// Target is MIA if it's either not in sight or has no LOF to it
			// If target is MIA for too long we will cancel the attack
			bool targetMIA = timesTargetMIA > 0;
			if (state.current_battle->visibleEnemies[owner].find(targetUnit) !=
			    state.current_battle->visibleEnemies[owner].end())
			{
				targetTile = targetUnit->position;
				targetMIA = targetMIA && !hasLineToUnit(targetUnit);
			}
			if (targetMIA)
			{
				timesTargetMIA++;
				if (timesTargetMIA > TIMES_TO_WAIT_FOR_MIA_TARGET)
				{
					return false;
				}
			}
			else
			{
				timesTargetMIA = 0;
			}
		}
		// Check if we are in range
		if (weaponRight && !weaponRight->canFire(state, targetPosition))
		{
			weaponRight = nullptr;
		}
		if (weaponLeft && !weaponLeft->canFire(state, targetPosition))
		{
			weaponLeft = nullptr;
		}
		// We cannot fire if both weapons are out of range
		if (!weaponLeft && !weaponRight)
		{
			return false;
		}
		// Check if we should turn to target tile (only do this if we're stationary)
		if (current_movement_state == MovementState::None)
		{
			if (BattleUnitMission::getFacing(*this, targetTile) != facing)
			{
				addMission(state, BattleUnitMission::turn(*this, targetTile));
			}
		}
	}
	// Even if it's not time we must check if ready weapons can fire
	else
	{
		if (weaponRight && fireHandReady(state, EquipmentSlotType::RightHand) &&
		    !weaponRight->canFire(state, targetPosition))
		{
			// Introduce small delay so we're not re-checking every frame
			fireTicksRight += WEAPON_MISFIRE_DELAY_TICKS;
			weaponRight = nullptr;
		}
		if (weaponLeft && fireHandReady(state, EquipmentSlotType::LeftHand) &&
		    !weaponLeft->canFire(state, targetPosition))
		{
			fireTicksLeft += WEAPON_MISFIRE_DELAY_TICKS;
			weaponLeft = nullptr;
		}
	}
	return true;
}

Vec3<float> BattleUnit::getTileAimPosition(Vec3<int> tile) const
{
	// The original aims at the tile's feature, else its ground, at the part's aim offset
	// (doc/battle-rules-spec.md 5)
	sp<BattleMapPart> ground, feature;
	auto &map = tileObject->map;
	if (map.tileIsValid(tile))
	{
		for (auto &obj : map.getTile(tile)->ownedObjects)
		{
			if (obj->getType() == TileObject::Type::Ground)
			{
				ground = std::static_pointer_cast<TileObjectBattleMapPart>(obj)->getOwner();
			}
			else if (obj->getType() == TileObject::Type::Feature)
			{
				feature = std::static_pointer_cast<TileObjectBattleMapPart>(obj)->getOwner();
			}
		}
	}
	return getTileAimPosition(tile, ground ? ground->type.getSp() : nullptr,
	                          feature ? feature->type.getSp() : nullptr);
}

Vec3<float> BattleUnit::getTileAimPosition(Vec3<int> tile, sp<BattleMapPartType> ground,
                                           sp<BattleMapPartType> feature)
{
	auto part = feature ? feature : ground;
	if (!part)
	{
		return (Vec3<float>)tile + Vec3<float>{0.5f, 0.5f, 10.0f / 40.0f};
	}
	const auto &offset = part->aimOffset;
	return (Vec3<float>)tile + Vec3<float>{offset.x / 24.0f, offset.y / 24.0f, offset.z / 40.0f};
}

void BattleUnit::updateAttacking(GameState &state, unsigned int ticks)
{
	if (isAttacking())
	{
		// Cancel acquire TU mission if attempting to attack
		if (!missions.empty() && missions.front()->type == BattleUnitMission::Type::AcquireTU)
		{
			cancelMissions(state);
		}
		// Prepare all needed positions
		static const Vec3<float> offsetTile = {0.5f, 0.5f, 0.0f};
		Vec3<float> muzzleLocation = getMuzzleLocation();
		Vec3<float> targetPosition;
		switch (targetingMode)
		{
			case TargetingMode::Unit:
				targetPosition = targetUnit->tileObject->getVoxelCentrePosition();
				break;
			case TargetingMode::TileCenter:
			{
				// Shoot parallel to the ground
				float unitZ = muzzleLocation.z;
				unitZ -= (int)unitZ;
				targetPosition =
				    (Vec3<float>)targetTile + offsetTile + Vec3<float>{0.0f, 0.0f, unitZ};
				break;
			}
			case TargetingMode::TileGround:
				targetPosition = getTileAimPosition(targetTile);
				break;
			case TargetingMode::NoTarget:
				LogError("Invalid targeting mode NoTarget while targeting");
				break;
		}

		// Prepare weapons we can use
		// We can use a weapon if we're set to fire this hand, and it's a weapon that can be fired
		auto weaponRight = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
		auto weaponLeft = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
		switch (weaponStatus)
		{
			case WeaponStatus::FiringBothHands:
				if (weaponRight && weaponRight->needsReload())
				{
					weaponRight->loadAmmo(state);
				}
				if (weaponRight && !weaponRight->canFire(state))
				{
					weaponRight = nullptr;
				}
				if (weaponLeft && weaponLeft->needsReload())
				{
					weaponLeft->loadAmmo(state);
				}
				if (weaponLeft && !weaponLeft->canFire(state))
				{
					weaponLeft = nullptr;
				}
				break;
			case WeaponStatus::FiringRightHand:
				if (weaponRight && weaponRight->needsReload())
				{
					weaponRight->loadAmmo(state);
				}
				if (weaponRight && !weaponRight->canFire(state))
				{
					weaponRight = nullptr;
				}
				weaponLeft = nullptr;
				break;
			case WeaponStatus::FiringLeftHand:
				if (weaponLeft && weaponLeft->needsReload())
				{
					weaponLeft->loadAmmo(state);
				}
				if (weaponLeft && !weaponLeft->canFire(state))
				{
					weaponLeft = nullptr;
				}
				weaponRight = nullptr;
				break;
			case WeaponStatus::NotFiring:
				LogError("Invalid targeting mode NoTarget while targeting");
				break;
		}

		// Firing - Make checks if we should stop firing, confirm target, turn to it etc.
		if (!updateAttackingRunCanFireChecks(state, ticks, weaponRight, weaponLeft, targetPosition))
		{
			stopAttacking();
		}
		else
		{
			updateFiring(state, weaponLeft, weaponRight, targetPosition);
		}
	}

	// Not attacking:
	// - was not firing
	// - was firing but fire checks just failed
	// - just fired and stopped firing
	if (!isAttacking())
	{
		// Decrement timer for residual aiming
		if (residual_aiming_ticks_remaining > 0)
		{
			residual_aiming_ticks_remaining -= ticks;
		}
		else if (canHandStateChange(HandState::AtEase))
		{
			beginHandStateChange(HandState::AtEase);
		}
	}
}

void BattleUnit::updateFiring(GameState &state, sp<AEquipment> &weaponLeft,
                              sp<AEquipment> &weaponRight, Vec3<float> &targetPosition)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;
	Vec3<float> muzzleLocation = getMuzzleLocation();

	// Should we start aiming?
	if (canHandStateChange(HandState::Aiming))
	{
		beginHandStateChange(HandState::Aiming);
	}

	// "No shot" fires nothing but a pending one-shot order, from the moment it is set; in real
	// time the unit keeps its weapon up at a target unit while its side sees it
	// (0x60C27..0x60C4D, doc/aim-and-cap-spec.md A.3)
	if (fire_permission_mode == FirePermissionMode::CeaseFire && !shotOrdered)
	{
		auto &seen = state.current_battle->visibleEnemies[owner];
		if (!realTime || targetingMode != TargetingMode::Unit ||
		    seen.find(targetUnit) == seen.end())
		{
			stopAttacking();
		}
		return;
	}

	// Is a gun ready to fire now? A hand fires when its timer has run out
	bool weaponFired = false;
	if (firing_animation_ticks_remaining == 0 && target_hand_state == HandState::Aiming)
	{
		sp<AEquipment> firingWeapon = nullptr;
		auto firingHand = EquipmentSlotType::RightHand;
		if (weaponRight && fireHandReady(state, EquipmentSlotType::RightHand))
		{
			firingWeapon = weaponRight;
			weaponRight = nullptr;
		}
		else if (weaponLeft && fireHandReady(state, EquipmentSlotType::LeftHand))
		{
			firingWeapon = weaponLeft;
			firingHand = EquipmentSlotType::LeftHand;
			weaponLeft = nullptr;
		}
		// Weapon ready to fire: check if facing the right way
		if (firingWeapon)
		{
			auto targetPosAdjusted = targetPosition;
			// Lead the target
			if (targetUnit)
			{
				auto projectileVelocity =
				    firingWeapon->getPayloadType()->speed * PROJECTILE_VELOCITY_MULTIPLIER;
				// Target's velocity (if falling/jumping)
				Vec3<float> targetVelocity = targetUnit->getVelocity();
				auto distanceVoxels =
				    glm::length((targetPosition - muzzleLocation) * VELOCITY_SCALE_BATTLE);
				float timeToImpact = distanceVoxels * (float)TICK_SCALE / projectileVelocity;
				targetPosAdjusted += Collision::getLeadingOffset(targetPosition - muzzleLocation,
				                                                 projectileVelocity * timeToImpact,
				                                                 targetVelocity * timeToImpact);
			}

			// Measured from the unit itself: the muzzle is shifted by the weapon held, so a target
			// straight above or below would lie behind it. Such a target is always in the arc.
			auto inFrontalArc = [this](const Vec3<float> &target)
			{
				const Vec2<float> toTarget{target.x - position.x, target.y - position.y};
				return glm::length(toTarget) < 0.5f ||
				       glm::dot(toTarget, Vec2<float>{facing.x, facing.y}) > 0.0f;
			};
			// If we meddled with target position see that we didn't break stuff
			if (targetPosAdjusted != targetPosition)
			{
				// Target must be within frontal arc, must have LOF to target
				if (!inFrontalArc(targetPosAdjusted) ||
				    !hasLineToPosition(targetPosAdjusted, false, targetUnit) ||
				    (firingWeapon->type->launcher &&
				     !firingWeapon->canFire(state, targetPosAdjusted)))
				{
					// Try firing at unit itself if we can't fire at the leading point
					targetPosAdjusted = targetPosition;
				}
			}

			// Target must be within frontal arc, must have LOF to if unit
			if (inFrontalArc(targetPosAdjusted))
			{
				if (targetingMode == TargetingMode::Unit &&
				    (state.current_battle->visibleEnemies[owner].find(targetUnit) ==
				         state.current_battle->visibleEnemies[owner].end() ||
				     !hasLineToUnit(targetUnit)))
				{
					// No LOF to target unit
					// Raise targetMIA flag, so that we start tracking how long is it MIA
					if (timesTargetMIA == 0)
					{
						timesTargetMIA = 1;
					}
				}
				else if (firingWeapon->type->launcher &&
				         !firingWeapon->canFire(state, targetPosAdjusted))
				{
					// No throw reaches the target from here (it moved since the shot was
					// ordered): wait, as for a target out of sight
				}
				else if (realTime || spendTU(state, getAttackCost(state, *firingWeapon, targetTile),
				                             false, false, false))
				{
					if (!realTime)
					{
						state.current_battle->giveInterruptChanceToUnits(
						    state, {&state, id}, agent->getReactionValue(),
						    targetingMode == TargetingMode::Unit ? targetUnit
						                                         : StateRef<BattleUnit>());
					}
					// Can fire and can afford firing, FIRE! The hand then waits the interval of
					// the fire mode of this shot (0x61EDC), taken before a reload changes the clip
					const unsigned int interval = firingWeapon->getFireInterval(getFireMode());
					firingWeapon->fire(state, targetPosAdjusted,
					                   targetingMode == TargetingMode::Unit ? targetUnit : nullptr);
					fireTicks(firingHand) = interval;
					shotOrdered = false;
					exertion = true;
					if (agent->type->inventory)
					{
						displayedItem = firingWeapon->type;
					}
					setHandState(HandState::Firing);
					weaponFired = true;
				}
				else
				{
					// Can't afford firing
					stopAttacking();
				}
			}
			else
			{
				// Target not in frontal arc
				// If this is a unit, start tracking how long is it so
				if (targetingMode == TargetingMode::Unit)
				{
					// Raise targetMIA flag, so that we start tracking how long is it MIA
					if (timesTargetMIA == 0)
					{
						timesTargetMIA = 1;
					}
				}
			}
		}
	}

	// Cancel firing (unless zerking):
	// - If turn based
	// - If fired weapon at ground - stop firing that hand
	if (weaponFired && moraleState != MoraleState::Berserk &&
	    (!realTime || targetingMode != TargetingMode::Unit))
	{
		switch (weaponStatus)
		{
			case WeaponStatus::FiringBothHands:
				if (!weaponRight)
				{
					if (!weaponLeft)
					{
						stopAttacking();
					}
					else
					{
						weaponStatus = WeaponStatus::FiringLeftHand;
					}
				}
				else if (!weaponLeft)
				{
					weaponStatus = WeaponStatus::FiringRightHand;
				}
				break;
			case WeaponStatus::FiringLeftHand:
				if (!weaponLeft)
				{
					stopAttacking();
				}
				break;
			case WeaponStatus::FiringRightHand:
				if (!weaponRight)
				{
					stopAttacking();
				}
				break;
			case WeaponStatus::NotFiring:
				LogError("Weapon fired while not firing!?");
				break;
		}
	}
}
void BattleUnit::updatePsi(GameState &state, unsigned int ticks)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;
	if (psiStatus != PsiStatus::NotEngaged)
	{
		auto e1 = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
		auto e2 = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
		if (e1 && e1->type != psiItem)
		{
			e1 = nullptr;
		}
		if (e2 && e2->type != psiItem)
		{
			e2 = nullptr;
		}
		auto bender = e1 ? e1 : e2;
		if (!bender)
		{
			stopAttackPsi(state);
		}
		else if (realTime || ticks == TICKS_SIMULATED_PER_TB_ROUND)
		{
			// Real time: every 76 ticks. Turn-based: the steps of the 400 original ticks the
			// original runs between rounds (doc/morale-spec.md section 5)
			ticksAccumulatedToNextPsiCheck += ticks;
			while (ticksAccumulatedToNextPsiCheck >= TICKS_PER_PSI_CHECK)
			{
				ticksAccumulatedToNextPsiCheck -= TICKS_PER_PSI_CHECK;
				auto cost = getPsiCost(psiStatus, false);
				if (cost > agent->modified_stats.psi_energy)
				{
					stopAttackPsi(state);
				}
				else
				{
					agent->modified_stats.psi_energy -= cost;
					psiTarget->applyPsiAttack(state, *this, psiStatus, psiItem, false);
				}
			}
		}
	}
}

void BattleUnit::updateAI(GameState &state, unsigned int)
{
	if (!isConscious())
	{
		return;
	}
	// A brainsucker on its victim has nothing left to decide: any new order (another jump, a
	// move) would pull it off before it takes the victim over
	if (!missions.empty() && missions.front()->type == BattleUnitMission::Type::Brainsuck)
	{
		return;
	}

	// Decide
	auto decision = aiList.think(state, *this);
	if (!decision.isEmpty())
	{
		LogWarning("AI {0} for unit {1} decided to {2}", decision.ai, id, decision.getName());
		executeAIDecision(state, decision);
	}
}

void BattleUnit::triggerProximity(GameState &state)
{
	auto it = state.current_battle->items.begin();
	while (it != state.current_battle->items.end())
	{
		auto i = *it++;
		// Only items on the moving unit's level react (doc/alien-specials-spec.md section 4)
		if (!i->item->primed || i->item->triggerDelay > 0 || i->proximityFuseTicks > 0 ||
		    (int)i->position.z != (int)position.z)
		{
			continue;
		}
		// Proximity explosion trigger
		if ((i->item->triggerType == TriggerType::Proximity ||
		     i->item->triggerType == TriggerType::Boomeroid) &&
		    BattleUnitTileHelper::getDistanceStatic(position, i->position) <=
		        i->item->triggerRange &&
		    i->item->getPayloadType()->damage_type->effectType !=
		        DamageType::EffectType::Brainsucker)
		{
			// A short fuse: (damage / falloff, rounded down to even) + 10 original ticks, counted
			// in game ticks in both modes (turn-based play runs them while units move)
			if (i->proximityFuseTicks == 0)
			{
				auto payload = i->item->getPayloadType();
				const int falloff = std::max(1, payload->explosion_depletion_rate);
				i->proximityFuseTicks = 4 * (payload->damage / falloff / 2 * 2 + 10);
			}
		}
		// Out of reach, a Boomeroid remembers the nearest unit that moves, and hops towards it
		// (BattleItem::update)
		else if (i->item->triggerType == TriggerType::Boomeroid)
		{
			const int distance = originalDistance(position, i->position);
			if (distance < i->boomeroidDistance)
			{
				i->boomeroidDistance = distance;
				i->boomeroidTarget = {&state, id};
			}
		}
	}
}

void BattleUnit::startFalling(GameState &state)
{
	if (target_body_state == BodyState::Jumping)
	{
		setBodyState(state, BodyState::Standing);
	}
	setMovementState(MovementState::None);
	falling = true;
	fallStartZ = position.z;
	launched = false;
}

int BattleUnit::getFallDamage(float levels)
{
	// 40 height units a level: nothing up to 41, then max(1, (d - 40) / 2)
	const int d = (int)(levels * 40.0f);
	return d > 41 ? std::max(1, (d - 40) / 2) : 0;
}

bool BattleUnit::calculateVelocityForLaunch(float distanceXY, float diffZ, float &velocityXY,
                                            float &velocityZ, float initialXY)
{
	static float dZ = 0.1f;

	// Initial setup
	velocityXY = initialXY;

	float a = -FALLING_ACCELERATION_UNIT / VELOCITY_SCALE_BATTLE.z / 2.0f / TICK_SCALE;
	float c = diffZ;
	float t = 0.0f;

	// We will continue reducing velocityXY  until we find such a trajectory
	// that makes the agent fall on top of the tile
	while (velocityXY > 0.0f)
	{
		t = distanceXY * TICK_SCALE / (velocityXY);
		velocityZ = TICK_SCALE * ((-c - a * t * t) / t - a);
		if (velocityZ - (FALLING_ACCELERATION_UNIT / VELOCITY_SCALE_BATTLE.z) * t < -0.125f)
		{
			return true;
		}
		else
		{
			velocityXY -= dZ;
		}
	}
	return false;
}

void BattleUnit::calculateVelocityForJump(float distanceXY, float diffZ, float &velocityXY,
                                          float &velocityZ, bool diagonAlley)
{
	velocityXY = diagonAlley ? 0.75f : 0.5f;

	float a = -FALLING_ACCELERATION_UNIT / VELOCITY_SCALE_BATTLE.z / 2.0f / TICK_SCALE;
	float c = diffZ;
	float t = 0.0f;

	t = distanceXY * TICK_SCALE / (velocityXY);
	velocityZ = TICK_SCALE * ((-c - a * t * t) / t - a);
	return;
}

bool BattleUnit::canLaunch(Vec3<float> targetPosition)
{
	Vec3<float> targetVectorXY;
	float velocityXY;
	float velocityZ;
	return canLaunch(targetPosition, targetVectorXY, velocityXY, velocityZ);
}

bool BattleUnit::canLaunch(Vec3<float> targetPosition, Vec3<float> &targetVectorXY,
                           float &velocityXY, float &velocityZ)
{
	// Flying units cannot jump
	if (canFly())
	{
		return false;
	}
	Vec3<float> targetVector = targetPosition - position;
	// Cannot jump to the same XY
	if (targetVector.x == 0.0f && targetVector.y == 0.0f)
	{
		return false;
	}
	// Cannot jump if target too far away and we are not a sucker
	Vec3<int> posDiff = (Vec3<int>)position - (Vec3<int>)targetPosition;
	bool sucker = agent->isBrainsucker;
	int limit = sucker ? 5 : 1;
	// A brainsucker leaps at most 2 levels up and any number down (doc/brainsucker-attack-spec.md
	// section 3.2)
	if (std::abs(posDiff.x) > limit || std::abs(posDiff.y) > limit ||
	    (sucker ? posDiff.z < -2 : std::abs(posDiff.z) > 1))
	{
		return false;
	}
	// Calculate starting velocity
	targetVectorXY = {targetVector.x, targetVector.y, 0.0f};
	float distance = glm::length(targetVectorXY);
	float initialXY = 0.5f;
	if (sucker)
	{
		initialXY *= sqrtf(targetVector.x * targetVector.x + targetVector.y * targetVector.y);
	}
	if (!calculateVelocityForLaunch(distance, position.z - targetPosition.z, velocityXY, velocityZ,
	                                initialXY))
	{
		return false;
	}
	return true;
}

void BattleUnit::launch(GameState &state, Vec3<float> targetPosition, BodyState bodyState)
{
	Vec3<float> targetVectorXY;
	float velocityXY;
	float velocityZ;
	if (!canLaunch(targetPosition, targetVectorXY, velocityXY, velocityZ))
	{
		return;
	}
	startFalling(state);
	launchGoal = targetPosition;
	launched = true;
	velocity = (glm::normalize(targetVectorXY) * velocityXY + Vec3<float>{0.0f, 0.0f, velocityZ}) *
	           VELOCITY_SCALE_BATTLE;
	collisionIgnoredTicks = (int)ceilf(36.0f / glm::length(velocity / VELOCITY_SCALE_BATTLE)) + 1;
	beginBodyStateChange(state, bodyState);
}

bool BattleUnit::canJumpDown(Vec3<int> target, Vec3<float> &landing)
{
	if (!tileObject || isLarge() || canFly() || !isConscious())
	{
		return false;
	}
	auto &map = tileObject->map;
	auto *ownTile = tileObject->getOwningTile();
	Vec3<int> from = ownTile->position;
	if (target.x == from.x && target.y == from.y)
	{
		return false;
	}
	if (std::abs(target.x - from.x) > 1 || std::abs(target.y - from.y) > 1)
	{
		return false;
	}
	if (target.z > from.z || target.z < 0 || !map.tileIsValid({target.x, target.y, from.z}))
	{
		return false;
	}
	float ownSurface = ownTile->getRestingPosition(false).z;
	auto *edgeTile = map.getTile(target.x, target.y, from.z);
	Tile *landingTile = nullptr;
	for (int z = from.z; z >= 0; z--)
	{
		auto *t = map.getTile(target.x, target.y, z);
		if (!t->getCanStand(false))
		{
			continue;
		}
		if (t->getRestingPosition(false).z >= ownSurface)
		{
			return false;
		}
		landingTile = t;
		break;
	}
	if (!landingTile || target.z < landingTile->position.z)
	{
		return false;
	}
	BattleUnitTileHelper helper(map, *this);
	if (!helper.canEnterTile(nullptr, landingTile) ||
	    landingTile->getUnitIfPresent(true, true, false, tileObject))
	{
		return false;
	}
	BattleUnitTileHelper edgeHelper(map, false, false, true, agent->type->bodyType->maxHeight,
	                                tileObject);
	bool jumped = false;
	bool doorInTheWay = false;
	float cost = 0.0f;
	if (!edgeHelper.canEnterTile(ownTile, edgeTile, landingTile != edgeTile, jumped, cost,
	                             doorInTheWay, true, true, true) ||
	    doorInTheWay)
	{
		return false;
	}
	landing = landingTile->getRestingPosition(false);
	return true;
}

void BattleUnit::jumpDown(GameState &state, Vec3<float> landing, BodyState bodyState)
{
	Vec3<float> targetVectorXY = {landing.x - position.x, landing.y - position.y, 0.0f};
	if (glm::length(targetVectorXY) == 0.0f)
	{
		return;
	}
	startFalling(state);
	launchGoal = landing;
	launched = true;
	velocity = glm::normalize(targetVectorXY) * 0.5f * VELOCITY_SCALE_BATTLE;
	collisionIgnoredTicks = (int)ceilf(36.0f / glm::length(velocity / VELOCITY_SCALE_BATTLE)) + 1;
	beginBodyStateChange(state, bodyState);
}

void BattleUnit::startMoving(GameState &state)
{
	auto targetMovementMode = missions.empty()
	                              ? MovementState::None
	                              : missions.front()->getNextMovementState(state, *this);
	if (targetMovementMode == MovementState::None)
	{
		if (movement_mode == MovementMode::Running && current_body_state != BodyState::Prone)
		{
			targetMovementMode = MovementState::Running;
		}
		else
		{
			targetMovementMode = MovementState::Normal;
		}
	}
	setMovementState(targetMovementMode);
}

void BattleUnit::requestGiveWay(const BattleUnit &requestor,
                                const std::list<Vec3<int>> &plannedPath, Vec3<int> pos)
{
	// If asked already or busy - cannot give way
	if (!giveWayRequestData.empty() || isBusy())
	{
		return;
	}
	// If unit is prone and we're trying to go into it's legs
	if (current_body_state == BodyState::Prone && tileObject->getOwningTile()->position != pos)
	{
		// Just ask unit to kneel for a moment
		giveWayRequestData.emplace_back(0, 0);
	}
	// If unit is not prone or we're trying to go into it's body
	else
	{
		// Start with unit's facing, and go to the sides, adding facings
		// if they're not in our path and not our current position.
		// Next facings: [0] is clockwise, [1] is counter-clockwise from current
		std::vector<int> nextFacings = {facing_dir_map.at(facing), facing_dir_map.at(facing)};
		for (int i = 0; i <= 4; i++)
		{
			int limit = i == 0 || i == 4 ? 0 : 1;
			for (int j = 0; j <= limit; j++)
			{
				auto nextFacing = dir_facing_map.at(nextFacings[j]);
				Vec3<int> nextPos = {position.x + nextFacing.x, position.y + nextFacing.y,
				                     position.z};
				if (nextPos == (Vec3<int>)requestor.position ||
				    std::find(plannedPath.begin(), plannedPath.end(), nextPos) != plannedPath.end())
				{
					continue;
				}
				bool inLargePath = false;
				if (requestor.isLarge())
				{
					for (int x = 0; x <= 1; x++)
					{
						for (int y = 0; y <= 1; y++)
						{
							for (int z = 0; z <= 1; z++)
							{
								if (x == 0 && y == 0 && z == 0)
								{
									continue;
								}
								if (std::find(plannedPath.begin(), plannedPath.end(),
								              nextPos - Vec3<int>{x, y, z}) != plannedPath.end())
								{
									inLargePath = true;
									break;
								}
							}
							if (inLargePath)
							{
								break;
							}
						}
						if (inLargePath)
						{
							break;
						}
					}
				}
				if (inLargePath)
				{
					continue;
				}
				giveWayRequestData.push_back(nextFacing);
			}
			nextFacings[0] = nextFacings[0] == 7 ? 0 : nextFacings[0] + 1;
			nextFacings[1] = nextFacings[1] == 0 ? 7 : nextFacings[1] - 1;
		}
	}
}

void BattleUnit::applyEnzymeEffect(GameState &state)
{
	// doc/entropy-spec.md section 2
	spawnEnzymeSmoke(state);
	const int intensity = enzymeDebuffIntensity;
	int carry = intensity;

	// Units with natural armour lose it on every part, others lose one worn armour piece
	std::list<BodyPart> naturalParts;
	for (auto &a : agent->type->armor)
	{
		if (a.second > 0)
		{
			naturalParts.push_back(a.first);
		}
	}
	if (!naturalParts.empty())
	{
		carry = 0;
		int remaining = (int)naturalParts.size();
		for (auto part : naturalParts)
		{
			const int loss = std::max(1, intensity / remaining--);
			const int value =
			    std::max(0, agent->getNaturalArmor(state, part) - naturalArmorLoss[part]);
			naturalArmorLoss[part] += std::min(loss, value);
			carry += std::max(0, loss - value);
		}
	}
	else
	{
		std::vector<sp<AEquipment>> worn;
		for (auto part : {BodyPart::Body, BodyPart::Legs, BodyPart::Helmet, BodyPart::LeftArm,
		                  BodyPart::RightArm})
		{
			auto e = agent->getArmor(part);
			if (e && std::find(worn.begin(), worn.end(), e) == worn.end())
			{
				worn.push_back(e);
			}
		}
		if (!worn.empty())
		{
			auto piece = pickRandom(state.rng, worn);
			piece->armor -= intensity;
			carry = std::max(0, -piece->armor);
			// Armour destroyed (doc/explosions-and-hazards-spec.md 5.1)
			if (piece->armor <= 0)
			{
				piece->ownerUnit = {&state, id};
				agent->removeEquipment(state, piece);
				piece->destroyedByDamage(state, position);
			}
		}
	}

	// What gets through eats the carried items by their size; built-in weapons are spared
	if (carry > 0)
	{
		auto isEaten = [this](const sp<AEquipment> &e)
		{
			return e->type != agent->type->built_in_weapon_left &&
			       e->type != agent->type->built_in_weapon_right;
		};
		int totalSize = 0;
		for (auto &e : agent->equipment)
		{
			if (isEaten(e))
			{
				totalSize += e->type->equipscreen_size.x * e->type->equipscreen_size.y;
			}
		}
		if (totalSize > 0)
		{
			const int perSize = std::max(1, carry / totalSize);
			auto equipment = agent->equipment;
			for (auto &item : equipment)
			{
				if (!isEaten(item))
				{
					continue;
				}
				item->armor -=
				    item->type->equipscreen_size.x * item->type->equipscreen_size.y * perSize;
				// Item destroyed (doc/explosions-and-hazards-spec.md 5.1)
				if (item->armor <= 0)
				{
					item->ownerUnit = {&state, id};
					agent->removeEquipment(state, item);
					item->destroyedByDamage(state, position);
				}
			}
		}
	}

	enzymeDebuffIntensity--;
}

void BattleUnit::spawnEnzymeSmoke(GameState &state)
{
	// The original adds random(10) + 2 x the enzyme counter to the smoke here, at most 63
	BattleHazardMap::addSmoke(state, position,
	                          randBoundsInclusive(state.rng, 0, 10) + 2 * enzymeDebuffIntensity);
}

// doc/explosions-and-hazards-spec.md 3.8
void BattleUnit::leaveSmokeTrail(GameState &state, Vec3<int> left)
{
	auto &b = *state.current_battle;
	auto player = state.getPlayer();
	if (owner != player && b.visibleUnits[player].count({&state, id}) == 0)
	{
		return;
	}
	// Top speed: the speed stat / 8 rounded, 5 to 14; a third of it prone, half walking
	int stat = agent->current_stats.speed;
	int top = clamp(stat / 8 + (stat % 8 > 4 ? 1 : 0), 5, 14);
	int speed = movement_mode == MovementMode::Running ? top
	            : movement_mode == MovementMode::Prone ? std::max(1, top / 3)
	                                                   : std::max(1, top / 2);
	// In real time the smoke goes on the tile left, in turn-based play on the tile entered
	Vec3<int> at = b.mode == Battle::Mode::TurnBased ? (Vec3<int>)position : left;
	BattleHazardMap::addSmoke(state, at, randBoundsInclusive(state.rng, 0, 10) + 3 * speed);
}

// doc/explosions-and-hazards-spec.md 4.2; random(4) is the original's body part number (4.4)
void BattleUnit::applyBurnHit(GameState &state, int strength)
{
	static const BodyPart PARTS[] = {BodyPart::Legs, BodyPart::Body, BodyPart::LeftArm,
	                                 BodyPart::RightArm, BodyPart::Helmet};
	applyDamage(state, (strength + 19) / 20, {&state, "DAMAGETYPE_INCENDIARY"},
	            PARTS[randBoundsInclusive(state.rng, 0, 4)], DamageSource::Hazard, burningAttacker);
}

// doc/explosions-and-hazards-spec.md 4.1
void BattleUnit::applyHazardEffect(GameState &state)
{
	if (isDead() || retreated || !tileObject)
	{
		return;
	}
	// The original's body part numbers (spec 4.4)
	static const BodyPart PARTS[] = {BodyPart::Legs, BodyPart::Body, BodyPart::LeftArm,
	                                 BodyPart::RightArm, BodyPart::Helmet};
	auto &b = *state.current_battle;
	Vec3<int> tile = position;
	auto cool = [this](int amount)
	{
		if (burning == 0)
		{
			return;
		}
		if (burning <= amount)
		{
			burning = 0;
			burningAttacker.clear();
		}
		else
		{
			burning -= amount;
		}
	};

	if (burning > 0)
	{
		// The spread keeps the original's test for the map's edge and top level; the burn hit and
		// the cooling happen everywhere (spec 7.6)
		if (tile.x > 0 && tile.x < b.size.x - 1 && tile.y > 0 && tile.y < b.size.y - 1 &&
		    tile.z < b.size.z - 1)
		{
			BattleHazardMap::spreadFire(state, tile, burning);
		}
		applyBurnHit(state, burning);
		cool(4);
		if (isDead())
		{
			return;
		}
	}

	uint8_t hazard = BattleHazardMap::get(state, tile);
	if (hazard == 0)
	{
		return;
	}
	int value = BattleHazardMap::strength(hazard);
	auto part = PARTS[randBoundsInclusive(state.rng, 0, 4)];
	switch (BattleHazardMap::kind(hazard))
	{
		case BattleHazard::KIND_SMOKE:
		{
			cool(8);
			int amount = value / 16 + 1;
			StateRef<DamageType> dtSmoke = {&state, "DAMAGETYPE_SMOKE"};
			if (stunDamage + amount < 255)
			{
				applyDamage(state, amount, dtSmoke, BodyPart::Helmet, DamageSource::Hazard);
			}
			else
			{
				applyDamageDirect(state,
				                  dtSmoke->dealDamage(amount / 2, agent->type->damage_modifier),
				                  false, BodyPart::Helmet, 0, nullptr, false);
			}
			break;
		}
		case BattleHazard::KIND_ALIEN_GAS:
			cool(4);
			if (stunDamage + value + 16 < 255)
			{
				applyDamage(state, value + 16, {&state, "DAMAGETYPE_ANTI-ALIEN_GAS"}, part,
				            DamageSource::Hazard);
			}
			break;
		case BattleHazard::KIND_FIRE:
		{
			int intensity = BattleHazardMap::fireIntensity(value);
			int health = agent->modified_stats.health;
			applyBurnHit(state, intensity);
			if (agent->modified_stats.health < health && !isDead() && burning < intensity)
			{
				burning = intensity;
				burningAttacker.clear();
			}
			break;
		}
		case BattleHazard::KIND_STUN_GAS:
			cool(4);
			if (stunDamage + value + 32 < 255)
			{
				applyDamage(state, value + 32, {&state, "DAMAGETYPE_STUN_GAS"}, part,
				            DamageSource::Hazard);
			}
			break;
	}
}

// doc/explosions-and-hazards-spec.md 4.3
void BattleUnit::applyHazardTurnBased(GameState &state, int timeUnits)
{
	if (state.current_battle->mode != Battle::Mode::TurnBased || initialTU <= 0)
	{
		return;
	}
	int count = timeUnits * 400 / initialTU / 16;
	for (int i = 0; i < count && !isDead() && isConscious(); i++)
	{
		applyHazardEffect(state);
	}
}

void BattleUnit::sendAgentMessage(GameState &state, const UString &text) const
{
	if (owner != state.current_battle->currentPlayer || !agent->type->allowsDirectControl)
	{
		return;
	}
	auto event = new GameAgentEvent(GameEventType::AgentMessage, {&state, agent.id});
	event->text = text;
	fw().pushEvent(event);
}

void BattleUnit::sendAgentEvent(GameState &state, GameEventType type, bool checkOwnership,
                                bool checkVisibility) const
{
	if ((!checkOwnership ||
	     (owner == state.current_battle->currentPlayer && agent->type->allowsDirectControl)) &&
	    (!checkVisibility || owner == state.current_battle->currentPlayer ||
	     state.current_battle->visibleUnits[state.current_battle->currentPlayer].find(
	         {&state, id}) !=
	         state.current_battle->visibleUnits[state.current_battle->currentPlayer].end()))
	{
		fw().pushEvent(new GameAgentEvent(type, {&state, agent.id}));
	}
}

int BattleUnit::getAccuracyExperience(const Projectile &projectile)
{
	// 0x5D927: the projectile's age, which counts the original's step costs
	// (Projectile::update); a guided projectile counts a quarter; at least 1
	const int steps = (int)projectile.age;
	int gain = steps / 24 / 8;
	if (projectile.type == Projectile::Type::Missile)
	{
		gain /= 4;
	}
	return std::max(1, gain);
}

void BattleUnit::processExperience(GameState &state)
{
	// 0xB2510, for the player's living units that can train (doc/combat-experience-spec.md); the
	// original's scales: miss figure 100 - accuracy, stamina / 10, bravery / 10
	if (!agent->type->canTrain || owner != state.getPlayer() || isDead())
	{
		return;
	}
	auto &stats = agent->current_stats;
	// Accuracy: the miss figure above 4 shrinks by (hits / 4)%, hits capped at 40
	{
		const int hits = std::min(experience.accuracyHits, 40);
		const int miss = std::max(0, 100 - stats.accuracy - 4) * (100 - hits / 4) / 100 + 4;
		stats.accuracy = 100 - miss;
	}
	// Stamina gains g = experience / maximum stamina, to at most 200 (OpenApoc's 2000)
	const int staminaGain =
	    stats.stamina >= 10 ? experience.staminaSpent / 10 / (stats.stamina / 10) : 0;
	stats.stamina = std::min(2000, stats.stamina + staminaGain * 10);
	// Speed gains min(g / 2, 5), to at most 100. The original adds this to the battle's working
	// copy of speed, which is not saved, so speed never rises: an original bug, not copied
	stats.speed = std::min(100, stats.speed + std::min(staminaGain / 2, 5));
	// Reactions gain min(counter / reactions, 5), to at most 100
	if (stats.reactions > 0)
	{
		stats.reactions =
		    std::min(100, stats.reactions + std::min(experience.reactionHits / stats.reactions, 5));
	}
	// Health and its maximum gain min(kill score / 15, 2), each to at most 100
	{
		const int gain = std::min(experience.killScore / 15, 2);
		stats.health = std::min(100, stats.health + gain);
		agent->modified_stats.health = std::min(100, agent->modified_stats.health + gain);
	}
	// Bravery gains 10 when the kill score / (bravery / 10) is over 5, from 10 to 90
	{
		const int bravery = stats.bravery / 10;
		if (bravery != 0 && bravery < 10 && experience.killScore / bravery > 5)
		{
			stats.bravery = (bravery + 1) * 10;
		}
	}
	agent->updateModifiedStats();
}

void BattleUnit::executeGroupAIDecision(GameState &state, AIDecision &decision,
                                        std::list<StateRef<BattleUnit>> &units)
{
	if (units.size() == 1)
	{
		units.front()->executeAIDecision(state, decision);
		return;
	}
	if (decision.action)
	{
		for (auto &u : units)
		{
			u->executeAIAction(state, *decision.action);
		}
	}
	if (decision.movement)
	{
		switch (decision.movement->type)
		{
			case AIMovement::Type::Patrol:
				// Stance change
				for (auto &u : units)
				{
					u->setKneelingMode(decision.movement->kneelingMode);
					u->setMovementMode(decision.movement->movementMode);
				}
				state.current_battle->groupMove(state, units, decision.movement->targetLocation);
				break;
			default:
				for (auto &u : units)
				{
					u->executeAIMovement(state, *decision.movement);
				}
				break;
		}
	}
}

void BattleUnit::executeAIDecision(GameState &state, AIDecision &decision)
{
	if (decision.action)
	{
		executeAIAction(state, *decision.action);
	}
	if (decision.movement)
	{
		executeAIMovement(state, *decision.movement);
	}
}

void BattleUnit::executeAIAction(GameState &state, AIAction &action)
{
	if (action.inProgress(*this))
	{
		return;
	}

	// Equip item we're going to use
	if (action.item)
	{
		UnitAIHelper::ensureItemInSlot(state, action.item, EquipmentSlotType::RightHand);
		if (action.type == AIAction::Type::AttackWeaponUnit ||
		    action.type == AIAction::Type::AttackWeaponTile)
		{
			action.item = nullptr;
			action.weaponStatus = WeaponStatus::FiringRightHand;
		}
	}

	// Do it
	switch (action.type)
	{
		case AIAction::Type::AttackWeaponTile:
			startAttacking(state, action.targetLocation, action.weaponStatus);
			break;
		case AIAction::Type::AttackWeaponUnit:
			startAttacking(state, action.targetUnit, action.weaponStatus);
			break;
		case AIAction::Type::AttackGrenade:
			if (action.item->getCanThrow(*this, action.targetUnit->position))
			{
				if (setMission(state, BattleUnitMission::throwItem(*this, action.item,
				                                                   action.targetUnit->position)))
				{
					action.item->prime(action.item->getPayloadType()->trigger_type !=
					                       TriggerType::Boomeroid,
					                   0, 12.0f);
				}
			}
			break;
		case AIAction::Type::AttackPsiMC:
			startAttackPsi(state, action.targetUnit, PsiStatus::Control, action.item->type);
			break;
		case AIAction::Type::AttackPsiStun:
			startAttackPsi(state, action.targetUnit, PsiStatus::Stun, action.item->type);
			break;
		case AIAction::Type::AttackPsiPanic:
			startAttackPsi(state, action.targetUnit, PsiStatus::Panic, action.item->type);
			break;
		case AIAction::Type::AttackBrainsucker:
			useBrainsucker(state);
			break;
		case AIAction::Type::AttackSuicide:
			die(state);
			break;
	}
}

void BattleUnit::executeAIMovement(GameState &state, AIMovement &movement)
{
	if (movement.inProgress(*this))
	{
		return;
	}

	// FIXME: USE teleporter to move?
	// Or maybe this is done in AI?

	// Stance change
	switch (movement.type)
	{
		case AIMovement::Type::Stop:
		case AIMovement::Type::Turn:
			break;
		default:
			setKneelingMode(movement.kneelingMode);
			if (movement_mode != movement.movementMode)
			{
				setMovementMode(movement.movementMode);
			}
			break;
	}

	// Do movement
	switch (movement.type)
	{
		case AIMovement::Type::Stop:
			for (auto &m : missions)
			{
				if (m->type == BattleUnitMission::Type::GotoLocation)
				{
					// Soft cancel
					m->targetLocation = goalPosition;
					m->currentPlannedPath.clear();
				}
			}
			aiList.reportExecuted(movement);
			break;
		case AIMovement::Type::Advance:
		case AIMovement::Type::GetInRange:
		case AIMovement::Type::TakeCover:
		case AIMovement::Type::Patrol:
		case AIMovement::Type::Pursue:
			if (setMission(state, BattleUnitMission::gotoLocation(*this, movement.targetLocation)))
			{
				aiList.reportExecuted(movement);
			}
			break;
		case AIMovement::Type::Retreat:
			if (setMission(state, BattleUnitMission::gotoLocation(*this, movement.targetLocation, 0,
			                                                      true, true, 1, true)))
			{
				aiList.reportExecuted(movement);
			}
			break;
		case AIMovement::Type::Turn:
			if (setMission(state, BattleUnitMission::turn(*this, movement.targetLocation)))
			{
				aiList.reportExecuted(movement);
			}
			break;
		case AIMovement::Type::ChangeStance:
			// Nothing, already applied above
			aiList.reportExecuted(movement);
			break;
	}
}

void BattleUnit::notifyUnderFire(GameState &state, Vec3<int> position, bool visible)
{
	if (!visible)
	{
		// Alert unit under fire if attacker is unseen
		sendAgentEvent(state, GameEventType::AgentUnderFire, true);
	}
	aiList.notifyUnderFire(position);
}

void BattleUnit::notifyHit(Vec3<int> position) { aiList.notifyHit(position); }

void BattleUnit::tryToRiseUp(GameState &state)
{
	// Do not rise up if unit is standing on us
	if (tileObject->getOwningTile()->getUnitIfPresent(true, true, false, tileObject))
	{
		if (isLarge())
		{
			return;
		}
		auto from = tileObject->getOwningTile();
		auto helper = BattleUnitTileHelper{tileObject->map, *this};
		Tile *freeTile = nullptr;
		for (int dir = 0; dir <= 7 && !freeTile; dir++)
		{
			auto heading = dir_facing_map.at(dir);
			for (int dz : {0, -1, 1})
			{
				Vec3<int> pos = {position.x + heading.x, position.y + heading.y, position.z + dz};
				if (!tileObject->map.isTileInBounds(pos))
				{
					continue;
				}
				auto to = tileObject->map.getTile(pos);
				if (helper.canEnterTile(from, to))
				{
					freeTile = to;
					break;
				}
			}
		}
		if (!freeTile)
		{
			return;
		}
		setPosition(state, freeTile->getRestingPosition(isLarge()), true);
		resetGoal();
	}

	// Find state we can rise into (with animation)
	auto targetState = BodyState::Standing;
	while (agent->getAnimationPack()->getFrameCountBody(displayedItem, current_body_state,
	                                                    targetState, current_hand_state,
	                                                    current_movement_state, facing) == 0)
	{
		switch (targetState)
		{
			case BodyState::Standing:
				if (agent->isBodyStateAllowed(BodyState::Flying))
				{
					targetState = BodyState::Flying;
					continue;
				}
			// Intentional fall-through
			case BodyState::Flying:
				if (agent->isBodyStateAllowed(BodyState::Kneeling))
				{
					targetState = BodyState::Kneeling;
					continue;
				}
			// Intentional fall-through
			case BodyState::Kneeling:
				if (canProne(position, facing))
				{
					targetState = BodyState::Prone;
					continue;
				}
			// Intentional fall-through
			case BodyState::Prone:
				// If we arrived here then we have no animation for standing up
				targetState = BodyState::Downed;
				break;
			case BodyState::Downed:
			case BodyState::Dead:
			case BodyState::Jumping:
			case BodyState::Throwing:
				LogError("Not possible to reach this?");
				break;
		}
		break;
	}
	// Find state we can rise into (with no animation)
	if (targetState == BodyState::Downed)
	{
		if (agent->isBodyStateAllowed(BodyState::Standing))
		{
			targetState = BodyState::Standing;
		}
		else if (agent->isBodyStateAllowed(BodyState::Flying))
		{
			targetState = BodyState::Flying;
		}
		else if (agent->isBodyStateAllowed(BodyState::Kneeling))
		{
			targetState = BodyState::Kneeling;
		}
		else
		{
			// Prone only unit ignores whether prone is allowed
			targetState = BodyState::Prone;
		}
	}

	missions.clear();
	aiList.reset(state, *this);
	addMission(state, BattleUnitMission::changeStance(*this, targetState));
	state.current_battle->checkMissionEnd(state, false, true);
}

void BattleUnit::dropDown(GameState &state)
{
	state.current_battle->checkMissionEnd(state, false, true);
	state.current_battle->checkIfBuildingDisabled(state);
	// Reset states, cancel actions
	cloakTicksAccumulated = 0;
	stopAttacking();
	stopAttackPsi(state);
	// Iterate over copy as stopAttackPsi will modify the map.
	auto psiAttackersCopy = psiAttackers;
	for (auto &a : psiAttackersCopy)
	{
		auto attacker = StateRef<BattleUnit>(&state, a.first);
		if (attacker->psiStatus != PsiStatus::Stun)
		{
			attacker->stopAttackPsi(state);
		}
	}

	aiList.reset(state, *this);
	resetGoal();
	setHandState(HandState::AtEase);
	setBodyState(state, target_body_state);
	startFalling(state);
	brainSucker.clear();
	burning = 0;
	burningAttacker.clear();
	enzymeDebuffIntensity = 0;
	moraleState = MoraleState::Normal;
	BodyState targetState = isDead() ? BodyState::Dead : BodyState::Downed;
	// Check if we can drop from current state
	// Adjust current state so that we can then drop down
	BodyState proposedBodyState = current_body_state;
	while (agent->getAnimationPack()->getFrameCountBody(displayedItem, proposedBodyState,
	                                                    targetState, current_hand_state,
	                                                    current_movement_state, facing) == 0)
	{
		switch (proposedBodyState)
		{
			case BodyState::Jumping:
			case BodyState::Throwing:
			case BodyState::Flying:
				if (agent->isBodyStateAllowed(BodyState::Standing))
				{
					proposedBodyState = BodyState::Standing;
					continue;
				}
			// Intentional fall-through
			case BodyState::Standing:
				if (agent->isBodyStateAllowed(BodyState::Kneeling))
				{
					proposedBodyState = BodyState::Kneeling;
					continue;
				}
			// Intentional fall-through
			case BodyState::Kneeling:
				proposedBodyState = BodyState::Prone;
				continue;
			// Unit has no downed animation, abort
			case BodyState::Prone:
			case BodyState::Downed:
				proposedBodyState = BodyState::Downed;
				break;
			case BodyState::Dead:
				LogError("Impossible");
				break;
		}
		break;
	}
	setBodyState(state, proposedBodyState);
	cancelMissions(state, true);
	// A dead unit drops everything but its armour; a stunned one only a primed item in a hand
	// (doc/battle-end-spec.md section 7)
	if (agent->type->inventory)
	{
		auto it = agent->equipment.begin();
		while (it != agent->equipment.end())
		{
			auto e = *it++;
			const bool inHand = e->equippedSlotType == EquipmentSlotType::RightHand ||
			                    e->equippedSlotType == EquipmentSlotType::LeftHand;
			if (isDead() ? e->type->type != AEquipmentType::Type::Armor : inHand && e->primed)
			{
				addMission(state, BattleUnitMission::dropItem(*this, e));
			}
		}
	}
	// Drop down
	addMission(state, BattleUnitMission::changeStance(*this, targetState));

	this->markUnVisible(state);
}

void BattleUnit::markUnVisible(GameState &state)
{ // Remove from list of visible units
	StateRef<BattleUnit> srThis = {&state, id};
	for (auto &units : state.current_battle->visibleUnits)
	{
		if (units.first != owner)
		{
			units.second.erase(srThis);
		}
	}
	for (auto &units : state.current_battle->visibleEnemies)
	{
		if (units.first != owner)
		{
			units.second.erase(srThis);
		}
	}
	for (auto &unit : state.current_battle->units)
	{
		if (unit.second->owner != owner)
		{
			unit.second->visibleUnits.erase(srThis);
			unit.second->visibleEnemies.erase(srThis);
		}
	}
}

void BattleUnit::retreat(GameState &state)
{
	this->markUnVisible(state);
	if (shadowObject)
	{
		shadowObject->removeFromMap();
	}
	tileObject->removeFromMap();
	stopAttackPsi(state);
	retreated = true;
	removeFromSquad(*state.current_battle);
	state.current_battle->refreshLeadershipBonus(agent->owner);
	sendAgentEvent(state, GameEventType::AgentLeftCombat, true);
	state.current_battle->checkMissionEnd(state, true, true);
}

bool BattleUnit::useSpawner(GameState &state, const AEquipmentType &item)
{
	std::list<Vec3<int>> posToCheck;
	Vec3<int> curPos = position;
	posToCheck.push_back(curPos + Vec3<int>{1, 0, 0});
	posToCheck.push_back(curPos + Vec3<int>{0, 1, 0});
	posToCheck.push_back(curPos + Vec3<int>{-1, 0, 0});
	posToCheck.push_back(curPos + Vec3<int>{0, -1, 0});
	posToCheck.push_back(curPos + Vec3<int>{1, 1, 0});
	posToCheck.push_back(curPos + Vec3<int>{1, -1, 0});
	posToCheck.push_back(curPos + Vec3<int>{-1, 1, 0});
	posToCheck.push_back(curPos + Vec3<int>{-1, -1, 0});
	posToCheck.push_back(curPos + Vec3<int>{2, 0, 0});
	posToCheck.push_back(curPos + Vec3<int>{0, 2, 0});
	posToCheck.push_back(curPos + Vec3<int>{-2, 0, 0});
	posToCheck.push_back(curPos + Vec3<int>{0, -2, 0});
	std::list<Vec3<int>> posToSpawn;
	posToSpawn.push_back(curPos);
	int numToSpawn = -1;
	for (const auto &entry : item.spawnList)
	{
		numToSpawn += entry.second;
	}
	auto &map = tileObject->map;
	auto helper = BattleUnitTileHelper(map, *this);
	while (numToSpawn > 0 && !posToCheck.empty())
	{
		auto pos = posToCheck.front();
		posToCheck.pop_front();
		if (!map.tileIsValid(pos))
		{
			continue;
		}
		if (state.current_battle->findShortestPath(curPos, pos, helper, false, false, true, 0, true)
		        .back() == pos)
		{
			numToSpawn--;
			posToSpawn.push_back(pos);
		}
	}
	auto aliens = state.getAliens();
	for (const auto &entry : item.spawnList)
	{
		for (int i = 0; i < entry.second; i++)
		{
			if (posToSpawn.empty())
			{
				break;
			}
			auto pos = posToSpawn.front();
			posToSpawn.pop_front();
			state.current_battle->spawnUnit(state, aliens, entry.first,
			                                {pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.1f}, facing,
			                                BodyState::Standing);
		}
	}
	return true;
}

void BattleUnit::die(GameState &state, StateRef<BattleUnit> attacker, bool violently,
                     bool deathMorale)
{
	if (state.current_battle && state.current_battle->originalAI)
	{
		state.current_battle->originalAI->unitDown(state, *this, attacker, true);
	}
	auto attackerOrg = attacker ? attacker->agent->owner : nullptr;
	auto ourOrg = agent->owner;
	if (attacker && attackerOrg == state.getPlayer() &&
	    attackerOrg->isRelatedTo(ourOrg) == Organisation::Relation::Hostile)
	{
		attacker->recordKill(*this);
	}
	bool destroy = false;
	// A Multiworm releases its Hyperworms on every death, a Popper blows up unless the killing hit
	// was of a type that spares it (doc/alien-specials-spec.md sections 1 and 2)
	for (auto &e : agent->equipment)
	{
		switch (e->type->type)
		{
			// Blow up
			case AEquipmentType::Type::Popper:
				if (violently)
				{
					state.current_battle->addExplosion(state, position,
					                                   e->type->damage_type->explosionDoodad,
					                                   e->type->damage_type, e->type->damage,
					                                   e->type->explosion_depletion_rate, owner);
					destroy = true;
				}
				break;
			case AEquipmentType::Type::Spawner:
			{
				// Not when the unit fell off the map
				if (position.z >= 0)
				{
					useSpawner(state, *e->type);
				}
				break;
			}
			default:
				break;
		}
	}
	// Clear focus
	for (auto &u : focusedByUnits)
	{
		u->focusUnit.clear();
	}
	focusedByUnits.clear();
	// Emit sound
	if (agent->type->dieSfx.find(agent->gender) != agent->type->dieSfx.end() &&
	    !agent->type->dieSfx.at(agent->gender).empty())
	{
		fw().soundBackend->playSample(pickRandom(state.rng, agent->type->dieSfx.at(agent->gender)),
		                              position);
	}
	// Morale and score
	auto player = state.getPlayer();
	// Find next highest ranking officer
	state.current_battle->refreshLeadershipBonus(ourOrg);
	// Penalty for teamkills
	if (attacker && attackerOrg == ourOrg)
	{
		attacker->combatRating -= getValue();
		// Teamkill penalty score
		if (ourOrg == player)
		{
			state.current_battle->score.friendlyFire -= 10;
		}
	}
	// Adjust relationships by the victim's value: its organisation turns against the killer's,
	// its allies too, its enemies warm to the killer (doc/battle-end-spec.md section 10)
	// The sides are the ones in control of the units
	if (attacker && attacker->owner != owner)
	{
		auto killerOrg = attacker->owner;
		auto victimOrg = owner;
		const int value = getValue();
		auto civilian = state.getCivilian();
		if (victimOrg != civilian)
		{
			victimOrg->adjustRelationTo(
			    state, killerOrg,
			    victimOrg->isRelatedTo(killerOrg) == Organisation::Relation::Hostile ? -(value / 2)
			                                                                         : -3 * value);
		}
		for (auto &org : state.organisations)
		{
			if (org.first == victimOrg.id || org.first == civilian.id)
			{
				continue;
			}
			const auto relation = org.second->isRelatedTo(victimOrg);
			if (relation == Organisation::Relation::Allied)
			{
				org.second->adjustRelationTo(state, killerOrg, -(value / 2));
			}
			else if (relation == Organisation::Relation::Hostile)
			{
				org.second->adjustRelationTo(state, killerOrg, value / 4);
			}
		}
	}
	// Score for death/kill
	if (ourOrg == player)
	{
		state.current_battle->score.casualtyPenalty -= getValue();
	}
	else if (attacker && attackerOrg == player &&
	         player->isRelatedTo(ourOrg) == Organisation::Relation::Hostile)
	{
		attacker->combatRating += getValue();
		attacker->experience.killScore += getValue();
		state.current_battle->score.combatRating += getValue();
	}
	// The dead unit's side loses morale, its enemies gain
	if (deathMorale)
	{
		applyDeathMorale(state);
	}
	// Events
	if (owner == state.current_battle->currentPlayer)
	{
		sendAgentEvent(state, GameEventType::AgentDiedBattle);
	}
	else if (state.current_battle->currentPlayer->isRelatedTo(owner) ==
	         Organisation::Relation::Hostile)
	{
		sendAgentEvent(state, GameEventType::HostileDied);
	}
	// Leave squad
	removeFromSquad(*state.current_battle);
	// Agent also dies
	agent->die(state);
	if (!destroy)
	{
		// Animate body
		dropDown(state);
	}
	else
	{
		// Remove body
		markUnVisible(state);
		if (shadowObject)
		{
			shadowObject->removeFromMap();
		}
		destroyed = true;
		tileObject->removeFromMap();
	}
}

void BattleUnit::fallUnconscious(GameState &state, StateRef<BattleUnit> attacker)
{
	if (state.current_battle && state.current_battle->originalAI)
	{
		state.current_battle->originalAI->unitDown(state, *this, attacker, false);
	}
	// Adjust relationships
	if (attacker)
	{
		if (config().getBool("OpenApoc.Mod.StunHostileAction"))
		{
			auto attackerOrg = attacker->agent->owner;
			auto ourOrg = agent->owner;

			// If we're hostile to attacker - lose 3 points
			if (ourOrg->isRelatedTo(attackerOrg) == Organisation::Relation::Hostile)
			{
				ourOrg->adjustRelationTo(state, attackerOrg, -3.0f);
			}
			// If we're not hostile to attacker - lose 20 points
			else
			{
				ourOrg->adjustRelationTo(state, attackerOrg, -20.0f);
			}
			// Our allies lose 3 points, enemies gain 1.5 points
			for (auto &org : state.organisations)
			{
				if (org.first != attackerOrg.id && org.first != state.getCivilian().id)
				{
					if (org.second->isRelatedTo(ourOrg) == Organisation::Relation::Hostile)
					{
						org.second->adjustRelationTo(state, attackerOrg, 1.5f);
					}
					else if (org.second->isRelatedTo(ourOrg) == Organisation::Relation::Allied)
					{
						org.second->adjustRelationTo(state, attackerOrg, -3.0f);
					}
				}
			}
		}
	}
	sendAgentEvent(state, GameEventType::AgentUnconscious, true);
	dropDown(state);
}

void BattleUnit::beginBodyStateChange(GameState &state, BodyState bodyState)
{

	// This is ONLY called from BattleUnit::updateBody, which already ensures that:
	// - bodyState is legal for this unit
	// - there is no current body change going on
	// Therefore, we're not checking here for those conditions

	// Already in target body state -> Exit
	if (target_body_state == bodyState)
	{
		return;
	}

	// Cease hand animation immediately
	if (hand_animation_ticks_remaining != 0)
		setHandState(target_hand_state);

	// Find which animation is possible
	int frameCount = agent->getAnimationPack()->getFrameCountBody(displayedItem, current_body_state,
	                                                              bodyState, current_hand_state,
	                                                              current_movement_state, facing);
	// No such animation -> Try without movement
	if (frameCount == 0 && current_movement_state != MovementState::None)
	{
		frameCount = agent->getAnimationPack()->getFrameCountBody(displayedItem, current_body_state,
		                                                          bodyState, current_hand_state,
		                                                          MovementState::None, facing);
		if (frameCount != 0)
		{
			setMovementState(MovementState::None);
		}
	}
	// No such animation -> Try without aiming
	if (frameCount == 0 && current_hand_state != HandState::AtEase)
	{
		frameCount = agent->getAnimationPack()->getFrameCountBody(displayedItem, current_body_state,
		                                                          bodyState, HandState::AtEase,
		                                                          current_movement_state, facing);
		if (frameCount != 0)
		{
			setHandState(HandState::AtEase);
		}
	}
	// No such animation -> Try without both
	if (frameCount == 0 && current_movement_state != MovementState::None &&
	    current_hand_state != HandState::AtEase)
	{
		frameCount = agent->getAnimationPack()->getFrameCountBody(displayedItem, current_body_state,
		                                                          bodyState, HandState::AtEase,
		                                                          MovementState::None, facing);
		if (frameCount != 0)
		{
			setMovementState(MovementState::None);
			setHandState(HandState::AtEase);
		}
	}
	int ticks = frameCount * TICKS_PER_FRAME_UNIT;
	if (ticks > 0)
	{
		target_body_state = bodyState;
		body_animation_ticks_total = ticks;
		body_animation_ticks_remaining = ticks;
		// Updates bounds etc.
		if (tileObject)
		{
			setPosition(state, position);
		}
	}
	else
	{
		setBodyState(state, bodyState);
	}
}

bool BattleUnit::useBrainsucker(GameState &state)
{
	// The first unit in unit order that the brainsucker's side sees, on one of the 8 tiles
	// around it, at most 2 levels above (any number below), with a free path to its head
	// (doc/brainsucker-attack-spec.md section 3.2; the original traces the leap's arc, OpenApoc a
	// straight line to the head)
	static const std::set<TileObject::Type> sceneryOnly = {TileObject::Type::Scenery};
	const Vec3<int> ourPos = position;
	auto &seen = state.current_battle->visibleUnits[owner];
	for (auto &pair : state.current_battle->units)
	{
		auto &target = pair.second;
		if (target.get() == this || !target->tileObject || !target->canBeBrainsuckedBy(*this) ||
		    seen.find({&state, target->id}) == seen.end())
		{
			continue;
		}
		const Vec3<int> targetPos = target->position;
		const Vec3<int> d = targetPos - ourPos;
		if (std::abs(d.x) > 1 || std::abs(d.y) > 1 || (d.x == 0 && d.y == 0) || d.z > 2)
		{
			continue;
		}
		if (tileObject->map.findCollision(getHeadLocation(), target->getHeadLocation(), sceneryOnly,
		                                  tileObject, true))
		{
			continue;
		}
		// Account for target movement
		auto targetPosAdjusted = target->getHeadLocation();
		Vec3<float> targetVelocity =
		    target->getVelocity() / (float)TICK_SCALE / VELOCITY_SCALE_BATTLE;
		// Scale to about 0.8 seconds, that's the amount
		// it normally takes sucker to arrive
		targetVelocity *= 0.8f * (float)TICKS_PER_SECOND;
		// We don't care about z differences
		targetVelocity.z = 0.0f;
		targetPosAdjusted += targetVelocity;
		if (!canLaunch(targetPosAdjusted))
		{
			continue;
		}
		// In turn-based play the leap costs 20% of the turn's time units; when they cannot be
		// paid the brainsucker stays where it is (spec section 3.2)
		if (state.current_battle->mode == Battle::Mode::TurnBased &&
		    !spendTU(state, initialTU * 20 / 100))
		{
			return false;
		}
		// Go for the head!
		setMission(state,
		           BattleUnitMission::jump(*this, targetPosAdjusted, BodyState::Jumping, false));
		return true;
	}
	return false;
}

bool BattleUnit::useItem(GameState &state, sp<AEquipment> item)
{
	if (item->ownerAgent != agent || (item->equippedSlotType != EquipmentSlotType::RightHand &&
	                                  item->equippedSlotType != EquipmentSlotType::LeftHand))
	{
		LogError("Unit {0} attempting to use item that is not in hand or does not belong to us?",
		         id);
		return false;
	}
	switch (item->type->type)
	{
		// Items that cannot be used this way
		case AEquipmentType::Type::Weapon:
		case AEquipmentType::Type::Grenade:
		case AEquipmentType::Type::MindBender:
		case AEquipmentType::Type::Teleporter:
			return false;
		// Items that do nothing
		case AEquipmentType::Type::AlienDetector:
		case AEquipmentType::Type::Ammo:
		case AEquipmentType::Type::Armor:
		case AEquipmentType::Type::CloakingField:
		case AEquipmentType::Type::DimensionForceField:
		case AEquipmentType::Type::DisruptorShield:
		case AEquipmentType::Type::Loot:
		// Works while in a hand (doc/morale-spec.md section 7)
		case AEquipmentType::Type::MindShield:
		case AEquipmentType::Type::MultiTracker:
		case AEquipmentType::Type::StructureProbe:
		case AEquipmentType::Type::VortexAnalyzer:
			return false;
		case AEquipmentType::Type::MotionScanner:
			if (item->inUse)
			{
				state.current_battle->removeScanner(state, *item);
			}
			else
			{
				if (state.current_battle->mode == Battle::Mode::TurnBased)
				{
					// 10% of max TUs
					if (!checkActionTU(state, getMotionScannerCost(),
					                   tr("Not enough TU's - TU cost to activate: ")) ||
					    !spendTU(state, getMotionScannerCost()))
					{
						return false;
					}
				}
				else
				{
					state.current_battle->addScanner(state, *item);
				}
				switchOffOtherHand(state, *item);
			}
			item->inUse = !item->inUse;
			return true;
		case AEquipmentType::Type::MediKit:
			// Initial use of medikit just brings up interface, action and TU spent happens
			// when individual body part is clicked
			if (!item->inUse)
			{
				switchOffOtherHand(state, *item);
			}
			item->inUse = !item->inUse;
			return true;
		case AEquipmentType::Type::Brainsucker:
			useBrainsucker(state);
			break;
		case AEquipmentType::Type::Popper:
			// The bomb goes off and the Popper is gone, without the death's effects on morale
			// (doc/alien-specials-spec.md section 3)
			die(state, nullptr, true, false);
			return true;
		case AEquipmentType::Type::Spawner:
			// Just suicide, spawn will happen automatically
			die(state);
			return true;
	}

	return false;
}

void BattleUnit::switchOffOtherHand(GameState &state, const AEquipment &item)
{
	if (state.current_battle->mode != Battle::Mode::TurnBased)
	{
		return;
	}
	const bool right = item.equippedSlotType == EquipmentSlotType::RightHand;
	auto other = right ? agent->leftHandItem : agent->rightHandItem;
	const bool otherFiring =
	    weaponStatus == WeaponStatus::FiringBothHands ||
	    weaponStatus == (right ? WeaponStatus::FiringLeftHand : WeaponStatus::FiringRightHand);
	if (!other || !otherFiring || !other->canFire(state))
	{
		return;
	}
	stopAttacking();
}

bool BattleUnit::useMedikit(GameState &state, BodyPart part, bool right)
{
	if (fatalWounds[part] == 0)
	{
		return false;
	}

	// doc/wounds-spec.md sections 2 and 3
	if (state.current_battle->mode == Battle::Mode::TurnBased)
	{
		// 37.5% of max TUs
		if (!spendTU(state, getMedikitCost()))
		{
			LogWarning("Notify unsufficient TU for medikit");
			return false;
		}
		fatalWounds[part]--;
	}
	else
	{
		// The other hand's medikit is already on it
		if (right ? (isHealingLeft && healingBodyPartLeft == part)
		          : (isHealing && healingBodyPart == part))
		{
			return false;
		}
		(right ? isHealing : isHealingLeft) = true;
		(right ? healingBodyPart : healingBodyPartLeft) = part;
		(right ? healingTicksRemaining : healingTicksRemainingLeft) = TICKS_PER_MEDIKIT_HEAL;
	}
	return true;
}

bool BattleUnit::isHealingPart(std::optional<BodyPart> part) const
{
	return (isHealing && (!part || healingBodyPart == *part)) ||
	       (isHealingLeft && (!part || healingBodyPartLeft == *part));
}

unsigned int BattleUnit::getBodyAnimationFrame() const
{
	return body_animation_ticks_remaining > 0
	           ? (body_animation_ticks_remaining + TICKS_PER_FRAME_UNIT - 1) / TICKS_PER_FRAME_UNIT
	           : body_animation_ticks_static / TICKS_PER_FRAME_UNIT;
}

void BattleUnit::setBodyState(GameState &state, BodyState bodyState)
{
	if (!agent->isBodyStateAllowed(bodyState))
	{
		LogError("SetBodyState called on {0} ({1}) ({2}) with bodyState {3}", id, agent->name,
		         agent->type->id, (int)bodyState);
		return;
	}
	bool roseUp = current_body_state == BodyState::Downed;
	current_body_state = bodyState;
	target_body_state = bodyState;
	body_animation_ticks_remaining = 0;
	body_animation_ticks_total = 1;
	// Update things that require tileObject (or stuff loaded after battle::init)
	if (tileObject)
	{
		// Ensure we have frames in this state
		auto animationPack = agent->getAnimationPack();
		if (animationPack->getFrameCountBody(displayedItem, current_body_state, target_body_state,
		                                     current_hand_state, current_movement_state,
		                                     facing) == 0)
		{
			// No animation for target state -> Try without movement
			if (current_movement_state != MovementState::None &&
			    animationPack->getFrameCountBody(displayedItem, current_body_state,
			                                     target_body_state, current_hand_state,
			                                     MovementState::None, facing) != 0)
			{
				setMovementState(MovementState::None);
			}
			// No animation for target state -> Try without aiming
			else if (current_hand_state != HandState::AtEase &&
			         animationPack->getFrameCountBody(displayedItem, current_body_state,
			                                          target_body_state, HandState::AtEase,
			                                          current_movement_state, facing) != 0)
			{
				setHandState(HandState::AtEase);
			}
			// We know for sure this body state is allowed,
			// and we know for sure allowed body state has frames w/o aiming and moving
			else
			{
				setMovementState(MovementState::None);
				setHandState(HandState::AtEase);
			}
		}
		// Updates bounds etc.
		setPosition(state, position);
		// Update vision since our head position may have changed
		refreshUnitVision(state);
		// If rose up - update vision for units that see this
		if (roseUp)
		{
			refreshUnitVisibilityAndVision(state);
		}
	}
}

unsigned int BattleUnit::getHandAnimationFrame() const
{
	return ((firing_animation_ticks_remaining > 0 ? firing_animation_ticks_remaining
	                                              : hand_animation_ticks_remaining) +
	        TICKS_PER_FRAME_UNIT - 1) /
	       TICKS_PER_FRAME_UNIT;
}

bool BattleUnit::canHandStateChange(HandState state)
{
	return firing_animation_ticks_remaining == 0 && hand_animation_ticks_remaining == 0 &&
	       body_animation_ticks_remaining == 0 && target_hand_state != state &&
	       (state == HandState::AtEase ||
	        (agent->isFireDuringMovementStateAllowed(current_movement_state) &&
	         current_body_state != BodyState::Throwing &&
	         current_body_state != BodyState::Jumping &&
	         (current_movement_state == MovementState::None ||
	          current_body_state != BodyState::Prone)));
}

void BattleUnit::beginHandStateChange(HandState state)
{
	// This is ONLY called after confirming with canHandStateChange that change is valid
	// Therefore, we're not checking for conditions

	if (target_hand_state == state)
	{
		return;
	}

	int frameCount = agent->getAnimationPack()->getFrameCountHands(
	    displayedItem, current_body_state, current_hand_state, state, current_movement_state,
	    facing);
	int ticks = frameCount * TICKS_PER_FRAME_UNIT;

	if (ticks > 0 && target_hand_state != state)
	{
		target_hand_state = state;
		hand_animation_ticks_remaining = ticks;
	}
	else
	{
		setHandState(state);
	}
	residual_aiming_ticks_remaining = 0;
}

void BattleUnit::setHandState(HandState state)
{
	current_hand_state = state;
	target_hand_state = state;
	hand_animation_ticks_remaining = 0;
	firing_animation_ticks_remaining =
	    state != HandState::Firing
	        ? 0
	        : agent->getAnimationPack()->getFrameCountFiring(displayedItem, current_body_state,
	                                                         current_movement_state, facing) *
	              TICKS_PER_FRAME_UNIT;
	residual_aiming_ticks_remaining = state == HandState::Aiming ? TICKS_PER_SECOND / 3 : 0;
}

void BattleUnit::beginTurning(GameState &, Vec2<int> newFacing)
{
	goalFacing = newFacing;
	turning_animation_ticks_remaining = TICKS_PER_FRAME_UNIT;
}

void BattleUnit::setFacing(GameState &state, Vec2<int> newFacing)
{
	facing = newFacing;
	goalFacing = newFacing;
	turning_animation_ticks_remaining = 0;
	refreshUnitVision(state);
}

void BattleUnit::setMovementState(MovementState state)
{
	if (!agent->isMovementStateAllowed(state))
	{
		LogError("WTF? Where the hell you're going?");
		return;
	}

	if (current_movement_state == state)
	{
		return;
	}

	switch (state)
	{
		case MovementState::None:
			movement_ticks_passed = 0;
			movement_sounds_played = 0;
			ticksUntillNextTargetCheck = 0;
			break;
		case MovementState::Running:
			if (current_hand_state != HandState::AtEase || target_hand_state != HandState::AtEase)
			{
				setHandState(HandState::AtEase);
			}
			break;
		case MovementState::Strafing:
			// Nothing TBD
			break;
		default:
			break;
	}

	// Ensure we have frames in this state
	if (agent->getAnimationPack()->getFrameCountBody(displayedItem, current_body_state,
	                                                 target_body_state, current_hand_state, state,
	                                                 facing) == 0)
	{
		// No animation for target state -> Try without aiming
		if (current_hand_state != HandState::AtEase &&
		    agent->getAnimationPack()->getFrameCountBody(displayedItem, current_body_state,
		                                                 target_body_state, HandState::AtEase,
		                                                 state, facing) != 0)
		{
			setHandState(HandState::AtEase);
		}
		else
		{
			LogError("setMovementState {0} incompatible with current body states {1} to {2}",
			         (int)state, (int)current_body_state, (int)target_body_state);
			return;
		}
	}

	current_movement_state = state;
}

void BattleUnit::setMovementMode(MovementMode mode)
{
	switch (mode)
	{
		case MovementMode::Prone:
			if (agent->isBodyStateAllowed(BodyState::Prone))
			{
				movement_mode = MovementMode::Prone;
			}
			break;
		case MovementMode::Walking:
			if (agent->isBodyStateAllowed(BodyState::Standing) ||
			    agent->isBodyStateAllowed(BodyState::Flying))
			{
				movement_mode = MovementMode::Walking;
			}
			break;
		case MovementMode::Running:
			if (agent->isMovementStateAllowed(MovementState::Running))
			{
				movement_mode = MovementMode::Running;
			}
			break;
	}
}

void BattleUnit::setKneelingMode(KneelingMode mode) { kneeling_mode = mode; }

void BattleUnit::setWeaponAimingMode(WeaponAimingMode mode) { fire_aiming_mode = mode; }

void BattleUnit::setFirePermissionMode(FirePermissionMode mode) { fire_permission_mode = mode; }

void BattleUnit::setBehaviorMode(BehaviorMode mode) { behavior_mode = mode; }

unsigned int BattleUnit::getWalkSoundIndex()
{
	if (current_movement_state == MovementState::Running || agent->type->walkSfxOncePerTile)
	{
		return ((movement_sounds_played + UNITS_TRAVELLED_PER_SOUND_RUNNING_DIVISOR - 1) /
		        UNITS_TRAVELLED_PER_SOUND_RUNNING_DIVISOR) %
		       2;
	}
	else
	{
		return movement_sounds_played % 2;
	}
}

void BattleUnit::playWalkSound(GameState &state)
{
	sp<Sample> walkSfx = nullptr;
	if (agent->type->walkSfx.size() > 0)
	{
		walkSfx = agent->type->walkSfx[getWalkSoundIndex() % agent->type->walkSfx.size()];
	}
	else
	{
		auto t = tileObject->getOwningTile();
		if (t->walkSfx && t->walkSfx->size() > 0)
		{
			walkSfx = t->walkSfx->at(getWalkSoundIndex() % t->walkSfx->size());
		}
	}
	if (walkSfx)
	{
		playDistantSound(state, walkSfx);
	}
}

void BattleUnit::playDistantSound(GameState &state, sp<Sample> sfx, float gainMult)
{
	float distance = FLT_MAX;
	if (owner == state.current_battle->currentPlayer)
	{
		distance = 0.0f;
	}
	else
	{
		for (auto &u : state.current_battle->units)
		{
			if (u.second->owner != state.current_battle->currentPlayer || !u.second->isConscious())
			{
				continue;
			}
			distance = std::min(distance, glm::distance(u.second->position, position));
		}
	}
	if (distance < MAX_HEARING_DISTANCE)
	{

		fw().soundBackend->playSample(sfx, getPosition(),
		                              gainMult * (MAX_HEARING_DISTANCE - distance) /
		                                  MAX_HEARING_DISTANCE);
	}
}

// The original spreads the units' checks over its 18 ticks by unit number
void BattleUnit::initCryTimer(GameState &state)
{
	ticksUntillNextCry = randBoundsInclusive(state.rng, 1, CRY_CHECK_TICKS);
}

bool BattleUnit::getNewGoal(GameState &state)
{
	atGoal = true;
	launched = false;

	bool popped = false;
	bool acquired = false;
	popped = popFinishedMissions(state);
	if (retreated)
	{
		return false;
	}
	do
	{
		// Try to get new destination
		acquired = getNextDestination(state, goalPosition);
		// Pop finished missions if present
		popped = popFinishedMissions(state);
		if (retreated)
		{
			return false;
		}
	} while (popped && !acquired);
	if (acquired)
	{
		atGoal = false;
		startMoving(state);
	}
	else if (!hasMovementQueued())
	{
		setMovementState(MovementState::None);
	}
	return acquired;
}

Vec3<float> BattleUnit::getMuzzleLocation() const
{
	// Shots leave from the eye, shifted by the weapon held (doc/battle-vision-spec.md 6.1)
	return getEyeLocation();
}

Vec3<float> BattleUnit::getHeadLocation() const
{
	return position +
	       Vec3<float>{0.0f, 0.0f,
	                   ((float)agent->type->bodyType->muzzleZPosition.at(current_body_state) *
	                        (body_animation_ticks_remaining) +
	                    (float)agent->type->bodyType->muzzleZPosition.at(target_body_state) *
	                        (body_animation_ticks_total - body_animation_ticks_remaining)) /
	                       (float)body_animation_ticks_total / 40.0f};
}

Vec3<float> BattleUnit::getEyeLocation() const
{
	// The original's eye (`0x240C0`, doc/battle-vision-spec.md 2 and 6.1): 4/5 of the unit's
	// height in its stance above its position (on stairs and mid-step too), the point it is aimed
	// at; shifted by facing by the weapon in the right hand, or else in the left, and kept inside
	// the map
	Vec3<float> eye =
	    tileObject ? tileObject->getVoxelCentrePosition()
	               : position + Vec3<float>{0.0f, 0.0f,
	                                        (float)getEyeHeight(agent->type->bodyType->maxHeight,
	                                                            current_body_state) /
	                                            40.0f};
	sp<AEquipment> weapon = agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
	if (!weapon || weapon->type->eyeOffsets.size() != 8)
	{
		weapon = agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
	}
	if (!weapon || weapon->type->eyeOffsets.size() != 8 || !tileObject)
	{
		return eye;
	}
	static const std::map<Vec2<int>, int> facingIndex = {{{0, -1}, 0}, {{1, -1}, 1}, {{1, 0}, 2},
	                                                     {{1, 1}, 3},  {{0, 1}, 4},  {{-1, 1}, 5},
	                                                     {{-1, 0}, 6}, {{-1, -1}, 7}};
	auto f = facingIndex.find(facing);
	if (f == facingIndex.end())
	{
		return eye;
	}
	const auto &offset = weapon->type->eyeOffsets[f->second];
	const auto size = tileObject->map.size;
	eye.x = glm::clamp(eye.x + offset.x / 24.0f, 0.0f, size.x - 1.0f / 24.0f);
	eye.y = glm::clamp(eye.y + offset.y / 24.0f, 0.0f, size.y - 1.0f / 24.0f);
	eye.z = glm::clamp(eye.z + offset.z / 40.0f, 0.0f, size.z - 1.0f / 40.0f);
	return eye;
}

Vec3<float> BattleUnit::getThrownItemLocation() const
{
	return position +
	       Vec3<float>{0.0f, 0.0f,
	                   ((float)agent->type->bodyType->height.at(BodyState::Throwing) - 4.0f) /
	                       2.0f / 40.0f};
}

unsigned int BattleUnit::getDistanceTravelled() const
{
	return movement_ticks_passed / TICKS_PER_UNIT_TRAVELLED_BATTLEUNIT;
}

bool BattleUnit::shouldPlaySoundNow()
{
	if (current_body_state == BodyState::Jumping && target_body_state == BodyState::Jumping)
	{
		return false;
	}
	bool play = false;
	unsigned int sounds_to_play = getDistanceTravelled() / UNITS_TRAVELLED_PER_SOUND;
	if (sounds_to_play != movement_sounds_played)
	{
		unsigned int divisor =
		    (current_movement_state == MovementState::Running || agent->type->walkSfxOncePerTile)
		        ? UNITS_TRAVELLED_PER_SOUND_RUNNING_DIVISOR
		        : 1;
		play = ((sounds_to_play + divisor - 1) % divisor) == 0;
		movement_sounds_played = sounds_to_play;
	}
	return play;
}

bool BattleUnit::popFinishedMissions(GameState &state)
{
	bool popped = false;
	while (missions.size() > 0 && missions.front()->isFinished(state, *this))
	{
		LogWarning("Unit {0} mission \"{1}\" finished", id, missions.front()->getName());
		missions.pop_front();
		popped = true;
		// We may have retreated as a result of finished mission
		if (retreated)
		{
			return popped;
		}

		if (!missions.empty())
		{
			missions.front()->start(state, *this);
			continue;
		}
		else
		{
			LogWarning("No next unit mission, going idle");
			break;
		}
	}
	return popped;
}

bool BattleUnit::hasMovementQueued()
{
	for (auto &m : missions)
	{
		if (m->type == BattleUnitMission::Type::GotoLocation ||
		    m->type == BattleUnitMission::Type::Brainsuck)
		{
			return true;
		}
	}
	return false;
}

bool BattleUnit::getNextDestination(GameState &state, Vec3<float> &dest)
{
	if (missions.empty())
	{
		return false;
	}
	return missions.front()->getNextDestination(state, *this, dest);
}

bool BattleUnit::getNextFacing(GameState &state, Vec2<int> &dest)
{
	if (missions.empty())
	{
		return false;
	}
	return missions.front()->getNextFacing(state, *this, dest);
}

bool BattleUnit::getNextBodyState(GameState &state, BodyState &dest)
{
	if (missions.empty())
	{
		return false;
	}
	return missions.front()->getNextBodyState(state, *this, dest);
}

bool BattleUnit::addMission(GameState &state, BattleUnitMission::Type type)
{
	switch (type)
	{
		case BattleUnitMission::Type::RestartNextMission:
			return addMission(state, BattleUnitMission::restartNextMission(*this));
		case BattleUnitMission::Type::ReachGoal:
			return addMission(state, BattleUnitMission::reachGoal(*this));
		case BattleUnitMission::Type::AcquireTU:
			return addMission(state, BattleUnitMission::acquireTU(*this));
		case BattleUnitMission::Type::DropItem:
		case BattleUnitMission::Type::ThrowItem:
		case BattleUnitMission::Type::Snooze:
		case BattleUnitMission::Type::ChangeBodyState:
		case BattleUnitMission::Type::Turn:
		case BattleUnitMission::Type::Brainsuck:
		case BattleUnitMission::Type::Jump:
		case BattleUnitMission::Type::GotoLocation:
		case BattleUnitMission::Type::Teleport:
			LogError("Cannot add mission by type if it requires parameters");
			break;
	}
	return false;
}

bool BattleUnit::cancelMissions(GameState &state, bool forced)
{
	if (forced)
	{
		// Drop gear used by missions, remove headcrab
		std::list<sp<AEquipment>> equipToDrop;
		for (auto &m : missions)
		{
			if (m->item && m->item->ownerAgent)
			{
				equipToDrop.push_back(m->item);
			}
			if (m->targetUnit && m->type == BattleUnitMission::Type::Brainsuck)
			{
				m->targetUnit->brainSucker.clear();
			}
		}
		missions.clear();
		for (auto &e : equipToDrop)
		{
			addMission(state, BattleUnitMission::dropItem(*this, e));
		}
	}
	else
	{
		popFinishedMissions(state);
		if (retreated)
		{
			return false;
		}
		if (missions.empty())
		{
			return true;
		}

		// Figure out if we can cancel the mission in front
		bool letFinish = false;
		int facingDelta = 0;
		switch (missions.front()->type)
		{
			// Missions that cannot be cancelled
			case BattleUnitMission::Type::ThrowItem:
			case BattleUnitMission::Type::Brainsuck:
				return false;
			// Jump can only be cancelled if we have not jumped yet
			case BattleUnitMission::Type::Jump:
				return !missions.front()->jumped;
			// Drop Item can only be cancelled if item is in agent's inventory
			case BattleUnitMission::Type::DropItem:
				if (missions.front()->item && !missions.front()->item->ownerAgent)
				{
					return false;
				}
				break;
			// Missions that must be let finish
			case BattleUnitMission::Type::ChangeBodyState:
			case BattleUnitMission::Type::Turn:
			case BattleUnitMission::Type::GotoLocation:
			case BattleUnitMission::Type::ReachGoal:
				letFinish = true;
				break;
			// Missions that can be cancelled
			case BattleUnitMission::Type::Snooze:
			case BattleUnitMission::Type::Teleport:
			case BattleUnitMission::Type::RestartNextMission:
			case BattleUnitMission::Type::AcquireTU:
				break;
		}

		// Figure out what to do with the unfinished mission
		if (letFinish)
		{
			auto &m = missions.front();
			// If turning - downgrade to a turning mission
			if (facing != goalFacing)
			{
				m->type = BattleUnitMission::Type::Turn;
				m->targetFacing = goalFacing;
				if (m->costPaidUpFront > 0)
				{
					// Refund queued action, subtract turning cost
					agent->modified_stats.time_units += m->costPaidUpFront - 1;
				}
			}
			// If changing body - downgrade to a body state change mission
			else if (current_body_state != target_body_state)
			{
				m->type = BattleUnitMission::Type::ChangeBodyState;
				m->targetBodyState = target_body_state;
			}
			else
			{
				facingDelta = m->facingDelta;
				letFinish = false;
			}
		}

		// Cancel missions
		while (missions.size() > (letFinish ? 1 : 0))
		{
			agent->modified_stats.time_units += missions.back()->costPaidUpFront;
			missions.pop_back();
		}
		if (missions.empty() && !atGoal)
		{
			addMission(state, BattleUnitMission::reachGoal(*this, facingDelta));
		}
	}
	return true;
}

bool BattleUnit::setMission(GameState &state, BattleUnitMission *mission)
{
	// Check if mission was actually passed
	// We can receive nullptr here in case mission was impossible
	if (!mission)
	{
		return false;
	}

	// Special checks and actions based on mission type
	switch (mission->type)
	{
		case BattleUnitMission::Type::Jump:
		case BattleUnitMission::Type::Turn:
			stopAttacking();
			break;
		default:
			// Nothing to check for in other missions
			break;
	}

	if (!cancelMissions(state))
	{
		delete mission;
		return false;
	}

	// There is a mission remaining that wants to let it finish
	if (!missions.empty())
	{
		switch (mission->type)
		{
			// Brainsuck overwhelms everything
			case BattleUnitMission::Type::Brainsuck:
			{
				setMovementState(MovementState::None);
				setBodyState(state, BodyState::Standing);
				setFacing(state, goalFacing);
				missions.clear();
				break;
			}
			// Instant throw always cancels if agent can afford it
			case BattleUnitMission::Type::ThrowItem:
			{
				// FIXME: actually read the option
				if (!config().getBool("OpenApoc.NewFeature.NoInstantThrows") &&
				    canAfford(state, getThrowCost(), true))
				{
					setMovementState(MovementState::None);
					setBodyState(state, BodyState::Standing);
					setFacing(state, BattleUnitMission::getFacing(*this, mission->targetLocation));
					missions.clear();
				}
				break;
			}
			// Turning can be cancelled if our mission will require us to turn in a different dir
			// Also reachGoal can be cancelled by GotoLocation
			case BattleUnitMission::Type::Turn:
			case BattleUnitMission::Type::GotoLocation:
			case BattleUnitMission::Type::ReachGoal:
			{
				if (missions.front()->type == BattleUnitMission::Type::ReachGoal &&
				    mission->type == BattleUnitMission::Type::GotoLocation)
				{
					missions.clear();
				}
				else if (facing != goalFacing)
				{
					Vec2<int> nextFacing;
					bool haveNextFacing = true;
					switch (mission->type)
					{
						case BattleUnitMission::Type::Turn:
							nextFacing =
							    BattleUnitMission::getFacingStep(*this, mission->targetFacing);
							break;
						case BattleUnitMission::Type::GotoLocation:
							// We have to start it in order to see where we're going
							mission->start(state, *this);
							if (mission->currentPlannedPath.empty())
							{
								haveNextFacing = false;
								break;
							}
							nextFacing = BattleUnitMission::getFacingStep(
							    *this, BattleUnitMission::getFacing(
							               *this, mission->currentPlannedPath.front()));
							break;
						case BattleUnitMission::Type::ReachGoal:
							nextFacing = BattleUnitMission::getFacingStep(
							    *this, BattleUnitMission::getFacing(*this, position, goalPosition));
							break;
						default: // don't cry about unhandled case, compiler
							break;
					}
					// If we are turning towards something that will not be our next facing when we
					// try
					// to execute our mission then we're better off canceling it
					if (haveNextFacing && nextFacing != goalFacing)
					{
						setFacing(state, facing);
						missions.clear();
					}
				}
				break;
			}
			default:
				break;
		}
	}

	// Finally, add the mission
	return addMission(state, mission);
}

bool BattleUnit::addMission(GameState &state, BattleUnitMission *mission, bool toBack)
{
	if (toBack)
	{
		missions.emplace_back(mission);
		return true;
	}

	switch (mission->type)
	{
		// Reach goal can only be added if it can overwrite the mission
		case BattleUnitMission::Type::ReachGoal:
		{
			if (missions.size() > 0)
			{
				switch (missions.front()->type)
				{
					// Missions that prevent going to goal
					case BattleUnitMission::Type::Snooze:
					case BattleUnitMission::Type::Jump:
					case BattleUnitMission::Type::ThrowItem:
					case BattleUnitMission::Type::ChangeBodyState:
					case BattleUnitMission::Type::ReachGoal:
					case BattleUnitMission::Type::DropItem:
					case BattleUnitMission::Type::Teleport:
					case BattleUnitMission::Type::RestartNextMission:
					case BattleUnitMission::Type::Brainsuck:
					case BattleUnitMission::Type::GotoLocation:
					case BattleUnitMission::Type::Turn:
						delete mission;
						return false;
					// Missions that can be overwritten
					case BattleUnitMission::Type::AcquireTU:
						break;
				}
			}
			missions.emplace_front(mission);
			mission->start(state, *this);
			break;
		}
		// Missions that can be added to the back at any time
		case BattleUnitMission::Type::Turn:
		case BattleUnitMission::Type::ChangeBodyState:
		case BattleUnitMission::Type::ThrowItem:
		case BattleUnitMission::Type::GotoLocation:
		case BattleUnitMission::Type::Jump:
		case BattleUnitMission::Type::Teleport:
			missions.emplace_back(mission);
			// Missions added to back normally start only if they are the only mission in the queue
			// Teleport always starts immediately, even if the agent is waiting to finish something
			if (missions.size() == 1 || mission->type == BattleUnitMission::Type::Teleport)
			{
				mission->start(state, *this);
			}
			break;
		// Missions that can be added to the front at any time
		case BattleUnitMission::Type::Snooze:
		case BattleUnitMission::Type::AcquireTU:
		case BattleUnitMission::Type::RestartNextMission:
		case BattleUnitMission::Type::DropItem:
		case BattleUnitMission::Type::Brainsuck:
			missions.emplace_front(mission);
			mission->start(state, *this);
			break;
	}
	return !mission->cancelled;
}

void BattleUnit::completedMission()
{
	if (agent)
	{
		agent->incrementMissionCount();
	}
}

void BattleUnit::recordKill(const BattleUnit &victim)
{
	if (agent)
	{
		agent->incrementKillCount(std::max(0, victim.getValue()));
	}
}

} // namespace OpenApoc
