#include "ui/UIEditBox/UIEditBoxImpl-common.h"

#include <string>

#include "XboxTextInput.h"

namespace cocos2d {
namespace ui {

class EditBoxImplXbox final : public EditBoxImplCommon
{
public:
    explicit EditBoxImplXbox(EditBox* editBox)
        : EditBoxImplCommon(editBox)
    {
    }

    bool isEditing() override { return _editingMode; }
    void createNativeControl(const Rect&) override {}
    void setNativeFont(const char*, int) override {}
    void setNativeFontColor(const Color4B&) override {}
    void setNativePlaceholderFont(const char*, int) override {}
    void setNativePlaceholderFontColor(const Color4B&) override {}
    void setNativeInputMode(EditBox::InputMode) override {}
    void setNativeInputFlag(EditBox::InputFlag) override {}
    void setNativeReturnType(EditBox::KeyboardReturnType) override {}
    void setNativeTextHorizontalAlignment(TextHAlignment) override {}
    void setNativeText(const char*) override {}
    void setNativePlaceHolder(const char*) override {}
    void setNativeVisible(bool) override {}
    void updateNativeFrame(const Rect&) override {}
    const char* getNativeDefaultFontName() override { return "Arial"; }
    void nativeCloseKeyboard() override {}
    void setNativeMaxLength(int) override {}

    void nativeOpenKeyboard() override
    {
        editBoxEditingDidBegin();
        std::string text = getText() ? getText() : "";
        const bool accepted = openwheels::xbox360::input::showOnScreenKeyboard(
            "OpenWheels", "Enter text for the game", text);

        if (accepted) {
            if (text != getText())
                editBoxEditingChanged(text);
            editBoxEditingDidEnd(text, EditBoxDelegate::EditBoxEndAction::RETURN);
        } else {
            editBoxEditingDidEnd(text, EditBoxDelegate::EditBoxEndAction::UNKNOWN);
        }
    }
};

EditBoxImpl* __createSystemEditBox(EditBox* editBox)
{
    return new EditBoxImplXbox(editBox);
}

} // namespace ui
} // namespace cocos2d
