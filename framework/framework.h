#pragma once

#include "framework/modinfo.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/vec.h"
#include <functional>
#include <future>

namespace OpenApoc
{

class Shader;
class GameCore;
class FrameworkPrivate;
class ApocCursor;
class Event;
class Image;
class Data;
class Renderer;
class SoundBackend;
class JukeBox;
class StageCmd;
class Stage;
class RGBImage;

#define FRAMES_PER_SECOND 100

class Framework
{
  private:
	up<FrameworkPrivate> p;
	UString programName;
	bool createWindow;
	void audioInitialise(bool headless);
	void audioShutdown();

	static Framework *instance;

	up<ApocCursor> cursor;

	std::list<StageCmd> stageCommands;

  public:
	std::unique_ptr<Data> data;
	std::unique_ptr<Renderer> renderer;
	std::unique_ptr<SoundBackend> soundBackend;
	std::unique_ptr<JukeBox> jukebox;

	Framework(const UString programName, bool createWindow = true);
	~Framework();

	static Framework &getInstance();
	static Framework *tryGetInstance();

	void run(sp<Stage> initialStage);
	void processEvents();
	/* PushEvent() take ownership of the Event, and will delete it after use*/
	void pushEvent(up<Event> e);
	void pushEvent(Event *e);

	void translateSdlEvents();
	void shutdownFramework();
	bool isShuttingDown();

	void displayInitialise();
	// Applies Framework.Screen.ScaleFilter and IntegerScale to the renderer and the mouse (at
	// once with the SDL_GPU renderer; HighDPI takes a new window, so the next start)
	void applyPresentOptions();
	// Applies Framework.Screen.Mode, ScaleX, ScaleY and AutoScale, and follows the window's size:
	// the display takes its new size at once with a renderer that scales the frame itself
	// (SDL_GPU), and at the next start with the others
	void applyScreenMode();
	void updateDisplaySize();
	void displayShutdown();
	int displayGetWidth();
	int displayGetHeight();
	Vec2<int> displayGetSize();
	// Counts the display's size changes, so screens can lay themselves out again
	unsigned int displayGeneration() const;
	void displaySetTitle(UString NewTitle);
	void displaySetIcon(sp<RGBImage> icon);
	bool displayHasWindow() const;
	void *getWindowHandle() const;

	// Map coordinates from window to display, for scaled displays
	int coordWindowToDisplayX(int x) const;
	int coordWindowToDisplayY(int y) const;
	Vec2<int> coordWindowsToDisplay(const Vec2<int> &coord) const;

	bool isSlowMode();
	void setSlowMode(bool SlowEnabled);

	sp<Stage> stageGetCurrent();
	sp<Stage> stageGetPrevious();
	sp<Stage> stageGetPrevious(sp<Stage> From);

	void stageQueueCommand(const StageCmd &cmd);
	// Carries out the queued stage commands, including those they queue in turn
	void processStageCommands();
	// Draws one frame of the current stage (with the tooltip, the cursor and the scale pass) into
	// the default surface, ready to present. False if there is no stage to draw.
	bool renderFrame();
	// With Framework.FrameInterpolation, how far the frame being drawn is from the last update
	// towards the next: 0 to just under 1. Otherwise 1 (the last update)
	float frameAlpha() const;
	// The refresh rate of the display the window is on, in Hz; 60 if it is not known
	float displayRefreshRate() const;
	// For tests that draw a frame at a chosen alpha; Framework::run sets it each frame
	void setFrameAlpha(float alpha);
	// Updates run before the frame being drawn: 1 without Framework.FrameInterpolation, and 0 or
	// more with it. Animations counted while drawing advance by this, so they keep the game's pace
	// at any frame rate.
	unsigned int updatesThisFrame() const;

	ApocCursor &getCursor();

	void textStartInput();
	void textStopInput();

	void toolTipStartTimer(up<Event> e);
	void toolTipStopTimer();
	void toolTipTimerCallback(unsigned int interval, void *data);
	void showToolTip(sp<Image> image, const Vec2<int> &position);

	void setMouseGrab();

	UString textGetClipboard();

	void threadPoolTaskEnqueue(std::function<void()> task);
	// add new work item to the pool
	template <class F, class... Args>
	auto threadPoolEnqueue(F &&f, Args &&...args)
	    -> std::shared_future<typename std::invoke_result_t<F, Args...>>
	{
		using return_type = typename std::invoke_result_t<F, Args...>;

		auto task = std::make_shared<std::packaged_task<return_type()>>(
		    std::bind(std::forward<F>(f), std::forward<Args>(args)...));

		std::shared_future<return_type> res = task->get_future().share();
		this->threadPoolTaskEnqueue(
		    [task, res]()
		    {
			    (*task)();
			    // Without a future.get() any exceptions are dropped on the floor
			    res.get();
		    });
		return res;
	}

	UString getDataDir() const;
	UString getCDPath() const;

	void setupModDataPaths();
};

static inline Framework &fw() { return Framework::getInstance(); }

}; // namespace OpenApoc
