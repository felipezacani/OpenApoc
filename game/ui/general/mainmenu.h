#pragma once

#include "framework/stage.h"
#include "library/sp.h"

namespace OpenApoc
{

class Form;

class MainMenu : public Stage
{
  private:
	sp<Form> mainmenuform;
	// Start the test arena named by the Game.Arena option when shown (the first menu after boot)
	bool startArena = false;

	void updateSoundButton();

  public:
	explicit MainMenu(bool startArena = false);
	~MainMenu() override;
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
}; // namespace OpenApoc
