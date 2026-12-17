#include "platform/CCApplication.h"

#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>

#include "base/CCDirector.h"
#include "audio/include/AudioEngine.h"
#include "net/NetLevels.h"
#include "input/Gamepad.h"
#include "platform/CCGLView.h"
#include "platform/CCFileUtils.h"
#include "platform/xbox360/XboxGLView.h"
#include "xsdk/log.h"

NS_CC_BEGIN

Application* Application::sm_pSharedApplication = nullptr;

Application::Application()
    : _animationInterval(1000000L / 60L)
{
    CC_ASSERT(!sm_pSharedApplication);
    sm_pSharedApplication = this;
}

Application::~Application()
{
    CC_ASSERT(this == sm_pSharedApplication);
    sm_pSharedApplication = nullptr;
}

int Application::run()
{
    initGLContextAttrs();
    if (!applicationDidFinishLaunching())
        return EXIT_FAILURE;

    Director* director = Director::getInstance();
    GLView* glview = director->getOpenGLView();
    if (glview == nullptr)
        return EXIT_FAILURE;

    glview->retain();

    bool firstFrame = true;
    while (!glview->windowShouldClose())
    {
        const auto frameInterval = std::chrono::microseconds(
            _animationInterval > 0 ? _animationInterval : (1000000L / 60L));
        const auto frameStart = std::chrono::steady_clock::now();
        if (firstFrame)
            xsdk_log_write("OpenWheelsXbox: entering first Director::mainLoop");
        director->mainLoop();
        if (firstFrame)
            xsdk_log_write("OpenWheelsXbox: first Director::mainLoop returned");
        glview->pollEvents();
        if (firstFrame)
        {
            xsdk_log_write("OpenWheelsXbox: first GLView pollEvents returned");
            firstFrame = false;
        }

        const auto elapsed =
            std::chrono::steady_clock::now() - frameStart;
        if (elapsed < frameInterval)
            std::this_thread::sleep_for(frameInterval - elapsed);
    }

    // Match the desktop Cocos lifecycle: release Director-owned resources
    // while the platform view and Xenos device are still valid.
    if (glview->isOpenGLReady())
    {
        // AudioEngineImpl's destructor unregisters its update callback from
        // Director::Scheduler. Do this before Director::end(): after the
        // singleton is destroyed, Director::getInstance() creates a new one.
        net::stopLevelSharing();
        openwheels::pad::stopRumble();
        experimental::AudioEngine::end();
        director->end();
        director->mainLoop();
    }

    const bool presentationFailed =
        static_cast<GLViewXSDK*>(glview)->hasFatalError();
    glview->release();
    return presentationFailed ? EXIT_FAILURE : EXIT_SUCCESS;
}

void Application::setAnimationInterval(float interval)
{
    if (interval <= 0.0f)
        interval = 1.0f / 60.0f;
    _animationInterval = static_cast<long>(interval * 1000000.0f);
}

void Application::setResourceRootPath(const std::string& rootResDir)
{
    _resourceRootPath = rootResDir;
    if (!_resourceRootPath.empty() && _resourceRootPath.back() != '/')
        _resourceRootPath += '/';

    FileUtils* fileUtils = FileUtils::getInstance();
    std::vector<std::string> paths = fileUtils->getSearchPaths();
    if (!_resourceRootPath.empty())
        paths.insert(paths.begin(), _resourceRootPath);
    fileUtils->setSearchPaths(paths);
}

const std::string& Application::getResourceRootPath()
{
    return _resourceRootPath;
}

Application::Platform Application::getTargetPlatform()
{
    // Cocos 3.17.2 has no Xbox 360 enumerator. XSDK supplies the POSIX
    // platform surface used by the Linux Cocos headers.
    return Platform::OS_LINUX;
}

std::string Application::getVersion()
{
    return "Xbox 360";
}

bool Application::openURL(const std::string&)
{
    // No browser integration is exposed by the current XSDK application layer.
    return false;
}

Application* Application::getInstance()
{
    CC_ASSERT(sm_pSharedApplication);
    return sm_pSharedApplication;
}

Application* Application::sharedApplication()
{
    return Application::getInstance();
}

const char* Application::getCurrentLanguageCode()
{
    return "en";
}

LanguageType Application::getCurrentLanguage()
{
    return LanguageType::ENGLISH;
}

NS_CC_END
