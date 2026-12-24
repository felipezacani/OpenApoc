#include "game/ui/city/infiltrationscreen.h"
#include "forms/form.h"
#include "forms/graphic.h"
#include "forms/label.h"
#include "forms/listbox.h"
#include "forms/ui.h"
#include "framework/event.h"
#include "framework/framework.h"
#include "framework/keycodes.h"
#include "game/state/gamestate.h"
#include "game/state/shared/organisation.h"
#include "game/ui/components/controlgenerator.h"
#include "library/line.h"
#include <algorithm>
#include <array>

namespace OpenApoc
{

// The original plots 56 days, oldest on the left, 6 pixels a day, as a smooth curve, with 1.5
// pixels per point of infiltration so that the full scale is 0..200 (doc/city-rules-spec.md 6)
constexpr int num_steps = INFILTRATION_HISTORY_DAYS + 1;
constexpr float day_width = 6.0f;
constexpr float value_height = 1.5f;
// Height of value 0 in the graph, which starts at the original's clip rectangle (21, 51)
constexpr float graph_zero_y = 296.0f;

static void drawOrgLine(sp<RGBImage> image, const Organisation &org, const Colour &colour,
                        int steps)
{
	// Oldest first; days before the history began count as 0
	auto values = std::vector<float>(steps, 0.0f);
	values[steps - 1] = static_cast<float>(org.infiltrationValue);
	int step = steps - 2;
	for (const auto value : org.infiltrationHistory)
	{
		if (step < 0)
		{
			break;
		}
		values[step--] = static_cast<float>(value);
	}
	auto point = [&](int i)
	{
		i = clamp(i, 0, steps - 1);
		return Vec2<float>{static_cast<float>(i) * day_width,
		                   graph_zero_y - values[i] * value_height};
	};

	auto image_lock = RGBImageLock(image);
	auto plot = [&](Vec2<int> from, Vec2<int> to)
	{
		const auto line = LineSegment<int, false>({from.x, from.y, 0}, {to.x, to.y, 0});
		for (auto p : line)
		{
			if (p.x >= 0 && p.y >= 0 && p.x < static_cast<int>(image->size.x) &&
			    p.y < static_cast<int>(image->size.y))
			{
				image_lock.set(Vec2<unsigned int>{static_cast<unsigned int>(p.x),
				                                  static_cast<unsigned int>(p.y)},
				               colour);
			}
		}
	};

	// A uniform cubic B-spline over the points, 31 lines a segment, as the original draws it
	constexpr int segment_steps = 31;
	bool first = true;
	Vec2<int> last;
	for (int i = -1; i < steps; i++)
	{
		const auto p0 = point(i - 1), p1 = point(i), p2 = point(i + 1), p3 = point(i + 2);
		for (int j = 0; j <= segment_steps; j++)
		{
			const float t = static_cast<float>(j) / segment_steps;
			const float b0 = (1 - t) * (1 - t) * (1 - t) / 6.0f;
			const float b1 = (3 * t * t * t - 6 * t * t + 4) / 6.0f;
			const float b2 = (-3 * t * t * t + 3 * t * t + 3 * t + 1) / 6.0f;
			const float b3 = t * t * t / 6.0f;
			const auto p = p0 * b0 + p1 * b1 + p2 * b2 + p3 * b3;
			const Vec2<int> current{static_cast<int>(std::round(p.x)),
			                        static_cast<int>(std::round(p.y))};
			if (!first)
			{
				plot(last, current);
			}
			first = false;
			last = current;
		}
	}
}

constexpr std::array<Colour, 10> line_colors = {
    Colour{195, 47, 47},  Colour{235, 79, 27}, Colour{243, 171, 87}, Colour{232, 247, 139},
    Colour{235, 213, 25}, Colour{24, 231, 24}, Colour{55, 145, 72},  Colour{5, 101, 255},
    Colour{54, 74, 200},  Colour{143, 15, 178}};

InfiltrationScreen::InfiltrationScreen(sp<GameState> state)
    : Stage(), menuform(ui().getForm("city/infiltration")), state(state)
{
	auto orgBox = menuform->findControlTyped<ListBox>(format("ORG_SELECT_BOX"));
	orgBox->addCallback(FormEventType::MouseClick,
	                    [this](FormsEvent *e)
	                    {
		                    auto list = std::static_pointer_cast<ListBox>(e->forms().RaisedBy);
		                    auto org = list->getSelectedData<Organisation>();
		                    add_orgs(*org);
		                    updateOrgControl(org);
	                    });

	for (int i = 0; i < 10; i++)
	{
		shown_org_names[i] = menuform->findControlTyped<Label>(format("ORG_NAME_{0}", i)).get();
		shown_orgs[i] = nullptr;
	}
	graph = menuform->findControlTyped<Graphic>("GRAPH");
}

InfiltrationScreen::~InfiltrationScreen() = default;

void InfiltrationScreen::begin()
{
	menuform->findControlTyped<Label>("TEXT_FUNDS")->setText(state->getPlayerBalance());
	this->reset_shown_orgs();
	this->updateOrgs();
	this->update_view();
	this->update();
}

void InfiltrationScreen::pause() {}

void InfiltrationScreen::resume() {}

void InfiltrationScreen::finish() {}

void InfiltrationScreen::eventOccurred(Event *e)
{
	menuform->eventOccured(e);

	if (e->type() == EVENT_KEY_DOWN)
	{
		if (e->keyboard().KeyCode == SDLK_ESCAPE || e->keyboard().KeyCode == SDLK_RETURN ||
		    e->keyboard().KeyCode == SDLK_KP_ENTER)
		{
			menuform->findControl("BUTTON_QUIT")->click();
			return;
		}
	}

	if (e->type() == EVENT_FORM_INTERACTION && e->forms().EventFlag == FormEventType::ButtonClick)
	{
		if (e->forms().RaisedBy->Name == "BUTTON_QUIT")
		{
			fw().stageQueueCommand({StageCmd::Command::POP});
			return;
		}
		if (e->forms().RaisedBy->Name == "BUTTON_TOPTEN")
		{
			this->reset_shown_orgs();
			updateOrgs();
			return;
		}
	}
}

void InfiltrationScreen::updateOrgs()
{
	// OG organisation order
	std::vector<std::string> organisationOrder = {
	    "ORG_GOVERNMENT",    "ORG_MEGAPOL",          "ORG_CULT_OF_SIRIUS",  "ORG_MARSEC",
	    "ORG_SUPERDYNAMICS", "ORG_GENERAL_METRO",    "ORG_CYBERWEB",        "ORG_TRANSTELLAR",
	    "ORG_SOLMINE",       "ORG_SENSOVISION",      "ORG_LIFETREE",        "ORG_NUTRIVEND",
	    "ORG_EVONET",        "ORG_SANCTUARY_CLINIC", "ORG_NANOTECH",        "ORG_ENERGEN",
	    "ORG_SYNTHEMESH",    "ORG_GRAVBALL_LEAGUE",  "ORG_PSYKE",           "ORG_DIABLO",
	    "ORG_OSIRON",        "ORG_S_E_L_F_",         "ORG_MUTANT_ALLIANCE", "ORG_EXTROPIANS",
	    "ORG_TECHNOCRATS",
	};

	// Populate orgs
	auto orgBox = menuform->findControlTyped<ListBox>(format("ORG_SELECT_BOX"));
	orgBox->clear();

	for (const auto &orgId : organisationOrder)
	{
		auto orgIt = state->organisations.find(orgId);
		if (orgIt != state->organisations.end())
		{
			auto org = orgIt->second;
			org->infiltrationSelected = false;

			auto control = ControlGenerator::createLargeOrganisationControl(*state, org);
			orgBox->replaceItem(control);
		}
	}
	for (auto &o : selectedOrgs)
	{
		auto orgPos = state->organisations.find(o->id);
		if (orgPos != state->organisations.end())
		{
			auto org = orgPos->second;
			org->infiltrationSelected = true;

			auto control = ControlGenerator::createLargeOrganisationControl(*state, org);
			orgBox->replaceItem(control);
		}
	}
}

void InfiltrationScreen::updateOrgControl(sp<Organisation> org)
{
	auto orgBox = menuform->findControlTyped<ListBox>(format("ORG_SELECT_BOX"));

	auto control = ControlGenerator::createLargeOrganisationControl(*state, org);
	orgBox->replaceItem(control);
}

void InfiltrationScreen::add_orgs(Organisation &org)
{
	auto it = std::find(selectedOrgs.begin(), selectedOrgs.end(), &org);
	if (it != selectedOrgs.end())
	{
		org.infiltrationSelected = false;
		for (int i = 0; i < 10; i++)
		{
			if (shown_orgs[i] == &org)
			{
				shown_orgs[i] = nullptr;
				break;
			}
		}
		selectedOrgs.erase(it);
	}
	else if (selectedOrgs.size() < 10)
	{
		for (int i = 0; i < 10; i++)
		{
			if (shown_orgs[i] == nullptr)
			{
				shown_orgs[i] = &org;
				selectedOrgs.push_back(&org);
				break;
			}
		}
		org.infiltrationSelected = true;
	}

	this->update_view();
}

void InfiltrationScreen::reset_shown_orgs()
{
	std::vector<const Organisation *> orgs;

	for (const auto &org : state->organisations)
	{
		if (org.second->id == "ORG_ALIEN" || org.second->id == "ORG_X-COM")
			continue;
		if (org.second->infiltrationValue == 0 || org.second->infiltrationValue == 200)
			continue;
		orgs.push_back(org.second.get());
	}

	auto infiltration_comparer = [](const Organisation *org1, const Organisation *org2)
	{ return org1->infiltrationValue > org2->infiltrationValue; };
	std::sort(orgs.begin(), orgs.end(), infiltration_comparer);

	shown_orgs.fill(nullptr);
	selectedOrgs.clear();

	for (int i = 0; i < 10; i++)
	{
		if (i >= orgs.size())
		{
			break;
		}
		shown_orgs[i] = orgs[i];
		selectedOrgs.push_back(orgs[i]);
	}

	this->update_view();
}

void InfiltrationScreen::update_view()
{
	auto newGraphImage = mksp<RGBImage>(graph->Size);

	for (int i = 0; i < 10; i++)
	{
		if (shown_orgs[i])
		{
			shown_org_names[i]->setText(shown_orgs[i]->name);
			drawOrgLine(newGraphImage, *shown_orgs[i], line_colors[i], num_steps);
		}
		else
		{
			shown_org_names[i]->setText("");
		}
	}

	graph->setImage(newGraphImage);
}

void InfiltrationScreen::update() { menuform->update(); }

void InfiltrationScreen::render()
{
	fw().stageGetPrevious(this->shared_from_this())->render();
	menuform->render();
}

bool InfiltrationScreen::isTransition() { return false; }

}; // namespace OpenApoc
