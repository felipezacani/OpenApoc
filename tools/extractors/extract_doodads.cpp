#include "framework/data.h"
#include "framework/framework.h"
#include "game/state/gamestate.h"
#include "game/state/rules/doodadtype.h"
#include "library/strings_format.h"
#include "tools/extractors/common/doodads.h"
#include "tools/extractors/extractors.h"

namespace OpenApoc
{

void InitialGameStateExtractor::extractDoodads(GameState &state) const
{
	// The original's doodads show a new frame every 2 of its ticks, in both games
	// (doc/extracted-data-spec.md section 9); OpenApoc counts doodad time in the original's ticks
	static const int FRAME_TIME = 2;
	static const int frameTTL = 1;
	// The frames of the battle program's doodad record (from 1)
	auto getBattleDoodadFrames = [this](int record)
	{
		std::vector<int> frames;
		const auto data = tacp.doodads->get(record - 1);
		for (int f = 0; f < data.frame_count && f < 20; f++)
		{
			frames.push_back(data.frames[f]);
		}
		return frames;
	};

	// DOODADS UFO2P
	{
		// The original's record for each of these, from 1; 12 is not an original doodad (it is the
		// second half of 11's frames) and is not used
		static const std::vector<int> originalRecord = {1, 2,  3,  4, 5,  6,  7, 8,
		                                                9, 10, 11, 0, 12, 13, 14};

		for (int i = 1; i <= 15; i++)
		{
			auto d = mksp<DoodadType>();
			UString doodad_id;
			switch (i)
			{
				case UFO_DOODAD_1:
					doodad_id = "DOODAD_1_AUTOCANNON";
					break;
				case UFO_DOODAD_2:
					doodad_id = "DOODAD_2_AIRGUARD";
					break;
				case UFO_DOODAD_3:
					doodad_id = "DOODAD_3_EXPLOSION";
					break;
				case UFO_DOODAD_4:
					doodad_id = "DOODAD_4_BLUEDOT";
					break;
				case UFO_DOODAD_5:
					doodad_id = "DOODAD_5_SMOKE_EXPLOSION";
					break;
				case UFO_DOODAD_6:
					doodad_id = "DOODAD_6_DIMENSION_GATE";
					d->repeatable = true;
					break;
				case UFO_DOODAD_7:
					doodad_id = "DOODAD_7_JANITOR";
					break;
				case UFO_DOODAD_8:
					doodad_id = "DOODAD_8_LASER";
					break;
				case UFO_DOODAD_9:
					doodad_id = "DOODAD_9_PLASMA";
					break;
				case UFO_DOODAD_10:
					doodad_id = "DOODAD_10_DISRUPTOR";
					break;
				case UFO_DOODAD_11:
					doodad_id = "DOODAD_11_SUBVERSION_BIG";
					break;
				case UFO_DOODAD_12:
					doodad_id = "DOODAD_12_SUBVERSION_SMALL";
					break;
				case UFO_DOODAD_13:
					doodad_id = "DOODAD_13_SMOKE_FUME";
					d->repeatable = true;
					break;
				case UFO_DOODAD_14:
					doodad_id = "DOODAD_14_INFILTRATION_BIG";
					break;
				case UFO_DOODAD_15:
					doodad_id = "DOODAD_15_INFILTRATION_SMALL";
					break;
			}

			std::vector<int> frames;
			const int record = originalRecord[i - 1];
			if (record > 0)
			{
				const auto data = ufo2p.doodads->get(record - 1);
				for (int f = 0; f < data.frame_count && f < 32; f++)
				{
					frames.push_back(data.frames[f]);
				}
			}
			else
			{
				frames = {108, 109, 110, 111, 112, 113};
			}

			d->imageOffset = CITY_IMAGE_OFFSET;
			d->lifetime = (int)frames.size() * FRAME_TIME;
			for (int j : frames)
			{
				d->frames.push_back(
				    {fw().data->loadImage(format("PCK:xcom3/ufodata/ptang.pck:xcom3/ufodata/"
				                                 "ptang.tab:{0}",
				                                 j)),
				     FRAME_TIME});
			}

			state.doodad_types[doodad_id] = d;
		}
	}

	// DOODADS TACP
	{
		static const std::vector<Vec2<int>> doodadTabOffsets = {
		    {28, 32},   {32, 44},   {44, 52},   {52, 60},   {60, 68},   {115, 126}, {126, 137},
		    {137, 148}, {148, 159}, {159, 170}, {170, 181}, {181, 186}, {186, 192}, {8, 26}};

		for (int i = 16; i <= 29; i++)
		{
			UString id;
			int ttlmult = 1;
			switch (i)
			{
				case CUSTOM_DOODAD_16: // tac 28, 32
					id = "DOODAD_16_BURNING_OBJECT";
					break;
				case CUSTOM_DOODAD_17: // tac 32, 44
					id = "DOODAD_17_FIRE";
					ttlmult = 2;
					break;
				case TAC_DOODAD_18: // tac 44, 52
					id = "DOODAD_18_SMOKE";
					ttlmult = 2;
					break;
				case TAC_DOODAD_19: // tac 52, 60
					id = "DOODAD_19_ALIEN_GAS";
					ttlmult = 2;
					break;
				case TAC_DOODAD_20: // tac 60, 68
					id = "DOODAD_20_STUN_GAS";
					ttlmult = 2;
					break;
				case TAC_DOODAD_21: // tac 115 - 125
					id = "DOODAD_21_AP";
					break;
				case TAC_DOODAD_22: // tac 126 - 136
					id = "DOODAD_22_LASER";
					break;
				case TAC_DOODAD_23: // tac 137 - 147
					id = "DOODAD_23_PLASMA";
					break;
				case TAC_DOODAD_24: // tac 148 - 158
					id = "DOODAD_24_DISRUPTOR";
					break;
				case TAC_DOODAD_25: // tac 159 - 169
					id = "DOODAD_25_DEVASTATOR";
					break;
				case TAC_DOODAD_26: // tac 170 - 180
					id = "DOODAD_26_STUN";
					break;
				case TAC_DOODAD_27: // tac 181 - 185 shield
					id = "DOODAD_27_SHIELD";
					break;
				case TAC_DOODAD_28: // tac 186 - 192
					id = "DOODAD_28_ENZYME";
					break;
				case CUSTOM_DOODAD_29: // tac 8, 26
					id = "DOODAD_29_EXPLODING_TERRAIN";
					break;
			}

			// 16 and 17 are OpenApoc's own; the others are the original's records 18 to 28, and 29
			// is its record 3
			std::vector<int> frames;
			if (i == CUSTOM_DOODAD_16 || i == CUSTOM_DOODAD_17)
			{
				auto tabOffsets = doodadTabOffsets[i - 16];
				for (int j = tabOffsets.x; j < tabOffsets.y; j++)
				{
					frames.push_back(j);
				}
			}
			else
			{
				frames = getBattleDoodadFrames(i == CUSTOM_DOODAD_29 ? 3 : i);
				ttlmult = FRAME_TIME;
			}
			auto d = mksp<DoodadType>();

			// For some reason, not equal to other offsets, which are 23,34?
			// d->imageOffset = { 23,32 };
			// Let's try common one
			// FIXME: ENSURE CORRECT
			d->imageOffset = BATTLE_IMAGE_OFFSET;
			d->lifetime = (int)frames.size() * frameTTL * ttlmult;
			d->repeatable = false;
			for (int j : frames)
			{
				d->frames.push_back(
				    {fw().data->loadImage(format("PCK:xcom3/tacdata/ptang.pck:xcom3/tacdata/"
				                                 "ptang.tab:{0}",
				                                 j)),
				     frameTTL * ttlmult});
			}

			state.doodad_types[id] = d;
		}

		// CUSTOM_DOODAD_30 30 // tac 78, 77
		{
			UString id = "DOODAD_30_EXPLODING_PAYLOAD";
			auto d = mksp<DoodadType>();

			// FIXME: ENSURE CORRECT
			d->imageOffset = BATTLE_IMAGE_OFFSET;
			d->repeatable = false;
			// The original's record 8
			const auto frames = getBattleDoodadFrames(8);
			d->lifetime = (int)frames.size() * FRAME_TIME;
			for (int j : frames)
			{
				d->frames.push_back(
				    {fw().data->loadImage(format("PCK:xcom3/tacdata/ptang.pck:xcom3/tacdata/"
				                                 "ptang.tab:{0}",
				                                 j)),
				     FRAME_TIME});
			}
			state.doodad_types[id] = d;
		}

		// CUSTOM EXPLOSION DOODADS
		{
			// The original's record for each facing
			static const std::vector<int> records = {11, 10, 14, 9, 13, 17, 12, 16, 15};

			static const std::map<int, UString> facingMap = {
			    {0, "00"}, // North West
			    {1, "01"}, // West
			    {2, "10"}, // North
			    {3, "02"}, // South West
			    {4, "11"}, // Center
			    {5, "20"}, // North East
			    {6, "12"}, // South
			    {7, "21"}, // East
			    {8, "22"}, // South East

			    // NW W N SW C NE S E SE

			};

			for (int facing = 0; facing < 9; facing++)
			{
				UString id = format("DOODAD_BATTLE_EXPLOSION_{0}", facingMap.at(facing));
				auto d = mksp<DoodadType>();

				// FIXME: ENSURE CORRECT
				d->imageOffset = BATTLE_IMAGE_OFFSET;
				const auto frames = getBattleDoodadFrames(records[facing]);
				d->lifetime = (int)frames.size() * FRAME_TIME;
				d->repeatable = false;

				for (int idx : frames)
				{
					d->frames.push_back(
					    {fw().data->loadImage(format("PCK:xcom3/tacdata/ptang.pck:xcom3/tacdata/"
					                                 "ptang.tab:{0}",
					                                 idx)),
					     FRAME_TIME});
				}

				state.doodad_types[id] = d;
			}
		}
	}
}

} // namespace OpenApoc
