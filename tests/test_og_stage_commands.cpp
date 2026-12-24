// A stage command queued while the framework carries out the frame's commands is carried out in
// the same pass. The skirmish relies on it: closing the equip screen resumes the skirmish stage,
// which queues the battle briefing.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/stage.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

class TestStage : public Stage
{
  public:
	sp<Stage> onResume;
	void begin() override {}
	void pause() override {}
	void resume() override
	{
		if (onResume)
		{
			auto next = onResume;
			onResume = nullptr;
			fw().stageQueueCommand({StageCmd::Command::REPLACEALL, next});
		}
	}
	void finish() override {}
	void eventOccurred(Event *) override {}
	void update() override {}
	void render() override {}
	bool isTransition() override { return false; }
};

} // namespace

int main(int argc, char **argv)
{
	// Registered like the other game state tests; the state is not needed here
	config().addPositionalArgument("common", "Common gamestate (unused)");
	config().addPositionalArgument("gamestate", "Gamestate (unused)");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	Framework fw("OpenApoc", false);

	auto skirmish = mksp<TestStage>();
	auto equip = mksp<TestStage>();
	auto briefing = mksp<TestStage>();
	skirmish->onResume = briefing;

	fw.stageQueueCommand({StageCmd::Command::PUSH, skirmish});
	fw.stageQueueCommand({StageCmd::Command::PUSH, equip});
	fw.processStageCommands();
	if (fw.stageGetCurrent() != equip)
	{
		LogError("FAILED: the equip stage is not current after the pushes");
		return EXIT_FAILURE;
	}

	// Closing the equip stage resumes the skirmish, which queues the briefing
	fw.stageQueueCommand({StageCmd::Command::POP});
	fw.processStageCommands();
	if (fw.stageGetCurrent() != briefing)
	{
		LogError("FAILED: the command queued by the resumed stage was dropped");
		return EXIT_FAILURE;
	}
	fw.stageQueueCommand({StageCmd::Command::QUIT});
	fw.processStageCommands();
	LogInfo("test_og_stage_commands passed");
	return EXIT_SUCCESS;
}
