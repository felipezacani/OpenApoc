// Renderer scene captures.
//
// Builds real game screens from a fresh, unseeded new game, runs a fixed number of updates, draws
// one frame through Framework::renderFrame (stage, tooltip, cursor and scale pass, as the game
// does) and writes the default surface as <output dir>/<scene>.png, with a cases.txt manifest
// like test_render_conformance's. No events are processed and no clock is read, so the same build
// gives the same pictures every run. Run it once per renderer and compare the folders with
// test_render_compare. See doc/sdl-gpu-renderer-plan.md, section 4.2.
//
//   test_render_scenes <output dir> [scene ...] --Framework.Renderers=... --Game.ModPath=...
//
// Needs the game data and the extracted mods (the arena scenes need the full CD). The main menu
// shows the build version, so comparing pictures from two commits differs there by design.
//
// --Scenes.Frames=N then runs each scene for N more frames, as the game loop does (an update,
// drawing, presenting), and logs how long each part took: average, 99th percentile and worst.
// The update is timed apart, so drawing measures the renderer (screens like the city redraw only
// after an update). Presenting includes any wait for the display (section 4.6).
//
// For soak runs (section 4.7): --Scenes.Soak=1 keeps a city at its top speed (turbo whenever the
// game allows it), closes any screen the game opens over the scene and handles queued events each
// frame, as the game loop does (window input included, so soak runs are not repeatable);
// --Scenes.Repeat=N runs the scene list N times in one process, each time with a new game.

#include "forms/ui.h"
#include "framework/configfile.h"
#include "framework/data.h"
#include "framework/framework.h"
#include "framework/image.h"
#include "framework/logger.h"
#include "framework/palette.h"
#include "framework/renderer.h"
#include "framework/stage.h"
#include "framework/video.h"
#include "game/state/city/base.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/ui/arena/arena.h"
#include "game/ui/base/basescreen.h"
#include "game/ui/base/researchscreen.h"
#include "game/ui/base/vequipscreen.h"
#include "game/ui/components/controlgenerator.h"
#include "game/ui/general/aequipscreen.h"
#include "game/ui/general/loadingscreen.h"
#include "game/ui/general/mainmenu.h"
#include "game/ui/general/messagebox.h"
#include "game/ui/general/transactioncontrol.h"
#include "game/ui/tileview/cityview.h"
#include "game/ui/tileview/tileview.h"
#include "game/ui/ufopaedia/ufopaediaview.h"
#include "library/sp.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <future>
#include <iostream>
#include <map>
#include <thread>

using namespace OpenApoc;

static ConfigOptionInt framesOption("Scenes", "Frames",
                                    "Frames to draw each scene after its capture, timed", 0);
static ConfigOptionBool soakOption("Scenes", "Soak",
                                   "While timing, keep a city at top speed and close screens "
                                   "the game opens over the scene",
                                   false);
static ConfigOptionInt repeatOption("Scenes", "Repeat", "Times to run the scene list", 1);

namespace
{

// The game the last scene was built on
sp<GameState> lastGame;

sp<GameState> newGame()
{
	auto state = mksp<GameState>();
	lastGame = state;
	state->loadMods();
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	return state;
}

// Shows one frame of a video, scaled as VideoScreen scales it
class VideoFrameStage : public Stage
{
	sp<FrameImage> frame;
	Vec2<int> position, size;

  public:
	VideoFrameStage(const UString &path, unsigned int frameNumber)
	{
		auto video = fw().data->loadVideo(path);
		if (!video)
		{
			LogError("Cannot load video \"{0}\"", path);
			return;
		}
		Vec2<float> unscaled = video->getVideoSize();
		Vec2<float> display = fw().displayGetSize();
		Vec2<float> factors = display / unscaled;
		float scale = std::min(factors.x, factors.y);
		size = unscaled * scale;
		position = (fw().displayGetSize() / 2) - (size / 2);
		for (unsigned int i = 0; i <= frameNumber; i++)
		{
			auto next = video->popImage();
			if (!next)
				break;
			frame = next;
		}
	}
	void begin() override {}
	void pause() override {}
	void resume() override {}
	void finish() override {}
	void eventOccurred(Event *) override {}
	void update() override {}
	void render() override
	{
		if (!frame)
			return;
		if (frame->palette)
			fw().renderer->setPalette(frame->palette);
		fw().renderer->drawScaled(frame->image, position, size, Renderer::Scaler::Nearest);
	}
	bool isTransition() override { return false; }
};

void show(sp<Stage> stage, StageCmd::Command command = StageCmd::Command::REPLACEALL)
{
	fw().stageQueueCommand({command, stage});
	fw().processStageCommands();
}

void updates(unsigned int count)
{
	for (unsigned int i = 0; i < count; i++)
	{
		fw().stageGetCurrent()->update();
		fw().processStageCommands();
	}
}

// Updates until the current stage is no longer a loading screen (its task finished)
bool waitForLoading()
{
	for (int i = 0; i < 6000; i++)
	{
		if (!std::dynamic_pointer_cast<LoadingScreen>(fw().stageGetCurrent()))
			return true;
		updates(1);
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	LogError("Loading did not finish");
	return false;
}

struct Scene
{
	UString name;
	std::function<bool()> setUp; // false if the scene could not be built
	int maxChannelDelta = 0;
	int maxPixels = 0;
};

std::vector<Scene> buildScenes()
{
	std::vector<Scene> scenes;
	auto add = [&](UString name, std::function<bool()> setUp) { scenes.push_back({name, setUp}); };

	add("main_menu",
	    []()
	    {
		    show(mksp<MainMenu>());
		    updates(10);
		    return true;
	    });
	add("loading_screen",
	    []()
	    {
		    std::promise<void> done;
		    done.set_value();
		    show(mksp<LoadingScreen>(nullptr, done.get_future().share(),
		                             []() -> sp<Stage> { return mksp<MainMenu>(); }));
		    // Draw it before its finished task replaces it: the spinner is a rotated image
		    return true;
	    });
	// The spinner is a rotated RGB image, filtered linearly: GPUs may round the last bit
	// differently
	scenes.back().maxChannelDelta = 1;
	for (unsigned int frame : {250u, 400u, 700u})
	{
		add(format("intro_video_{0}", frame),
		    [frame]()
		    {
			    show(mksp<VideoFrameStage>("SMK:xcom3/smk/intro1.smk", frame));
			    return true;
		    });
	}
	add("city",
	    []()
	    {
		    auto view = mksp<CityView>(newGame());
		    show(view);
		    view->setUpdateSpeed(CityUpdateSpeed::Speed3);
		    updates(300);
		    return true;
	    });
	// The city just after its last base is lost, before the queued GameLost is handled: the city
	// keeps updating in between and once crashed there
	add("city_base_lost",
	    []()
	    {
		    auto state = newGame();
		    auto view = mksp<CityView>(state);
		    show(view);
		    updates(10);
		    state->current_base->die(*state, true);
		    updates(2);
		    return true;
	    });
	add("city_strategy",
	    []()
	    {
		    auto view = mksp<CityView>(newGame());
		    show(view);
		    view->setUpdateSpeed(CityUpdateSpeed::Speed3);
		    updates(300);
		    view->setViewMode(TileViewMode::Strategy);
		    updates(30);
		    return true;
	    });
	add("city_night",
	    []()
	    {
		    // A new game starts at midday: 1 am is in the night palette (pal_03)
		    auto state = newGame();
		    state->gameTime.addTicks(13 * TICKS_PER_HOUR);
		    auto view = mksp<CityView>(state);
		    show(view);
		    updates(30);
		    return true;
	    });
	add("alien_city",
	    []()
	    {
		    // As the debug warp does: with no craft of ours there, the city view would otherwise
		    // switch back to the human city at once
		    auto state = newGame();
		    state->current_city = {state.get(), "CITYMAP_ALIEN"};
		    auto view = mksp<CityView>(state);
		    view->DEBUG_FORCE_ALIEN_DIMENSION = true;
		    show(view);
		    updates(30);
		    return true;
	    });
	add("city_message_box",
	    []()
	    {
		    auto view = mksp<CityView>(newGame());
		    show(view);
		    updates(30);
		    show(mksp<MessageBox>("Renderer test", "A message box over the city, with its text.",
		                          MessageBox::ButtonOptions::YesNo),
		         StageCmd::Command::PUSH);
		    updates(5);
		    return true;
	    });
	add("base_screen",
	    []()
	    {
		    auto state = newGame();
		    show(mksp<CityView>(state));
		    show(mksp<BaseScreen>(state), StageCmd::Command::PUSH);
		    updates(5);
		    return true;
	    });
	add("research_screen",
	    []()
	    {
		    auto state = newGame();
		    show(mksp<CityView>(state));
		    show(mksp<ResearchScreen>(state), StageCmd::Command::PUSH);
		    updates(5);
		    return true;
	    });
	add("ufopaedia",
	    []()
	    {
		    auto state = newGame();
		    show(mksp<CityView>(state));
		    show(mksp<UfopaediaView>(state), StageCmd::Command::PUSH);
		    updates(5);
		    return true;
	    });
	add("vehicle_equip",
	    []()
	    {
		    auto state = newGame();
		    show(mksp<CityView>(state));
		    show(mksp<VEquipScreen>(state), StageCmd::Command::PUSH);
		    updates(5);
		    return true;
	    });
	add("agent_equip",
	    []()
	    {
		    auto state = newGame();
		    show(mksp<CityView>(state));
		    show(mksp<AEquipScreen>(state), StageCmd::Command::PUSH);
		    updates(5);
		    return true;
	    });
	add("vehicle_arena",
	    []()
	    {
		    show(createArena(ArenaType::Vehicle));
		    if (!waitForLoading())
			    return false;
		    updates(200);
		    return true;
	    });
	add("ground_arena",
	    []()
	    {
		    show(createArena(ArenaType::Ground));
		    if (!waitForLoading())
			    return false;
		    updates(200);
		    return true;
	    });
	add("ground_arena_strategy",
	    []()
	    {
		    show(createArena(ArenaType::Ground));
		    if (!waitForLoading())
			    return false;
		    updates(50);
		    auto view = std::dynamic_pointer_cast<TileView>(fw().stageGetCurrent());
		    if (!view)
		    {
			    LogError("The ground arena is not a tile view");
			    return false;
		    }
		    view->setViewMode(TileViewMode::Strategy);
		    updates(10);
		    return true;
	    });
	return scenes;
}

} // anonymous namespace

// Average, 99th percentile and worst of a list of times
static UString describeTimes(std::vector<float> times)
{
	std::sort(times.begin(), times.end());
	float total = 0;
	for (auto t : times)
		total += t;
	return format("average {0:.3f} ms, 99th percentile {1:.3f} ms, worst {2:.3f} ms",
	              total / times.size(), times[times.size() * 99 / 100], times.back());
}

static void timeFrames(Framework &fw, const UString &name, int frames)
{
	if (frames <= 0)
		return;
	std::vector<float> updateMs, drawMs, presentMs;
	const bool soak = soakOption.get();
	const auto sceneStage = fw.stageGetCurrent();
	for (int i = 0; i < frames; i++)
	{
		if (soak)
		{
			fw.processEvents();
			fw.processStageCommands();
			// Closing the window ends the program, as in the game
			if (!fw.stageGetCurrent())
			{
				LogWarning("Scene \"{0}\": the window was closed after {1} frames", name, i);
				return;
			}
			while (fw.stageGetCurrent() != sceneStage && fw.stageGetPrevious())
			{
				fw.stageQueueCommand({StageCmd::Command::POP});
				fw.processStageCommands();
			}
			if (auto city = std::dynamic_pointer_cast<CityView>(sceneStage))
				city->setUpdateSpeed(CityUpdateSpeed::Speed5);
		}
		auto updateStart = std::chrono::steady_clock::now();
		updates(1);
		auto start = std::chrono::steady_clock::now();
		updateMs.push_back(std::chrono::duration<float, std::milli>(start - updateStart).count());
		if (!fw.renderFrame())
			return;
		auto drawn = std::chrono::steady_clock::now();
		fw.renderer->present();
		auto presented = std::chrono::steady_clock::now();
		drawMs.push_back(std::chrono::duration<float, std::milli>(drawn - start).count());
		presentMs.push_back(std::chrono::duration<float, std::milli>(presented - drawn).count());
	}
	LogInfo("Scene \"{0}\" over {1} frames on {2}: updating {3}; drawing {4}; presenting {5}", name,
	        frames, fw.renderer->getName(), describeTimes(updateMs), describeTimes(drawMs),
	        describeTimes(presentMs));
	if (lastGame)
		LogInfo("Game time: day {0}, {1:02}:00", lastGame->gameTime.getDay(),
		        lastGame->gameTime.getHours());
}

int main(int argc, char **argv)
{
	config().addPositionalArgument("output", "Folder to write the scene pictures into");
	config().addPositionalArgument("scenes",
	                               "Scenes to capture, separated by commas (default all)");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	UString output = config().getString("output");
	if (output.empty())
	{
		std::cerr << "Must give an output folder\n";
		config().showHelp();
		return EXIT_FAILURE;
	}
	std::vector<UString> wanted;
	if (!config().getString("scenes").empty())
		wanted = split(config().getString("scenes"), ",");

	Framework fw("OpenApoc", true);
	LogInfo("Scenes on renderer \"{0}\"", fw.renderer->getName());
	// What Framework::run does before its first frame, then what BootUp does before the first
	// screen, in that order (the palette is loaded before the mod data paths change)
	auto firstPalette = fw.data->loadPalette("xcom3/ufodata/pal_06.dat");
	if (!firstPalette)
	{
		LogError("Cannot load the first palette");
		return EXIT_FAILURE;
	}
	fw.renderer->setPalette(firstPalette);
	fw.setupModDataPaths();
	ui();

	std::ofstream manifest(output + "/cases.txt");
	if (!manifest)
	{
		std::cerr << "Cannot write to \"" << output << "\"\n";
		return EXIT_FAILURE;
	}
	manifest << "# renderer " << fw.renderer->getName() << "\n";
	int failures = 0;
	bool windowClosed = false;
	for (int run = 0; run < repeatOption.get() && !windowClosed; run++)
		for (auto &scene : buildScenes())
		{
			if (!wanted.empty() &&
			    std::find(wanted.begin(), wanted.end(), scene.name) == wanted.end())
				continue;
			LogInfo("Scene \"{0}\"", scene.name);
			if (!scene.setUp() || !fw.renderFrame())
			{
				LogError("Scene \"{0}\" could not be drawn", scene.name);
				failures++;
				continue;
			}
			auto def = fw.renderer->getDefaultSurface();
			auto picture =
			    def->rendererPrivateData ? def->rendererPrivateData->readBack() : nullptr;
			if (!picture || !fw.data->writeImage(output + "/" + scene.name + ".png", picture))
			{
				LogError("Scene \"{0}\": no picture", scene.name);
				failures++;
				continue;
			}
			manifest << scene.name << " " << scene.maxChannelDelta << " " << scene.maxPixels
			         << "\n";
			timeFrames(fw, scene.name, framesOption.get());
			windowClosed = !fw.stageGetCurrent();
			if (windowClosed)
				break;
		}
	// Leave nothing running before the framework goes
	lastGame.reset();
	fw.stageQueueCommand({StageCmd::Command::QUIT});
	fw.processStageCommands();
	// What main does after the game loop
	UI::unload();
	ControlGenerator::unload();
	TransactionControl::releaseResources();
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
