#include "game/state/shared/aequipment.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/options.h"
#include "framework/sound.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/battle/battlecommonsamplelist.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include "library/sp.h"
#include <algorithm>
#include <glm/glm.hpp>
#include <list>

namespace OpenApoc
{

AEquipment::AEquipment()
    : equippedPosition(0, 0), ammo(0), triggerType(TriggerType::None),
      aimingMode(WeaponAimingMode::Aimed)
{
}

/*
// Alexey Andronov (Istrebitel):
// Just in case we need to check, here's old formula I have hand-calculated
// based on values tested from the game

int AEquipment::getAccuracy(BodyState bodyState, MovementState movementState,
                            WeaponAimingMode fireMode, bool thrown)
{
    float accuracy = 0.0f;
    auto agent = ownerAgent ? ownerAgent : (ownerUnit ? ownerUnit->agent : nullptr);
    if (agent)
    {
        accuracy = agent->modified_stats.accuracy;
    }

    if (thrown)
    {
        return (int)accuracy;
        // Throwing accuracy is unaffected by movement, stance or mode of fire
    }

    StateRef<AEquipmentType> payload = getPayloadType();
    if (!payload)
    {
        payload = *type->ammo_types.begin();
    }

    if (this->type->type != AEquipmentType::Type::Weapon)
    {
        LogError("getAccuracy (non-thrown) called on non-weapon");
        return 0;
    }

    // Accuracy calculation algorithm

    // Take agent and weapon's accuracy

    auto agentAccuracy = accuracy;
    auto payloadAccuracy =
        type->type == AEquipmentType::Type::Weapon ? (float)payload->accuracy : 100.0f;

    // Calculate dispersion, the inverse of accuracy, and scale values to 0-1 for simplicity

    float agentDispersion = 1.0f - agentAccuracy / 100.0f;
    float weaponDispersion = 1.0f - payloadAccuracy / 100.0f;


    // Snap and Auto increase agent's dispersion by 2x and 4x respectively
    agentDispersion *= (float)fireMode;

    // Moving also increase it: Moving or flying by 1,35x running by 1,70x
    agentDispersion *= movementState == MovementState::None && bodyState != BodyState::Flying
        ? 1.00f
        : (movementState == MovementState::Running ? 1.70f : 1.35f);

    // Having both hands busy also increases it by another 1,5x
    if (ownerAgent && (equippedSlotType == EquipmentSlotType::LeftHand ||
        equippedSlotType == EquipmentSlotType::RightHand) &&
        ownerAgent->getFirstItemInSlot(EquipmentSlotType::LeftHand) &&
        ownerAgent->getFirstItemInSlot(EquipmentSlotType::RightHand))
    {
        agentDispersion *= 1.5f;
    }

    // Kneeling decreases agent's and weapon's dispersion, multiplying it by 0,8x
    if (bodyState == BodyState::Kneeling)
    {
        agentDispersion *= 0.8f;
        weaponDispersion *= 0.8f;
    }

    // Calculate total dispersion based on agent and weapon dispersion
    // Let:
    // * qrt(x) = qube root of x
    // * aD = sqrt(agentDispersion / 5)
    // * pD = qrt(weaponDispersion / 10)
    //
    // Then formula of total dispersion would be:
    //   tD = qrt(ad^3 + pd^3)
    // which can be further simplified to:
    //   tD = qrt((agentDispersion / 5) ^ 3/2 + weaponDispersion / 10)
    float totalDispersion =
        powf(powf(agentDispersion / 5.0f, 3.0f / 2.0f) + weaponDispersion / 10.0f, 1.0f / 3.0f);

    return std::max(0, (int)(100.0f - totalDispersion * 100.0f));
}

*/

int AEquipment::getThrowAccuracy(BodyState bodyState, MovementState movementState,
                                 float accuracy) const
{
	// The original's throw error: twice the miss figure with the movement and stance factors,
	// x1.1 from the left hand, then injury, wounds, berserk and a brainsucker as for a shot; no
	// weapon, fire mode or flying term (doc/battle-rules-spec.md 4)
	float skill = 2.0f * (1.0f - accuracy / 100.0f);
	switch (movementState)
	{
		case MovementState::None:
		case MovementState::Brainsuck:
			skill *= 0.8f;
			break;
		default:
			skill *= bodyState == BodyState::Prone ? 1.0f : 1.25f;
			break;
	}
	if (bodyState == BodyState::Kneeling)
	{
		skill *= 0.8f;
	}
	else if (bodyState == BodyState::Prone)
	{
		skill *= 0.6f;
	}
	const bool inHand = equippedSlotType == EquipmentSlotType::LeftHand ||
	                    equippedSlotType == EquipmentSlotType::RightHand;
	if (equippedSlotType == EquipmentSlotType::LeftHand)
	{
		skill *= 1.1f;
	}
	float injury = 0.0f, wounds = 0.0f, berserk = 0.0f, brainsucker = 0.0f;
	auto unit = ownerUnit ? ownerUnit : (ownerAgent ? ownerAgent->unit : nullptr);
	if (unit)
	{
		auto &agent = *unit->agent;
		injury = (float)(agent.current_stats.health - agent.modified_stats.health) /
		         (float)agent.current_stats.health;
		if (agent.type->bodyKind < 2)
		{
			int count = 0;
			for (auto &w : unit->fatalWounds)
			{
				const bool arm = w.first == BodyPart::LeftArm || w.first == BodyPart::RightArm;
				if ((!inHand && arm) || w.first == (equippedSlotType == EquipmentSlotType::LeftHand
				                                        ? BodyPart::LeftArm
				                                        : BodyPart::RightArm))
				{
					count += w.second;
				}
			}
			wounds = 1.5f * count;
		}
		berserk = unit->moraleState == MoraleState::Berserk ? 2.0f : 0.0f;
		brainsucker = unit->brainSucker ? 10.0f : 0.0f;
	}
	const float total = sqrtf(skill * skill + injury * injury + wounds * wounds +
	                          berserk * berserk + brainsucker * brainsucker);
	return std::max(0, (int)(100.0f - total * 100.0f));
}

int AEquipment::getAccuracy(BodyState bodyState, MovementState movementState,
                            WeaponAimingMode fireMode, bool thrown)
{
	float accuracy = 0.0f;
	auto agent = ownerAgent ? ownerAgent : (ownerUnit ? ownerUnit->agent : nullptr);
	if (agent)
	{
		accuracy = agent->modified_stats.accuracy;
	}

	if (thrown)
	{
		return getThrowAccuracy(bodyState, movementState, accuracy);
	}

	StateRef<AEquipmentType> payload = getPayloadType();
	if (!payload)
	{
		payload = *type->ammo_types.begin();
	}

	if (this->type->type != AEquipmentType::Type::Weapon)
	{
		LogError("getAccuracy (non-thrown) called on non-weapon");
		return 0;
	}

	// Accuracy calculation algorithm

	// Take agent and weapon's accuracy

	auto agentAccuracy = accuracy;
	auto payloadAccuracy =
	    type->type == AEquipmentType::Type::Weapon ? (float)payload->accuracy : 100.0f;

	// Calculate dispersion, the inverse of accuracy, and scale values to 0-1 for simplicity

	float agentDispersion = 1.0f - agentAccuracy / 100.0f;
	float weaponDispersion = 1.0f - payloadAccuracy / 100.0f;

	// Weapon dispersion is half as important
	weaponDispersion *= 0.5f;

	// Firing mode: Auto increases dispersion and Aimed decreases by factors of 2
	agentDispersion *= 0.5f * (float)fireMode;

	// Moving affects dispersion: at full pace walking and running are alike, crawling is slower
	// (doc/battle-rules-spec.md 1)
	switch (movementState)
	{
		case MovementState::None:
		case MovementState::Brainsuck:
			agentDispersion *= 0.8f;
			break;
		default:
			agentDispersion *= bodyState == BodyState::Prone ? 1.0f : 1.25f;
			break;
	}

	// Body state affects dispersion
	switch (bodyState)
	{
		case BodyState::Flying:
			agentDispersion *= 1.15f;
			break;
		case BodyState::Kneeling:
			agentDispersion *= 0.8f;
			break;
		case BodyState::Prone:
			agentDispersion *= 0.6f;
			break;
		default:
			// no change
			break;
	}

	// Checks that apply only if weapon is in agent inventory
	float healthDispersion = 0.0f;
	float woundDispersion = 0.0f;
	float berserkDispersion = 0.0f;
	float brainsuckerDispersion = 0.0f;
	if (ownerAgent)
	{
		auto unit = ownerAgent->unit;

		// Checks that apply only if weapon is in hand
		if (equippedSlotType == EquipmentSlotType::LeftHand ||
		    equippedSlotType == EquipmentSlotType::RightHand)
		{
			// Both hands full and either item big: 1.4x dispersion (doc/battle-rules-spec.md 1)
			auto left = ownerAgent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
			auto right = ownerAgent->getFirstItemInSlot(EquipmentSlotType::RightHand);
			auto big = [](const sp<AEquipment> &item)
			{ return item->type->equipscreen_size.x * item->type->equipscreen_size.y > 4; };
			if (left && right && (big(left) || big(right)))
			{
				agentDispersion *= 1.4f;
			}
		}

		// 1.5 dispersion for every fatal wound in the arm used to hold the weapon, for humanoid
		// body kinds only (doc/battle-rules-spec.md 1)
		// Assume right hand if not yet holding it in hands
		if (ownerAgent->type->bodyKind < 2)
		{
			woundDispersion = 1.5f * (float)(equippedSlotType == EquipmentSlotType::LeftHand
			                                     ? unit->fatalWounds[BodyPart::LeftArm]
			                                     : unit->fatalWounds[BodyPart::RightArm]);
		}

		// Health penalty: the share of maximum health lost (doc/battle-rules-spec.md 1)
		healthDispersion =
		    (float)(ownerAgent->current_stats.health - ownerAgent->modified_stats.health) /
		    (float)ownerAgent->current_stats.health;

		// Berserk penalty
		berserkDispersion = unit->moraleState == MoraleState::Berserk ? 2.0f : 0.0f;

		// A brainsucker on the firer (doc/battle-rules-spec.md 1)
		brainsuckerDispersion = unit->brainSucker ? 10.0f : 0.0f;
	}

	float totalDispersion = sqrtf(
	    agentDispersion * agentDispersion + weaponDispersion * weaponDispersion +
	    healthDispersion * healthDispersion + woundDispersion * woundDispersion +
	    berserkDispersion * berserkDispersion + brainsuckerDispersion * brainsuckerDispersion);
	return std::max(0, (int)(100.0f - totalDispersion * 100.0f));
}

int AEquipment::getWeight() const
{
	return type->weight + ((payloadType && ammo > 0) ? payloadType->weight : 0);
}

int AEquipment::getFireCost(WeaponAimingMode fireMode)
{
	return getPayloadType()->fire_delay / TICKS_MULTIPLIER / (int)fireMode;
}

int AEquipment::getFireCost(WeaponAimingMode fireMode, int maxTU)
{
	// Aimed F, snap F / 2, auto F / 4 percent of the turn's TUs, computed in quarter percent and
	// at least 1 (doc/battle-rules-spec.md 3.2)
	const int quarterPercent = getPayloadType()->fire_delay / TICKS_MULTIPLIER * 4 / (int)fireMode;
	return std::max(1, maxTU * quarterPercent / 400);
}

void AEquipment::stopFiring()
{
	weapon_fire_ticks_remaining = 0;
	readyToFire = false;
}

void AEquipment::startFiring(WeaponAimingMode fireMode, bool instant)
{
	if (ammo == 0)
		return;
	if (instant)
	{
		weapon_fire_ticks_remaining = TICKS_PER_SECOND / 4;
	}
	else
	{
		// The original's hand timer, in its time units: F for a snap shot, F / 2 for auto fire,
		// 2F for an aimed shot (doc/battle-rules-spec.md 2)
		const int delay = getPayloadType()->fire_delay / TICKS_MULTIPLIER;
		int interval = delay;
		switch (fireMode)
		{
			case WeaponAimingMode::Auto:
				interval = delay / 2;
				break;
			case WeaponAimingMode::Aimed:
				interval = delay * 2;
				break;
			default:
				break;
		}
		weapon_fire_ticks_remaining = interval * TICKS_MULTIPLIER;
	}
	readyToFire = false;
	aimingMode = fireMode;
}

static sp<AEquipment> getAutoreloadAmmoType(const AEquipment &weapon)
{
	LogAssert(weapon.type->type == AEquipmentType::Type::Weapon);
	LogAssert(weapon.getPayloadType() != weapon.type);

	// Check if the auto-reload option is disabled
	if (!Options::optionAutoReload.get())
	{
		return nullptr;
	}

	// Prefer loading the same type of ammo again
	if (weapon.lastLoadedAmmoType)
	{
		auto equippedAmmo = weapon.ownerAgent->getFirstItemByType(weapon.lastLoadedAmmoType);
		if (equippedAmmo)
		{
			LogAssert(equippedAmmo->type->type == AEquipmentType::Type::Ammo);
			return equippedAmmo;
		}
	}
	// Otherwise find any possible ammo on the agent
	if (!config().getBool("OpenApoc.NewFeature.LoadSameAmmo"))
	{
		for (const auto &ammoType : weapon.type->ammo_types)
		{
			auto equippedAmmo = weapon.ownerAgent->getFirstItemByType(ammoType);
			if (equippedAmmo)
			{
				LogAssert(equippedAmmo->type->type == AEquipmentType::Type::Ammo);
				return equippedAmmo;
			}
		}
	}
	// No ammo found
	return nullptr;
}

void AEquipment::loadAmmo(GameState &state, sp<AEquipment> ammoItem)
{
	// Cannot load if this is using itself for payload or is not a weapon
	if (type->type != AEquipmentType::Type::Weapon || getPayloadType() == type)
	{
		return;
	}
	if (ammoItem)
	{
		// Check if supplied ammo is of correct type
		if (ammoItem->type->type != AEquipmentType::Type::Ammo ||
		    std::find(type->ammo_types.begin(), type->ammo_types.end(), ammoItem->type) ==
		        type->ammo_types.end())
		{
			LogError("Incorrect ammo type \"{0}\" for \"{1}\"", ammoItem->type->name, type->name);
			return;
		}
	}
	else
	{
		// If no ammoItem is supplied then look in the agent's inventory
		if (!ownerAgent)
		{
			LogError("Trying to auto-reload a weapon not in agent inventory!?");
			return;
		}
		ammoItem = getAutoreloadAmmoType(*this);
	}
	// No ammo was found in the inventory
	if (!ammoItem)
	{
		if (ownerAgent->unit)
		{
			ownerAgent->unit->sendAgentEvent(state, GameEventType::AgentOutOfAmmo, true);
		}
		return;
	}

	// Store the loaded ammo type for autoreload
	lastLoadedAmmoType = ammoItem->type;

	// If this has ammo, swap if clip can't be refilled
	if (payloadType && (ammoItem->ammo + ammo > payloadType->max_ammo))
	{
		auto ejectedType = payloadType;
		auto ejectedAmmo = ammo;
		payloadType = ammoItem->type;
		ammo = ammoItem->ammo;
		ammoItem->type = ejectedType;
		ammoItem->ammo = ejectedAmmo;
	}
	else
	{
		payloadType = ammoItem->type;
		// Fill partial clip
		ammo = ammoItem->ammo + ammo;
		// Spend ammo
		ammoItem->ammo = 0;
		// Remove item from battle/agent
		auto ownerItem = ammoItem->ownerItem.lock();
		if (ownerItem)
		{
			ownerItem->die(state, false);
		}
		else if (ownerAgent)
		{
			ownerAgent->removeEquipment(state, ammoItem);
		}
	}
}

sp<AEquipment> AEquipment::unloadAmmo()
{
	if (!payloadType)
	{
		return nullptr;
	}
	auto clip = mksp<AEquipment>();
	clip->type = payloadType;
	clip->ammo = ammo;
	payloadType = nullptr;
	ammo = 0;
	return clip;
}

void AEquipment::updateInner(GameState &state, unsigned int ticks)
{
	// Recharge update
	auto payload = getPayloadType();
	if (payload && payload->recharge > 0 && ammo < payload->max_ammo)
	{
		if (state.current_battle->mode == Battle::Mode::TurnBased &&
		    type->type == AEquipmentType::Type::DisruptorShield)
		{
			ammo += payload->rechargeTB;
			ammo = std::min(payload->max_ammo, ammo);
		}
		else if (state.current_battle->mode == Battle::Mode::TurnBased)
		{
			// The original runs 400 counts of the battle clock between rounds and recharges at
			// every whole second of them (doc/battle-rules-spec.md 9)
			recharge_ticks_accumulated += TICKS_BETWEEN_ROUNDS;
			while (recharge_ticks_accumulated >= TICKS_PER_SECOND)
			{
				recharge_ticks_accumulated -= TICKS_PER_SECOND;
				ammo += payload->recharge;
			}
			ammo = std::min(payload->max_ammo, ammo);
		}
		else
		{
			recharge_ticks_accumulated += ticks;
			if (recharge_ticks_accumulated > TICKS_PER_RECHARGE)
			{
				recharge_ticks_accumulated = 0;
				ammo += payload->recharge;
				ammo = std::min(payload->max_ammo, ammo);
			}
		}
	}

	// Process primed explosives
	if (primed && activated)
	{
		if (triggerDelay > ticks)
		{
			triggerDelay -= ticks;
		}
		else
		{
			triggerDelay = 0;
		}
	}
}

bool AEquipment::canBeUsed(GameState &state) const
{
	if (ownerAgent)
	{
		return type->canBeUsed(state, ownerAgent->owner);
	}
	return true;
}

void AEquipment::update(GameState &state, unsigned int ticks)
{
	bool realTime = state.current_battle->mode == Battle::Mode::RealTime;

	// Firing update
	if (weapon_fire_ticks_remaining > 0)
	{
		if (weapon_fire_ticks_remaining > ticks)
		{
			weapon_fire_ticks_remaining -= ticks;
		}
		else
		{
			weapon_fire_ticks_remaining = 0;
			readyToFire = true;
		}
	}

	if (isFiring())
	{
		// If firing - confirm we're still in inventory
		// If firing - confirm we're still aiming
		if (!ownerAgent || ownerAgent->unit->target_hand_state == HandState::AtEase)
		{
			stopFiring();
		}
		else
		{
			// If firing - confirm we're still attacking with it and it's in right place
			switch (equippedSlotType)
			{
				// Check if we're still firing
				case EquipmentSlotType::LeftHand:
					if (ownerAgent->unit->weaponStatus != WeaponStatus::FiringBothHands &&
					    ownerAgent->unit->weaponStatus != WeaponStatus::FiringLeftHand)
					{
						stopFiring();
					}
					else if (ownerAgent->unit->fire_aiming_mode != aimingMode)
					{
						startFiring(ownerAgent->unit->fire_aiming_mode, !realTime);
					}
					break;
				case EquipmentSlotType::RightHand:
					if (ownerAgent->unit->weaponStatus != WeaponStatus::FiringBothHands &&
					    ownerAgent->unit->weaponStatus != WeaponStatus::FiringRightHand)
					{
						stopFiring();
					}
					else if (ownerAgent->unit->fire_aiming_mode != aimingMode)
					{
						startFiring(ownerAgent->unit->fire_aiming_mode, !realTime);
					}
					break;
				// If weapon was moved to any other slot from hands, stop firing
				default:
					stopFiring();
					break;
			}
		}
	}

	if (inUse)
	{
		// If in use - confirm we're still in agent's inventory
		if (!ownerAgent)
		{
			inUse = false;
			if (battleScanner)
			{
				state.current_battle->removeScanner(state, *this);
			}
		}
		// If in use - confirm we're still in the right place
		else
		{
			switch (equippedSlotType)
			{
				case EquipmentSlotType::LeftHand:
				case EquipmentSlotType::RightHand:
					break;
				default:
					inUse = false;
					if (battleScanner)
					{
						state.current_battle->removeScanner(state, *this);
					}
					break;
			}
		}
	}

	if (primed && !activated && !ownerAgent)
	{
		activated = true;
	}

	if (realTime)
	{
		updateInner(state, ticks);
	}

	if (primed && activated && triggerDelay == 0)
	{
		auto payload = getPayloadType();
		switch (triggerType)
		{
			case TriggerType::None:
				LogError("Primed activated item with no trigger?");
				break;
			case TriggerType::Contact:
			{
				auto item = ownerItem.lock();
				if (item)
				{
					if (!item->falling)
					{
						item->die(state);
					}
				}
				else
				{
					// Contact trigger in inventory? Blow up!
					explode(state);
				}
				break;
			}
			case TriggerType::Proximity:
			case TriggerType::Boomeroid:
			{
				auto item = ownerItem.lock();
				if (item)
				{
					// Nothing, triggered by moving units
				}
				else
				{
					// Proxy trigger in inventory? Blow up!
					if (payload->damage_type->effectType != DamageType::EffectType::Brainsucker)
					{
						explode(state);
					}
				}
				break;
			}
			case TriggerType::Timed:
			{
				auto item = ownerItem.lock();
				if (item)
				{
					item->die(state);
				}
				else
				{
					explode(state);
				}
				break;
			}
		}
	}
}

void AEquipment::updateTB(GameState &state) { updateInner(state, TICKS_PER_TURN); }

void AEquipment::prime(bool onImpact, int triggerDelay, float triggerRange)
{
	if (type->type != AEquipmentType::Type::Grenade && type->type != AEquipmentType::Type::Ammo)
	{
		return;
	}

	if (onImpact)
	{
		triggerType = TriggerType::Contact;
	}
	else
	{
		triggerType = type->trigger_type;
	}
	this->triggerDelay = triggerDelay;
	this->triggerRange = triggerRange;
	this->primed = true;
}

// doc/explosions-and-hazards-spec.md 5.1
void AEquipment::destroyedByDamage(GameState &state, Vec3<float> position)
{
	auto owner =
	    ownerUnit ? ownerUnit->owner : (ownerAgent ? ownerAgent->owner : ownerOrganisation);
	const bool grenade =
	    type->type == AEquipmentType::Type::Grenade || type->type == AEquipmentType::Type::Popper;
	if (!config().getBool("OpenApoc.NewFeature.PayloadExplosion"))
	{
		// Without the option only grenades go off, as if thrown
		if (grenade)
		{
			state.current_battle->addExplosion(state, position, type->explosion_graphic,
			                                   type->damage_type, type->damage,
			                                   type->explosion_depletion_rate, owner, ownerUnit);
		}
		return;
	}
	// A fixed high explosive blast from the item table
	auto fixedBlast = [&]()
	{
		if (type->destroyed_blast_power > 0)
		{
			StateRef<DamageType> explosive = {&state, "DAMAGETYPE_EXPLOSIVE"};
			state.current_battle->addExplosion(state, position, explosive->explosionDoodad,
			                                   explosive, type->destroyed_blast_power,
			                                   type->destroyed_blast_depletion, owner, ownerUnit);
		}
	};
	// Each round goes off with the given chance, as one shot in a random direction
	auto strayShots = [&](StateRef<AEquipmentType> payload, int rounds)
	{
		// A pod has no projectile of its own in OpenApoc
		if (!payload || !payload->damage_type ||
		    payload->damage_type->effectType == DamageType::EffectType::Brainsucker)
		{
			return;
		}
		for (int i = 0; i < rounds; i++)
		{
			if (randBoundsInclusive(state.rng, 0, 8) != 0)
			{
				continue;
			}
			// A random point of a box 9 tiles and 9 levels across (spec 7.10)
			auto velocity = Vec3<float>{randBoundsInclusive(state.rng, -108, 108) / 24.0f,
			                            randBoundsInclusive(state.rng, -108, 108) / 24.0f,
			                            randBoundsInclusive(state.rng, -180, 180) / 40.0f};
			if (velocity == Vec3<float>{0.0f, 0.0f, 0.0f})
			{
				continue;
			}
			velocity =
			    glm::normalize(velocity) * (float)payload->speed * PROJECTILE_VELOCITY_MULTIPLIER;
			auto p = mksp<Projectile>(
			    payload->guided ? Projectile::Type::Missile : Projectile::Type::Beam,
			    StateRef<BattleUnit>(), nullptr, Vec3<float>{0.0f, 0.0f, 0.0f},
			    position + Vec3<float>{0.0f, 0.0f, 0.125f}, velocity, 0, payload->ttl,
			    payload->damage, /*delay*/ 0, payload->explosion_depletion_rate, payload->tail_size,
			    payload->projectile_sprites, payload->impact_sfx, payload->explosion_graphic,
			    payload->damage_type);
			state.current_battle->map->addObjectToMap(p);
			state.current_battle->projectiles.insert(p);
		}
	};
	switch (type->type)
	{
		case AEquipmentType::Type::Grenade:
		case AEquipmentType::Type::Popper:
		{
			// One in three nothing, one in three the blast, one in three with doubled falloff
			int roll = randBoundsInclusive(state.rng, 0, 2);
			if (roll > 0)
			{
				state.current_battle->addExplosion(
				    state, position, type->explosion_graphic, type->damage_type, type->damage,
				    type->explosion_depletion_rate * roll, owner, ownerUnit);
			}
			break;
		}
		case AEquipmentType::Type::Weapon:
			strayShots(getPayloadType(), ammo);
			fixedBlast();
			break;
		case AEquipmentType::Type::Ammo:
			if (ammo > 0)
			{
				strayShots(type, ammo);
			}
			else
			{
				fixedBlast();
			}
			break;
		default:
			fixedBlast();
			break;
	}
}

void AEquipment::explode(GameState &state)
{
	Vec3<float> position;
	auto item = ownerItem.lock();
	if (item)
	{
		position = item->position;
	}
	else
	{
		position = ownerAgent->unit->position;
	}
	if (ownerAgent)
	{
		if (!ownerUnit)
		{
			ownerUnit = ownerAgent->unit;
		}
		ownerAgent->removeEquipment(state, shared_from_this());
	}
	switch (type->type)
	{
		case AEquipmentType::Type::Grenade:
			state.current_battle->addExplosion(
			    state, position, type->explosion_graphic, type->damage_type, type->damage,
			    type->explosion_depletion_rate,
			    ownerUnit ? ownerUnit->owner : (ownerAgent ? ownerAgent->owner : ownerOrganisation),
			    ownerUnit);
			break;
		case AEquipmentType::Type::Weapon:
		case AEquipmentType::Type::Ammo:
			destroyedByDamage(state, position);
			break;
		default:
			LogWarning("Implement blown up payload firing in all directions etc.");
			break;
	}
}

void AEquipment::fire(GameState &state, Vec3<float> targetPosition, StateRef<BattleUnit> targetUnit)
{
	if (this->type->type != AEquipmentType::Type::Weapon)
	{
		LogError("fire() called on non-Weapon");
		return;
	}
	if (!readyToFire)
	{
		LogError("fire() called on non-ready Weapon");
		return;
	}

	auto unit = ownerAgent->unit;
	auto payload = getPayloadType();
	Vec3<float> originalTarget = targetPosition;
	int number_of_shots;

	if (payload->fire_sfx)
	{
		fw().soundBackend->playSample(payload->fire_sfx, unit->position);
	}

	number_of_shots = std::min(this->type->burst, this->ammo);

	if (type->launcher)
	{
		auto item = mksp<AEquipment>();
		item->type = payload;
		item->ammo = 1;
		// A Brainsucker pod just lies where it lands until it hatches
		// (doc/brainsucker-pod-spec.md)
		if (payload->damage_type->effectType != DamageType::EffectType::Brainsucker)
		{
			item->prime();
		}
		item->ownerUnit = ownerAgent->unit;
		float velocityXY = 0.0f;
		float velocityZ = 0.0f;
		if (!getVelocityForLaunch(*unit, targetPosition, velocityXY, velocityZ))
		{
			LogError("Firing a launcher with no valid trajectory?");
			return;
		}
		// Throw item (accuracy applied inside)

		for (int shot_number = 0; shot_number < number_of_shots; shot_number++)
		{
			item->throwItem(state, targetPosition, velocityXY, velocityZ, true);
		}
	}
	else
	{
		auto unitPos = unit->getMuzzleLocation();

		auto fromPos = unitPos * VELOCITY_SCALE_BATTLE;
		auto toPos = targetPosition * VELOCITY_SCALE_BATTLE;

		for (int shot_number = 0; shot_number < number_of_shots; shot_number++)
		{
			// Apply accuracy algorithm
			Battle::accuracyAlgorithmBattle(state, fromPos, toPos,
			                                getAccuracy(unit->current_body_state,
			                                            unit->current_movement_state,
			                                            unit->fire_aiming_mode),
			                                targetUnit && targetUnit->isCloaked());
			// Fire
			Vec3<float> velocity = toPos - fromPos;
			velocity = glm::normalize(velocity);
			// Move projectile a little bit forward so that it does not shoot from inside our chest
			// We are protecting firer from collisison for first frames anyway, so this is redundant
			// for all cases except when a unit fires with a brainsucker on it's head!
			// But this also looks better since it does visually fire from the muzzle, not from
			// inside
			// the soldier
			unitPos += velocity * 3.5f / 8.0f;
			// Scale velocity according to speed
			velocity *= payload->speed * PROJECTILE_VELOCITY_MULTIPLIER;

			if (state.current_battle->map->tileIsValid(unitPos))
			{
				const auto projectile_type =
				    payload->guided ? Projectile::Type::Missile : Projectile::Type::Beam;

				auto projectile = mksp<Projectile>(
				    projectile_type, unit, targetUnit, originalTarget, unitPos, velocity,
				    payload->turn_rate, payload->ttl, payload->damage, payload->projectile_delay,
				    payload->explosion_depletion_rate, payload->tail_size,
				    payload->projectile_sprites, payload->impact_sfx, payload->explosion_graphic,
				    payload->damage_type);
				state.current_battle->map->addObjectToMap(projectile);
				state.current_battle->projectiles.insert(projectile);
			}
		}
	}

	readyToFire = false;
	if (!config().getBool("OpenApoc.Cheat.InfiniteAmmo") ||
	    this->ownerAgent->owner != state.getPlayer())
	{
		if (this->ammo < number_of_shots)
		{
			number_of_shots = this->ammo;
		}
		this->ammo -= number_of_shots;
	}
	if (ammo == 0 && payloadType)
	{
		payloadType.clear();
		loadAmmo(state);
		ownerAgent->updateSpeed();
	}
}

void AEquipment::throwItem(GameState &state, Vec3<int> targetPosition, float velocityXY,
                           float velocityZ, bool launch)
{
	auto &unit = *ownerUnit;
	Vec3<float> position = unit.getThrownItemLocation();
	if (state.battle_common_sample_list->throwSounds.size() > 0)
	{
		fw().soundBackend->playSample(
		    pickRandom(state.rng, state.battle_common_sample_list->throwSounds), position);
	}

	// This will be modified by the accuracy algorithm
	Vec3<float> targetLocationModified =
	    Vec3<float>(targetPosition) + Vec3<float>{0.5f, 0.5f, 0.0f};
	// This is proper target vector, stored to get difference later
	Vec3<float> targetVector = targetLocationModified - position;
	// Apply accuracy (if launching apply normal, narrower spread)
	Battle::accuracyAlgorithmBattle(state, position, targetLocationModified,
	                                getAccuracy(unit.current_body_state,
	                                            unit.current_movement_state, unit.fire_aiming_mode,
	                                            true),
	                                false, !launch);
	Vec3<float> targetVectorModified = targetLocationModified - position;
	// Calculate difference in lengths to modify velocity
	float targetVectorDifference = glm::length(targetVectorModified) / glm::length(targetVector);

	velocityXY *= targetVectorDifference;
	velocityZ *= targetVectorDifference;

	auto bi = state.current_battle->placeItem(state, shared_from_this(), position);
	// prevent normalizing of 0 vector throwing exception
	Vec3<float> norm = {0.0f, 0.0f, 0.0f};
	if (targetVectorModified.x != 0.0f && targetVectorModified.y != 0.0f)
	{
		norm = glm::normalize(Vec3<float>{targetVectorModified.x, targetVectorModified.y, 0.0f});
	}
	bi->velocity = (norm * velocityXY + Vec3<float>{0.0f, 0.0f, velocityZ}) * VELOCITY_SCALE_BATTLE;
	bi->falling = true;
	// 36 / (velocity length) = enough ticks to pass 1 whole tile
	bi->ownerInvulnerableTicks =
	    (int)ceilf(36.0f / glm::length(bi->velocity / VELOCITY_SCALE_BATTLE)) + 1;
}

StateRef<AEquipmentType> AEquipment::getPayloadType() const
{
	if (type->type == AEquipmentType::Type::Weapon && type->ammo_types.size() > 0)
	{
		return payloadType;
	}
	return type;
}

bool AEquipment::canFire(GameState &state) const
{
	return (type->type == AEquipmentType::Type::Weapon && ammo > 0 && canBeUsed(state));
}

bool AEquipment::canFire(GameState &state, Vec3<float> to) const
{
	if (!canFire(state))
		return false;
	float distanceToTarget =
	    glm::length((ownerAgent->unit->getMuzzleLocation() - to) * VELOCITY_SCALE_BATTLE);
	if (getPayloadType()->range < distanceToTarget)
		return false;
	if (!type->launcher)
	{
		return true;
	}
	// Launchers need to additionally confirm a throw trajectory to target
	float ignore1, ignore2;
	return getVelocityForLaunch(*ownerAgent->unit, to, ignore1, ignore2);
};

bool AEquipment::needsReload() const
{
	return type->type == AEquipmentType::Type::Weapon && ammo == 0 && !type->ammo_types.empty();
}

// Alexey Andronov: Istrebitel
// Made up values calculated by trying several throws in game
// This formula closely resembles results I've gotten
// But it may be completely wrong
float AEquipment::getMaxThrowDistance(int weight, int strength, int heightDifference)
{
	static float max = 30.0f;
	if (weight <= 2)
	{
		return max;
	}
	int mod = heightDifference > 0 ? heightDifference : heightDifference * 2;
	return std::max(0.0f, std::min(max, (float)strength / ((float)weight - 1) - 2 + mod));
}

int AEquipment::getThrowPower(int strength, int weight)
{
	// doc/battle-rules-spec.md 4
	const int s = strength;
	const int strength2 = s * 49 * s / 25;
	const int weight2 = weight * weight;
	const int power = (s * 7 / 160 + 16) * (strength2 - weight2) / (strength2 + weight2 * 128);
	return std::max(0, power);
}

int AEquipment::getThrowRange(int power)
{
	return (int)std::round(power * power * 250.0 / 121.0) / 24;
}

int AEquipment::getThrowRise(int power)
{
	return (int)std::round(power * power * 125.0 / 121.0) / 40;
}

int AEquipment::getThrowPower(const BattleUnit &unit) const
{
	// x0.9 from the left hand, /4 with a fatal wound in the throwing arm (humanoids only); an item
	// not in a hand is weakened only when both arms are wounded (doc/battle-rules-spec.md 4)
	int strength = unit.agent->modified_stats.strength;
	auto wounds = [&unit](BodyPart part)
	{
		auto it = unit.fatalWounds.find(part);
		return it != unit.fatalWounds.end() && it->second > 0;
	};
	const bool humanoid = unit.agent->type->bodyKind < 2;
	if (equippedSlotType == EquipmentSlotType::LeftHand ||
	    equippedSlotType == EquipmentSlotType::RightHand)
	{
		const bool left = equippedSlotType == EquipmentSlotType::LeftHand;
		if (left)
		{
			strength = strength * 9 / 10;
		}
		if (humanoid && wounds(left ? BodyPart::LeftArm : BodyPart::RightArm))
		{
			strength /= 4;
		}
	}
	else if (humanoid && wounds(BodyPart::LeftArm) && wounds(BodyPart::RightArm))
	{
		strength /= 4;
	}
	return getThrowPower(strength, getWeight());
}

// Calculate starting velocity among xy and z to reach target
bool AEquipment::calculateNextVelocityForThrow(float distanceXY, float diffZ, float &velocityXY,
                                               float &velocityZ)
{
	static float dZ = 0.2f;

	// Initial setup
	// Start with X = 2.0f on first try, this is max speed item can have on XY
	if (velocityXY == 0.0f)
	{
		velocityXY = 2.0f;
	}
	else
	{
		velocityXY -= dZ;
	}

	// For simplicity assume moving only along X
	//
	// t = time, in ticks
	// VelocityZ(t) = VelocityZ0 - (Falling_Acceleration / VELOCITY_SCALE_Z) * t;
	// Let:	a = -Falling_acc / VELOCITY_SCALE_Z/ 2 / TICK_SCALE,
	//		b = a + VelocityZ / TICK_SCALE,
	//		c = diffZ
	// z(t) = a*t^2 + b*t + c
	//
	// x = coordinate on the tile grid, in tiles
	// x = t * VelocityX / TICK_SCALE
	// t = x * TICK_SCALE / VelocityX
	//
	// We need to find VelocityZ, given a, t, c, that will produce a desired throw
	// a*t^2 + b*t + c = 0 (hit the target at desired distance)
	// b*t = -c-a*t^2
	// b =  (-c-a*t^2)/t
	// VelocityZ = TICK_SCALE * ((-c -a * t^2) / t - a)
	//
	// However, item must fall from above to the target
	// Therefore, it's VelocityZ when arriving at target must be negative, and big enough
	// If it's not, we must reduce VelocityX

	float a = -FALLING_ACCELERATION_ITEM / VELOCITY_SCALE_BATTLE.z / 2.0f / TICK_SCALE;
	float c = diffZ;
	float t = 0.0f;

	// We will continue reducing velocityXY  until we find such a trajectory
	// that makes the item fall on top of the tile
	while (velocityXY > 0.0f)
	{
		// FIXME: Should we prevent very high Z-trajectories, unrealistic for heavy items?
		t = distanceXY * TICK_SCALE / (velocityXY);
		velocityZ = TICK_SCALE * ((-c - a * t * t) / t - a);
		if (velocityZ - (FALLING_ACCELERATION_ITEM / VELOCITY_SCALE_BATTLE.z) * t < -0.125f)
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

bool AEquipment::getVelocityForThrowLaunch(const BattleUnit *unit, const TileMap &map, int strength,
                                           int weight, Vec3<float> startPos, Vec3<int> target,
                                           float &velocityXY, float &velocityZ, int throwPower)
{
	// Check distance to target
	Vec3<int> pos = startPos;
	Vec3<float> targetVectorXY = target - pos;
	targetVectorXY = {targetVectorXY.x, targetVectorXY.y, 0.0f};
	float distance = glm::length(targetVectorXY);
	if (throwPower >= 0)
	{
		// A unit's throw: the original's range and rise (doc/battle-rules-spec.md 4)
		const int range = getThrowRange(throwPower);
		const int dx = target.x - pos.x, dy = target.y - pos.y;
		if (dx * dx + dy * dy > range * range || target.z - pos.z > getThrowRise(throwPower))
		{
			return false;
		}
	}
	else if (distance >= getMaxThrowDistance(weight, strength, pos.z - target.z))
	{
		return false;
	}

	// Calculate trajectory
	bool valid = true;
	while (AEquipment::calculateNextVelocityForThrow(distance, startPos.z - target.z - 6.0f / 40.0f,
	                                                 velocityXY, velocityZ))
	{
		valid = map.checkThrowTrajectory(unit ? unit->tileObject : nullptr, startPos, target,
		                                 targetVectorXY, velocityXY, velocityZ);
		if (valid)
		{
			break;
		}
	}
	return valid;
}
bool AEquipment::getCanThrow(const TileMap &map, int strength, Vec3<float> startPos,
                             Vec3<int> target)
{
	float nothing1 = 0.0f;
	float nothing2 = 0.0f;
	return getVelocityForThrow(map, strength, startPos, target, nothing1, nothing2);
}

bool AEquipment::getVelocityForThrow(const TileMap &map, int strength, Vec3<float> startPos,
                                     Vec3<int> target, float &velocityXY, float &velocityZ) const
{
	return getVelocityForThrowLaunch(nullptr, map, strength, getWeight(), startPos, target,
	                                 velocityXY, velocityZ);
}

bool AEquipment::getCanThrow(const BattleUnit &unit, Vec3<int> target)
{
	float nothing1 = 0.0f;
	float nothing2 = 0.0f;
	return getVelocityForThrow(unit, target, nothing1, nothing2);
}

bool AEquipment::getVelocityForThrow(const BattleUnit &unit, Vec3<int> target, float &velocityXY,
                                     float &velocityZ) const
{
	return getVelocityForThrowLaunch(
	    &unit, unit.tileObject->map, unit.agent->modified_stats.strength, getWeight(),
	    unit.getThrownItemLocation(), target, velocityXY, velocityZ, getThrowPower(unit));
}

bool AEquipment::getVelocityForLaunch(const BattleUnit &unit, Vec3<int> target, float &velocityXY,
                                      float &velocityZ) const
{
	// Launchers use weapon's projectile speed as their XY speed
	// Item's velocityXY is later multiplied by velocity_scale
	// Projectile's speed is already in that scale, but is later multiplied by velocity_multiplier
	// Therefore we multiply by velocity_mult and divide by scale to convert proj speed to item
	// speed
	velocityXY =
	    (float)getPayloadType()->speed * PROJECTILE_VELOCITY_MULTIPLIER / VELOCITY_SCALE_BATTLE.x;
	return getVelocityForThrowLaunch(&unit, unit.tileObject->map,
	                                 unit.agent->modified_stats.strength, payloadType->weight,
	                                 unit.getThrownItemLocation(), target, velocityXY, velocityZ);
}

sp<Image> AEquipment::getEquipmentArmorImage() const { return this->type->body_sprite; }

sp<Image> AEquipment::getEquipmentImage() const { return this->type->equipscreen_sprite; }

Vec2<int> AEquipment::getEquipmentSlotSize() const { return this->type->equipscreen_size; }

} // namespace OpenApoc
