#include "framework/framework.h"
#include "framework/ThreadPool/ThreadPool.h"
#include "framework/apocresources/cursor.h"
#include "framework/configfile.h"
#include "framework/data.h"
#include "framework/event.h"
#include "framework/filesystem.h"
#include "framework/fixedstep.h"
#include "framework/image.h"
#include "framework/jukebox.h"
#include "framework/logger_file.h"
#include "framework/logger_sdldialog.h"
#include "framework/options.h"
#include "framework/renderer.h"
#include "framework/renderer_interface.h"
#include "framework/sound_interface.h"
#include "framework/stagestack.h"
#include "library/sp.h"
#include "library/xorshift.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <list>
#include <map>
#include <string_view>
#include <vector>

#ifdef __APPLE__
// Used for NASTY chdir() app bundle hacks
#include <unistd.h>
#endif

#ifdef _WIN32
// windows.h does all kinds of polluting defines/namespace stuff, so try to avoid that
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

// Use physfs to get prefs dir
#include <physfs.h>

using namespace OpenApoc;

namespace OpenApoc
{

UString Framework::getDataDir() const { return Options::dataPathOption.get(); }

UString Framework::getCDPath() const { return Options::cdPathOption.get(); }

Framework *Framework::instance = nullptr;
class FrameworkPrivate
{
  private:
	friend class Framework;
	bool quitProgram;
	// How far the frame being drawn is from the last update towards the next (FixedStep)
	float frameAlpha = 1.0f;
	// Updates run before the frame being drawn (1 without FixedStep)
	unsigned int updatesThisFrame = 1;

	SDL_DisplayMode screenMode;
	SDL_Window *window;
	SDL_GLContext context;

	std::map<UString, std::unique_ptr<RendererFactory>> registeredRenderers;
	std::map<UString, std::unique_ptr<SoundBackendFactory>> registeredSoundBackends;

	std::list<up<Event>> eventQueue;
	std::mutex eventQueueLock;

	StageStack ProgramStages;
	sp<Surface> defaultSurface;
	// The display size may be scaled up to windowSize
	Vec2<int> displaySize;
	Vec2<int> windowSize;
	// The part of the window the display is shown in, in window coordinates
	Vec2<float> presentPosition = {0, 0};
	Vec2<float> presentSize = {0, 0};

	sp<Surface> scaleSurface;
	// Whether the renderer scales the frame into the window itself, so the display can change
	// size while the game runs
	bool rendererScales = false;
	unsigned int displayGeneration = 0;
	up<ThreadPool> threadPool;

	std::atomic<int> toolTipTimerId = 0;
	up<Event> toolTipTimerEvent;
	sp<Image> toolTipImage;
	Vec2<int> toolTipPosition;

	FrameworkPrivate()
	    : quitProgram(false), window(nullptr), context(0), displaySize(0, 0), windowSize(0, 0)
	{
		int threadPoolSize = Options::threadPoolSizeOption.get();
		if (threadPoolSize > 0)
		{
			LogInfo("Set thread pool size to {0}", threadPoolSize);
		}
		else if (std::thread::hardware_concurrency() != 0)
		{
			threadPoolSize = std::thread::hardware_concurrency();
			LogInfo("Set thread pool size to reported HW concurrency of {0}", threadPoolSize);
		}
		else
		{
			threadPoolSize = 2;
			LogInfo("Failed to get HW concurrency, falling back to pool size {0}", threadPoolSize);
		}

		this->threadPool.reset(new ThreadPool(threadPoolSize));
	}
};

Framework::Framework(const UString programName, bool createWindow)
    : p(new FrameworkPrivate), programName(programName), createWindow(createWindow)
{
	LogInfo("Starting framework");

	if (this->instance)
	{
		LogError("Multiple Framework instances created");
	}

	this->instance = this;

#ifdef __APPLE__
	{
		// FIXME: A hack to set the working directory to the Resources directory in the app bundle.
		const char *basePath = SDL_GetBasePath();
		// FIXME: How to check we're being run from the app bundle and not directly from the
		// terminal? On my testing (macos 10.15.1 19B88) it seems to have a "/" working directory,
		// which is unlikely in terminal use, so use that?
		if (fs::current_path() == "/")
		{
			LogWarning("Setting working directory to \"{0}\"", basePath);
			chdir(basePath);
		}
		else
		{
			LogWarning("Leaving default working directory \"{0}\"", fs::current_path().string());
		}
	}
#endif

	if (!PHYSFS_isInit())
	{
		if (PHYSFS_init(programName.c_str()) == 0)
		{
			PHYSFS_ErrorCode error = PHYSFS_getLastErrorCode();
			LogError("Failed to init code {0} PHYSFS: {1}", (int)error,
			         PHYSFS_getErrorByCode(error));
		}
	}
#ifdef ANDROID
	SDL_SetHint(SDL_HINT_ANDROID_SEPARATE_MOUSE_AND_TOUCH, "1");
#endif
	// Full screen on macOS covers the display at once, as on the other systems, instead of
	// moving to a Space of its own: that move happens later, if at all (not for a window
	// started in the background), so the game could not take the new size when it switches
	SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, "0");
	// Initialize subsystems separately?
	if (!SDL_Init(SDL_INIT_EVENTS))
	{
		LogError("Cannot init SDL");
		LogError("SDL error: {0}", SDL_GetError());
		p->quitProgram = true;
		return;
	}
	if (createWindow)
	{
		if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
		{
			LogError("Cannot init SDL_VIDEO - \"{0}\"", SDL_GetError());
			p->quitProgram = true;
			return;
		}
	}
	LogInfo("Loading config\n");
	p->quitProgram = false;
	UString settingsPath(PHYSFS_getPrefDir(PROGRAM_ORGANISATION, PROGRAM_NAME));
	settingsPath += "/settings.cfg";

	UString logPath(PHYSFS_getPrefDir(PROGRAM_ORGANISATION, PROGRAM_NAME));
	std::ifstream portableFile("./portable.txt");
	if (portableFile)
	{
		logPath = ".";
	}

	logPath += "/log.txt";

	// Only when asked for (Logger.FileLevel): at info level a long run writes gigabytes.
	// Warnings and errors always go to the console.
	if (Options::fileLogLevelOption.get() > 0)
	{
		enableFileLogger(logPath.c_str());
	}

	Options::dumpOptionsToLog();

	std::vector<UString> resourcePaths;
	resourcePaths.push_back(Options::cdPathOption.get());
	resourcePaths.push_back(Options::dataPathOption.get());

	this->data.reset(Data::createData(resourcePaths));

	auto testFile = this->data->fs.open("music");
	if (!testFile)
	{
		LogError("Failed to open \"music\" from the CD - likely the cd couldn't be loaded or paths "
		         "are incorrect if using an extracted CD image");
	}

	auto testFile2 = this->data->fs.open("filedoesntexist");
	if (testFile2)
	{
		LogError("Succeeded in opening \"FileDoesntExist\" - either you have the weirdest filename "
		         "preferences or something is wrong");
	}
	srand(static_cast<unsigned int>(SDL_GetTicks()));

	if (createWindow)
	{
		displayInitialise();
		enableSDLDialogLogger(p->window);
	}
	audioInitialise(!createWindow);
}

Framework::~Framework()
{
	LogInfo("Destroying framework");
	// Stop any audio first, as if you've got ongoing music/samples it could call back into the
	// framework for the threadpool/data read/all kinda of stuff it shouldn't do on a
	// half-destroyed framework
	audioShutdown();
	LogInfo("Stopping threadpool");
	p->threadPool.reset();
	LogInfo("Clearing stages");
	p->ProgramStages.clear();
	LogInfo("Saving config");
	if (config().getBool("Config.Save"))
		config().save();

	LogInfo("Shutdown");
	// Make sure we destroy the data implementation before the renderer to ensure any possibly
	// cached images are already destroyed
	this->data.reset();
	if (createWindow)
	{
		displayShutdown();
	}
	LogInfo("SDL shutdown");
	PHYSFS_deinit();
	SDL_Quit();
	instance = nullptr;
}

Framework &Framework::getInstance()
{
	if (!instance)
	{
		LogError("Framework::getInstance() called with no live Framework");
	}
	return *instance;
}
Framework *Framework::tryGetInstance() { return instance; }

void Framework::run(sp<Stage> initialStage)
{
	size_t frameCount = Options::frameLimit.get();
	if (!createWindow)
	{
		LogError("Trying to run framework without window");
		return;
	}
	size_t frame = 0;
	LogInfo("Program loop started");

	// Framework.FrameInterpolation: 60 updates a second whatever the frame rate, and TargetFPS
	// caps drawing only (doc/frame-interpolation-plan.md). Without it, one update a frame, so
	// TargetFPS is the game speed. TargetFPS 0 (the default) is automatic: 60 without
	// interpolation; with it, the refresh rate of the window's display, or vsync alone when
	// SwapInterval asks for it.
	const bool interpolate = Options::frameInterpolation.get();
	const int targetFPS = Options::targetFPS.get();
	const bool followDisplay = interpolate && targetFPS <= 0;
	const bool vsync = Options::swapInterval.get() != 0;
	// Frames a second, 0 for not paced; following the display, the first frame sets it
	float drawRate = followDisplay ? -1.0f : targetFPS > 0 ? targetFPS : 60.0f;
	auto frameDuration = [](float rate)
	{ return std::chrono::nanoseconds(rate > 0 ? (int64_t)(1e9 / rate) : 0); };
	auto target_frame_duration = frameDuration(std::max(drawRate, 0.0f));
	bool paced = drawRate > 0;
	FixedStep fixedStep;
	auto last_frame_time = std::chrono::steady_clock::now();
	unsigned int updatesSinceLog = 0;

	p->ProgramStages.push(initialStage);

	this->renderer->setPalette(this->data->loadPalette("xcom3/ufodata/pal_06.dat"));
	auto expected_frame_time = std::chrono::steady_clock::now();

	bool frame_time_limited_warning_shown = false;

	// Framework.FrameTimeLog: the time from the start of each frame to its present, logged as
	// average, 99th percentile and worst every 600 frames. Vsync waits count, so measure with
	// SwapInterval=0.
	const bool logFrameTimes = Options::frameTimeLog.get();
	std::vector<float> frameTimesMs;

	while (!p->quitProgram)
	{
		if (followDisplay)
		{
			// Read every frame: the window can move to a display with another rate
			const float rate = vsync ? 0.0f : displayRefreshRate();
			if (rate != drawRate)
			{
				LogInfo("Drawing paced by {0}",
				        rate > 0 ? format("the display's refresh rate, {0:.2f} Hz", rate)
				                 : UString("vsync"));
				drawRate = rate;
				target_frame_duration = frameDuration(drawRate);
				paced = drawRate > 0;
				expected_frame_time = std::chrono::steady_clock::now();
			}
		}
		auto frame_time_now = std::chrono::steady_clock::now();
		if (paced && expected_frame_time > frame_time_now)
		{
			auto time_to_sleep = expected_frame_time - frame_time_now;
			auto time_to_sleep_us =
			    std::chrono::duration_cast<std::chrono::microseconds>(time_to_sleep);
			LogDebug("sleeping for {0} us", time_to_sleep_us.count());
			std::this_thread::sleep_for(time_to_sleep);
			continue;
		}
		if (interpolate && frame_time_now > expected_frame_time + target_frame_duration)
		{
			// Behind (a stall, a battle loading): with the game's speed not tied to frames,
			// catching up would only draw frames back to back, so the schedule starts again
			expected_frame_time = frame_time_now;
		}
		expected_frame_time += target_frame_duration;
		frame++;

		if (paced && !frame_time_limited_warning_shown &&
		    frame_time_now > expected_frame_time + 5 * target_frame_duration)
		{
			frame_time_limited_warning_shown = true;
			LogWarning("Over 5 frames behind - likely vsync limited?");
		}

		processEvents();

		if (p->ProgramStages.isEmpty())
		{
			break;
		}
		if (interpolate)
		{
			const int updates = fixedStep.advance(frame_time_now - last_frame_time);
			for (int i = 0; i < updates && !p->ProgramStages.isEmpty(); i++)
			{
				p->ProgramStages.current()->update();
				processStageCommands();
			}
			updatesSinceLog += updates;
			p->frameAlpha = fixedStep.alpha();
			p->updatesThisFrame = updates;
		}
		else
		{
			p->ProgramStages.current()->update();
			updatesSinceLog++;
		}
		last_frame_time = frame_time_now;

		processStageCommands();

		if (renderFrame())
		{
			renderer->present();
		}
		if (logFrameTimes)
		{
			frameTimesMs.push_back(std::chrono::duration<float, std::milli>(
			                           std::chrono::steady_clock::now() - frame_time_now)
			                           .count());
			if (frameTimesMs.size() == 600)
			{
				float total = 0;
				for (auto t : frameTimesMs)
					total += t;
				std::sort(frameTimesMs.begin(), frameTimesMs.end());
				LogInfo("Frame time over 600 frames: average {0:.2f} ms, 99th percentile {1:.2f} "
				        "ms, worst {2:.2f} ms, {3} updates ({4})",
				        total / frameTimesMs.size(), frameTimesMs[593], frameTimesMs.back(),
				        updatesSinceLog, renderer->getName());
				frameTimesMs.clear();
				updatesSinceLog = 0;
			}
		}
		if (frameCount && frame == frameCount)
		{
			LogWarning("Quitting hitting frame count limit of {0}", (unsigned long long)frame);
			p->quitProgram = true;
		}
	}
}

float Framework::frameAlpha() const { return p->frameAlpha; }

float Framework::displayRefreshRate() const
{
	constexpr float UNKNOWN_RATE = 60.0f;
	if (!p->window)
	{
		return UNKNOWN_RATE;
	}
	const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(p->window));
	if (!mode || mode->refresh_rate <= 0)
	{
		return UNKNOWN_RATE;
	}
	return mode->refresh_rate;
}

void Framework::setFrameAlpha(float alpha) { p->frameAlpha = alpha; }

unsigned int Framework::updatesThisFrame() const { return p->updatesThisFrame; }

bool Framework::renderFrame()
{
	auto surface = p->scaleSurface ? p->scaleSurface : p->defaultSurface;
	RendererSurfaceBinding b(*this->renderer, surface);
	{
		this->renderer->clear();
	}
	if (p->ProgramStages.isEmpty())
	{
		return false;
	}
	p->ProgramStages.current()->render();
	if (p->toolTipImage)
	{
		renderer->draw(p->toolTipImage, p->toolTipPosition);
	}
	this->cursor->render();
	if (p->scaleSurface)
	{
		RendererSurfaceBinding scaleBind(*this->renderer, p->defaultSurface);
		this->renderer->clear();
		this->renderer->drawScaled(p->scaleSurface, {0, 0}, p->windowSize);
	}
	this->renderer->flush();
	this->renderer->newFrame();
	return true;
}

void Framework::processStageCommands()
{
	// Commands queued while these are carried out (a stage resumed by a POP that starts the next
	// screen, or a stage torn down by REPLACEALL) are carried out in the same pass, as the list
	// iteration did before it was changed to iterate a copy. Taking each command off the front
	// keeps that safe when the stage stack is cleared.
	while (!stageCommands.empty())
	{
		const StageCmd cmd = stageCommands.front();
		stageCommands.pop_front();
		switch (cmd.cmd)
		{
			case StageCmd::Command::CONTINUE:
				break;
			case StageCmd::Command::REPLACE:
				p->ProgramStages.pop();
				p->ProgramStages.push(cmd.nextStage);
				break;
			case StageCmd::Command::REPLACEALL:
				p->ProgramStages.clear();
				p->ProgramStages.push(cmd.nextStage);
				break;
			case StageCmd::Command::PUSH:
				p->ProgramStages.push(cmd.nextStage);
				break;
			case StageCmd::Command::POP:
				p->ProgramStages.pop();
				break;
			case StageCmd::Command::QUIT:
				p->quitProgram = true;
				p->ProgramStages.clear();
				break;
		}
		if (p->quitProgram)
		{
			break;
		}
	}
	stageCommands.clear();
}

enum class ScreenMode
{
	Unknown,
	Windowed,
	FullScreen,
	Borderless
};

static ScreenMode optionsScreenMode()
{
	constexpr std::array<std::pair<std::string_view, ScreenMode>, 3> mode_names = {
	    {{"windowed", ScreenMode::Windowed},
	     {"fullscreen", ScreenMode::FullScreen},
	     {"borderless", ScreenMode::Borderless}}};

	for (const auto &mode_name : mode_names)
	{
		if (Options::screenModeOption.get() == mode_name.first)
		{
			return mode_name.second;
		}
	}
	return ScreenMode::Unknown;
}

void Framework::processEvents()
{
	if (p->ProgramStages.isEmpty())
	{
		p->quitProgram = true;
		return;
	}

	// TODO: Consider threading the translation
	translateSdlEvents();

	while (p->eventQueue.size() > 0 && !p->ProgramStages.isEmpty())
	{
		up<Event> e;
		{
			std::lock_guard<std::mutex> l(p->eventQueueLock);
			e = std::move(p->eventQueue.front());
			p->eventQueue.pop_front();
		}
		if (!e)
		{
			LogError("Invalid event on queue");
			continue;
		}
		// Headless runs have no cursor
		if (this->cursor)
		{
			this->cursor->eventOccured(e.get());
		}
		if (e->type() == EVENT_KEY_DOWN)
		{
			if (e->keyboard().KeyCode == SDLK_PRINTSCREEN)
			{
				int screenshotId = 0;
				UString screenshotName;
				do
				{
					screenshotName = format("screenshot{0:03}.png", screenshotId);
					screenshotId++;
				} while (fs::exists(fs::path(screenshotName)));
				LogWarning("Writing screenshot to \"{0}\"", screenshotName);
				if (!p->defaultSurface->rendererPrivateData)
				{
					LogWarning("No renderer data on surface - nothing drawn yet?");
				}
				else
				{
					auto img = p->defaultSurface->rendererPrivateData->readBack();
					if (!img)
					{
						LogWarning("No image returned");
					}
					else
					{
						this->threadPoolTaskEnqueue(
						    [img, screenshotName]
						    {
							    auto ret = fw().data->writeImage(screenshotName, img);
							    if (!ret)
							    {
								    LogWarning("Failed to write screenshot");
							    }
							    else
							    {
								    LogWarning("Wrote screenshot to \"{0}\"", screenshotName);
							    }
						    });
					}
				}
			}
		}
		switch (e->type())
		{
			case EVENT_WINDOW_CLOSED:
				shutdownFramework();
				return;
			default:
				p->ProgramStages.current()->eventOccurred(e.get());
				break;
		}
	}
	/* Drop any events left in the list, as it's possible an event caused the last stage to pop
	 * with events outstanding, but they can safely be ignored as we're quitting anyway */
	{
		std::lock_guard<std::mutex> l(p->eventQueueLock);
		p->eventQueue.clear();
	}
}

void Framework::pushEvent(up<Event> e)
{
	std::lock_guard<std::mutex> l(p->eventQueueLock);
	p->eventQueue.push_back(std::move(e));
}

void Framework::pushEvent(Event *e) { this->pushEvent(up<Event>(e)); }

void Framework::translateSdlEvents()
{
	SDL_Event e;
	Event *fwE;
	bool touch_events_enabled = Options::optionEnableTouchEvents.get();

	// FIXME: That's not the right way to figure out the primary finger!
	SDL_FingerID primaryFingerID = 0; // 0 is never a valid finger ID
	int numTouchDevices = 0;
	SDL_TouchID *touchDevices = SDL_GetTouchDevices(&numTouchDevices);
	if (touchDevices && numTouchDevices > 0)
	{
		int numFingers = 0;
		SDL_Finger **fingers = SDL_GetTouchFingers(touchDevices[0], &numFingers);
		if (fingers && numFingers > 0)
		{
			primaryFingerID = fingers[0]->id;
		}
		SDL_free(fingers);
	}
	SDL_free(touchDevices);

	while (SDL_PollEvent(&e))
	{
		switch (e.type)
		{
			case SDL_EVENT_QUIT:
				fwE = new DisplayEvent(EVENT_WINDOW_CLOSED);
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_JOYSTICK_ADDED:
			case SDL_EVENT_JOYSTICK_REMOVED:
				// FIXME: Do nothing?
				break;
			case SDL_EVENT_KEY_DOWN:
				fwE = new KeyboardEvent(EVENT_KEY_DOWN);
				fwE->keyboard().KeyCode = e.key.key;
				fwE->keyboard().ScanCode = e.key.scancode;
				fwE->keyboard().Modifiers = e.key.mod;
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_KEY_UP:
				fwE = new KeyboardEvent(EVENT_KEY_UP);
				fwE->keyboard().KeyCode = e.key.key;
				fwE->keyboard().ScanCode = e.key.scancode;
				fwE->keyboard().Modifiers = e.key.mod;
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_TEXT_INPUT:
				fwE = new TextEvent();
				fwE->text().Input = e.text.text;
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_TEXT_EDITING:
				// FIXME: Do nothing?
				break;
			case SDL_EVENT_MOUSE_MOTION:
				fwE = new MouseEvent(EVENT_MOUSE_MOVE);
				fwE->mouse().X = coordWindowToDisplayX(static_cast<int>(e.motion.x));
				fwE->mouse().Y = coordWindowToDisplayY(static_cast<int>(e.motion.y));
				fwE->mouse().DeltaX = static_cast<int>(e.motion.xrel);
				fwE->mouse().DeltaY = static_cast<int>(e.motion.yrel);
				fwE->mouse().WheelVertical = 0;   // These should be handled
				fwE->mouse().WheelHorizontal = 0; // in a separate event
				fwE->mouse().Button = e.motion.state;
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_MOUSE_WHEEL:
				// FIXME: Check these values for sanity
				fwE = new MouseEvent(EVENT_MOUSE_SCROLL);
				// Since I'm using some variables that are not used anywhere else,
				// this code should be in its own small block.
				{
					float mx, my;
					fwE->mouse().Button = SDL_GetMouseState(&mx, &my);
					fwE->mouse().X = coordWindowToDisplayX(static_cast<int>(mx));
					fwE->mouse().Y = coordWindowToDisplayY(static_cast<int>(my));
					fwE->mouse().DeltaX = 0; // FIXME: This might cause problems?
					fwE->mouse().DeltaY = 0;
					// Whole scroll "ticks", like SDL2 reported
					fwE->mouse().WheelVertical = e.wheel.integer_y;
					fwE->mouse().WheelHorizontal = e.wheel.integer_x;
				}
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
				fwE = new MouseEvent(EVENT_MOUSE_DOWN);
				fwE->mouse().X = coordWindowToDisplayX(static_cast<int>(e.button.x));
				fwE->mouse().Y = coordWindowToDisplayY(static_cast<int>(e.button.y));
				fwE->mouse().DeltaX = 0; // FIXME: This might cause problems?
				fwE->mouse().DeltaY = 0;
				fwE->mouse().WheelVertical = 0;
				fwE->mouse().WheelHorizontal = 0;
				fwE->mouse().Button = SDL_BUTTON_MASK(e.button.button);
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_MOUSE_BUTTON_UP:
				fwE = new MouseEvent(EVENT_MOUSE_UP);
				fwE->mouse().X = coordWindowToDisplayX(static_cast<int>(e.button.x));
				fwE->mouse().Y = coordWindowToDisplayY(static_cast<int>(e.button.y));
				fwE->mouse().DeltaX = 0; // FIXME: This might cause problems?
				fwE->mouse().DeltaY = 0;
				fwE->mouse().WheelVertical = 0;
				fwE->mouse().WheelHorizontal = 0;
				fwE->mouse().Button = SDL_BUTTON_MASK(e.button.button);
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_FINGER_DOWN:
				if (!touch_events_enabled)
					break;
				fwE = new FingerEvent(EVENT_FINGER_DOWN);
				fwE->finger().X = static_cast<int>(e.tfinger.x * displayGetWidth());
				fwE->finger().Y = static_cast<int>(e.tfinger.y * displayGetHeight());
				fwE->finger().DeltaX = static_cast<int>(e.tfinger.dx * displayGetWidth());
				fwE->finger().DeltaY = static_cast<int>(e.tfinger.dy * displayGetHeight());
				fwE->finger().Id = static_cast<int>(e.tfinger.fingerID);
				fwE->finger().IsPrimary =
				    e.tfinger.fingerID == primaryFingerID; // FIXME: Try to remember the ID of
				                                           // the first touching finger!
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_FINGER_UP:
				if (!touch_events_enabled)
					break;
				fwE = new FingerEvent(EVENT_FINGER_UP);
				fwE->finger().X = static_cast<int>(e.tfinger.x * displayGetWidth());
				fwE->finger().Y = static_cast<int>(e.tfinger.y * displayGetHeight());
				fwE->finger().DeltaX = static_cast<int>(e.tfinger.dx * displayGetWidth());
				fwE->finger().DeltaY = static_cast<int>(e.tfinger.dy * displayGetHeight());
				fwE->finger().Id = static_cast<int>(e.tfinger.fingerID);
				fwE->finger().IsPrimary =
				    e.tfinger.fingerID == primaryFingerID; // FIXME: Try to remember the ID of
				                                           // the first touching finger!
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_FINGER_MOTION:
				if (!touch_events_enabled)
					break;
				fwE = new FingerEvent(EVENT_FINGER_MOVE);
				fwE->finger().X = static_cast<int>(e.tfinger.x * displayGetWidth());
				fwE->finger().Y = static_cast<int>(e.tfinger.y * displayGetHeight());
				fwE->finger().DeltaX = static_cast<int>(e.tfinger.dx * displayGetWidth());
				fwE->finger().DeltaY = static_cast<int>(e.tfinger.dy * displayGetHeight());
				fwE->finger().Id = static_cast<int>(e.tfinger.fingerID);
				fwE->finger().IsPrimary =
				    e.tfinger.fingerID == primaryFingerID; // FIXME: Try to remember the ID of
				                                           // the first touching finger!
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
				// The window moved to a display with another pixel density
				updateDisplaySize();
				break;
			case SDL_EVENT_WINDOW_RESIZED:
				updateDisplaySize();
				// A window the player sized opens at that size next time
				if (p->rendererScales && optionsScreenMode() == ScreenMode::Windowed &&
				    !(SDL_GetWindowFlags(p->window) &
				      (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED)))
				{
					config().set("Framework.Screen.Width", e.window.data1);
					config().set("Framework.Screen.Height", e.window.data2);
				}
				fwE = new DisplayEvent(EVENT_WINDOW_RESIZE);
				fwE->display().X = 0;
				fwE->display().Y = 0;
				fwE->display().Width = e.window.data1;
				fwE->display().Height = e.window.data2;
				fwE->display().Active = true;
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_WINDOW_HIDDEN:
			case SDL_EVENT_WINDOW_MINIMIZED:
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				// FIXME: Check if we should react this way for each of those events
				// FIXME: Check if we're missing some of the events
				fwE = new DisplayEvent(EVENT_WINDOW_DEACTIVATE);
				fwE->display().X = 0;
				fwE->display().Y = 0;
				// FIXME: Is this even necessary?
				SDL_GetWindowSize(p->window, &(fwE->display().Width), &(fwE->display().Height));
				fwE->display().Active = false;
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_WINDOW_SHOWN:
			case SDL_EVENT_WINDOW_EXPOSED:
			case SDL_EVENT_WINDOW_RESTORED:
			case SDL_EVENT_WINDOW_MOUSE_ENTER:
				// FIXME: Should we handle all these events as "aaand we're back"
				// events?
				fwE = new DisplayEvent(EVENT_WINDOW_ACTIVATE);
				fwE->display().X = 0;
				fwE->display().Y = 0;
				// FIXME: Is this even necessary?
				SDL_GetWindowSize(p->window, &(fwE->display().Width), &(fwE->display().Height));
				fwE->display().Active = false;
				pushEvent(up<Event>(fwE));
				break;
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				// Closing a window will be a "quit" event.
				fwE = new DisplayEvent(EVENT_WINDOW_CLOSED);
				pushEvent(up<Event>(fwE));
				break;
			default:
				break;
		}
	}
}

void Framework::shutdownFramework()
{
	LogInfo("Shutdown framework");
	p->ProgramStages.clear();
	p->quitProgram = true;
}

// The OpenGL attributes, set before a window for an OpenGL renderer is made
static void setGLAttributes()
{
#ifdef OPENAPOC_GLES
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
#ifdef SDL_OPENGL_CORE
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif

#endif
#ifdef DEBUG_RENDERER
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
	// Request context version 3.0
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	// Request RGBA8888 - change if needed
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
}

// Makes the game's window with the size, display and screen mode from the options, adding
// display_flags to what they need. Null if SDL fails.
static SDL_Window *createDisplayWindow(SDL_WindowFlags display_flags)
{
	ScreenMode mode = optionsScreenMode();
	if (mode == ScreenMode::Unknown)
	{
		LogError("Unknown screen mode specified: {{{0}}}", Options::screenModeOption.get());
		mode = ScreenMode::Windowed;
	}

	// Without a fullscreen display mode set, SDL3 fullscreen is borderless desktop fullscreen.
	// Exclusive fullscreen sets a display mode once the window exists.
	if (mode == ScreenMode::Borderless)
		display_flags |= SDL_WINDOW_FULLSCREEN;

	int displayNumber = Options::screenDisplayNumberOption.get();
	int numDisplays = 0;
	SDL_DisplayID *displays = SDL_GetDisplays(&numDisplays);
	if (displayNumber < 0 || displayNumber >= numDisplays)
	{
		LogWarning("Requested display number ({0}) does not exist. Using display 0", displayNumber);
		displayNumber = 0;
	}
	SDL_DisplayID displayID =
	    (displays && numDisplays > 0) ? displays[displayNumber] : SDL_GetPrimaryDisplay();
	SDL_free(displays);

	int scrW = Options::screenWidthOption.get();
	int scrH = Options::screenHeightOption.get();

	if (scrW < 640 || scrH < 480)
	{
		LogError("Requested display size of {{{0},{1}}} is lower than {{640,480}} and probably "
		         "won't work",
		         scrW, scrH);
	}

	SDL_PropertiesID windowProps = SDL_CreateProperties();
	SDL_SetStringProperty(windowProps, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "OpenApoc");
	SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_X_NUMBER,
	                      SDL_WINDOWPOS_UNDEFINED_DISPLAY(displayID));
	SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_Y_NUMBER,
	                      SDL_WINDOWPOS_UNDEFINED_DISPLAY(displayID));
	SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, scrW);
	SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, scrH);
	SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, display_flags);
	SDL_Window *window = SDL_CreateWindowWithProperties(windowProps);
	SDL_DestroyProperties(windowProps);

	if (!window)
	{
		return nullptr;
	}

	if (mode == ScreenMode::FullScreen)
	{
		SDL_DisplayMode fullscreenMode;
		if (SDL_GetClosestFullscreenDisplayMode(displayID, scrW, scrH, 0.0f, false,
		                                        &fullscreenMode))
		{
			SDL_SetWindowFullscreenMode(window, &fullscreenMode);
		}
		else
		{
			LogWarning("No fullscreen mode close to {{{0},{1}}}, using desktop fullscreen: {2}",
			           scrW, scrH, SDL_GetError());
		}
		SDL_SetWindowFullscreen(window, true);
		// Wait for the mode change so the window size read below is correct
		SDL_SyncWindow(window);
	}

	return window;
}

// Makes an OpenGL context on the window and logs its parameters. Null if that fails.
static SDL_GLContext createGLContext(SDL_Window *window)
{
	SDL_GLContext context = SDL_GL_CreateContext(window);
	if (!context)
	{
		LogWarning("Could not create GL context! [SDLError: {0}]", SDL_GetError());
		LogWarning("Attempting to create context by lowering the requested version");
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
		context = SDL_GL_CreateContext(window);
		if (!context)
		{
			LogError("Failed to create GL context! [SDLerror: {0}]", SDL_GetError());
			return nullptr;
		}
	}
	// Output the context parameters
	LogInfo("Created OpenGL context, parameters:");
	int value;
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &value);
	UString profileType;
	switch (value)
	{
		case SDL_GL_CONTEXT_PROFILE_ES:
			profileType = "ES";
			break;
		case SDL_GL_CONTEXT_PROFILE_CORE:
			profileType = "Core";
			break;
		case SDL_GL_CONTEXT_PROFILE_COMPATIBILITY:
			profileType = "Compatibility";
			break;
		default:
			profileType = "Unknown";
	}
	LogInfo("  Context profile: {0}", profileType);
	int ctxMajor, ctxMinor;
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &ctxMajor);
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &ctxMinor);
	LogInfo("  Context version: {0}.{1}", ctxMajor, ctxMinor);
	int bitsRed, bitsGreen, bitsBlue, bitsAlpha;
	SDL_GL_GetAttribute(SDL_GL_RED_SIZE, &bitsRed);
	SDL_GL_GetAttribute(SDL_GL_GREEN_SIZE, &bitsGreen);
	SDL_GL_GetAttribute(SDL_GL_BLUE_SIZE, &bitsBlue);
	SDL_GL_GetAttribute(SDL_GL_ALPHA_SIZE, &bitsAlpha);
	LogInfo("  RGBA bits: {0}-{1}-{2}-{3}", bitsRed, bitsGreen, bitsBlue, bitsAlpha);
	return context;
}

// The display's size for a window of this size (in window coordinates), from ScaleX, ScaleY
// and AutoScale. A display smaller than 640x480 grows to that, keeping its shape.
static Vec2<int> scaledDisplaySize(Vec2<int> windowSize)
{
	// Scale is stored as an integer in 1/100 units (ie 100 is 1.0 == same size)
	const int scaleX = Options::screenScaleXOption.get();
	const int scaleY = Options::screenScaleYOption.get();
	const bool autoScale = Options::screenAutoScale.get();
	if (scaleX == 100 && scaleY == 100 && !autoScale)
	{
		return windowSize;
	}
	float scaleXFloat = (float)scaleX / 100.0f;
	float scaleYFloat = (float)scaleY / 100.0f;
	if (autoScale)
	{
		constexpr int referenceWidth = 1280;
		scaleYFloat = scaleXFloat = (float)referenceWidth / std::max(1, windowSize.x);
		LogInfo("Autoscaling enabled, scaling by ({0},{1})", scaleXFloat, scaleYFloat);
	}
	Vec2<float> size = {(float)windowSize.x * scaleXFloat, (float)windowSize.y * scaleYFloat};
	const float grow = std::max(640.0f / std::max(1.0f, size.x), 480.0f / std::max(1.0f, size.y));
	if (grow > 1.0f)
	{
		LogInfo("Scaled size {0} is lower than {{640,480}}: growing it by {1}", size, grow);
		size *= grow;
	}
	const Vec2<int> displaySize = {(int)size.x, (int)size.y};
	LogInfo("Scaling from {0} to {1}", displaySize, windowSize);
	return displaySize;
}

void Framework::displayInitialise()
{
	if (!this->createWindow)
	{
		return;
	}
	LogInfo("Init display");
	p->registeredRenderers["GLES_3_0"].reset(getGLES30RendererFactory());
#ifndef __ANDROID__ // GL2 is not available on Android
	p->registeredRenderers["GL_2_0"].reset(getGL20RendererFactory());
#endif
	p->registeredRenderers["SDL_GPU"].reset(getSDLGPURendererFactory());

	auto destroyWindow = [this]()
	{
		if (p->context)
		{
			SDL_GL_DestroyContext(p->context);
			p->context = nullptr;
		}
		SDL_DestroyWindow(p->window);
		p->window = nullptr;
	};
	// One window serves every OpenGL renderer tried. A renderer that is not OpenGL gets a window
	// without the OpenGL flag, and that window is never used again once it has failed: it may
	// have been claimed, and a claimed window can't get an OpenGL context.
	bool windowForGL = false;
	for (auto &rendererName : split(Options::renderersOption.get(), ":"))
	{
		auto rendererFactory = p->registeredRenderers.find(rendererName);
		if (rendererFactory == p->registeredRenderers.end())
		{
			LogInfo("Renderer \"{0}\" not in supported list", rendererName);
			continue;
		}
		const bool needsGL = rendererFactory->second->needsGLContext();
		if (p->window && needsGL != windowForGL)
		{
			destroyWindow();
		}
		if (!p->window)
		{
			if (needsGL)
			{
				setGLAttributes();
			}
			// The full pixel density only for a renderer that scales the frame itself
			p->window = createDisplayWindow(
			    needsGL ? SDL_WINDOW_OPENGL
			            : (SDL_WINDOW_RESIZABLE |
			               (Options::screenHighDPI.get() ? SDL_WINDOW_HIGH_PIXEL_DENSITY : 0)));
			if (!p->window)
			{
				LogError("Failed to create window \"{0}\"", SDL_GetError());
				exit(1);
			}
			windowForGL = needsGL;
		}
		if (needsGL && !p->context)
		{
			p->context = createGLContext(p->window);
			if (!p->context)
			{
				LogInfo("Renderer \"{0}\" has no OpenGL context", rendererName);
				continue;
			}
			SDL_GL_MakeCurrent(p->window, p->context); // for good measure?
			// Needs the current context: SDL refuses it before
			if (!SDL_GL_SetSwapInterval(Options::swapInterval.get()))
			{
				LogWarning("Cannot set swap interval {0}: {1}", Options::swapInterval.get(),
				           SDL_GetError());
			}
		}
		Renderer *r = rendererFactory->second->create(p->window);
		if (!r)
		{
			LogInfo("Renderer \"{0}\" failed to init", rendererName);
			if (!needsGL)
			{
				destroyWindow();
			}
			continue;
		}
		this->renderer.reset(r);
		LogInfo("Using renderer: {0}", this->renderer->getName());
		break;
	}
	SDL_HideCursor();
	if (!this->renderer)
	{
		LogError("No functional renderer found");
		abort();
	}
	int width, height;
	SDL_GetWindowSize(p->window, &width, &height);
	p->windowSize = {width, height};

	setMouseGrab();

	p->displaySize = scaledDisplaySize(p->windowSize);
	applyPresentOptions();
	this->p->defaultSurface = this->renderer->getDefaultSurface();
	// Only a renderer that scales the frame itself follows a window the player sizes
	SDL_SetWindowResizable(p->window, p->rendererScales);
	this->cursor.reset(new ApocCursor(this->data->loadPalette("xcom3/tacdata/tactical.pal")));
}

void Framework::applyPresentOptions()
{
	if (!this->renderer)
	{
		return;
	}
	p->presentPosition = {0, 0};
	p->presentSize = p->windowSize;

	auto filter = Renderer::PresentFilter::Linear;
	const auto filterName = Options::screenScaleFilter.get();
	if (filterName == "nearest")
	{
		filter = Renderer::PresentFilter::Nearest;
	}
	else if (filterName == "sharp")
	{
		filter = Renderer::PresentFilter::SharpBilinear;
	}
	else if (filterName == "scanlines")
	{
		filter = Renderer::PresentFilter::Scanlines;
	}
	else if (filterName != "linear")
	{
		LogWarning("Unknown scale filter \"{0}\", using linear", filterName);
	}
	const bool integerScale = Options::screenIntegerScale.get();
	p->rendererScales = this->renderer->presentScaled(p->displaySize, filter, integerScale);
	if (p->rendererScales)
	{
		// The renderer scales the frame into the window: the mouse follows the part it is shown
		// in (worked out in pixels, as the renderer does)
		int pixelsX = 0, pixelsY = 0;
		SDL_GetWindowSizeInPixels(p->window, &pixelsX, &pixelsY);
		Vec2<int> position, size;
		presentArea(p->displaySize, {pixelsX, pixelsY}, integerScale, position, size);
		const Vec2<float> density = {(float)pixelsX / std::max(1, p->windowSize.x),
		                             (float)pixelsY / std::max(1, p->windowSize.y)};
		p->presentPosition = Vec2<float>(position) / density;
		p->presentSize = Vec2<float>(size) / density;
		LogInfo("Presenting {0} in {1} pixels at {2} of {3}", p->displaySize, size, position,
		        Vec2<int>{pixelsX, pixelsY});
	}
	else if (p->displaySize != p->windowSize && !p->scaleSurface)
	{
		p->scaleSurface = mksp<Surface>(p->displaySize);
	}
}

void Framework::updateDisplaySize()
{
	if (!p->window || !this->renderer)
	{
		return;
	}
	int width = 0, height = 0;
	SDL_GetWindowSize(p->window, &width, &height);
	if (!p->rendererScales)
	{
		// The window keeps its first size with these renderers: the display stays as it is
		return;
	}
	p->windowSize = {width, height};
	const auto size = scaledDisplaySize(p->windowSize);
	const bool changed = size != p->displaySize;
	p->displaySize = size;
	// The mouse follows the new part of the window even when the display keeps its size
	applyPresentOptions();
	if (changed)
	{
		p->defaultSurface = this->renderer->getDefaultSurface();
		p->displayGeneration++;
		LogInfo("Display {0} in a window of {1}", p->displaySize, p->windowSize);
	}
}

void Framework::applyScreenMode()
{
	if (!p->window || !p->rendererScales)
	{
		return;
	}
	ScreenMode mode = optionsScreenMode();
	if (mode == ScreenMode::FullScreen)
	{
		SDL_DisplayMode fullscreenMode;
		if (SDL_GetClosestFullscreenDisplayMode(
		        SDL_GetDisplayForWindow(p->window), Options::screenWidthOption.get(),
		        Options::screenHeightOption.get(), 0.0f, false, &fullscreenMode))
		{
			SDL_SetWindowFullscreenMode(p->window, &fullscreenMode);
		}
	}
	else
	{
		// Desktop fullscreen
		SDL_SetWindowFullscreenMode(p->window, nullptr);
	}
	SDL_SetWindowFullscreen(p->window,
	                        mode == ScreenMode::FullScreen || mode == ScreenMode::Borderless);
	// The window's new size, before the display takes it
	SDL_SyncWindow(p->window);
	updateDisplaySize();
}

unsigned int Framework::displayGeneration() const { return p->displayGeneration; }

void Framework::displayShutdown()
{
	this->cursor.reset();
	if (!p->window)
	{
		return;
	}
	LogInfo("Shutdown Display");
	p->defaultSurface.reset();
	renderer.reset();

	if (p->context)
	{
		SDL_GL_DestroyContext(p->context);
	}
	SDL_DestroyWindow(p->window);
}

int Framework::displayGetWidth() { return p->displaySize.x; }

int Framework::displayGetHeight() { return p->displaySize.y; }

Vec2<int> Framework::displayGetSize() { return p->displaySize; }

int Framework::coordWindowToDisplayX(int x) const
{
	const int d = ((float)x - p->presentPosition.x) / p->presentSize.x * p->displaySize.x;
	return std::clamp(d, 0, std::max(0, p->displaySize.x - 1));
}

int Framework::coordWindowToDisplayY(int y) const
{
	const int d = ((float)y - p->presentPosition.y) / p->presentSize.y * p->displaySize.y;
	return std::clamp(d, 0, std::max(0, p->displaySize.y - 1));
}

Vec2<int> Framework::coordWindowsToDisplay(const Vec2<int> &coord) const
{
	return Vec2<int>(coordWindowToDisplayX(coord.x), coordWindowToDisplayY(coord.y));
}

bool Framework::displayHasWindow() const
{
	if (createWindow == false)
		return false;
	if (!p->window)
		return false;
	return true;
}

void Framework::displaySetTitle(UString NewTitle)
{
	if (p->window)
	{
		SDL_SetWindowTitle(p->window, NewTitle.c_str());
	}
}

void Framework::displaySetIcon(sp<RGBImage> image)
{
	if (!p->window)
	{
		return;
	}
#ifdef _WIN32
	HINSTANCE handle = GetModuleHandle(NULL);
	HICON icon = LoadIcon(handle, L"ALLEGRO_ICON");
	HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(
	    SDL_GetWindowProperties(p->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
	SetClassLongPtr(hwnd, GCLP_HICON, (LONG_PTR)icon);
#else
	RGBImageLock reader(image, ImageLockUse::Read);
	// TODO: Should set the pixels instead of using a void*
	// RGBImage pixels are Colour {r, g, b, a} bytes
	SDL_Surface *surface =
	    SDL_CreateSurfaceFrom(image->size.x, image->size.y, SDL_PIXELFORMAT_RGBA32,
	                          reader.getData(), image->size.x * sizeof(Colour));
	if (!surface)
	{
		LogWarning("Failed to create window icon surface: {0}", SDL_GetError());
		return;
	}
	SDL_SetWindowIcon(p->window, surface);
	SDL_DestroySurface(surface);
#endif
}

void Framework::audioInitialise(bool headless)
{
	LogInfo("Initialise Audio");

	if (!headless)
	{
		p->registeredSoundBackends["SDLRaw"].reset(getSDLSoundBackend());
	}
	p->registeredSoundBackends["null"].reset(getNullSoundBackend());

	auto concurrent_sample_count = Options::audioConcurrentSampleCount.get();

	for (auto &soundBackendName : split(Options::audioBackendsOption.get(), ":"))
	{
		auto backendFactory = p->registeredSoundBackends.find(soundBackendName);
		if (backendFactory == p->registeredSoundBackends.end())
		{
			LogInfo("Sound backend {0} not in supported list", soundBackendName);
			continue;
		}
		SoundBackend *backend = backendFactory->second->create(concurrent_sample_count);
		if (!backend)
		{
			LogInfo("Sound backend {0} failed to init", soundBackendName);
			continue;
		}
		this->soundBackend.reset(backend);
		LogInfo("Using sound backend {0}", soundBackendName);
		break;
	}
	if (!this->soundBackend)
	{
		LogError("No functional sound backend found");
	}
	this->jukebox = createJukebox(*this);

	/* Setup initial gain */
	this->soundBackend->setGain(SoundBackend::Gain::Global,
	                            Options::audioMuteOption.get()
	                                ? 0.0f
	                                : static_cast<float>(Options::audioGlobalGainOption.get()) /
	                                      20.0f);
	this->soundBackend->setGain(SoundBackend::Gain::Music,
	                            static_cast<float>(Options::audioMusicGainOption.get()) / 20.0f);
	this->soundBackend->setGain(SoundBackend::Gain::Sample,
	                            static_cast<float>(Options::audioSampleGainOption.get()) / 20.0f);
}

void Framework::audioShutdown()
{
	LogInfo("Shutdown Audio");
	this->jukebox.reset();
	this->soundBackend.reset();
}

sp<Stage> Framework::stageGetCurrent() { return p->ProgramStages.current(); }

sp<Stage> Framework::stageGetPrevious() { return p->ProgramStages.previous(); }

sp<Stage> Framework::stageGetPrevious(sp<Stage> From) { return p->ProgramStages.previous(From); }

void Framework::stageQueueCommand(const StageCmd &cmd) { stageCommands.emplace_back(cmd); }

ApocCursor &Framework::getCursor() { return *this->cursor; }

void Framework::textStartInput() { SDL_StartTextInput(p->window); }

void Framework::textStopInput() { SDL_StopTextInput(p->window); }

void Framework::toolTipStartTimer(up<Event> e)
{
	int delay = config().getInt("Options.Misc.ToolTipDelay");
	if (delay <= 0)
	{
		return;
	}
	// remove any pending timers
	toolTipStopTimer();
	p->toolTipTimerEvent = std::move(e);
	p->toolTipTimerId = SDL_AddTimer(
	    delay,
	    [](void *data, SDL_TimerID, Uint32 interval) -> Uint32
	    {
		    fw().toolTipTimerCallback(interval, data);
		    // remove this sdl timer
		    return 0;
	    },
	    nullptr);
}
void Framework::toolTipStopTimer()
{
	if (p->toolTipTimerId)
	{
		SDL_RemoveTimer(p->toolTipTimerId);
		p->toolTipTimerId = 0;
	}
	p->toolTipTimerEvent.reset();
	p->toolTipImage.reset();
}

void Framework::toolTipTimerCallback(unsigned int interval [[maybe_unused]],
                                     void *data [[maybe_unused]])
{
	// the sdl timer will be removed, so we forget about
	// clear the timerid and reset the event
	pushEvent(std::move(p->toolTipTimerEvent));
	p->toolTipTimerId = 0;
}

void Framework::showToolTip(sp<Image> image, const Vec2<int> &position)
{
	p->toolTipImage = image;
	p->toolTipPosition = position;
}

void Framework::setMouseGrab()
{
	auto mouseCapture = Options::mouseCaptureOption.get();
	SDL_SetWindowMouseGrab(p->window, mouseCapture);
	SDL_SetWindowRelativeMouseMode(p->window, mouseCapture);
}

UString Framework::textGetClipboard()
{
	UString str;
	char *text = SDL_GetClipboardText();
	if (text != nullptr)
	{
		str = text;
		SDL_free(text);
	}
	return str;
}

void Framework::threadPoolTaskEnqueue(std::function<void()> task) { p->threadPool->enqueue(task); }

void *Framework::getWindowHandle() const { return static_cast<void *>(p->window); }

void Framework::setupModDataPaths()
{
	auto mods = split(Options::modList.get(), ":");
	for (const auto &modString : mods)
	{
		LogWarning("Loading mod data \"{0}\"", modString);
		auto modPath = Options::modPath.get() + "/" + modString;
		auto _modInfo = ModInfo::getInfo(modPath);
		if (!_modInfo)
		{
			LogError("Failed to load ModInfo for mod \"{0}\"", modString);
			continue;
		}
		const auto modInfo = *_modInfo;
		auto modDataPath = modPath + "/" + modInfo.getDataPath();
		LogInfo("Loaded modinfo for mod ID \"{0}\"", modInfo.getID());
		if (modInfo.getDataPath() != "")
		{
			LogInfo("Appending data path \"{0}\"", modDataPath);
			this->data->fs.addPath(modDataPath);
		}
	}
}

}; // namespace OpenApoc
