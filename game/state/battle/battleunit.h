#pragma once
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include "game/state/battle/ai/unitai.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/gametime.h"
#include "game/state/rules/agenttype.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/vec.h"
#include <list>
#include <map>
#include <optional>
#include <vector>

// How many in-game ticks are required to travel one in-game unit for battleunits
#define TICKS_PER_UNIT_TRAVELLED_BATTLEUNIT 32
// How many in-game ticks are required to pass 1 animation frame
#define TICKS_PER_FRAME_UNIT 8
// Every this amount of units travelled, unit will emit an appropriate sound
#define UNITS_TRAVELLED_PER_SOUND 12
// If running, unit will only emit sound every this number of times it normally would
#define UNITS_TRAVELLED_PER_SOUND_RUNNING_DIVISOR 2
// Ticks between a unit's cry checks: the original's 18 ticks
#define CRY_CHECK_TICKS (18 * (int)TICKS_MULTIPLIER)
// This defines how fast a flying unit accelerates to full speed
#define FLYING_ACCELERATION_DIVISOR 2
// A bit faster than items
#define FALLING_ACCELERATION_UNIT 0.16666667f // 1/6th
// How far should unit spread information about seeing an enemy
#define DISTANCE_TO_RELAY_VISIBLE_ENEMY_INFORMATION 5
// How far does unit see, in tiles along an axis: the original's sight budget of 1200 at 48 a tile
// (doc/battle-vision-spec.md)
#define VIEW_DISTANCE 25
#define SIGHT_BUDGET 1200
#define SIGHT_BUDGET_PSIMORPH 1800
#define SIGHT_COST_CLOAKED 600
// Base movement ticks consumption rate, this allows us to divide by 2,3,4,5,6,8,9,10,12,15,18,20..
#define BASE_MOVETICKS_CONSUMPTION_RATE 360
// Movement cost in TUs for walking movement to adjacent (non-diagonal) tile
#define STANDARD_MOVE_TU_COST 4

namespace OpenApoc
{

static const unsigned TICKS_REGEN_PER_TURN = TICKS_PER_TURN * 3;
// A psionic link acts every 19 original ticks (doc/morale-spec.md section 5)
static const unsigned TICKS_PER_PSI_CHECK = 76;
// FIXME: Seems to correspond to vanilla behavior, but ensure it's right
// Bleeding: every 100 original ticks (doc/wounds-spec.md section 1)
static const unsigned TICKS_PER_WOUND_EFFECT = 400;
// A medikit heals a wound every 150 original ticks (doc/wounds-spec.md section 2)
static const unsigned TICKS_PER_MEDIKIT_HEAL = 600;
// The original simulates 400 of its ticks between turn-based rounds (doc/wounds-spec.md section 1)
static const unsigned TICKS_SIMULATED_PER_TB_ROUND = 1600;
// Entropy acts every 6 original ticks (doc/entropy-spec.md section 2)
static const unsigned TICKS_PER_ENZYME_EFFECT = 24;
static const unsigned TICKS_PER_FIRE_EFFECT = TICKS_PER_SECOND;
// Real-time morale check: every 100 original ticks (doc/morale-spec.md section 3.1)
static const unsigned LOWMORALE_CHECK_INTERVAL = 400;
// How frequently unit tracks its target
static const unsigned LOS_CHECK_INTERVAL_TRACKING = TICKS_PER_SECOND / 4;
// How many ticks to skip after weapon that was ready to fire could not fire
static const unsigned WEAPON_MISFIRE_DELAY_TICKS = TICKS_PER_SECOND / 16;
// How many times to wait for MIA target to come back before giving up
static const unsigned TIMES_TO_WAIT_FOR_MIA_TARGET =
    2 * TICKS_PER_SECOND / LOS_CHECK_INTERVAL_TRACKING;
// How many ticks are required to brainsuck a unit: the original's 70 ticks, about 1.94 seconds
// (doc/brainsucker-attack-spec.md section 4)
static const unsigned TICKS_TO_BRAINSUCK = 70 * TICKS_MULTIPLIER;
// Chance out of 100 to be brainsucked, less half the helmet's armour (spec section 5.1)
static const int BRAINSUCK_CHANCE = 80;
static const unsigned TICKS_SUPPRESS_SPOTTED_MESSAGES = TICKS_PER_TURN;
// As per Yataka Shimaoka on forums, cloaking effect returns after 2 seconds of inaction
static const unsigned CLOAK_TICKS_REQUIRED_UNIT = TICKS_PER_SECOND * 2;

class TileObjectBattleUnit;
class TileObjectShadow;
class Battle;
class DamageType;
class BattleMapPartType;
class AIDecision;
class AIAction;
class AIMovement;
enum class GameEventType;
enum class DamageSource;
class Agent;

enum class MovementMode
{
	Running,
	Walking,
	Prone
};
enum class KneelingMode
{
	None,
	Kneeling
};

enum class WeaponAimingMode
{
	Aimed = 1,
	Snap = 2,
	Auto = 4
};

enum class ReserveShotMode
{
	Aimed = 1,
	Snap = 2,
	Auto = 4,
	None = 0
};

// Unit's general type, used in pathfinding
enum class BattleUnitType
{
	SmallWalker,
	SmallFlyer,
	LargeWalker,
	LargeFlyer
};

// Enum for tracking unit's weapon state
enum class WeaponStatus
{
	NotFiring,
	FiringLeftHand,
	FiringRightHand,
	FiringBothHands
};

enum class PsiStatus
{
	NotEngaged,
	Control,
	Panic,
	Stun,
	Probe
};

enum class MoraleState
{
	Normal,
	PanicFreeze,
	PanicRun,
	Berserk,
	// The original's state 1: runs no orders and stays (doc/morale-spec.md section 4)
	Panic
};

class BattleUnitExperience
{
  public:
	BattleUnitExperience() = default;
	// Accuracy experience: the original's +0x8C, capped at 40 when the battle ends
	int accuracyHits = 0;
	// Reaction experience: the original's +0x6E, one per weapon hand for each new automatic
	// target (doc/combat-experience-spec.md)
	int reactionHits = 0;
	int staminaSpent = 0;
	int killScore = 0;
};

static const std::list<BattleUnitType> BattleUnitTypeList = {
    BattleUnitType::LargeFlyer, BattleUnitType::LargeWalker, BattleUnitType::SmallFlyer,
    BattleUnitType::SmallWalker};

// Get cost of psi attack or upkeep
static int getPsiCost(PsiStatus status, bool attack = true);
// Get chance of psi attack going through psi defence
static int getPsiAttackChance(int psiAttack, int psiDefense, PsiStatus status, bool attack = true);

class BattleUnit : public StateObject<BattleUnit>, public std::enable_shared_from_this<BattleUnit>
{
  public:
	// [Enums]

	enum class BehaviorMode
	{
		Aggressive,
		Normal,
		Evasive
	};
	enum class FirePermissionMode
	{
		AtWill,
		CeaseFire
	};
	// Enum for tracking unit's targeting mode
	enum class TargetingMode
	{
		NoTarget,
		Unit,
		TileCenter,
		TileGround
	};

	// [Properties]

	UString id;

	// Unit ownership

	StateRef<Agent> agent;
	StateRef<Organisation> owner;

	// Squad

	// Squad number, -1 = not assigned to any squad
	int squadNumber = 0;
	// Squad position, has no meaning if not in squad
	unsigned int squadPosition = 0;

	// Attacking and turning to hostiles

	WeaponStatus weaponStatus = WeaponStatus::NotFiring;
	// What are we targeting - unit or tile
	TargetingMode targetingMode = TargetingMode::NoTarget;
	// Tile we're targeting right now (or tile with unit we're targeting, if targeting unit)
	Vec3<int> targetTile;
	// How many times we checked and target we are ready to fire on was MIA
	unsigned int timesTargetMIA = 0;
	// Unit we're targeting right now
	StateRef<BattleUnit> targetUnit;
	// Unit we're ordered to focus on (in real time)
	StateRef<BattleUnit> focusUnit;
	// Units focusing this unit
	std::list<StateRef<BattleUnit>> focusedByUnits;
	// Ticks until we check if target is still valid, turn to it etc.
	unsigned int ticksUntillNextTargetCheck = 0;
	// The fire timers of the two hands (the original's +0x250 right, +0x252 left), in ticks. They
	// run down all the time and a hand can fire only at 0 (doc/aim-and-cap-spec.md A.1)
	unsigned int fireTicksRight = 0;
	unsigned int fireTicksLeft = 0;
	// The engine's automatic target (+0x258): the last unit its target choice gave the unit
	StateRef<BattleUnit> autoTarget;
	// An attack order that fires once is pending (+0x28E, +0x29E); it fires even in "no shot"
	bool shotOrdered = false;

	// Psi

	PsiStatus psiStatus = PsiStatus::NotEngaged;
	// Unit in process of being psi attacked by this
	StateRef<BattleUnit> psiTarget;
	// Item used for psi attack
	StateRef<AEquipmentType> psiItem;
	// Ticks accumulated towards next psi check
	unsigned int ticksAccumulatedToNextPsiCheck = 0;
	// Map of units and attacks in progress against this unit
	std::map<UString, PsiStatus> psiAttackers;

	// Brainsucking

	StateRef<BattleUnit> brainSucker;
	// Taken over by a brainsucker once: never a victim again (doc/brainsucker-attack-spec.md 1)
	bool brainsucked = false;
	// Whether this unit may be a brainsucker's victim (spec section 1): a host type, alive,
	// conscious, hostile to the brainsucker, never taken before and without one on it
	bool canBeBrainsuckedBy(const BattleUnit &sucker) const;

	// Stats

	// Accumulated xp points for each stat
	BattleUnitExperience experience;
	// Points earned for kills
	int combatRating = 0;
	// Fatal wounds for each body part
	std::map<BodyPart, int> fatalWounds;
	// Which body part the right hand's medikit heals
	BodyPart healingBodyPart = BodyPart::Body;
	// Is using a medikit in the right hand
	bool isHealing = false;
	// Ticks until the right hand's medikit heals a wound
	unsigned int healingTicksRemaining = 0;
	// The same for the left hand (doc/wounds-spec.md section 2)
	BodyPart healingBodyPartLeft = BodyPart::Body;
	bool isHealingLeft = false;
	unsigned int healingTicksRemainingLeft = 0;
	// Ticks towards next wound damage
	unsigned int woundTicksAccumulated = 0;
	// Ticks towards next regeneration of stats (psi, stamina, stun)
	unsigned int regenTicksAccumulated = 0;
	// Ticks towards the next stamina period, in both modes (doc/battle-rules-spec.md 6)
	unsigned int staminaTicksAccumulated = 0;
	// Fired since the last stamina period: costs stamina when moving
	bool exertion = false;
	// Stun damage acquired
	int stunDamage = 0;
	// Ticks accumulated towards next enzyme hit
	unsigned int enzymeDebuffTicksAccumulated = 0;
	// Enzyme debuff intensity remaining
	int enzymeDebuffIntensity = 0;
	// Natural armour eaten by Entropy, per body part (doc/entropy-spec.md section 2)
	std::map<BodyPart, int> naturalArmorLoss;
	// Burning counter and who set it (doc/explosions-and-hazards-spec.md 4.1)
	int burning = 0;
	StateRef<BattleUnit> burningAttacker;
	// State of unit's morale
	MoraleState moraleState = MoraleState::Normal;
	// How much time unit has to spend in low morale state
	unsigned int moraleStateTicksRemaining = 0;
	// Ticks accumulated towards next morale check
	unsigned int moraleTicksAccumulated = 0;
	// Settings saved on entering a low morale state, given back when it ends
	// (doc/morale-spec.md section 4)
	BehaviorMode moraleSavedBehavior = BehaviorMode::Normal;
	WeaponAimingMode moraleSavedAimingMode = WeaponAimingMode::Snap;
	FirePermissionMode moraleSavedFirePermission = FirePermissionMode::AtWill;
	MovementMode moraleSavedMovementMode = MovementMode::Walking;
	// Turn-based: the state's action for this turn is still to come (doc/morale-spec.md 4.2)
	bool moraleActionPending = false;
	// The original's engine positioning (doc/battle-behaviour-spec.md 4): the cover tile (z -1:
	// none), the positioning steps left holding it, where a cautious unit goes on to afterwards
	// and when the next step is due
	Vec3<int> coverTarget = {-1, -1, -1};
	int coverTimer = 0;
	Vec3<int> coverResume = {-1, -1, -1};
	uint64_t coverStepTicks = 0;
	// A turn-based reaction move runs at the reaction's pace; the unit's own is given back after
	bool reactionPaceSaved = false;
	MovementMode reactionSavedPace = MovementMode::Walking;
	// Where a frozen unit was going; it goes on there when it recovers
	bool moraleHasGoal = false;
	Vec3<int> moraleGoal = {0, 0, 0};
	// TU at turn start (used to calculate percentage of TU)
	int initialTU = 0;
	// TU to reserve for shot
	int reserveShotCost = 0;
	// Stealth, increases each turn, set to 0 when taking action or no stealth in hand
	// Unit is cloaked when this is >= CLOAK_TICKS_REQUIRED_UNIT: set at once while a cloaking
	// field is in hand (doc/battle-rules-spec.md 11)
	unsigned int cloakTicksAccumulated = 0;
	// Ticks until sound is emitted
	int ticksUntillNextCry = 0;

	// User set modes

	BehaviorMode behavior_mode = BehaviorMode::Normal;
	WeaponAimingMode fire_aiming_mode = WeaponAimingMode::Snap;
	FirePermissionMode fire_permission_mode = FirePermissionMode::AtWill;
	MovementMode movement_mode = MovementMode::Walking;
	KneelingMode kneeling_mode = KneelingMode::None;
	ReserveShotMode reserve_shot_mode = ReserveShotMode::None;
	KneelingMode reserve_kneel_mode = KneelingMode::None;
	// The "TUs reserved for ..." message was shown this turn
	bool reserveMessageShown = false;

	// Body

	// Time, in game ticks, until body animation is finished
	unsigned int body_animation_ticks_remaining = 0;
	// Required for transition of derived params, like muzzle location
	unsigned int body_animation_ticks_total = 0;
	// Animations ticks for static body state (no body state change is in progress)
	unsigned int body_animation_ticks_static = 0;
	BodyState current_body_state = BodyState::Standing;
	BodyState target_body_state = BodyState::Standing;

	// Hands

	// Time, in game ticks, until hands animation is finished
	unsigned int hand_animation_ticks_remaining = 0;
	// Time, in game ticks, until unit will lower it's weapon
	unsigned int residual_aiming_ticks_remaining = 0;
	// Time, in game ticks, until firing animation is finished
	unsigned int firing_animation_ticks_remaining = 0;
	HandState current_hand_state = HandState::AtEase;
	HandState target_hand_state = HandState::AtEase;

	// Movement

	// Distance, in movement ticks, spent since starting to move
	unsigned int movement_ticks_passed = 0;
	// Movement sounds played
	unsigned int movement_sounds_played = 0;
	MovementState current_movement_state = MovementState::None;
	Vec3<float> position;
	Vec3<float> goalPosition;
	bool atGoal = false;
	bool usingLift = false;
	// Value 0 - 100, Simulates slow takeoff, when starting to use flight this slowly rises to 1
	unsigned int flyingSpeedModifier = 0;
	// Freefalling
	bool falling = false;
	// Height a fall started from, for fall damage (doc/battle-rules-spec.md 8)
	float fallStartZ = 0.0f;
	// Launched (will check launch goal if falling, will travel by parabola if moving)
	bool launched = false;
	// Goal we launched for, after reaching this will set xy velocity to 0
	Vec3<float> launchGoal;
	// Bounced after falling
	bool bounced = false;
	// Ticks to ignore collision when launching
	unsigned int collisionIgnoredTicks = 0;
	// Current falling/jumping speed
	Vec3<float> velocity;
	// Movement counter for TB motion scanner
	unsigned int tilesMoved = 0;

	// Turning

	// Time, in game ticks, until unit can turn by 1/8th of a circle
	unsigned int turning_animation_ticks_remaining = 0;
	Vec2<int> facing;
	Vec2<int> goalFacing;

	// Missions

	// Mission list
	std::list<up<BattleUnitMission>> missions;

	// Vision

	// Item shown in unit's hands
	// Units without inventory never show items in hands
	StateRef<AEquipmentType> displayedItem;
	// Visible units from other orgs
	std::set<StateRef<BattleUnit>> visibleUnits;
	// Visible units that are hostile to us
	std::set<StateRef<BattleUnit>> visibleEnemies;

	// Miscellaneous

	// Unit successfully retreated from combat
	bool retreated = false;

	// Unit died and corpse was destroyed in an explosion
	bool destroyed = false;

	// If unit is asked to give way, this list will be filled with facings
	// in order of priority that should be tried by it
	std::list<Vec2<int>> giveWayRequestData;

	// AI list
	AIBlockUnit aiList;

	// [Methods]

	// Misc methods

	// Called before unit is added to the map itself
	void init(GameState &state);
	// Clears all possible cases of circular refs
	void destroy() override;
	// Reload weapons before the battle begins
	void reloadWeapons(GameState &state);

	// Squad

	// Remove unit from squad in battle's forces
	void removeFromSquad(Battle &b);
	// Assign unit to squad (optionally specify squad number and position)
	bool assignToSquad(Battle &b, int squadNumber = -1, int squadPosition = -1);

	// Fatal wounds

	// Whether unit is fatally wounded
	bool isFatallyWounded();
	// Add fatal wound to a body part
	void addFatalWound(BodyPart fatalWoundPart);

	// Attacking and turning to hostiles

	// Get full cost of attacking (including turn and pose change)
	int getAttackCost(GameState &state, AEquipment &item, Vec3<int> tile);
	// Set unit's focus (RT)
	void setFocus(GameState &state, StateRef<BattleUnit> unit);
	// Start attacking a unit
	bool startAttacking(GameState &state, StateRef<BattleUnit> unit,
	                    WeaponStatus status = WeaponStatus::FiringBothHands);
	// Start attacking a tile
	bool startAttacking(GameState &state, Vec3<int> tile,
	                    WeaponStatus status = WeaponStatus::FiringBothHands, bool atGround = false);
	// An attack order (the original's commands 6 and 12): primes the fire timers in real time
	// when the weapon is down, and fires once even in "no shot" (doc/aim-and-cap-spec.md A.1.6,
	// A.3)
	bool orderAttack(GameState &state, StateRef<BattleUnit> unit,
	                 WeaponStatus status = WeaponStatus::FiringBothHands);
	bool orderAttack(GameState &state, Vec3<int> tile,
	                 WeaponStatus status = WeaponStatus::FiringBothHands, bool atGround = false);
	// Cease attacking
	void stopAttacking();
	// The fire mode the shots use: "no shot" (cease fire) fires one-shot orders as snap shots
	WeaponAimingMode getFireMode() const;
	// A hand's fire timer
	unsigned int &fireTicks(EquipmentSlotType hand);
	// The engine's target choice gave the unit this target, or none; a new one delays the hands
	// (doc/aim-and-cap-spec.md A.1.7) and is reaction experience (doc/combat-experience-spec.md)
	void setAutoTarget(GameState &state, sp<BattleUnit> target);
	// Returns which hands can be used for an attack (or none if attack cannot be made)
	// Checks whether target unit is in range, and clear LOF exists to it
	WeaponStatus canAttackUnit(GameState &state, sp<BattleUnit> unit);
	// Returns whether unit can be attacked by one of the two supplied weapons
	// Checks whether target unit is in range, and clear LOF exists to it
	WeaponStatus canAttackUnit(GameState &state, sp<BattleUnit> unit, sp<AEquipment> rightHand,
	                           sp<AEquipment> leftHand = nullptr);
	// Clear LOF: the first thing met on the line from the muzzle to the target's eye is the
	// target (or a unit of its side overlapping it), as in the original
	// Clear LOS (OpenApoc's sight-only variant): no map part in between
	bool hasLineToUnit(const sp<BattleUnit> unit, bool useLOS = false) const;
	// Clear LOF: no map part and no unit in between, except targetUnit (or a unit of its side
	// overlapping it), as in the original
	// Clear LOS (OpenApoc's sight-only variant): no map part in between
	bool hasLineToPosition(Vec3<float> targetPosition, bool useLOS = false,
	                       const sp<BattleUnit> targetUnit = nullptr) const;

	// Psi
	// Get chance of psi attack to succeed
	int getPsiChanceForEquipment(StateRef<BattleUnit> target, PsiStatus status,
	                             StateRef<AEquipmentType> item);
	// Starts attacking target, returns if attack successful
	bool startAttackPsi(GameState &state, StateRef<BattleUnit> target, PsiStatus status,
	                    StateRef<AEquipmentType> item);
	// Stop / break psi attack
	void stopAttackPsi(GameState &state);
	// Applies psi attack effects to this unit, returns false if attack must be terminated because
	// of some failure
	void applyPsiAttack(GameState &state, BattleUnit &attacker, PsiStatus status,
	                    StateRef<AEquipmentType> item, bool impact);
	// Change unit's owner (mind control)
	// False when the new side has no room in its squads (only when the side changes)
	bool changeOwner(GameState &state, StateRef<Organisation> newOwner);

	// Items

	// Attempts to use item, returns if success
	bool useItem(GameState &state, sp<AEquipment> item);
	// Turn-based: switching an item on in one hand while a loaded weapon fires from the other
	// stops that weapon (doc/battle-rules-spec.md 11)
	void switchOffOtherHand(GameState &state, const AEquipment &item);
	// Use medikit on bodypart
	// The unit's shield points: the sum of its usable disruptor shields' charges
	int getShieldPoints(GameState &state) const;
	// Take damage off the shields in order, destroying drained ones
	void drainShields(GameState &state, int damage);
	// Once a second: +1 to the first shield that is not full (doc/damage-spec.md, "Shield")
	void rechargeShields(GameState &state);
	// Heal a body part with the medikit in the right or left hand
	bool useMedikit(GameState &state, BodyPart part, bool right = true);
	// Is either hand's medikit healing this body part (any part if none is given)
	bool isHealingPart(std::optional<BodyPart> part = std::nullopt) const;
	// Use brainsucker ability
	bool useBrainsucker(GameState &state);
	// Use unit spawner (suicide)
	bool useSpawner(GameState &state, const AEquipmentType &item);

	// Body

	// Get body animation frame to be drawn
	unsigned int getBodyAnimationFrame() const;
	// Set unit's body state
	void setBodyState(GameState &state, BodyState bodyState);
	// Begin unit's body change towards target body state
	void beginBodyStateChange(GameState &state, BodyState bodyState);

	// Hands

	// Get hand animation frame to be drawn
	unsigned int getHandAnimationFrame() const;
	// Set unit's hand state
	void setHandState(HandState state);
	// Begin unit's hand state change towards target state
	void beginHandStateChange(HandState state);
	// Whether unit is allowed to change handState to target state
	bool canHandStateChange(HandState state);

	// Movement

	// Set unit's movement state
	void setMovementState(MovementState state);
	// Get distance that unit has travelled (used in drawing and footstep sounds)
	unsigned int getDistanceTravelled() const;

	// User set modes

	// Set unit preferred movement mode
	void setMovementMode(MovementMode mode);
	// Set unit preferred kneeling mode
	void setKneelingMode(KneelingMode mode);
	// Set unit preferred weapon aiming mode
	void setWeaponAimingMode(WeaponAimingMode mode);
	// Set unit fire permission mode
	void setFirePermissionMode(FirePermissionMode mode);
	// Set unit behavior mode
	void setBehaviorMode(BehaviorMode mode);
	// Set unit's reserve TU for fire mode
	void setReserveShotMode(GameState &state, ReserveShotMode mode);
	// Where a shot at a tile aims (doc/battle-rules-spec.md 5)
	Vec3<float> getTileAimPosition(Vec3<int> tile) const;
	static Vec3<float> getTileAimPosition(Vec3<int> tile, sp<BattleMapPartType> ground,
	                                      sp<BattleMapPartType> feature);
	// TUs the reserves hold back (doc/battle-rules-spec.md 3.4)
	int getReserveCost(GameState &state, bool ignoreKneelReserve, bool ignoreShootReserve) const;
	// After a charge failed: the reserve message and fire mode (doc/battle-rules-spec.md 3.5)
	void notifyReserve(GameState &state, bool ignoreKneelReserve, bool ignoreShootReserve);
	// Set unit's reserve TU for kneeling mode
	void setReserveKneelMode(KneelingMode mode);

	// Sound

	// Should the unit play walk step sound now
	bool shouldPlaySoundNow();
	// Current sound index for the unit
	unsigned int getWalkSoundIndex();
	// Play walking sound
	void playWalkSound(GameState &state);
	// Play sound adjusting gain by distance to closest player unit
	void playDistantSound(GameState &state, sp<Sample> sfx, float gainMult = 1.0f);
	// Init the delay before the unit's first cry check in combat
	void initCryTimer(GameState &state);

	// Movement and position

	// Set unit's goal to unit's position
	void resetGoal();
	// Get new goal for unit position, returns true if goal acquired
	bool getNewGoal(GameState &state);
	// Updates to do when unit reached goal
	void onReachGoal(GameState &state);
	// Calculate velocity for jumping (manually) towards target,
	// returning fastest allowed velocity that makes unit drop on top of the tile.
	// Returns true if successful, false if not
	// For explanation how it works look @ AEquipment::calculateNextVelocityForThrow
	bool calculateVelocityForLaunch(float distanceXY, float diffZ, float &velocityXY,
	                                float &velocityZ, float initialXY = 0.5f);
	// Calculates velocity for jumping (during movement, auto-jump over tile gap)
	// For explanation how it works look @ AEquipment::calculateNextVelocityForThrow
	void calculateVelocityForJump(float distanceXY, float diffZ, float &velocityXY,
	                              float &velocityZ, bool diagonAlley);
	// Returns whether unit can launch towards target position
	bool canLaunch(Vec3<float> targetPosition);
	// Returns whether unit can launch, and calculates all vectors and velocities if yes
	bool canLaunch(Vec3<float> targetPosition, Vec3<float> &targetVectorXY, float &velocityXY,
	               float &velocityZ);
	// Launch unit towards target position
	void launch(GameState &state, Vec3<float> targetPosition,
	            BodyState bodyState = BodyState::Standing);
	// Returns whether the unit may step off its ledge into the adjacent tile column "target",
	// filling "landing" with the resting position it would come down on
	bool canJumpDown(Vec3<int> target, Vec3<float> &landing);
	// Step off the ledge towards "landing" at a constant horizontal speed, gravity does the rest
	void jumpDown(GameState &state, Vec3<float> landing, BodyState bodyState);
	// Start unit's falling routine
	void startFalling(GameState &state);
	// The original's fall damage for a drop of the given number of levels, 0 if none
	static int getFallDamage(float levels);
	// The original's sight distance for a difference in tiles: 24 units a tile across, 40 a level
	// up, an octagonal measure with diagonals and levels costing more (doc/battle-vision-spec.md)
	static int getSightDistance(Vec3<int> diff);
	// The same measure for a difference already in fine units (24 a tile, 40 a level)
	static int getSightDistanceFine(Vec3<int> fineDiff);
	// The original's direction from one point to another in sixteenths of a turn, clockwise from
	// -y, for a difference in fine units
	static int getDirectionSector(int dx, int dy);
	// Whether a unit facing this way has the point in its view cone: within three sixteenths of
	// its facing either way (doc/battle-vision-spec.md 2)
	static bool isInViewCone(Vec2<int> facing, Vec3<float> from, Vec3<float> to);
	// The original's eye height in 40ths of a level: 4/5 of the unit's height in its stance
	static int getEyeHeight(int fullHeight, BodyState bodyState);
	// The original's height of a unit in its stance in 40ths of a level
	static int getStanceHeight(int fullHeight, BodyState bodyState);
	// The sight budget left to see a unit once its distance is spent, below 0 if it is too far
	static int getSightBudgetLeft(const BattleUnit &target, Vec3<int> diff);
	// Make unit move
	void startMoving(GameState &state);
	// Set unit's position
	void setPosition(GameState &state, const Vec3<float> &pos, bool goal = false);
	// Get unit's velocity (for purpose of leading the unit
	Vec3<float> getVelocity() const;

	// Turning

	// Set unit's facing
	void setFacing(GameState &state, Vec2<int> newFacing);
	// Begin turning unit towards new facing
	void beginTurning(GameState &state, Vec2<int> newFacing);

	// Missions

	// Pops all finished missions, returns true if popped
	bool popFinishedMissions(GameState &state);
	// Returns whether unit has a mission queued that will make it move
	bool hasMovementQueued();
	// Gets next destination from current mission, returns true if got one
	bool getNextDestination(GameState &state, Vec3<float> &dest);
	// Gets next facing from current mission, returns true if got one
	bool getNextFacing(GameState &state, Vec2<int> &dest);
	// Gets next body state from current mission, returns true if got one
	bool getNextBodyState(GameState &state, BodyState &dest);
	// Add mission, if possible to the front, otherwise to the back
	// (or, if toBack = true, then always to the back)
	// Returns true if succeeded in adding
	bool addMission(GameState &state, BattleUnitMission *mission, bool toBack = false);
	// Add parameterless mission by type, if possible to front, otherwise to the back
	// Returns true if succeeded in adding
	bool addMission(GameState &state, BattleUnitMission::Type type);
	// Attempt to cancel all unit missions, returns true if successful
	bool cancelMissions(GameState &state, bool forced = false);
	// Attempt to give unit a new mission, replacing all others, returns true if successful
	bool setMission(GameState &state, BattleUnitMission *mission);

	// TB / TU functions

	// Refresh unit's reserve cost
	void refreshReserveCost(GameState &state);
	// Returns whether unit can afford action
	bool canAfford(GameState &state, int cost, bool ignoreKneelReserve = false,
	               bool ignoreShootReserve = false) const;
	// Returns if unit did spend (false if insufficient TUs)
	bool spendTU(GameState &state, int cost, bool ignoreKneelReserve = false,
	             bool ignoreShootReserve = false, bool allowInterrupt = false);
	// Spend all remaining TUs for the unit
	void spendRemainingTU(GameState &state, bool allowInterrupt = false);
	// In turn-based play, whether the unit can afford an action; if not, the reserve message and
	// the original's "Not enough TU's - ..." text followed by the cost
	// (doc/battle-rules-spec.md 3.7)
	bool checkActionTU(GameState &state, int cost, const UString &text);
	// A psi attack as ordered: 10% of the turn's TUs per attempt in turn-based play, then the
	// attack (doc/battle-rules-spec.md 3.7)
	bool orderPsiAttack(GameState &state, StateRef<BattleUnit> target, PsiStatus status,
	                    StateRef<AEquipmentType> item);
	// Do routine that must be done at unit's turn start
	// Called after updateTB was called
	void beginTurn(GameState &state);

	// TU costs

	// A cost in quarter percent of the turn's TUs, at least 1
	int getPercentageCost(int quarterPercent) const;
	// Get cost to pick up item from ground
	int getPickupCost() const;
	// Get cost to throw item
	int getThrowCost() const;
	// Get cost to use medikit
	int getMedikitCost() const;
	// Get cost to use motion scanner
	int getMotionScannerCost() const;
	// Get cost to use teleporter
	int getTeleporterCost() const;
	// Get cost of a psi attempt
	int getPsiAttemptCost() const;
	// Teleporter charge a jump to the target uses: its distance in tiles
	int getTeleporterCharge(Vec3<int> target) const;
	// Get cost to turn 1 frame
	int getTurnCost() const;
	// Get cost to change body state
	int getBodyStateChangeCost(BodyState from, BodyState to) const;

	// AI execution

	// Execute group decision made by AI
	static void executeGroupAIDecision(GameState &state, AIDecision &decision,
	                                   std::list<StateRef<BattleUnit>> &units);
	// Execute decision
	void executeAIDecision(GameState &state, AIDecision &decision);
	// Execute action
	void executeAIAction(GameState &state, AIAction &action);
	// Execute movement
	void executeAIMovement(GameState &state, AIMovement &movement);

	// Notifications

	// Called to notify unit he's under fire
	void notifyUnderFire(GameState &state, Vec3<int> position, bool visible);
	// Called to notify unit he's hit
	void notifyHit(Vec3<int> position);

	// Experience

	// Process unit experience into stat increases
	void processExperience(GameState &state);
	// Accuracy experience for a projectile that hit the unit it was fired at
	static int getAccuracyExperience(const Projectile &projectile);

	// Unit state queries

	// Returns true if the unit is dead
	bool isDead() const;
	// Returns true if the unit is unconscious and not dead
	bool isUnconscious() const;
	// Return true if the unit is conscious
	// and not currently in the dropped state (current and target)
	bool isConscious() const;
	// What the unit is worth as a kill or a loss: its type's value, 2 more per rank
	// (doc/battle-end-spec.md section 9)
	int getValue() const;
	// So we can stop going ->isLarge() all the time
	bool isLarge() const { return agent->type->bodyType->large; }
	// Whether unit is static - not moving, not falling, not changing body state
	bool isStatic() const;
	// Whether unit is busy - with aiming or firing or otherwise involved
	bool isBusy() const;
	// Whether unit is firing its weapon (or aiming in preparation of firing)
	bool isAttacking() const;
	// Whether unit is throwing an item
	bool isThrowing() const;
	// Whether unit is moving (has Goto Location queued)
	bool isMoving() const;
	// Whether unit is doing a specific mission (has it queued)
	bool isDoing(BattleUnitMission::Type missionType) const;
	// Return unit's general type
	BattleUnitType getType() const;
	// Whether unit is AI controlled
	bool isAIControlled(GameState &state) const;
	// Cloaked status
	bool isCloaked() const;
	// Unit's current AI type (can be modified by panic etc.)
	AIType getAIType() const;

	// Returns true if the unit is conscious and can fly
	bool canFly() const;
	// Returns true if the unit is conscious and can fly
	bool canMove() const;
	// Whether unit can go prone in position and facing
	bool canProne(Vec3<int> pos, Vec2<int> fac) const;
	// Whether unit can kneel in current position and facing
	bool canKneel() const;

	// Get unit's height in current situation
	int getCurrentHeight() const { return agent->type->bodyType->height.at(current_body_state); }
	// Get unit's gun muzzle location (where shots come from)
	Vec3<float> getMuzzleLocation() const;
	// The top of the head, where a brainsucker holds on (OpenApoc's stance muzzle heights)
	Vec3<float> getHeadLocation() const;
	// Get unit's eyes (where vision rays come from)
	// FIXME: This likely won't work properly for large units
	// Idea here is to LOS from the center of the occupied tile
	Vec3<float> getEyeLocation() const;
	// Get thrown item's departure location
	Vec3<float> getThrownItemLocation() const;

	// Determine body part hit
	BodyPart determineBodyPartHit(StateRef<DamageType> damageType, Vec3<float> cposition,
	                              Vec3<float> direction);

	// Returns true if sound and doodad were handled by it
	bool applyDamage(GameState &state, int power, StateRef<DamageType> damageType,
	                 BodyPart bodyPart, DamageSource source,
	                 StateRef<BattleUnit> attacker = nullptr);
	// The damage of a fall when the unit lands (doc/battle-rules-spec.md 8)
	void applyFallDamage(GameState &state, int damage);
	// Apply damage directly (after all calculations)
	void applyDamageDirect(GameState &state, int damage, bool generateFatalWounds,
	                       BodyPart fatalWoundPart, int stunPower,
	                       StateRef<BattleUnit> attacker = nullptr, bool violent = true);
	// Calculate chance of resisting psi-damage and apply damage to morale
	void applyMoraleDamage(int moraleDamage, int psiAttackPower, GameState &state);

	// Returns true if sound and doodad were handled by it
	bool handleCollision(GameState &state, Collision &c);

	// Get unit's position
	const Vec3<float> &getPosition() const { return this->position; }

	// Misc

	// Request this unit give way to other unit
	void requestGiveWay(const BattleUnit &requestor, const std::list<Vec3<int>> &plannedPath,
	                    Vec3<int> pos);
	// Apply enzyme to this unit
	void applyEnzymeEffect(GameState &state);
	// An Entropy hit raises the unit's Entropy counter (doc/entropy-spec.md section 1)
	void applyEntropyHit(GameState &state, int damage);
	// Spawn enzyme smoke on this unit
	void spawnEnzymeSmoke(GameState &state);
	// Frame of the burning picture: 3 - burning / 25, 0 to 3
	// (doc/explosions-and-hazards-spec.md 4.2)
	int getBurningFrame() const { return clamp(3 - burning / 25, 0, 3); }
	// The popper's smoke trail after moving out of a tile (doc/explosions-and-hazards-spec.md 3.8)
	void leaveSmokeTrail(GameState &state, Vec3<int> left);
	// The effect of the hazard on this unit's tile and of burning, once a second in real time
	// (doc/explosions-and-hazards-spec.md 4.1)
	void applyHazardEffect(GameState &state);
	// Burn hit at a strength (spec 4.2)
	void applyBurnHit(GameState &state, int strength);
	// Turn-based play: hazard effects for spending time units (spec 4.3)
	void applyHazardTurnBased(GameState &state, int timeUnits);
	// Send AgentEvent of specified type
	// checkOwnership means event not set unless agent owned by player
	// checkVisibility means event not sent unless agent seen by player
	// Show a message about one of the player's own units
	void sendAgentMessage(GameState &state, const UString &text) const;
	void sendAgentEvent(GameState &state, GameEventType type, bool checkOwnership = false,
	                    bool checkVisibility = false) const;
	// Trigger proximity mines around unit
	void triggerProximity(GameState &state);
	// Retreat unit
	void retreat(GameState &state);
	// Drop unit to the ground
	void dropDown(GameState &state);
	// Try to make unit rise (may fail if other unit stands on top)
	void tryToRiseUp(GameState &state);
	// Process unit becoming unconscious
	void fallUnconscious(GameState &state, StateRef<BattleUnit> attacker = nullptr);
	// Process unit dying
	// violently: a Popper's bomb goes off (doc/alien-specials-spec.md section 2); deathMorale:
	// the death changes morale (a Popper that blows itself up just disappears)
	void die(GameState &state, StateRef<BattleUnit> attacker = nullptr, bool violently = true,
	         bool deathMorale = true);
	// Remove unit from any 'visible' lists
	void markUnVisible(GameState &state);

	// Update

	// Main update function
	void update(GameState &state, unsigned int ticks);
	// Update function for TB (called when unit's turn begins
	void updateTB(GameState &state);
	// Updates unit's cloak status
	void updateCloak(GameState &state, unsigned int ticks);
	// Updates unit bleeding, debuffs and morale states
	void updateStateAndStats(GameState &state, unsigned int ticks);
	// Updates unit's morale
	void updateMorale(GameState &state, unsigned int ticks);
	// Morale lost by the dead unit's side and gained by its enemies (doc/morale-spec.md 2.2)
	void applyDeathMorale(GameState &state);
	// A unit in a low morale state returns to normal, with 20 more morale
	// (doc/morale-spec.md section 4.5)
	void endLowMorale(GameState &state);
	// The original's morale check (doc/morale-spec.md section 3)
	void checkMorale(GameState &state, bool turnBased);
	// Breaks the unit's morale, choosing the low morale state
	void startLowMorale(GameState &state);
	// Puts the unit in a low morale state, or runs the state again at a later check
	// (doc/morale-spec.md section 4)
	void setMoraleState(GameState &state, MoraleState newState);
	// What a unit in a low morale state does at each morale check (doc/morale-spec.md 4.1)
	void applyMoraleState(GameState &state);
	// The block a unit that panics and runs heads for, if it is not its own
	// (doc/morale-spec.md section 4.1)
	std::optional<Vec3<int>> getPanicRunDestination(GameState &state);
	// A random spot a berserk unit fires at when it has no target
	Vec3<int> getBerserkTarget(GameState &state, bool sameLevel);
	// The nearest enemy a unit in a low morale state shoots at, if any
	sp<BattleUnit> getLowMoraleTarget(GameState &state);
	// Turn-based: carries out the state's action for this turn, then spends the time units
	void actLowMoraleTurnBased(GameState &state);
	// Updates unit's wounds (bleeding)
	void updateWoundsAndHealing(GameState &state, unsigned int ticks);
	// Real-time medikit healing (doc/wounds-spec.md section 2)
	void updateMedikitHealing(GameState &state, unsigned int ticks);
	// Updates unit's regeneration
	void updateRegen(GameState &state, unsigned int ticks);
	// The original's stamina period: rest in real time, drain while moving in both modes
	void updateStamina(GameState &state, unsigned int ticks);
	// Stamina recovered at the start of the unit's turn (doc/battle-rules-spec.md 6)
	int getTurnStaminaRecovery() const;
	// The original's movement speed, used for an exhausted crawl (doc/battle-rules-spec.md 6)
	int getMovementSpeed() const;
	// Updates unit give way request and events
	void updateEvents(GameState &state);
	// Updates unit's give way (give way if requested)
	void updateGiveWay(GameState &state);
	// Updates unit that is idle
	void updateIdling(GameState &state);
	// Update crying
	void updateCrying(GameState &state, unsigned int ticks);
	// Checks if unit should begin falling
	void updateCheckBeginFalling(GameState &state);
	// Updates unit's body transition and acquires new target body state
	void updateBody(GameState &state, unsigned int &bodyTicksRemaining);
	// Updates unit's hands transition
	void updateHands(GameState &state, unsigned int &handsTicksRemaining);
	// Updates unit's movement if unit is falling
	void updateMovementFalling(GameState &state, unsigned int &moveTicksRemaining,
	                           bool &wasUsingLift);
	// Update unit falling into another unit
	void updateFallingIntoUnit(GameState &state, BattleUnit &unit);
	// Updates unit's movement if unit is sucking brain
	void updateMovementBrainsucker(GameState &state, unsigned int &moveTicksRemaining,
	                               bool &wasUsingLift);
	// Updates unit's movement if unit is jumping (over one tile gap)
	void updateMovementJumping(GameState &state, unsigned int &moveTicksRemaining,
	                           bool &wasUsingLift);
	// Updates unit's movement if unit is moving normally
	void updateMovementNormal(GameState &state, unsigned int &moveTicksRemaining,
	                          bool &wasUsingLift);
	// Updates unit's movement
	// Return true if retreated or destroyed and we must halt immediately
	void updateMovement(GameState &state, unsigned int &moveTicksRemaining, bool &wasUsingLift);
	// Updates unit's transition and acquires new target
	void updateTurning(GameState &state, unsigned int &turnTicksRemaining,
	                   unsigned int const handsTicksRemaining);
	// Updates unit's displayed item (which one will draw in unit's hands on screen)
	void updateDisplayedItem(GameState &state);
	// Runs all fire checks and returns false if we must stop attacking
	bool updateAttackingRunCanFireChecks(GameState &state, unsigned int ticks,
	                                     sp<AEquipment> &weaponRight, sp<AEquipment> &weaponLeft,
	                                     Vec3<float> &targetPosition);
	// Updates unit's attacking parameters (gun cooldown, hand states, aiming etc)
	void updateAttacking(GameState &state, unsigned int ticks);
	// Updates unit firing weapons
	void updateFiring(GameState &state, sp<AEquipment> &weaponLeft, sp<AEquipment> &weaponRight,
	                  Vec3<float> &targetPosition);
	// Updates unit's psi attack (sustain payment, effect application etc.)
	void updatePsi(GameState &state, unsigned int ticks);
	// Updates unit's AI list
	void updateAI(GameState &state, unsigned int ticks);

	// Following members are not serialized, but rather are set in initBattle method

	sp<std::vector<sp<Image>>> strategyImages;
	StateRef<DoodadType> burningDoodad;
	sp<std::list<sp<Sample>>> genericHitSounds;
	sp<std::list<sp<Sample>>> psiSuccessSounds;
	sp<std::list<sp<Sample>>> psiFailSounds;
	sp<TileObjectBattleUnit> tileObject;
	sp<TileObjectShadow> shadowObject;

	/*
	- curr. mind state (controlled/berserk/)
	- ref. to psi attacker (who is controlling it/...)
	*/
  private:
	friend class Battle;

	// Start attacking (inner function which initialises everything regardless of target)
	bool startAttacking(GameState &state, WeaponStatus status);
	// Whether a hand may fire now: its timer is 0, or the unit is reacting in turn-based play
	bool fireHandReady(GameState &state, EquipmentSlotType hand);
	// Prime the fire timers of an attack order (doc/aim-and-cap-spec.md A.1.6)
	void primeFireTicks();
	// Start psi (internal function which actually does the attack)
	bool startAttackPsiInternal(GameState &state, StateRef<BattleUnit> target, PsiStatus status,
	                            StateRef<AEquipmentType> item);

	// Reveal a line-of-sight block to the unit's organisation
	void revealLosBlock(GameState &state, int idx);
	// The original's terrain pass: rays to the line-of-sight blocks not seen yet; all round
	// instead of in the view cone at battle start
	void calculateVisionToTerrain(GameState &state, bool allRound = false);
	// Whether the unit sees a point (a body or an item): sight distance, view cone, map parts
	bool seesPoint(GameState &state, Vec3<float> target);
	// The unit's place in the schedule of sight jobs (Battle::updateSightJobs)
	int sightSlot() const;
	// Calculate vision to every other unit
	void calculateVisionToUnits(GameState &state);
	// Return if unit sees unit
	bool calculateVisionToUnit(GameState &state, BattleUnit &u);
	// Return if target is within vision cone
	bool isWithinVision(Vec3<int> pos);
	bool isWithinVision(Vec3<float> pos);

	// Update unit's vision of other units and terrain
	void refreshUnitVisibility(GameState &state);
	// Update other units's vision of this unit
	void refreshUnitVision(GameState &state, bool forceBlind = false,
	                       StateRef<BattleUnit> targetUnit = StateRef<BattleUnit>());
	// Update both this unit's vision and other unit's vision of this unit
	void refreshUnitVisibilityAndVision(GameState &state);

	// Increment mission count if agent survives battle
	void completedMission();
	// Increment agent kill count, adding the victim's value to the commendation points
	void recordKill(const BattleUnit &victim);
};
} // namespace OpenApoc
