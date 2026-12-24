#pragma once

#include "game/state/battle/battle.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/vec.h"
#include <cstdint>

// The original's fire, smoke and gas model: doc/explosions-and-hazards-spec.md 3

namespace OpenApoc
{

class TileObjectBattleHazard;
class BattleMapPart;
class DamageType;
class HazardType;
class GameState;
class Image;

// One tile of the hazard map. Battle::hazards holds one of these for every tile whose hazard byte
// is not 0; they are what is saved and drawn.
class BattleHazard : public std::enable_shared_from_this<BattleHazard>
{
  public:
	// Hazard kinds, the top two bits of the original's byte (spec 3.1)
	static constexpr int KIND_SMOKE = 0;
	static constexpr int KIND_ALIEN_GAS = 1;
	static constexpr int KIND_FIRE = 2;
	static constexpr int KIND_STUN_GAS = 3;

	Vec3<float> getPosition() const { return this->position; }

	// Centre of the tile
	Vec3<float> position;
	StateRef<DamageType> damageType;
	StateRef<HazardType> hazardType;
	// Strength (smoke and gas, 1..63) or age (fire, 1..26)
	int power = 0;

	int getKind() const;
	// The hazard byte of this tile
	uint8_t getByte() const;
	// Fire intensity for fire, strength for the others
	int getIntensity() const;
	sp<Image> getFrame() const;
	void updateTileVisionBlock(GameState &state);

	// Turn-based flicker of the pictures (spec 3.7): -1 in real time, else the number of the
	// current flicker period. Display only, set by Battle::update.
	static int64_t flickerPeriod;

	BattleHazard() = default;
	~BattleHazard() = default;

	// Not serialized, set up when the hazard is added to the map
	sp<TileObjectBattleHazard> tileObject;
};

// The hazard map of the current battle (spec 3)
class BattleHazardMap
{
  public:
	// Fire intensity by age (spec 3.1)
	static int fireIntensity(int age);
	static int kind(uint8_t value) { return value >> 6; }
	static int strength(uint8_t value) { return value & 0x3F; }
	static uint8_t make(int kind, int strength);
	// Explosion and hazard kind of a damage type, -1 when it has none (spec 2.1)
	static int damageTypeKind(const StateRef<DamageType> &damageType);
	static StateRef<DamageType> kindDamageType(GameState &state, int kind);

	// Build the tile lookup; convert hazards of saves made before the original's model
	static void init(GameState &state);
	static uint8_t get(GameState &state, Vec3<int> pos);
	static void set(GameState &state, Vec3<int> pos, uint8_t value);
	// Smoke added by moving units, the entropy enzyme and debris: nothing on fire, else the
	// smoke there plus amount, at most 63
	static void addSmoke(GameState &state, Vec3<int> pos, int amount);

	// Real time: one original tick for every 4 OpenApoc ticks
	static void update(GameState &state, unsigned int ticks);
	// Run the hazard map for the given number of original ticks
	static void runTicks(GameState &state, int count, bool unitEffects);
	// Battle start on crash sites (spec 3.6)
	static void battleStart(GameState &state);

	// Spec 3.3; returns the new strength of the source tile
	static int spreadGas(GameState &state, Vec3<int> pos, int strength, int kind);
	// Spec 3.5
	static void spreadFire(GameState &state, Vec3<int> pos, int strength);
	// Spec 5, once every 36 ticks
	static void damageItemsInFire(GameState &state);

	// Map parts in the original's tile order: 0 ground, 1 left wall, 2 right wall, 3 feature.
	// Only parts that are alive and not falling count.
	static sp<BattleMapPart> getPart(GameState &state, Vec3<int> pos, int part);
	// Block of a part in a block column (0 physical, 1 gas, 2 fire, 3 psionic), 0 with no part
	static int partBlock(GameState &state, Vec3<int> pos, int part, int column);
	// Block column of an explosion or hazard kind (spec 1)
	static int blockColumn(int kind);

	// Block of the wall between two horizontally adjacent tiles, or of the ground crossed between
	// two vertically adjacent tiles, in a block column (0 physical, 1 gas, 2 fire, 3 psionic)
	static int wallBlock(GameState &state, Vec3<int> from, Vec3<int> to, int column);
	static int floorBlock(GameState &state, Vec3<int> from, Vec3<int> to, int column);

  private:
	static void updateRow(GameState &state, int y, int z);
	static void updateFire(GameState &state, Vec3<int> pos, uint8_t value);
};

} // namespace OpenApoc
