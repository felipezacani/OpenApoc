#include "game/ui/general/cheatoptions.h"
#include "forms/checkbox.h"
#include "forms/form.h"
#include "forms/label.h"
#include "forms/scrollbar.h"
#include "forms/ui.h"
#include "framework/configfile.h"
#include "framework/event.h"
#include "framework/framework.h"
#include "framework/keycodes.h"
#include "game/state/gamestate.h"
#include "game/state/shared/organisation.h"
#include <limits>
#include <map>

namespace OpenApoc
{

namespace
{
struct multiplierDescriptor
{
	UString controlName;
	float multMin;
	float multMax;
	UString optionName;
};
std::list<multiplierDescriptor> multiplierDescriptors{
    {"DAMAGE_INFLICTED_MULT", 0.0f, 5.0f, "OpenApoc.Cheat.DamageInflictedMultiplier"},
    {"DAMAGE_RECEIVED_MULT", 0.0f, 5.0f, "OpenApoc.Cheat.DamageReceivedMultiplier"},
    {"HOSTILES_MULT", 0.5f, 3.0f, "OpenApoc.Cheat.HostilesMultiplier"},
    {"STAT_GROWTH_MULT", 0.0f, 99.5f, "OpenApoc.Cheat.StatGrowthMultiplier"}};

// What the controls under the mouse are described as, by name (the nearest named one wins)
const std::map<UString, UString> descriptions{
    {"ROW_DAMAGE_INFLICTED", "Damage that X-COM's agents and craft deal, as a share of normal."},
    {"ROW_DAMAGE_RECEIVED", "Damage that X-COM's agents and craft take, as a share of normal."},
    {"ROW_HOSTILES", "How many aliens a battle starts with, as a share of normal."},
    {"CHECKBOX_INFINITE_AMMO", "Weapons of X-COM's agents and craft never run out of ammo."},
    {"ROW_STAT_GROWTH", "How fast agents' stats grow in training, as a share of normal."},
    {"ROW_FUNDS", "Adds the amount on the slider, in thousands, to X-COM's funds (or takes it "
                  "away)."},
    {"BUTTON_GIVE_ALL_RESEARCH", "Finishes every research topic at once."},
    {"BUTTON_ORGS_FRIENDLY", "Every organisation becomes allied with X-COM."},
    {"BUTTON_ORGS_HOSTILE", "Every organisation becomes hostile to X-COM."},
    {"BUTTON_ORGS_UTOPIA", "Every organisation becomes allied with every other one."},
    {"BUTTON_ORGS_CHAOS", "Every organisation becomes hostile to every other one."},
    {"ROW_SKIP", "Moves the clock forward a day or a week."},
    {"ROW_END_OF", "Sets the clock to the last second of the day, week or month, so what comes at "
                   "its end happens next."},
    {"BUTTON_RESET", "Puts the settings on the left back to normal: every share at 100% and "
                     "infinite ammo off."},
};
const UString HINT = "Settings on the left are kept until changed; buttons on the right change the "
                     "game at once. Point at one to see what it does.";
} // namespace

CheatOptions::CheatOptions(sp<GameState> state)
    : Stage(), menuform(ui().getForm("cheatoptions")), state(state)
{
}
CheatOptions::~CheatOptions() {}

bool CheatOptions::isTransition() { return false; }

int CheatOptions::scaleMultiplierToScrollbar(float multiplierValue, float multMin, float multMax,
                                             int scrollMin, int scrollMax)
{
	return (multiplierValue - multMin) / (multMax - multMin) * (scrollMax - scrollMin) + scrollMin;
}
float CheatOptions::scaleScrollbarToMultiplier(int scrollbarValue, float multMin, float multMax,
                                               int scrollMin, int scrollMax)
{
	return (double)(scrollbarValue - scrollMin) / (double)(scrollMax - scrollMin) *
	           (multMax - multMin) +
	       multMin;
}
void CheatOptions::begin()
{
	menuform->findControlTyped<Label>("DESCRIPTION")->WordWrap = true;
	menuform->findControlTyped<Label>("DESCRIPTION")->setText(HINT);
	menuform->findControlTyped<Label>("TEXT_FUNDS")->setText(state->getPlayerBalance());
	menuform->findControlTyped<CheckBox>("CHECKBOX_INFINITE_AMMO")
	    ->setChecked(config().getBool("OpenApoc.Cheat.InfiniteAmmo"));

	for (auto &desc : multiplierDescriptors)
	{
		auto bar = menuform->findControlTyped<ScrollBar>(desc.controlName);
		bar->setValue(scaleMultiplierToScrollbar(config().getFloat(desc.optionName), desc.multMin,
		                                         desc.multMax, bar->getMinimum(),
		                                         bar->getMaximum()));
		updateMultiplierText(desc.controlName, desc.multMin, desc.multMax);
	}
}

void CheatOptions::updateMultiplierText(UString controlName, float multMin, float multMax)
{
	auto bar = menuform->findControlTyped<ScrollBar>(controlName);
	auto label = menuform->findControlTyped<Label>("TEXT_" + controlName);
	label->setText(
	    format("{0:.0f}%", scaleScrollbarToMultiplier(bar->getValue(), multMin, multMax,
	                                                  bar->getMinimum(), bar->getMaximum()) *
	                           100));
}

void CheatOptions::pause() {}

void CheatOptions::resume() {}

void CheatOptions::finish()
{
	/* Store persistent options */

	config().set("OpenApoc.Cheat.InfiniteAmmo",
	             menuform->findControlTyped<CheckBox>("CHECKBOX_INFINITE_AMMO")->isChecked());

	for (auto &desc : multiplierDescriptors)
	{
		auto bar = menuform->findControlTyped<ScrollBar>(desc.controlName);
		config().set(desc.optionName,
		             scaleScrollbarToMultiplier(bar->getValue(), desc.multMin, desc.multMax,
		                                        bar->getMinimum(), bar->getMaximum()));
	}
}

void CheatOptions::eventOccurred(Event *e)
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
	if (e->type() == EVENT_FORM_INTERACTION && e->forms().EventFlag == FormEventType::MouseMove)
	{
		UString text = HINT;
		for (auto c = e->forms().RaisedBy; c; c = c->getParent())
		{
			const auto description = descriptions.find(c->Name);
			if (description != descriptions.end())
			{
				text = description->second;
				break;
			}
		}
		menuform->findControlTyped<Label>("DESCRIPTION")->setText(text);
		return;
	}
	if (e->type() == EVENT_FORM_INTERACTION && e->forms().EventFlag == FormEventType::ButtonClick)
	{
		if (e->forms().RaisedBy->Name == "BUTTON_OK")
		{
			fw().stageQueueCommand({StageCmd::Command::POP});
			return;
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_RESET")
		{
			menuform->findControlTyped<CheckBox>("CHECKBOX_INFINITE_AMMO")->setChecked(false);
			for (auto &desc : multiplierDescriptors)
			{
				auto bar = menuform->findControlTyped<ScrollBar>(desc.controlName);
				bar->setValue(scaleMultiplierToScrollbar(1.0f, desc.multMin, desc.multMax,
				                                         bar->getMinimum(), bar->getMaximum()));
				updateMultiplierText(desc.controlName, desc.multMin, desc.multMax);
			}
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_GIVE_ALL_RESEARCH")
		{
			for (auto &r : this->state->research.topics)
			{
				LogWarning("Topic \"{0}\"", r.first);
				auto &topic = r.second;
				if (topic->isComplete())
				{
					LogWarning("Topic \"{0}\" already complete", r.first);
				}
				else
				{
					topic->forceComplete();
					LogWarning("Topic \"{0}\" marked as complete", r.first);
				}
			}
			this->state->research.resortTopicList();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_ORGS_FRIENDLY")
		{
			for (auto &r : state->organisations)
			{
				r.second->adjustRelationTo(*state, state->player,
				                           std::numeric_limits<float>::infinity());
			}
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_ORGS_HOSTILE")
		{
			for (auto &r : state->organisations)
			{
				r.second->adjustRelationTo(*state, state->player,
				                           -std::numeric_limits<float>::infinity());
			}
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_ORGS_UTOPIA")
		{
			for (auto &r : state->organisations)
			{
				for (auto &s : state->organisations)
				{
					r.second->adjustRelationTo(*state, state->getOrganisation(s.first),
					                           std::numeric_limits<float>::infinity());
				}
			}
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_ORGS_CHAOS")
		{
			for (auto &r : state->organisations)
			{
				for (auto &s : state->organisations)
				{
					r.second->adjustRelationTo(*state, state->getOrganisation(s.first),
					                           -std::numeric_limits<float>::infinity());
				}
			}
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_MODIFY_FUNDS")
		{
			state->getPlayer()->balance +=
			    menuform->findControlTyped<ScrollBar>("MODIFY_FUNDS")->getValue() * 1000;
			menuform->findControlTyped<Label>("TEXT_FUNDS")->setText(state->getPlayerBalance());
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_SET_TIME_BEFORE_MIDNIGHT")
		{
			GameTime gt = state->gameTime;
			state->gameTime.addTicks(gt.getTicksBetween(gt.getMonthDay(), gt.getHours(),
			                                            gt.getMinutes(), gt.getSeconds(),
			                                            gt.getMonthDay(), 23, 59, 59));

			// Clear the time flags in order to avoid side effects due to
			// "out of game scope" ticks amount added (e.g: flag that a day/week has passed)
			state->gameTime.clearFlags();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_FAST_FORWARD_END_WEEK")
		{
			GameTime gt = state->gameTime;
			state->gameTime.addTicks(gt.getTicksBetween(gt.getMonthDay(), gt.getHours(),
			                                            gt.getMinutes(), gt.getSeconds(),
			                                            gt.getLastDayOfCurrentWeek(), 23, 59, 59));

			// Clear the time flags in order to avoid side effects due to
			// "out of game scope" ticks amount added (e.g: flag that a day/week has passed)
			state->gameTime.clearFlags();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_FAST_FORWARD_END_MONTH")
		{
			GameTime gt = state->gameTime;
			state->gameTime.addTicks(gt.getTicksBetween(gt.getMonthDay(), gt.getHours(),
			                                            gt.getMinutes(), gt.getSeconds(),
			                                            gt.getLastDayOfCurrentMonth(), 23, 59, 59));

			// Clear the time flags in order to avoid side effects due to
			// "out of game scope" ticks amount added (e.g: flag that a day/week has passed)
			state->gameTime.clearFlags();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_FAST_FORWARD_DAY")
		{
			state->gameTime.addTicks(TICKS_PER_DAY);
			// state->gameTime.setDayPassed( true);
			LogWarning("Scheduling end of day");
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_FAST_FORWARD_WEEK")
		{
			state->gameTime.addTicks(TICKS_PER_DAY * 7);
			//	state->gameTime.setWeekPassed( true);
			LogWarning("Scheduling end of week");
		}
	}
	if (e->type() == EVENT_FORM_INTERACTION &&
	    e->forms().EventFlag == FormEventType::ScrollBarChange)
	{
		if (e->forms().RaisedBy->Name == "MODIFY_FUNDS")
		{
			auto bar = std::dynamic_pointer_cast<ScrollBar>(e->forms().RaisedBy);
			if (!bar)
			{
				LogError("Failed to cast \"{0}\" control to ScrollBar", e->forms().RaisedBy->Name);
				return;
			}
			menuform->findControlTyped<Label>("TEXT_MODIFY_FUNDS")
			    ->setText(format("{0:+d}k", bar->getValue()));
		}
		else
		{
			for (auto &desc : multiplierDescriptors)
			{
				if (e->forms().RaisedBy->Name == desc.controlName)
				{
					auto bar = std::dynamic_pointer_cast<ScrollBar>(e->forms().RaisedBy);
					if (!bar)
					{
						LogError("Failed to cast \"{0}\" control to ScrollBar",
						         e->forms().RaisedBy->Name);
						return;
					}
					updateMultiplierText(desc.controlName, desc.multMin, desc.multMax);
					break;
				}
			}
		}
	}
}

void CheatOptions::update() { menuform->update(); }

void CheatOptions::render()
{
	fw().stageGetPrevious(this->shared_from_this())->render();
	menuform->render();
}
} // namespace OpenApoc
