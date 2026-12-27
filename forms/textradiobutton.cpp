#include "forms/textradiobutton.h"
#include "dependencies/pugixml/src/pugixml.hpp"
#include "forms/label.h"
#include "forms/ui.h"
#include "framework/data.h"
#include "framework/framework.h"
#include "framework/renderer.h"

namespace OpenApoc
{

TextRadioButton::TextRadioButton(sp<RadioButtonGroup> radioButtonGroup, const UString &text,
                                 sp<BitmapFont> font)
    : RadioButton(radioButtonGroup), label(mksp<Label>(text, font)),
      buttonbackground(fw().data->loadImage("ui/textbuttonback.png"))
{
}

TextRadioButton::~TextRadioButton() = default;

UString TextRadioButton::getText() const { return label->getText(); }

void TextRadioButton::setText(const UString &text) { label->setText(text); }

void TextRadioButton::onRender()
{
	Control::onRender();

	// The label joins the button when it is first drawn, as a text button's does, so copying the
	// button never copies it twice
	if (label->getParent() == nullptr)
	{
		label->setParent(shared_from_this());
		label->Size = this->Size;
		label->TextHAlign = HorizontalAlignment::Centre;
		label->TextVAlign = VerticalAlignment::Centre;
	}

	auto &renderer = *fw().renderer;
	const Vec2<float> size = Size;
	renderer.drawScaled(buttonbackground, Vec2<float>{0, 0}, Size);
	renderer.drawRect(Vec2<float>{2, 2}, size - 4.0f, Colour{48, 48, 48});
	if (isChecked())
	{
		// Pressed in: a darker face, lit from below
		renderer.drawFilledRect(Vec2<float>{3, 3}, size - 6.0f, Colour{92, 92, 92});
		renderer.drawFilledRect(Vec2<float>{3, 3}, Vec2<float>{size.x - 6, 1}, Colour{40, 40, 40});
		renderer.drawFilledRect(Vec2<float>{3, size.y - 4}, Vec2<float>{size.x - 6, 1},
		                        Colour{176, 176, 176});
	}
	else
	{
		// A menu text button's face
		renderer.drawFilledRect(Vec2<float>{3, 3}, size - 6.0f, Colour{160, 160, 160});
		renderer.drawFilledRect(Vec2<float>{3, 3}, Vec2<float>{size.x - 6, 1},
		                        Colour{220, 220, 220});
		renderer.drawFilledRect(Vec2<float>{3, size.y - 5}, Vec2<float>{size.x - 6, 1},
		                        Colour{100, 100, 100});
		renderer.drawFilledRect(Vec2<float>{3, size.y - 4}, Vec2<float>{size.x - 6, 1},
		                        Colour{64, 64, 64});
	}
	if (isChecked() || (mouseDepressed && mouseInside))
	{
		renderer.drawRect(Vec2<float>{0, 0}, size, Colour{255, 255, 255}, 2);
	}
}

sp<Control> TextRadioButton::copyTo(sp<Control> CopyParent)
{
	sp<TextRadioButton> copy;
	sp<RadioButtonGroup> newGroup;
	if (CopyParent)
	{
		if (this->group)
		{
			auto groupIt = CopyParent->radiogroups.find(this->group->ID);
			if (groupIt == CopyParent->radiogroups.end())
			{
				CopyParent->radiogroups[this->group->ID] = mksp<RadioButtonGroup>(this->group->ID);
			}
			newGroup = CopyParent->radiogroups[this->group->ID];
		}
		copy =
		    CopyParent->createChild<TextRadioButton>(newGroup, label->getText(), label->getFont());
	}
	else
	{
		copy = mksp<TextRadioButton>(newGroup, label->getText(), label->getFont());
	}
	copyControlData(copy);
	if (newGroup)
	{
		newGroup->radioButtons.push_back(copy);
	}
	return copy;
}

void TextRadioButton::configureSelfFromXml(pugi::xml_node *node)
{
	RadioButton::configureSelfFromXml(node);
	if (node->attribute("text"))
	{
		label->setText(node->attribute("text").as_string());
	}
	auto fontNode = node->child("font");
	if (fontNode)
	{
		label->setFont(ui().getFont(fontNode.text().get()));
	}
}

}; // namespace OpenApoc
