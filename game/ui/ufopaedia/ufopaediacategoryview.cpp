#include "game/ui/ufopaedia/ufopaediacategoryview.h"
#include "forms/form.h"
#include "forms/graphic.h"
#include "forms/label.h"
#include "forms/listbox.h"
#include "forms/scrollbar.h"
#include "forms/textbutton.h"
#include "forms/ui.h"
#include "framework/event.h"
#include "framework/font.h"
#include "framework/framework.h"
#include "framework/keycodes.h"
#include "game/state/city/building.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/rules/city/facilitytype.h"
#include "game/state/rules/city/ufopaedia.h"
#include "game/state/rules/city/vammotype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/organisation.h"
#include "library/sp.h"
#include "library/strings_format.h"
#include <algorithm>

namespace OpenApoc
{

UfopaediaCategoryView::UfopaediaCategoryView(sp<GameState> state, sp<UfopaediaCategory> cat,
                                             sp<UfopaediaEntry> entry)
    : Stage(), menuform(ui().getForm("ufopaedia")), state(state), category(cat), baseY(0), baseH(0)
{
	// Start with the intro page
	this->position_iterator = this->category->entries.end();
	if (entry)
	{
		auto it = cat->entries.begin();
		while (it != cat->entries.end())
		{
			if (*it == entry)
			{
				position_iterator = it;
				break;
			}
			it++;
		}
		if (it == cat->entries.end())
		{
			LogError("Failed to find UFOpaedia entry {0} in category {1}", entry->title,
			         cat->title);
		}
	}
}

UfopaediaCategoryView::~UfopaediaCategoryView() = default;

void UfopaediaCategoryView::begin()
{
	auto infoLabel = menuform->findControlTyped<Label>("TEXT_INFO");
	auto entryList = menuform->findControlTyped<ListBox>("LISTBOX_SHORTCUTS");
	entryList->clear();
	for (auto &entryRef : this->category->entries)
	{
		// Skip non-visible entries
		if (!entryRef->isVisible())
		{
			continue;
		}

		auto entryControl = mksp<TextButton>(entryRef->title, infoLabel->getFont());
		entryControl->Name = "ENTRY_SHORTCUT";
		entryControl->RenderStyle = TextButton::ButtonRenderStyle::Flat;
		entryControl->TextHAlign = HorizontalAlignment::Left;
		entryControl->TextVAlign = VerticalAlignment::Centre;
		entryControl->Size.y = infoLabel->getFont()->getFontHeight() + 2;
		entryControl->setData(entryRef.getSp());
		entryList->addItem(entryControl);
	}
	baseY = infoLabel->Location.y;
	baseH = infoLabel->Size.y;
	for (int i = 0; i < 10; i++)
	{
		auto labelName = format("LABEL_{0}", i + 1);
		auto label = menuform->findControlTyped<Label>(labelName);
		if (!label)
		{
			LogError("Failed to find UI control matching \"{0}\"", labelName);
		}
		label->setText("");
		statsLabels.push_back(label);

		auto valueName = format("VALUE_{0}", i + 1);
		auto value = menuform->findControlTyped<Label>(valueName);
		if (!value)
		{
			LogError("Failed to find UI control matching \"{0}\"", valueName);
		}
		value->setText("");
		statsValues.push_back(value);
		statsRowY.push_back(label->Location.y);
	}
	for (int i = 0; i < 4; i++)
	{
		auto labelName = format("ORG_LABEL_{0}", i + 1);
		auto label = menuform->findControlTyped<Label>(labelName);
		if (!label)
		{
			LogError("Failed to find UI control matching \"{0}\"", labelName);
		}
		label->setText("");
		orgLabels.push_back(label);

		auto valueName = format("ORG_VALUE_{0}", i + 1);
		auto value = menuform->findControlTyped<Label>(valueName);
		if (!value)
		{
			LogError("Failed to find UI control matching \"{0}\"", valueName);
		}
		value->setText("");
		orgValues.push_back(value);
	}
	this->setFormData();
}

void UfopaediaCategoryView::pause() {}

void UfopaediaCategoryView::resume() {}

void UfopaediaCategoryView::finish() {}

void UfopaediaCategoryView::eventOccurred(Event *e)
{
	menuform->eventOccured(e);

	if (e->type() == EVENT_KEY_DOWN)
	{
		switch (e->keyboard().KeyCode)
		{
			case SDLK_ESCAPE:
			case SDLK_RETURN:
			case SDLK_KP_ENTER:
				menuform->findControl("BUTTON_QUIT")->click();
				return;
			case SDLK_UP:
				setNextSection();
				return;
			case SDLK_DOWN:
				setPreviousSection();
				return;
			case SDLK_RIGHT:
				setNextTopic();
				return;
			case SDLK_LEFT:
				setPreviousTopic();
				return;
			default:
				break;
		}
	}

	if (e->type() == EVENT_FORM_INTERACTION && e->forms().EventFlag == FormEventType::ButtonClick)
	{
		if (e->forms().RaisedBy->Name == "BUTTON_QUIT")
		{
			fw().stageQueueCommand({StageCmd::Command::POP});
			return;
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_NEXT_TOPIC")
		{
			setNextTopic();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_PREVIOUS_TOPIC")
		{
			setPreviousTopic();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_NEXT_SECTION")
		{
			setNextSection();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_PREVIOUS_SECTION")
		{
			setPreviousSection();
		}
		else if (e->forms().RaisedBy->Name == "ENTRY_SHORTCUT")
		{
			auto entry = e->forms().RaisedBy->getData<UfopaediaEntry>();
			if (!entry)
			{
				LogError("Invalid UfopaediaEntry in shortcut control");
			}
			auto it = this->category->entries.begin();
			// Find the entry iterator
			while (*it != entry)
			{
				it++;
				if (it == this->category->entries.end())
				{
					LogError("Failed to find current category \"{0}\"", this->category->title);
				}
			}
			this->position_iterator = it;
			this->setFormData();
		}
		else if (e->forms().RaisedBy->Name == "BUTTON_INFORMATION")
		{
			menuform->findControl("INFORMATION_PANEL")
			    ->setVisible(!menuform->findControl("INFORMATION_PANEL")->isVisible());
			return;
		}
	}
}

void UfopaediaCategoryView::update() { menuform->update(); }

void UfopaediaCategoryView::render()
{
	fw().stageGetPrevious(this->shared_from_this())->render();
	menuform->render();
}

void UfopaediaCategoryView::setFormData()
{
	UString title;
	UString description;
	sp<Image> background;
	if (this->position_iterator == this->category->entries.end())
	{
		title = category->title;
		description = category->description;
		background = category->background->getRealImage();
	}
	else
	{
		title = (*this->position_iterator)->title;
		description = (*this->position_iterator)->description;
		background = (*this->position_iterator)->background->getRealImage();
	}
	menuform->findControlTyped<Graphic>("BACKGROUND_PICTURE")->setImage(background);
	menuform->findControlTyped<Label>("TEXT_INFO")->setText(description);
	menuform->findControlTyped<Label>("TEXT_TITLE_DATA")->setText(title);

	// Every time you we change the entry reset the info panel
	menuform->findControl("INFORMATION_PANEL")->setVisible(false);

	setFormStats();
}

void UfopaediaCategoryView::setFormStats()
{
	for (unsigned int i = 0; i < statsLabels.size(); i++)
	{
		statsLabels[i]->setText("");
		statsLabels[i]->TextHAlign = HorizontalAlignment::Left;
		statsValues[i]->setText("");
	}
	for (unsigned int i = 0; i < orgLabels.size(); i++)
	{
		orgLabels[i]->setText("");
		orgValues[i]->setText("");
	}
	unsigned int row = 0;
	if (this->position_iterator != this->category->entries.end())
	{
		UString data_id = (*this->position_iterator)->data_id;
		UfopaediaEntry::Data data_type = (*this->position_iterator)->data_type;
		// The first line's height on the page depends on the kind of page; lines are 16
		// pixels apart (doc/ufopaedia-spec.md, section 3)
		int firstRowY = statsRowY[0];
		switch (data_type)
		{
			case UfopaediaEntry::Data::Vehicle:
				firstRowY = 72;
				break;
			case UfopaediaEntry::Data::VehicleEquipment:
			case UfopaediaEntry::Data::Equipment:
			case UfopaediaEntry::Data::Facility:
				firstRowY = 80;
				break;
			default:
				break;
		}
		for (unsigned int i = 0; i < statsLabels.size(); i++)
		{
			statsLabels[i]->Location.y = statsRowY[i] - statsRowY[0] + firstRowY;
			statsValues[i]->Location.y = statsLabels[i]->Location.y;
		}
		if (data_id.length() > 0)
		{
			switch (data_type)
			{
				case UfopaediaEntry::Data::Organisation:
				{
					StateRef<Organisation> ref = {state.get(), data_id};
					StateRef<Organisation> player = state->getPlayer();
					// FIXME: Should this be hardcoded?
					if (data_id != "ORG_ALIEN")
					{
						orgLabels[1]->setText(tr("Balance"));
						orgValues[1]->setText(format("${0}", state->formatCurrency(ref->balance)));
						orgLabels[2]->setText(tr("Income"));
						orgValues[2]->setText(format("${0}", state->formatCurrency(ref->income)));

						if (ref != player)
						{
							UString relation;
							switch (ref->isRelatedTo(player))
							{
								case Organisation::Relation::Allied:
									relation = format(tr("{0}: allied towards: {1}"), ref->name,
									                  player->name);
									break;
								case Organisation::Relation::Friendly:
									relation = format(tr("{0}: friendly towards: {1}"), ref->name,
									                  player->name);
									break;
								case Organisation::Relation::Neutral:
									relation = format(tr("{0}: neutral towards: {1}"), ref->name,
									                  player->name);
									break;
								case Organisation::Relation::Unfriendly:
									relation = format(tr("{0}: unfriendly towards: {1}"), ref->name,
									                  player->name);
									break;
								case Organisation::Relation::Hostile:
									relation = format(tr("{0}: hostile towards: {1}"), ref->name,
									                  player->name);
									break;
							}
							orgLabels[0]->setText(relation);
							orgLabels[3]->setText(tr("Alien Infiltration"));
							orgValues[3]->setText(format("{0}%", ref->infiltrationValue / 2));
						}
					}
					break;
				}
				case UfopaediaEntry::Data::Vehicle:
				{
					StateRef<VehicleType> ref = {state.get(), data_id};
					statsLabels[row]->setText(tr("Constitution"));
					statsValues[row++]->setText(Strings::fromInteger(ref->health));
					int armour = 0;
					for (auto &slot : ref->armour)
					{
						armour += slot.second;
					}
					statsLabels[row]->setText(tr("Armor"));
					statsValues[row++]->setText(Strings::fromInteger(armour));
					statsLabels[row]->setText(tr("Weight"));
					statsValues[row++]->setText(Strings::fromInteger(ref->weight));
					statsLabels[row]->setText(tr("Passengers"));
					statsValues[row++]->setText(Strings::fromInteger(ref->passengers));
					int weaponSpace = 0;
					int weaponAmount = 0;
					int engineSpace = 0;
					int generalSpace = 0;
					for (auto &slot : ref->equipment_layout_slots)
					{
						int space = slot.bounds.size().x * slot.bounds.size().y;
						switch (slot.type)
						{
							case EquipmentSlotType::VehicleEngine:
								engineSpace += space;
								break;
							case EquipmentSlotType::VehicleWeapon:
								weaponSpace += space;
								weaponAmount++;
								break;
							case EquipmentSlotType::VehicleGeneral:
								generalSpace += space;
								break;
							default:
								break;
						}
					}
					statsLabels[row]->setText(tr("Weapons space"));
					statsValues[row++]->setText(Strings::fromInteger(weaponSpace));
					statsLabels[row]->setText(tr("Weapons slots"));
					statsValues[row++]->setText(Strings::fromInteger(weaponAmount));
					statsLabels[row]->setText(tr("Engine size"));
					statsValues[row++]->setText(Strings::fromInteger(engineSpace));
					statsLabels[row]->setText(tr("Equipment space"));
					statsValues[row++]->setText(Strings::fromInteger(generalSpace));
					break;
				}
				case UfopaediaEntry::Data::VehicleEquipment:
				{
					StateRef<VEquipmentType> ref = {state.get(), data_id};
					statsLabels[row]->setText(tr("Weight"));
					statsValues[row++]->setText(Strings::fromInteger(ref->weight));
					statsLabels[row]->setText(tr("Size"));
					statsValues[row++]->setText(
					    format("{0}x{1}", ref->equipscreen_size.x, ref->equipscreen_size.y));
					switch (ref->type)
					{
						case EquipmentSlotType::VehicleEngine:
							statsLabels[row]->setText(tr("Power"));
							statsValues[row++]->setText(Strings::fromInteger(ref->power));
							statsLabels[row]->setText(tr("Top Speed"));
							statsValues[row++]->setText(Strings::fromInteger(ref->top_speed));
							break;
						case EquipmentSlotType::VehicleWeapon:
							statsLabels[row]->setText(tr("Damage"));
							statsValues[row++]->setText(Strings::fromInteger(ref->damage));
							statsLabels[row]->setText(tr("Accuracy"));
							statsValues[row++]->setText(format("{0}%", ref->accuracy));
							statsLabels[row]->setText(tr("Range"));
							statsValues[row++]->setText(format("{0}m", ref->getRangeInMetres()));
							statsLabels[row]->setText(tr("Fire Rate"));
							statsValues[row++]->setText(format(
							    "{0:.2f} r/s", (float)TICKS_PER_SECOND / (float)ref->fire_delay));
							if (ref->max_ammo > 0 && ref->ammo_type)
							{
								statsLabels[row]->setText(tr("Ammo type"));
								statsValues[row++]->setText(ref->ammo_type->name);
								if (ref->getShownAmmoCapacity() > 0)
								{
									statsLabels[row]->setText(tr("Ammo capacity"));
									statsValues[row++]->setText(
									    Strings::fromInteger(ref->getShownAmmoCapacity()));
								}
							}
							if (ref->turn_rate > 0)
							{
								statsLabels[row]->setText(tr("Turn Rate"));
								statsValues[row++]->setText(Strings::fromInteger(ref->turn_rate));
							}
							break;
						case EquipmentSlotType::VehicleGeneral:
							if (ref->accuracy_modifier > 0)
							{
								statsLabels[row]->setText(tr("Accuracy"));
								statsValues[row++]->setText(
								    format("+{0}%", ref->accuracy_modifier));
							}
							if (ref->cargo_space > 0)
							{
								statsLabels[row]->setText(tr("Cargo"));
								statsValues[row++]->setText(Strings::fromInteger(ref->cargo_space));
							}
							if (ref->passengers > 0)
							{
								statsLabels[row]->setText(tr("Passengers"));
								statsValues[row++]->setText(Strings::fromInteger(ref->passengers));
							}
							if (ref->alien_space > 0)
							{
								statsLabels[row]->setText(tr("Aliens Held"));
								statsValues[row++]->setText(Strings::fromInteger(ref->alien_space));
							}
							if (ref->missile_jamming > 0)
							{
								statsLabels[row]->setText(tr("Jamming"));
								statsValues[row++]->setText(format("{0}%", ref->missile_jamming));
							}
							if (ref->shielding > 0)
							{
								statsLabels[row]->setText(tr("Shielding"));
								statsValues[row++]->setText(format("+{0}", ref->shielding));
							}
							// Abilities are centred lines without a value (doc/ufopaedia-spec.md,
							// section 3.2)
							if (ref->cloaking)
							{
								statsLabels[row]->TextHAlign = HorizontalAlignment::Centre;
								statsLabels[row++]->setText(tr("Cloaks Craft"));
							}
							if (ref->teleporting)
							{
								statsLabels[row]->TextHAlign = HorizontalAlignment::Centre;
								statsLabels[row++]->setText(tr("Teleports"));
							}
							if (ref->dimensionShifting)
							{
								statsLabels[row]->TextHAlign = HorizontalAlignment::Centre;
								statsLabels[row++]->setText(tr("Dimension shifts"));
							}
							break;
						default:
						{
							LogError("Trying to read non-vehicle equipment type {0} on vehicle "
							         "equipment ufopaedia page",
							         ref->id);
							break;
						}
					}
					break;
				}
				case UfopaediaEntry::Data::Equipment:
				{
					StateRef<AEquipmentType> ref = {state.get(), data_id};
					if (ref->type == AEquipmentType::Type::Armor)
					{
						// The whole set: its total weight, then each piece's protection
						// (doc/ufopaedia-spec.md, section 3.3)
						const auto pieces = UfopaediaEntry::getArmourSet(*state, *ref);
						int weight = 0;
						for (const auto &piece : pieces)
						{
							weight += piece->weight;
						}
						statsLabels[row]->setText(tr("Weight"));
						statsValues[row++]->setText(Strings::fromInteger(weight));
						statsLabels[row++]->setText(tr("Protection"));
						for (const auto &piece : pieces)
						{
							if (row >= statsLabels.size())
							{
								break;
							}
							statsLabels[row]->setText(piece->name);
							statsValues[row++]->setText(Strings::fromInteger(piece->armor));
						}
						break;
					}
					statsLabels[row]->setText(tr("Weight"));
					statsValues[row++]->setText(Strings::fromInteger(ref->weight));
					statsLabels[row]->setText(tr("Size"));
					statsValues[row++]->setText(
					    format("{0}x{1}", ref->equipscreen_size.x, ref->equipscreen_size.y));
					if (ref->type == AEquipmentType::Type::Ammo ||
					    (ref->type == AEquipmentType::Type::Weapon && ref->ammo_types.empty()))
					{
						statsLabels[row]->setText(tr("Power"));
						statsValues[row++]->setText(Strings::fromInteger(ref->damage));
						statsLabels[row]->setText(tr("Damage Type"));
						statsValues[row++]->setText(ref->damage_type->name);
						statsLabels[row]->setText("Range");
						statsValues[row++]->setText(format("{0}m", ref->getRangeInMetres()));
						statsLabels[row]->setText("Fire Rate");
						statsValues[row++]->setText(
						    format("{0:.2f} r/s", ref->getRoundsPerSecond()));
					}
					else if (ref->type == AEquipmentType::Type::Grenade)
					{
						statsLabels[row]->setText(tr("Power"));
						statsValues[row++]->setText(Strings::fromInteger(ref->damage));
						statsLabels[row]->setText(tr("Damage Type"));
						statsValues[row++]->setText(ref->damage_type->name);
					}
					else if (ref->type == AEquipmentType::Type::Weapon &&
					         ref->ammo_types.size() == 1)
					{
						const auto &ammoType = *ref->ammo_types.begin();
						statsLabels[row]->setText(tr("Power"));
						statsValues[row++]->setText(Strings::fromInteger(ammoType->damage));
						statsLabels[row]->setText(tr("Damage Type"));
						statsValues[row++]->setText(ammoType->damage_type->name);
						statsLabels[row]->setText(tr("Range"));
						statsValues[row++]->setText(format("{0}m", ammoType->getRangeInMetres()));
						statsLabels[row]->setText(tr("Fire Rate"));
						statsValues[row++]->setText(
						    format("{0:.2f} r/s", ammoType->getRoundsPerSecond()));
					}
					else if (ref->type == AEquipmentType::Type::Weapon &&
					         ref->ammo_types.size() > 1)
					{
						statsLabels[row]->setText(tr("Power"));
						statsValues[row++]->setText(tr("Depends on clip"));
						statsLabels[row]->setText(tr("Damage Type"));
						statsValues[row++]->setText(tr("Depends on clip"));
						statsLabels[row]->setText(tr("Range"));
						statsValues[row++]->setText(tr("Depends on clip"));
						statsLabels[row]->setText(tr("Fire Rate"));
						statsValues[row++]->setText(tr("Depends on clip"));
					}
					break;
				}
				case UfopaediaEntry::Data::Facility:
				{
					StateRef<FacilityType> ref = {state.get(), data_id};
					statsLabels[row]->setText(tr("Construction cost"));
					statsValues[row++]->setText(
					    format("${0}", state->formatCurrency(ref->buildCost)));
					statsLabels[row]->setText(tr("Days to build"));
					statsValues[row++]->setText(Strings::fromInteger(ref->buildTime));
					statsLabels[row]->setText(tr("Weekly cost"));
					statsValues[row++]->setText(
					    format("${0}", state->formatCurrency(ref->weeklyCost)));
					if (ref->capacityAmount > 0)
					{
						statsLabels[row]->setText(tr("Capacity"));
						statsValues[row++]->setText(Strings::fromInteger(ref->capacityAmount));
					}
					break;
				}
				default:
					break;
			}
		}
		// Building pages have no data_id: they are found through the building function
		// (doc/ufopaedia-spec.md, section 3.5)
		if (data_type == UfopaediaEntry::Data::Building)
		{
			auto function =
			    UfopaediaEntry::getBuildingFunction(*state, this->position_iterator->id);
			const auto potential =
			    function ? UfopaediaEntry::getInfiltrationPotential(function->infiltrationSpeed)
			             : UString();
			if (!potential.empty())
			{
				statsLabels[row]->setText(tr("Alien infiltration potential: "));
				statsValues[row++]->setText(potential);
			}
		}
	}
	if (row > 0)
	{
		row--;
		// The text starts after one empty line
		int y = statsLabels[row]->Location.y;
		y += (statsRowY[1] - statsRowY[0]) * 2;
		menuform->findControlTyped<Label>("TEXT_INFO")->Location.y = y;
		menuform->findControlTyped<Label>("TEXT_INFO")->Size.y = baseH - (y - baseY);
	}
	else
	{
		menuform->findControlTyped<Label>("TEXT_INFO")->Location.y = baseY;
		menuform->findControlTyped<Label>("TEXT_INFO")->Size.y = baseH;
	}
	menuform->findControlTyped<ScrollBar>("SCROLL_INFO")->Location.y =
	    menuform->findControlTyped<Label>("TEXT_INFO")->Location.y;
	menuform->findControlTyped<ScrollBar>("SCROLL_INFO")->Size.y =
	    menuform->findControlTyped<Label>("TEXT_INFO")->Size.y;
}

void UfopaediaCategoryView::setNextTopic()
{
	do
	{
		if (this->position_iterator == this->category->entries.end())
		{
			this->position_iterator = this->category->entries.begin();
		}
		else
		{
			this->position_iterator++;
		}
		// Loop until we find the end (which shows the category intro screen)
		// or a visible entry
	} while (this->position_iterator != this->category->entries.end() &&
	         !(*this->position_iterator)->isVisible());
	this->setFormData();
	return;
}

void UfopaediaCategoryView::setPreviousTopic()
{
	do
	{
		if (this->position_iterator == this->category->entries.begin())
		{
			this->position_iterator = this->category->entries.end();
		}
		else
		{
			this->position_iterator--;
		}
		// Loop until we find the end (which shows the category intro screen)
		// or a visible entry
	} while (this->position_iterator != this->category->entries.end() &&
	         !(*this->position_iterator)->isVisible());
	this->setFormData();
	return;
}

void UfopaediaCategoryView::setNextSection()
{
	const auto sections = UfopaediaCategory::getSectionOrder(*state);
	auto it = std::find(sections.begin(), sections.end(), this->category);
	if (it == sections.end())
	{
		LogError("Failed to find current category \"{0}\"", this->category->title);
		return;
	}
	// Increment it once to get the next, looping around to the beginning
	it++;
	if (it == sections.end())
	{
		it = sections.begin();
	}
	fw().stageQueueCommand({StageCmd::Command::REPLACE, mksp<UfopaediaCategoryView>(state, *it)});
	return;
}

void UfopaediaCategoryView::setPreviousSection()
{
	const auto sections = UfopaediaCategory::getSectionOrder(*state);
	auto it = std::find(sections.begin(), sections.end(), this->category);
	if (it == sections.end())
	{
		LogError("Failed to find current category \"{0}\"", this->category->title);
		return;
	}
	// Loop around to the end, then decrement once to get the previous
	if (it == sections.begin())
	{
		it = sections.end();
	}
	it--;
	fw().stageQueueCommand({StageCmd::Command::REPLACE, mksp<UfopaediaCategoryView>(state, *it)});
	return;
}

bool UfopaediaCategoryView::isTransition() { return false; }

}; // namespace OpenApoc
