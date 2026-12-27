#include "game/ui/general/moreoptions.h"
#include "forms/checkbox.h"
#include "forms/form.h"
#include "forms/graphic.h"
#include "forms/graphicbutton.h"
#include "forms/label.h"
#include "forms/listbox.h"
#include "forms/scrollbar.h"
#include "forms/textradiobutton.h"
#include "forms/ui.h"
#include "framework/configfile.h"
#include "framework/data.h"
#include "framework/event.h"
#include "framework/font.h"
#include "framework/framework.h"
#include "framework/keycodes.h"
#include "game/state/gamestate.h"
#include "library/strings_format.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace OpenApoc
{
namespace
{

// A row of a list page: an option with a short name (its description from the settings is shown
// when the mouse is over it), or a heading when there is no option
struct OptionRow
{
	const char *option;
	const char *label;
};

struct OptionPage
{
	const char *name;
	// Shown at the bottom while the mouse is over no option
	const char *hint;
	std::vector<OptionRow> rows;
};

const char *const RULES_HINT = "Point at an option to see what it does. The defaults follow the "
                               "original game; anything else is an OpenApoc extra.";

const std::vector<OptionPage> LIST_PAGES = {
    {"INTERFACE",
     "Point at an option to see what it does. These change the screens and controls, not the "
     "game's rules.",
     {
         {nullptr, "Screens"},
         {"OpenApoc.NewFeature.MarketOnRight", "Market stock on the right"},
         {"OpenApoc.NewFeature.LeftClickIconEquip", "Left-click an agent's icon to equip"},
         {"OpenApoc.NewFeature.AdvancedInventoryControls", "Unload clips and quick equip"},
         {"OpenApoc.NewFeature.EnableAgentTemplates", "Agent equipment templates"},
         {"OpenApoc.NewFeature.formatAsCurrency", "Show money as currency"},
         {"OpenApoc.NewFeature.Autosave", "Autosave each day and each battle"},
         {nullptr, "Sounds"},
         {"OpenApoc.NewFeature.NoScrollSounds", "No scrolling sounds"},
         {"OpenApoc.NewFeature.GravliftSounds", "Gravlift sounds"},
         {"OpenApoc.NewFeature.AlternateVehicleShieldSound", "Alternate vehicle shield sound"},
         {nullptr, "Cityscape"},
         {"OpenApoc.NewFeature.OpenApocCityControls", "Improved city controls"},
         {"OpenApoc.NewFeature.ShowCurrentDimensionVehicles",
          "Show the vehicles in the current dimension"},
         {"OpenApoc.NewFeature.ShowNonXCOMVehiclesPrefix", "Prefix other owners' vehicles"},
         {"OpenApoc.NewFeature.IsoOnlyFollow", "Don't follow vehicles in the strategy view"},
         {nullptr, "Battlescape"},
         {"OpenApoc.NewFeature.AdditionalUnitIcons", "More unit icons (fatal wounds, psi)"},
         {"OpenApoc.NewFeature.DisplayUnitPaths", "Show unit paths"},
         {"OpenApoc.NewFeature.BattlescapeVertScroll", "Mouse wheel changes the level"},
         {"OpenApoc.NewFeature.SingleSquadSelect", "Select a squad with one click"},
         {"OpenApoc.NewFeature.RunAndKneel", "Units run and kneel by default"},
         {"OpenApoc.NewFeature.AutoReload", "Reload empty weapons automatically"},
         {"OpenApoc.NewFeature.LoadSameAmmo", "Reload with the same ammunition only"},
     }},
    {"CITYSCAPE",
     RULES_HINT,
     {
         {nullptr, "Vehicles"},
         {"OpenApoc.NewFeature.CrashingGroundVehicles", "Unsupported ground vehicles crash"},
         {"OpenApoc.NewFeature.CrashingDimensionGate", "Unfit vehicles crash in dimension gates"},
         {"OpenApoc.NewFeature.CrashingOutOfFuel", "Vehicles crash when out of fuel"},
         {"OpenApoc.NewFeature.SkipTurboMovement", "Skip turbo movement calculations"},
         {"OpenApoc.NewFeature.AllowAttackingOwnedVehicles", "Allow attacking owned vehicles"},
         {"OpenApoc.NewFeature.VehicleWeaponToggle", "Vehicle weapons can be switched off"},
         {"OpenApoc.NewFeature.RescueWreckTowing", "Rescue craft tow wrecks home"},
         {"OpenApoc.NewFeature.ATVUFOMission", "ATVs can start UFO recovery missions"},
         {nullptr, "Transport and loot"},
         {"OpenApoc.NewFeature.AllowManualCityTeleporters", "Manual use of city teleporters"},
         {"OpenApoc.NewFeature.AllowManualCargoFerry", "Manual ferrying of cargo and staff"},
         {"OpenApoc.NewFeature.AllowSoldierTaxiUse", "Agents can call taxis"},
         {"OpenApoc.NewFeature.CallExistingFerry", "Call existing transport, don't create it"},
         {"OpenApoc.NewFeature.EnforceCargoLimits", "Enforce vehicle cargo limits"},
         {"OpenApoc.NewFeature.FerryChecksRelationshipWhenBuying",
          "Transtellar checks relations when buying"},
         {"OpenApoc.NewFeature.AllowNearbyVehicleLootPickup", "Nearby vehicles pick up loot"},
         {"OpenApoc.NewFeature.AllowBuildingLootDeposit", "Loot can be stashed in the building"},
         {"OpenApoc.NewFeature.StoreDroppedEquipment", "Recover equipment dropped in the city"},
         {nullptr, "Buildings and organisations"},
         {"OpenApoc.NewFeature.ArmoredRoads", "Armoured roads"},
         {"OpenApoc.Mod.InvulnerableRoads", "Invulnerable roads"},
         {"OpenApoc.NewFeature.CollapseRaidedBuilding", "A successful raid collapses the building"},
         {"OpenApoc.Mod.RaidHostileAction", "A raid makes the owner fully hostile"},
         {"OpenApoc.NewFeature.ScrambleOnUnintentionalHit",
          "Any hit on a hostile building brings retaliation"},
         {"OpenApoc.NewFeature.CrewQuartersCollapseKills",
          "Collapsing crew quarters kill the agents inside"},
         {"OpenApoc.NewFeature.NightlySceneryRepair", "Buildings are repaired every night"},
         {"OpenApoc.Mod.MaxTileRepair", "Tiles a construction vehicle repairs a night"},
         {"OpenApoc.Mod.SceneryRepairCostFactor", "Repair cost, percent of a tile's price"},
     }},
    {"BATTLESCAPE",
     RULES_HINT,
     {
         {nullptr, "Combat"},
         {"OpenApoc.NewFeature.InstantExplosionDamage", "Explosions damage instantly"},
         {"OpenApoc.NewFeature.UFODamageModel", "X-COM 1 damage model (0-200%)"},
         {"OpenApoc.NewFeature.PayloadExplosion", "Ammunition explodes when blown up"},
         {"OpenApoc.NewFeature.AllowForceFiringParallel", "Force-fire parallel to the ground"},
         {"OpenApoc.NewFeature.GravliftLineOfFire", "Gravlift floors don't block fire or sight"},
         {"OpenApoc.NewFeature.NoInstantThrows", "Throwing needs proper facing and pose"},
         {"OpenApoc.NewFeature.InstantPrimingRealTime", "Instant priming in real time"},
         {"OpenApoc.NewFeature.PanicDropsItems", "Panicking units may drop what they hold"},
         {nullptr, "Organisations"},
         {"OpenApoc.Mod.StunHostileAction", "Stunning hurts relations"},
     }},
    {"DEBUG",
     "Tools for testing OpenApoc; the original has none of these.",
     {
         {"OpenApoc.NewFeature.DebugCommandsVisible", "Show the debug commands"},
         {"OpenApoc.NewFeature.DebugHotkeys", "F1 switches the debug hotkeys (cheats) on"},
         {"OpenApoc.NewFeature.SeedRng", "New random numbers for each game"},
     }},
};

const char *const DISPLAY_HINT =
    "Point at a setting to see what it does. Settings apply when you leave this screen, unless "
    "they say otherwise.";

// The options that are numbers, and their limits; the rest of the list options are on or off
const std::array<const char *, 1> INT_OPTIONS = {"OpenApoc.Mod.MaxTileRepair"};
const std::array<const char *, 1> FLOAT_OPTIONS = {"OpenApoc.Mod.SceneryRepairCostFactor"};
constexpr float NUMBER_MIN = 0.0f;
constexpr float NUMBER_MAX = 100.0f;

bool isIntOption(const UString &option)
{
	return std::find(INT_OPTIONS.begin(), INT_OPTIONS.end(), option) != INT_OPTIONS.end();
}

bool isFloatOption(const UString &option)
{
	return std::find(FLOAT_OPTIONS.begin(), FLOAT_OPTIONS.end(), option) != FLOAT_OPTIONS.end();
}

UString numberText(const UString &option, float value)
{
	return isIntOption(option) ? format("{0}", (int)std::lround(value)) : format("{0:.1f}", value);
}

// The description the settings give an option
UString optionDescription(const UString &option)
{
	const auto dot = option.rfind('.');
	return config().describe(option.substr(0, dot), option.substr(dot + 1));
}

// An option's value, or its default, leaving its value as it is
template <typename T, typename Get> T optionValue(const UString &option, bool defaults, Get get)
{
	const T value = get(option);
	if (!defaults)
	{
		return value;
	}
	config().resetToDefault(option);
	const T defaultValue = get(option);
	config().set(option, value);
	return defaultValue;
}

bool boolOption(const UString &option, bool defaults)
{
	return optionValue<bool>(option, defaults,
	                         [](const UString &o) { return config().getBool(o); });
}

int intOption(const UString &option, bool defaults)
{
	return optionValue<int>(option, defaults, [](const UString &o) { return config().getInt(o); });
}

float floatOption(const UString &option, bool defaults)
{
	return optionValue<float>(option, defaults,
	                          [](const UString &o) { return config().getFloat(o); });
}

UString stringOption(const UString &option, bool defaults)
{
	return optionValue<UString>(option, defaults,
	                            [](const UString &o) { return config().getString(o); });
}

// The scale choices: control, screen pixels per game pixel (0 for auto), description
struct ScaleChoice
{
	const char *control;
	float multiplier;
	const char *description;
};
const std::array<ScaleChoice, 5> SCALES = {{
    {"SCALE_AUTO", 0.0f, "Pick the scale from the window's size, as for a 1280 pixel wide window."},
    {"SCALE_1", 1.0f, "Each of the game's pixels takes one screen pixel."},
    {"SCALE_1_5", 1.5f,
     "Each of the game's pixels takes one and a half screen pixels. The game is always at least "
     "640x480."},
    {"SCALE_2", 2.0f,
     "Each of the game's pixels takes two screen pixels. The game is always at least 640x480."},
    {"SCALE_3", 3.0f,
     "Each of the game's pixels takes three screen pixels. The game is always at least 640x480."},
}};

// The Framework.Screen.ScaleX and ScaleY value of a multiplier
int scalePercent(float multiplier) { return (int)std::lround(100.0f / multiplier); }

// The filter choices: control, Framework.Screen.ScaleFilter value, description
struct FilterChoice
{
	const char *control;
	const char *value;
	const char *description;
};
const std::array<FilterChoice, 6> FILTERS = {{
    {"FILTER_LINEAR", "linear", "Smooth scaling, a little blurred."},
    {"FILTER_NEAREST", "nearest",
     "Blocky whole pixels; uneven at scales that are not whole numbers."},
    {"FILTER_SHARP", "sharp", "Whole pixels with smooth edges between them."},
    {"FILTER_SCANLINES", "scanlines",
     "Sharp, with every other line darkened like an old monitor (at twice the size or more)."},
    {"FILTER_CRT", "crt",
     "An old monitor's glowing lines and coloured stripes (at three times the size or more; "
     "scanlines at twice)."},
    {"FILTER_SCALE2X", "scale2x",
     "Smooths the stair-step edges of the pixel art (at twice the size or more)."},
}};

// The display page's other controls and what they are described as
const std::array<std::pair<const char *, const char *>, 7> DISPLAY_DESCRIPTIONS = {{
    {"SCREEN_WINDOW", "Play in a window, which can be resized."},
    {"SCREEN_FULL", "Fill the whole screen."},
    {"INTEGERSCALE_TOGGLE",
     "Scale the picture by whole numbers only, with black bars round it, so every pixel is the "
     "same size."},
    {"HIGHDPI_TOGGLE",
     "Use the screen's full pixel density, as on Retina screens: sharper with the nearest, sharp "
     "and scanline filters. Takes effect at the next start."},
    {"MOUSEGRAB_TOGGLE", "Keep the mouse pointer inside the game's window."},
    {"INTERPOLATION_TOGGLE",
     "Draw movement between the game's updates at the screen's refresh rate. Takes effect at the "
     "next start."},
    {"VSYNC_TOGGLE",
     "Wait for the screen's refresh before showing a picture, so it never tears. Takes effect at "
     "the next start."},
}};

} // namespace

MoreOptions::MoreOptions(sp<GameState> state)
    : Stage(), menuform(ui().getForm("moreoptions")), state(state)
{
}

MoreOptions::~MoreOptions() = default;

bool MoreOptions::isTransition() { return false; }

void MoreOptions::begin()
{
	menuform->findControlTyped<Label>("TEXT_FUNDS")->setText(state->getPlayerBalance());
	menuform->findControlTyped<Label>("DESCRIPTION")->WordWrap = true;

	for (const auto &listPage : LIST_PAGES)
	{
		for (const auto &row : listPage.rows)
		{
			if (!row.option)
			{
				continue;
			}
			if (isIntOption(row.option))
			{
				numberValues[row.option] = (float)intOption(row.option, false);
			}
			else if (isFloatOption(row.option))
			{
				numberValues[row.option] = floatOption(row.option, false);
			}
			else
			{
				boolValues[row.option] = boolOption(row.option, false);
			}
		}
	}
	for (const auto &scale : SCALES)
	{
		descriptions[menuform->findControl(scale.control).get()] = scale.description;
	}
	for (const auto &filter : FILTERS)
	{
		descriptions[menuform->findControl(filter.control).get()] = filter.description;
	}
	for (const auto &[control, description] : DISPLAY_DESCRIPTIONS)
	{
		descriptions[menuform->findControl(control).get()] = description;
	}
	showDisplaySettings(false);
	menuform->findControlTyped<TextRadioButton>("TAB_DISPLAY")->setChecked(true);
	showPage("DISPLAY");
}

void MoreOptions::selectPage(const UString &newPage)
{
	menuform->findControlTyped<TextRadioButton>("TAB_" + newPage)->setChecked(true);
	showPage(newPage);
}

void MoreOptions::showPage(const UString &newPage)
{
	page = newPage;
	const bool display = page == "DISPLAY";
	menuform->findControl("PAGE_DISPLAY")->setVisible(display);
	menuform->findControl("PAGE_LIST")->setVisible(!display);
	if (!display)
	{
		fillList();
	}
	described = nullptr;
	describe(nullptr);
}

void MoreOptions::fillList()
{
	for (const auto *row : listRows)
	{
		descriptions.erase(row);
	}
	listRows.clear();

	auto list = menuform->findControlTyped<ListBox>("OPTIONS_LIST");
	list->clear();
	if (list->scroller)
	{
		list->scroller->setValue(0);
	}
	auto font = ui().getFont("smalfont");
	const auto pageRows = std::find_if(LIST_PAGES.begin(), LIST_PAGES.end(),
	                                   [this](const OptionPage &p) { return page == p.name; });
	if (pageRows == LIST_PAGES.end())
	{
		return;
	}
	const Vec2<int> rowSize = {list->Size.x - 4, list->ItemSize};
	for (const auto &row : pageRows->rows)
	{
		if (!row.option)
		{
			// A heading: its name, then a line to the end of the row
			auto heading = mksp<Control>();
			heading->Size = rowSize;
			auto name = heading->createChild<Label>(row.label, font);
			name->Size = {font->getFontWidth(row.label) + 2, rowSize.y};
			name->TextVAlign = VerticalAlignment::Centre;
			auto line = heading->createChild<Graphic>(fw().data->loadImage("city/menu-hr.png"));
			line->ImagePosition = FillMethod::Stretch;
			line->Location = {name->Size.x + 6, rowSize.y / 2};
			line->Size = {rowSize.x - line->Location.x, 1};
			list->addItem(heading);
			continue;
		}
		const UString option = row.option;
		sp<Control> control;
		if (isIntOption(option) || isFloatOption(option))
		{
			// A number: its value with buttons to raise and lower it at the end of the row
			control = mksp<Control>();
			auto value =
			    control->createChild<Label>(numberText(option, numberValues[option]), font);
			value->Location = {rowSize.x - 96, 0};
			value->Size = {50, rowSize.y};
			value->TextHAlign = HorizontalAlignment::Right;
			value->TextVAlign = VerticalAlignment::Centre;
			const std::array<std::pair<int, float>, 2> buttons = {{{13, 1.0f}, {15, -1.0f}}};
			int x = rowSize.x - 40;
			for (const auto &[icon, step] : buttons)
			{
				auto button = control->createChild<GraphicButton>(
				    fw().data->loadImage(
				        format("PCK:xcom3/ufodata/icons.pck:xcom3/ufodata/icons.tab:{0}:ui/"
				               "menuopt.pal",
				               icon)),
				    fw().data->loadImage(
				        format("PCK:xcom3/ufodata/icons.pck:xcom3/ufodata/icons.tab:{0}:ui/"
				               "menuopt.pal",
				               icon + 1)));
				button->Location = {x, 0};
				button->Size = {17, rowSize.y};
				button->ToolTipText = step > 0 ? "More" : "Less";
				button->ToolTipFont = ui().getFont("smallset");
				button->addCallback(FormEventType::ButtonClick,
				                    [this, option, value, step = step](FormsEvent *)
				                    {
					                    auto &number = numberValues[option];
					                    number = std::clamp(std::round(number + step), NUMBER_MIN,
					                                        NUMBER_MAX);
					                    value->setText(numberText(option, number));
				                    });
				x += 20;
			}
		}
		else
		{
			auto checkBox = mksp<CheckBox>(fw().data->loadImage("BUTTON_CHECKBOX_TRUE"),
			                               fw().data->loadImage("BUTTON_CHECKBOX_FALSE"));
			checkBox->setChecked(boolValues[option]);
			checkBox->addCallback(FormEventType::CheckBoxChange,
			                      [this, option, checkBox = checkBox.get()](FormsEvent *)
			                      { boolValues[option] = checkBox->isChecked(); });
			control = checkBox;
		}
		control->Size = rowSize;
		auto label = control->createChild<Label>(row.label, font);
		label->Location = {24, 0};
		label->Size = {rowSize.x - 24 - 100, rowSize.y};
		label->TextVAlign = VerticalAlignment::Centre;
		descriptions[control.get()] = optionDescription(option);
		listRows.push_back(control.get());
		list->addItem(control);
	}
}

void MoreOptions::showDisplaySettings(bool defaults)
{
	const bool fullScreen = stringOption("Framework.Screen.Mode", defaults) != "windowed";
	menuform->findControlTyped<TextRadioButton>(fullScreen ? "SCREEN_FULL" : "SCREEN_WINDOW")
	    ->setChecked(true);

	// A scale from the settings file that is none of the choices stays until one is picked
	const int scaleX = intOption("Framework.Screen.ScaleX", defaults);
	const char *scale = nullptr;
	if (boolOption("Framework.Screen.AutoScale", defaults))
	{
		scale = SCALES[0].control;
	}
	else if (scaleX == intOption("Framework.Screen.ScaleY", defaults))
	{
		for (const auto &choice : SCALES)
		{
			if (choice.multiplier > 0 && scaleX == scalePercent(choice.multiplier))
			{
				scale = choice.control;
			}
		}
	}
	customScale = scale ? 0 : scaleX;
	for (const auto &choice : SCALES)
	{
		menuform->findControlTyped<TextRadioButton>(choice.control)
		    ->setChecked(scale && UString(choice.control) == scale);
	}
	menuform->findControlTyped<Label>("SCALE_CUSTOM")
	    ->setText(customScale ? format("Now {0}%", customScale) : UString(""));

	const auto filter = stringOption("Framework.Screen.ScaleFilter", defaults);
	const auto chosen =
	    std::find_if(FILTERS.begin(), FILTERS.end(),
	                 [&filter](const FilterChoice &choice) { return filter == choice.value; });
	menuform
	    ->findControlTyped<TextRadioButton>(chosen != FILTERS.end() ? chosen->control
	                                                                : FILTERS[0].control)
	    ->setChecked(true);

	menuform->findControlTyped<CheckBox>("INTEGERSCALE_TOGGLE")
	    ->setChecked(boolOption("Framework.Screen.IntegerScale", defaults));
	menuform->findControlTyped<CheckBox>("HIGHDPI_TOGGLE")
	    ->setChecked(boolOption("Framework.Screen.HighDPI", defaults));
	menuform->findControlTyped<CheckBox>("MOUSEGRAB_TOGGLE")
	    ->setChecked(boolOption("Framework.MouseCapture", defaults));
	menuform->findControlTyped<CheckBox>("INTERPOLATION_TOGGLE")
	    ->setChecked(boolOption("Framework.FrameInterpolation", defaults));
	menuform->findControlTyped<CheckBox>("VSYNC_TOGGLE")
	    ->setChecked(intOption("Framework.SwapInterval", defaults) != 0);
}

void MoreOptions::saveDisplaySettings()
{
	if (menuform->findControlTyped<TextRadioButton>("SCREEN_WINDOW")->isChecked())
	{
		config().set("Framework.Screen.Mode", UString("windowed"));
	}
	else if (config().getString("Framework.Screen.Mode") == "windowed")
	{
		// Desktop full screen: the display mode stays as it is
		config().set("Framework.Screen.Mode", UString("borderless"));
	}

	for (const auto &choice : SCALES)
	{
		if (!menuform->findControlTyped<TextRadioButton>(choice.control)->isChecked())
		{
			continue;
		}
		config().set("Framework.Screen.AutoScale", choice.multiplier == 0);
		if (choice.multiplier > 0)
		{
			config().set("Framework.Screen.ScaleX", scalePercent(choice.multiplier));
			config().set("Framework.Screen.ScaleY", scalePercent(choice.multiplier));
		}
	}

	for (const auto &choice : FILTERS)
	{
		if (menuform->findControlTyped<TextRadioButton>(choice.control)->isChecked())
		{
			config().set("Framework.Screen.ScaleFilter", UString(choice.value));
		}
	}

	config().set("Framework.Screen.IntegerScale",
	             menuform->findControlTyped<CheckBox>("INTEGERSCALE_TOGGLE")->isChecked());
	config().set("Framework.Screen.HighDPI",
	             menuform->findControlTyped<CheckBox>("HIGHDPI_TOGGLE")->isChecked());
	config().set("Framework.MouseCapture",
	             menuform->findControlTyped<CheckBox>("MOUSEGRAB_TOGGLE")->isChecked());
	config().set("Framework.FrameInterpolation",
	             menuform->findControlTyped<CheckBox>("INTERPOLATION_TOGGLE")->isChecked());
	// Any swap interval other than 0 waits for the refresh, so one already set is kept
	const bool vsync = menuform->findControlTyped<CheckBox>("VSYNC_TOGGLE")->isChecked();
	if (vsync != (config().getInt("Framework.SwapInterval") != 0))
	{
		config().set("Framework.SwapInterval", vsync ? 1 : 0);
	}
}

void MoreOptions::describe(const Control *control)
{
	auto text = menuform->findControlTyped<Label>("DESCRIPTION");
	const auto description = descriptions.find(control);
	if (description != descriptions.end())
	{
		text->setText(description->second);
		return;
	}
	if (page == "DISPLAY")
	{
		text->setText(DISPLAY_HINT);
		return;
	}
	for (const auto &listPage : LIST_PAGES)
	{
		if (page == listPage.name)
		{
			text->setText(listPage.hint);
		}
	}
}

void MoreOptions::resetToDefaults()
{
	if (page == "DISPLAY")
	{
		showDisplaySettings(true);
		return;
	}
	for (const auto &listPage : LIST_PAGES)
	{
		if (page != listPage.name)
		{
			continue;
		}
		for (const auto &row : listPage.rows)
		{
			if (!row.option)
			{
				continue;
			}
			if (isIntOption(row.option))
			{
				numberValues[row.option] = (float)intOption(row.option, true);
			}
			else if (isFloatOption(row.option))
			{
				numberValues[row.option] = floatOption(row.option, true);
			}
			else
			{
				boolValues[row.option] = boolOption(row.option, true);
			}
		}
	}
	fillList();
}

void MoreOptions::pause() {}

void MoreOptions::resume() {}

void MoreOptions::finish()
{
	for (const auto &[option, value] : boolValues)
	{
		config().set(option, value);
	}
	for (const auto &[option, value] : numberValues)
	{
		if (isIntOption(option))
		{
			config().set(option, (int)std::lround(value));
		}
		else
		{
			config().set(option, value);
		}
	}
	saveDisplaySettings();
	fw().setMouseGrab();
	// The filter and scaling at once, then full screen and the scale, which give the display a
	// new size
	fw().applyPresentOptions();
	fw().applyScreenMode();
}

void MoreOptions::eventOccurred(Event *e)
{
	menuform->eventOccured(e);

	if (e->type() == EVENT_KEY_DOWN)
	{
		if (e->keyboard().KeyCode == SDLK_ESCAPE || e->keyboard().KeyCode == SDLK_RETURN ||
		    e->keyboard().KeyCode == SDLK_KP_ENTER)
		{
			menuform->findControl("BUTTON_OK")->click();
			return;
		}
	}
	if (e->type() != EVENT_FORM_INTERACTION)
	{
		return;
	}
	const auto &raisedBy = e->forms().RaisedBy;
	if (e->forms().EventFlag == FormEventType::MouseMove)
	{
		// The control under the mouse raises it: the nearest one, itself or a parent, that has a
		// description is described
		const Control *control = nullptr;
		for (auto c = raisedBy; c; c = c->getParent())
		{
			if (descriptions.find(c.get()) != descriptions.end())
			{
				control = c.get();
				break;
			}
		}
		if (control != described)
		{
			described = control;
			describe(control);
		}
		return;
	}
	if (e->forms().EventFlag == FormEventType::CheckBoxChange && raisedBy->Name.find("TAB_") == 0)
	{
		if (std::static_pointer_cast<TextRadioButton>(raisedBy)->isChecked())
		{
			showPage(raisedBy->Name.substr(4));
		}
		return;
	}
	if (e->forms().EventFlag == FormEventType::ButtonClick)
	{
		if (raisedBy->Name == "BUTTON_OK")
		{
			fw().stageQueueCommand({StageCmd::Command::POP});
			return;
		}
		if (raisedBy->Name == "BUTTON_RESET_DEFAULTS")
		{
			resetToDefaults();
			return;
		}
	}
}

void MoreOptions::update() { menuform->update(); }

void MoreOptions::render()
{
	fw().stageGetPrevious(this->shared_from_this())->render();
	menuform->render();
}
} // namespace OpenApoc
