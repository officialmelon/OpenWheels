#pragma once

#include <cstdint>

#include "platform/CCGLView.h"

namespace cocos2d {

// Cocos 3.17 still calls this a GLView, but this implementation owns no GL
// context. XSDK owns the Xenos display and the present buffers.
class GLViewXSDK final : public GLView
{
public:
    static GLViewXSDK* create();

    void end() override;
    bool isOpenGLReady() override;
    void swapBuffers() override;
    void setIMEKeyboardState(bool open) override;
    void pollEvents() override;
    bool windowShouldClose() override;
    bool hasFatalError() const { return _fatalError; }
    void setScissorInPoints(float x, float y, float width, float height) override;
    void disableScissor();
    bool isScissorEnabled() override;
    cocos2d::Rect getScissorRect() const override;

private:
    GLViewXSDK();

    bool init();
    bool _shouldClose;
    bool _fatalError;
    bool _frameReady;
    uint32_t _frameAddress;
    uint32_t _frameWidth;
    uint32_t _frameHeight;
    bool _initialTargetCleared;
    bool _scissorEnabled;
    cocos2d::Rect _scissorRect;
};

} // namespace cocos2d
