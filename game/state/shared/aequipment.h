#pragma once
#include "game/state/battle/battle.h"
#include "game/state/gametime.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/equipment.h"
#include "library/sp.h"
#include "library/vec.h"

namespace OpenApoc
{
// Items recharge their recharge rate of ammo every 4 seconds in real time; in turn-based play once
// a second of the 400 battle clock counts the original runs between rounds
static const unsigned TICKS_PER_RECHARGE = TICKS_PER_TURN;
static const unsigned TICKS_BETWEEN_ROUNDS = 400 * TICKS_MULTIPLIER;

// How many shots does an exploded payload fire (max)

class BattleItem;
class BattleScanner;
class BattleUnit;
class Organisation;
class Projectile;
class AEquipmentType;
enum class TriggerType;
enum class WeaponAimingMode;

class AEquipment : public std::enable_shared_from_this<AEquipment>, public Equipment
{
  public:
	AEquipment();
	~AEquipment() = default;

	StateRef<AEquipmentType> type;
	// Type of loaded ammunition
	StateRef<AEquipmentType> payloadType;
	StateRef<AEquipmentType> lastLoadedAmmoType;
	// Function to simplify getting payload for weapons and grenades
	StateRef<AEquipmentType> getPayloadType() const;

	Vec2<int> equippedPosition;
	EquipmentSlotType equippedSlotType = EquipmentSlotType::General;
	// Agent in who's inventory this item is located
	StateRef<Agent> ownerAgent;
	// Organization which brought this item to the battle
	StateRef<Organisation> ownerOrganisation;
	// Unit that threw or dropped the item last
	StateRef<BattleUnit> ownerUnit;

	// Ammunition for weapons, charge for items
	int ammo = 0;

	// Armor for armor, durability for other items (hidden)
	int armor = 0;

	// Explosives parameters

	// If set, will activate upon leaving agent inventory
	bool primed = false;
	// If set, will count down timer and go off when trigger condition is satisfied
	bool activated = false;
	// Delay until trigger is activated, in ticks
	unsigned int triggerDelay = 0;
	// Range for proximity, same scale as TUs (4 linear, 6 diagonal etc.)
	float triggerRange = 0.0f;
	// Type of trigger used
	TriggerType triggerType;

	void prime(bool onImpact = true, int triggerDelay = 0, float triggerRange = 0.0f);
	void explode(GameState &state);
	// What the item does when damage destroys it at the given place, in the original's way when
	// the PayloadExplosion option is on (doc/explosions-and-hazards-spec.md 5.1)
	void destroyedByDamage(GameState &state, Vec3<float> position);

	// Ticks until recharge rate is added to ammo for anything that recharges
	unsigned int recharge_ticks_accumulated = 0;

	// Weapon parameters

	// Weapon is ready to fire now
	bool readyToFire = false;
	// Ticks until weapon is ready to fire
	unsigned int weapon_fire_ticks_remaining = 0;
	// Aiming mode for the weapon
	WeaponAimingMode aimingMode;

	// In use, for medikit and motion scanner
	bool inUse = false;

	StateRef<BattleScanner> battleScanner;

	int getAccuracy(BodyState bodyState, MovementState movementState, WeaponAimingMode fireMode,
	                bool thrown = false);
	int getWeight() const;

	// Returned value assumes 100 max TU and must be scaled
	// The original's throw error, as an accuracy (doc/battle-rules-spec.md 4)
	int getThrowAccuracy(BodyState bodyState, MovementState movementState, float accuracy) const;
	int getFireCost(WeaponAimingMode fireMode);
	int getFireCost(WeaponAimingMode fireMode, int maxTU);
	bool isFiring() const { return weapon_fire_ticks_remaining > 0 || readyToFire; };
	bool canFire(GameState &state) const;
	bool canFire(GameState &state, Vec3<float> to) const;
	bool needsReload() const;
	void stopFiring();
	void startFiring(WeaponAimingMode fireMode, bool instant);

	// Support nullptr ammoItem for auto-reloading
	void loadAmmo(GameState &state, sp<AEquipment> ammoItem = nullptr);
	sp<AEquipment> unloadAmmo();

	// Can item be used (based on research by agent's owner)
	bool canBeUsed(GameState &state) const;

	void update(GameState &state, unsigned int ticks);
	void updateTB(GameState &state);
	void updateInner(GameState &state, unsigned int ticks);

	void fire(GameState &state, Vec3<float> targetPosition,
	          StateRef<BattleUnit> targetUnit = nullptr);
	void throwItem(GameState &state, Vec3<int> targetPosition, float velocityXY, float velocityZ,
	               bool launch = false);

	bool getVelocityForThrow(const TileMap &map, int strength, Vec3<float> startPos,
	                         Vec3<int> target, float &velocityXY, float &velocityZ) const;
	bool getVelocityForThrow(const BattleUnit &unit, Vec3<int> target, float &velocityXY,
	                         float &velocityZ) const;
	bool getVelocityForLaunch(const BattleUnit &unit, Vec3<int> target, float &velocityXY,
	                          float &velocityZ) const;
	bool getCanThrow(const TileMap &map, int strength, Vec3<float> startPos, Vec3<int> target);
	bool getCanThrow(const BattleUnit &unit, Vec3<int> target);
	// The original's throw power from strength and weight, before the distance conversion
	// (doc/battle-rules-spec.md 4)
	static int getThrowPower(int strength, int weight);
	// Range in tiles and highest rise in levels for a throw of the given power
	static int getThrowRange(int power);
	static int getThrowRise(int power);
	// This item's throw power in the given unit's hands
	int getThrowPower(const BattleUnit &unit) const;

	sp<Image> getEquipmentArmorImage() const override;
	sp<Image> getEquipmentImage() const override;
	Vec2<int> getEquipmentSlotSize() const override;

  private:
	static float getMaxThrowDistance(int weight, int strength, int heightDifference);
	static bool calculateNextVelocityForThrow(float distanceXY, float diffZ, float &velocityXY,
	                                          float &velocityZ);
	static bool getVelocityForThrowLaunch(const BattleUnit *unit, const TileMap &map, int strength,
	                                      int weight, Vec3<float> startPos, Vec3<int> target,
	                                      float &velocityXY, float &velocityZ, int throwPower = -1);

  public:
	// Following members are not serialized, but rather are set in initBattle method

	wp<BattleItem> ownerItem;
};
} // namespace OpenApoc
