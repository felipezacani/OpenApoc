#pragma once

#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/vec.h"
#include <set>

#define FALLING_ACCELERATION_ITEM 0.14285714f // 1/7th

namespace OpenApoc
{
class TileObjectShadow;
class TileObjectBattleItem;
class Collision;
class GameState;
class TileMap;
class Battle;
class BattleUnit;
class AEquipment;
class Image;
class Organisation;
class DamageType;

class BattleItem : public std::enable_shared_from_this<BattleItem>
{

  public:
	sp<AEquipment> item;

	Vec3<float> getPosition() const { return this->position; }

	Vec3<float> position;
	Vec3<float> velocity;
	// The sides one of whose units has seen it lying here; never cleared, as in the original
	// (`0x74790`, doc/battle-vision-spec.md 6.5)
	std::set<StateRef<Organisation>> seenBy;

	// Item can bounce once after being thrown
	bool bounced = false;

	bool falling = false;

	// Amount of ticks during which collision with owner agent is not checked
	unsigned int ownerInvulnerableTicks = 0;

	// Amount of ticks during which collision is not checked
	unsigned int collisionIgnoredTicks = 0;

	unsigned int ticksUntilCollapse = 0;

	// Ticks towards the next hatching roll of a Brainsucker pod
	unsigned int hatchTicksAccumulated = 0;
	// Ticks left before a proximity item a unit set off explodes, in both modes
	// (doc/alien-specials-spec.md section 4)
	unsigned int proximityFuseTicks = 0;
	// The nearest unit that moved within reach of a Boomeroid since its last hop, and its
	// distance in the original's map distance (30 is 15 tiles; doc/alien-specials-spec.md
	// section 4)
	StateRef<BattleUnit> boomeroidTarget;
	int boomeroidDistance = 30;

	StateRef<Organisation> owner;

	// Check if we are still supported, and collapse if not
	void tryCollapse();
	void collapse();

	// Returns true if sound and doodad were handled by it
	bool applyDamage(GameState &state, int power, StateRef<DamageType> damageType);

	void die(GameState &state, bool violently = true, bool scoreAsLost = true);
	// Destroyed by a blast, fire or a hit: removed, then what the item does when destroyed
	// (doc/explosions-and-hazards-spec.md 5.1)
	void destroyByDamage(GameState &state);

	void hopTo(GameState &state, Vec3<float> targetPosition);

	void update(GameState &state, unsigned int ticks);
	void updateTB(GameState &state);
	// A Brainsucker pod lying on the ground may hatch (doc/brainsucker-pod-spec.md)
	void updateHatching(GameState &state, unsigned int ticks);

	BattleItem() = default;
	~BattleItem() = default;

	void setPosition(const Vec3<float> &pos);

	Collision checkItemCollision(Vec3<float> previousPosition, Vec3<float> nextPosition);

	bool findSupport();
	void getSupport();

	// Following members are not serialized, but rather are set up in the initBattle method

	sp<Image> strategySprite;

	sp<TileObjectBattleItem> tileObject;
	sp<TileObjectShadow> shadowObject;
};
} // namespace OpenApoc
