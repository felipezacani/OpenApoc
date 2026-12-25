#include "game/ui/general/mainmenu.h"
#include "creditsmenu.h"
#include "forms/form.h"
#include "forms/label.h"
#include "forms/textbutton.h"
#include "forms/ui.h"
#include "framework/event.h"
#include "framework/framework.h"
#include "framework/jukebox.h"
#include "framework/keycodes.h"
#include "framework/logger.h"
#include "framework/options.h"
#include "framework/sound.h"
#include "game/ui/arena/arena.h"
#include "game/ui/debugtools/debugmenu.h"
#include "game/ui/general/difficultymenu.h"
#include "game/ui/general/loadingscreen.h"
#include "game/ui/general/messagebox.h"
#include "game/ui/general/savemenu.h"
#include "game/ui/tileview/cityview.h"
#include "library/strings.h"
#include "library/strings_format.h"
#include "version.h"

namespace OpenApoc
{

MainMenu::MainMenu(bool startArena)
    : Stage(), mainmenuform(ui().getForm("mainmenu")), startArena(startArena)
{
	auto versionLabel = mainmenuform->findControlTyped<Label>("VERSION_LABEL");
	// The original's picture is used, so the label names the program running it
	versionLabel->setText(format("OpenApoc {0}", OPENAPOC_VERSION));
	updateSoundButton();
#ifndef NDEBUG
	auto debugButton = mainmenuform->findControlTyped<Control>("BUTTON_DEBUG");
	debugButton->setVisible(true);
#endif
}

MainMenu::~MainMenu() = default;

void MainMenu::updateSoundButton()
{
	auto soundButton = mainmenuform->findControlTyped<TextButton>("BUTTON_SOUND");
	soundButton->setText(Options::audioMuteOption.get() ? "Sound: Off" : "Sound: On");
}

void MainMenu::begin()
{
	fw().jukebox->play(JukeBox::PlayList::City);
	// A test arena asked for on the command line (doc/test-arenas.md). The settings note below
	// waits for the main menu the arena goes back to.
	if (startArena)
	{
		startArena = false;
		const auto arena = to_lower(Options::arenaOption.get());
		if (arena == "ground" || arena == "vehicle")
		{
			fw().stageQueueCommand(
			    {StageCmd::Command::PUSH,
			     createArena(arena == "ground" ? ArenaType::Ground : ArenaType::Vehicle)});
			return;
		}
		if (!arena.empty())
		{
			LogWarning("Unknown arena \"{0}\": use ground or vehicle", Options::arenaOption.get());
		}
	}
	// Told once, after settings from an older OpenApoc were brought up to date
	const auto changed = Options::takeSettingsUpgradeChanges();
	if (!changed.empty())
	{
		fw().stageQueueCommand(
		    {StageCmd::Command::PUSH,
		     mksp<MessageBox>(
		         tr("Settings"),
		         format(tr("Your settings came from an older OpenApoc. {0} options that change "
		                   "the game from the original have been turned back off, so the game "
		                   "plays as the original. You can turn them on again in More Options."),
		                changed.size()),
		         MessageBox::ButtonOptions::Ok)});
	}
}

void MainMenu::pause() {}

void MainMenu::resume() {}

void MainMenu::finish() {}

void MainMenu::eventOccurred(Event *e)
{
	mainmenuform->eventOccured(e);

	if (e->type() == EVENT_KEY_DOWN)
	{
		if (e->keyboard().KeyCode == SDLK_ESCAPE)
		{
			fw().stageQueueCommand({StageCmd::Command::QUIT});
			return;
		}
		// The original's hotkeys: Enter starts a campaign, L loads a game
		if (e->keyboard().KeyCode == SDLK_RETURN || e->keyboard().KeyCode == SDLK_KP_ENTER)
		{
			fw().stageQueueCommand({StageCmd::Command::PUSH, mksp<DifficultyMenu>()});
			return;
		}
		if (e->keyboard().KeyCode == SDLK_L)
		{
			fw().stageQueueCommand(
			    {StageCmd::Command::PUSH, mksp<SaveMenu>(SaveMenuAction::LoadNewGame, nullptr)});
			return;
		}
		if (e->keyboard().KeyCode == SDLK_D)
		{
			fw().stageQueueCommand({StageCmd::Command::PUSH, mksp<DebugMenu>()});
			return;
		}
	}

	if (e->type() == EVENT_FORM_INTERACTION && e->forms().EventFlag == FormEventType::ButtonClick)
	{
		/* Options menu commented out until useful
		* if (e->forms().RaisedBy->Name == "BUTTON_OPTIONS")
		*{
		*	fw().stageQueueCommand({StageCmd::Command::PUSH, mksp<OptionsMenu>()});
		*	return;
		} */
		if (e->forms().RaisedBy->Name == "BUTTON_CREDITS")
		{
			fw().stageQueueCommand({StageCmd::Command::PUSH, mksp<CreditsMenu>()});
			return;
		}
		if (e->forms().RaisedBy->Name == "BUTTON_SOUND")
		{
			// Saved in the config file, so it stays off until switched back on
			const bool mute = !Options::audioMuteOption.get();
			Options::audioMuteOption.set(mute);
			fw().soundBackend->setGain(
			    SoundBackend::Gain::Global,
			    mute ? 0.0f : static_cast<float>(Options::audioGlobalGainOption.get()) / 20.0f);
			updateSoundButton();
			return;
		}
		if (e->forms().RaisedBy->Name == "BUTTON_QUIT")
		{
			fw().stageQueueCommand({StageCmd::Command::QUIT});
			return;
		}
		if (e->forms().RaisedBy->Name == "BUTTON_NEWGAME")
		{
			fw().stageQueueCommand({StageCmd::Command::PUSH, mksp<DifficultyMenu>()});
			return;
		}
		if (e->forms().RaisedBy->Name == "BUTTON_DEBUG")
		{
			fw().stageQueueCommand({StageCmd::Command::PUSH, mksp<DebugMenu>()});
			return;
		}
		if (e->forms().RaisedBy->Name == "BUTTON_LOADGAME")
		{
			fw().stageQueueCommand(
			    {StageCmd::Command::PUSH, mksp<SaveMenu>(SaveMenuAction::LoadNewGame, nullptr)});
			return;
		}
	}
}

void MainMenu::update() { mainmenuform->update(); }

void MainMenu::render() { mainmenuform->render(); }

bool MainMenu::isTransition() { return false; }
}; // namespace OpenApoc
