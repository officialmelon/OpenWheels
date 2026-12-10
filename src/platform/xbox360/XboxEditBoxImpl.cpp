#include "ui/UIEditBox/UIEditBoxImpl-common.h"

#include <algorithm>
#include <string>

#include "XboxTextInput.h"

namespace cocos2d {
namespace ui {
namespace {

void applyEditBoxLimits(std::string& text, int maxLength, EditBox::InputMode inputMode)
{
    if (inputMode != EditBox::InputMode::ANY) {
        text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
        text.erase(std::remove(text.begin(), text.end(), '\n'), text.end());
    }

    if (inputMode == EditBox::InputMode::NUMERIC) {
        text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char ch) {
            return ch < '0' || ch > '9';
        }), text.end());
    } else if (inputMode == EditBox::InputMode::DECIMAL) {
        bool decimalSeen = false;
        bool signSeen = false;
        bool valueStarted = false;
        text.erase(std::remove_if(text.begin(), text.end(), [&](unsigned char ch) {
            if (ch >= '0' && ch <= '9') {
                valueStarted = true;
                return false;
            }
            if (ch == '.' && !decimalSeen) {
                decimalSeen = true;
                valueStarted = true;
                return false;
            }
            if (ch == '-' && !signSeen && !valueStarted) {
                signSeen = true;
                return false;
            }
            return true;
        }), text.end());
    } else if (inputMode == EditBox::InputMode::PHONE_NUMBER) {
        text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char ch) {
            return !((ch >= '0' && ch <= '9') || ch == '+' || ch == '-' ||
                     ch == '(' || ch == ')' || ch == ' ');
        }), text.end());
    }

    if (maxLength < 0)
        return;

    size_t position = 0;
    int characters = 0;
    while (position < text.size() && characters < maxLength) {
        const unsigned char first = static_cast<unsigned char>(text[position]);
        size_t bytes = 1;
        if ((first & 0xE0u) == 0xC0u) bytes = 2;
        else if ((first & 0xF0u) == 0xE0u) bytes = 3;
        else if ((first & 0xF8u) == 0xF0u) bytes = 4;
        if (position + bytes > text.size())
            bytes = 1;
        position += bytes;
        ++characters;
    }
    text.resize(position);
}

} // namespace

class EditBoxImplXbox final : public EditBoxImplCommon
{
public:
    explicit EditBoxImplXbox(EditBox* editBox)
        : EditBoxImplCommon(editBox)
    {
    }

    ~EditBoxImplXbox() override
    {
        openwheels::xbox360::input::cancelOnScreenKeyboard();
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
    void nativeCloseKeyboard() override
    {
        openwheels::xbox360::input::cancelOnScreenKeyboard();
    }
    void setNativeMaxLength(int) override {}

    void nativeOpenKeyboard() override
    {
        editBoxEditingDidBegin();
        const std::string initial = getText() ? getText() : "";
        const bool started = openwheels::xbox360::input::beginOnScreenKeyboard(
            "OpenWheels",
            "Enter text for the game",
            initial,
            [this](bool accepted, const std::string& entered) {
                if (accepted) {
                    std::string text = entered;
                    applyEditBoxLimits(text, _maxLength, _editBoxInputMode);
                    if (text != getText())
                        editBoxEditingChanged(text);
                    editBoxEditingDidEnd(text, EditBoxDelegate::EditBoxEndAction::RETURN);
                } else {
                    editBoxEditingDidEnd(
                        getText() ? getText() : "",
                        EditBoxDelegate::EditBoxEndAction::UNKNOWN);
                }
            });
        if (!started) {
            editBoxEditingDidEnd(initial, EditBoxDelegate::EditBoxEndAction::UNKNOWN);
        }
    }
};


EditBoxImpl* __createSystemEditBox(EditBox* editBox)
{
    return new EditBoxImplXbox(editBox);
}

} // namespace ui
} // namespace cocos2d
