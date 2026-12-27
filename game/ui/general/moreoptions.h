#pragma once

#include "framework/stage.h"
#include "library/sp.h"
#include "library/strings.h"
#include <map>
#include <vector>

namespace OpenApoc
{

class Control;
class GameState;
class Form;

// OpenApoc's own settings, in pages: display, interface, cityscape and battlescape rules, and
// debug. Nothing is saved until the screen closes.
class MoreOptions : public Stage
{
  private:
	sp<Form> menuform;
	sp<GameState> state;
	// The page shown: a tab's name without "TAB_"
	UString page;

	// What the list pages show for each option, saved when the screen closes
	std::map<UString, bool> boolValues;
	std::map<UString, float> numberValues;
	// The scale in the settings file when it is none of the choices (ScaleX percent), else 0
	int customScale = 0;

	// What each control under the mouse is described as; the list rows' entries go when the
	// list is filled again
	std::map<const Control *, UString> descriptions;
	std::vector<const Control *> listRows;
	const Control *described = nullptr;

	void showPage(const UString &newPage);
	void fillList();
	void showDisplaySettings(bool defaults);
	void saveDisplaySettings();
	void describe(const Control *control);

  public:
	MoreOptions(sp<GameState> state);
	~MoreOptions() override;

	// Puts the options of the page shown back to their defaults (saved when the screen closes)
	void resetToDefaults();
	// Shows a page by its tab's name without "TAB_" (for the renderer tests)
	void selectPage(const UString &newPage);

	// Stage control
	void begin() override;
	void pause() override;
	void resume() override;
	void finish() override;
	void eventOccurred(Event *e) override;
	void update() override;
	void render() override;
	bool isTransition() override;
};
} // namespace OpenApoc
