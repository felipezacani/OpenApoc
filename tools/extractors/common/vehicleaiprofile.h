#pragma once

#include <cstdint>

// These are offsets into UFO2P.EXE (v1.0); the GOG build has the same table at data 0x12D8BE
// (doc/vehicle-ai-spec.md section 1)

#define VEHICLE_AI_PROFILE_COUNT 15
#define VEHICLE_AI_PROFILE_TYPE_COUNT 34
#define VEHICLE_AI_PROFILE_OFFSET_START 0x18EF62
#define VEHICLE_AI_PROFILE_OFFSET_END                                                              \
	(VEHICLE_AI_PROFILE_OFFSET_START +                                                             \
	 VEHICLE_AI_PROFILE_COUNT * sizeof(struct VehicleAIProfileData))

struct VehicleAIProfileData
{
	uint8_t looks_for_targets;
	uint8_t keeps_distance;
	uint8_t keep_distance[VEHICLE_AI_PROFILE_TYPE_COUNT];
	uint8_t may_fire;
	uint8_t may_fire_at[VEHICLE_AI_PROFILE_TYPE_COUNT];
	uint8_t chases;
	uint8_t may_chase[VEHICLE_AI_PROFILE_TYPE_COUNT];
	uint8_t evades;
	uint8_t evades_from[VEHICLE_AI_PROFILE_TYPE_COUNT];
	uint8_t unused1;
	int16_t detection_range;
	int16_t mission_type;
	uint8_t retreat_percent;
	uint8_t unused2;
};
static_assert(sizeof(struct VehicleAIProfileData) == 0x94, "Invalid vehicle_ai_profile size");
