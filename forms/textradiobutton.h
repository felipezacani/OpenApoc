#pragma once

#include "forms/radiobutton.h"
#include "library/sp.h"
#include "library/strings.h"

namespace OpenApoc
{

class BitmapFont;
class Image;
class Label;

// A radio button shown as a menu text button (an OpenApoc control, for its own settings): raised
// while it is not chosen, pressed in and framed in white once it is, so a row of them reads as
// one choice. In a form file: <textradiobutton groupid="..." text="..."><font>...</font>.
class TextRadioButton : public RadioButton
{
  private:
	sp<Label> label;
	sp<Image> buttonbackground;

  protected:
	void onRender() override;

  public:
	TextRadioButton(sp<RadioButtonGroup> radioButtonGroup = nullptr, const UString &text = "",
	                sp<BitmapFont> font = nullptr);
	~TextRadioButton() override;

	UString getText() const;
	void setText(const UString &text);

	sp<Control> copyTo(sp<Control> CopyParent) override;
	void configureSelfFromXml(pugi::xml_node *node) override;
};

}; // namespace OpenApoc
