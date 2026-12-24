#include "game/ui/general/aequipmentsheet.h"
#include "forms/graphic.h"
#include "forms/label.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/state/rules/battle/damage.h"

namespace OpenApoc
{

AEquipmentSheet::AEquipmentSheet(sp<Form> dstForm) : form(dstForm) {}

void AEquipmentSheet::display(sp<AEquipment> item, bool researched)
{
	clear();
	displayImplementation(item, *item->type, researched);
}

void AEquipmentSheet::display(const AEquipmentType &itemType, bool researched)
{
	clear();
	displayImplementation(nullptr, itemType, researched);
}

void AEquipmentSheet::clear()
{
	for (int i = 0; i < 10; i++)
	{
		for (char alignment : {'L', 'C', 'R'})
		{
			auto labelName = format("LABEL_{0}_{1}", i + 1, alignment);
			auto label = form->findControlTyped<Label>(labelName);
			if (!label)
			{
				LogError("Failed to find UI control matching \"{0}\"", labelName);
			}
			else
			{
				label->setText("");
			}
		}
	}
}

void AEquipmentSheet::displayImplementation(sp<AEquipment> item, const AEquipmentType &itemType,
                                            const bool researched)
{
	const auto itemName = researched
	                          ? itemType.name
	                          : (itemType.bioStorage ? tr("Alien Organism") : tr("Alien Artifact"));

	const auto selectedImage =
	    researched && item ? item->getEquipmentImage() : itemType.equipscreen_sprite;

	auto itemLabel = form->findControlTyped<Label>("ITEM_NAME");
	itemLabel->WordWrap = true;
	itemLabel->setText(itemName);

	if (itemLabel->wordWrapped)
	{
		itemLabel->Size.y = wrappedYSize;
		shiftLabels(wrappedBaseY);
	}
	else
	{
		itemLabel->Size.y = singleYSize;
		shiftLabels(singleBaseY);
	}

	form->findControlTyped<Graphic>("SELECTED_IMAGE")->setImage(selectedImage);

	// The lines are those of the original's item panel (doc/agent-screens-spec.md, section 6)
	row = 1;
	// when possible, the actual item's weight takes precedence
	setLine(tr("Weight"), format("{0}", item ? item->getWeight() : itemType.weight));

	if (!researched)
		return;

	switch (itemType.type)
	{
		case AEquipmentType::Type::Grenade:
			displayGrenade(item, itemType);
			break;
		case AEquipmentType::Type::Ammo:
			displayAmmo(item, itemType);
			break;
		case AEquipmentType::Type::Weapon:
			displayWeapon(item, itemType);
			break;
		case AEquipmentType::Type::Armor:
			displayArmor(item, itemType);
			break;
		default:
			displayOther(item, itemType);
	}
}

void AEquipmentSheet::setLine(const UString &label, const UString &value)
{
	if (row > 10)
	{
		return;
	}
	form->findControlTyped<Label>(format("LABEL_{0}_L", row))->setText(label);
	form->findControlTyped<Label>(format("LABEL_{0}_R", row))->setText(value);
	row++;
}

void AEquipmentSheet::setCentredLine(const UString &text)
{
	if (row > 10)
	{
		return;
	}
	form->findControlTyped<Label>(format("LABEL_{0}_C", row))->setText(text);
	row++;
}

void AEquipmentSheet::displayGrenade(sp<AEquipment> item [[maybe_unused]],
                                     const AEquipmentType &itemType)
{
	setCentredLine(itemType.damage_type->name);
	setLine(tr("Power"), format("{0}", itemType.damage));
}

void AEquipmentSheet::displayFiring(const AEquipmentType &payload)
{
	// Accuracy as shown everywhere (100 - stored), fire rate as 1000 / the original's reload
	// time and range in the original's units of 16
	setLine(tr("Accuracy"), format("{0}", payload.accuracy));
	const int fireDelay = payload.fire_delay / (int)TICKS_MULTIPLIER;
	setLine(tr("Fire rate"), format("{0}", fireDelay > 0 ? 1000 / fireDelay : 0));
	setLine(tr("Range"), format("{0}", payload.getRangeInMetres()));
}

void AEquipmentSheet::displayPayload(const AEquipmentType &payload, int rounds)
{
	setCentredLine(tr("Ammo Type:"));
	setCentredLine(payload.damage_type->name);
	setLine(tr("Power"), format("{0}", payload.damage));
	setLine(tr("Rounds"), format("{0}", rounds));
	if (payload.turn_rate != 0)
	{
		setLine(tr("Turn rate"), format("{0}", payload.turn_rate));
	}
}

void AEquipmentSheet::displayAmmo(sp<AEquipment> item, const AEquipmentType &itemType)
{
	displayPayload(itemType, item ? item->ammo : itemType.max_ammo);
}

void AEquipmentSheet::displayWeapon(sp<AEquipment> item, const AEquipmentType &itemType)
{
	if (itemType.ammo_types.empty())
	{
		// built-in ammunition, which recharges
		displayFiring(itemType);
		setCentredLine(tr("Ammo Type:"));
		setCentredLine(itemType.damage_type->name);
		setLine(tr("Power"), format("{0}", itemType.damage));
		setLine(tr("Rounds"), format("{0}", itemType.max_ammo));
		if (itemType.recharge > 0)
		{
			setCentredLine(tr("(Recharges)"));
		}
		return;
	}

	auto payload = item ? item->getPayloadType() : nullptr;
	if (payload && item->ammo > 0)
	{
		displayFiring(*payload);
		displayPayload(*payload, item->ammo);
		return;
	}

	// Not loaded: the first clip's firing lines, then every researched clip it takes
	displayFiring(**itemType.ammo_types.begin());
	setCentredLine(tr("Ammo types:"));
	int currentY =
	    form->findControlTyped<Label>(format("LABEL_{0}_C", std::min(row, 10)))->Location.y;
	for (auto &ammo : itemType.ammo_types)
	{
		if (!ammo->isResearched())
		{
			continue;
		}
		if (row > 10)
		{
			break;
		}
		auto ammoLabel = form->findControlTyped<Label>(format("LABEL_{0}_C", row));
		ammoLabel->WordWrap = true;
		ammoLabel->setText(ammo->name);

		int height = ammoLabel->wordWrapped ? wrappedYSize : singleYSize;
		ammoLabel->Size.y = height;
		ammoLabel->Location.y = currentY;
		currentY += height;
		row++;
	}
}

void AEquipmentSheet::displayArmor(sp<AEquipment> item [[maybe_unused]],
                                   const AEquipmentType &itemType)
{
	setLine(tr("Protection"), format("{0}", itemType.armor));
}

void AEquipmentSheet::displayOther(sp<AEquipment> item [[maybe_unused]],
                                   const AEquipmentType &itemType [[maybe_unused]])
{
}

void AEquipmentSheet::shiftLabels(const int &baseY)
{
	int labelCount = 10;
	int wrappedOffset = 16;

	for (int i = 1; i <= labelCount; i++)
	{
		auto labelLeft = form->findControlTyped<Label>(format("LABEL_{0}_L", i));
		auto labelCenter = form->findControlTyped<Label>(format("LABEL_{0}_C", i));
		auto labelRight = form->findControlTyped<Label>(format("LABEL_{0}_R", i));

		labelLeft->Location.y = baseY + wrappedOffset * (i - 1);
		labelCenter->Location.y = baseY + wrappedOffset * (i - 1);
		labelRight->Location.y = baseY + wrappedOffset * (i - 1);
	}
}

}; // namespace OpenApoc
