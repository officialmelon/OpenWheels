#include "platform/xbox360/XboxFileUtils.h"

#include <sys/stat.h>
#include <string>

#include "platform/CCFileUtils.h"
#include "platform/xbox360/XboxSaveStore.h"
#include "xsdk/log.h"

namespace openwheels {
namespace xbox360 {
namespace platform {
namespace {

class XboxFileUtils final : public cocos2d::FileUtils
{
public:
    bool init() override
    {
        // All user-provided game data is copied beside the XEX under assets/.
        _defaultResRootPath = "game:/assets/";
        _writablePath = storage::writablePath();
        return cocos2d::FileUtils::init();
    }

    std::string getWritablePath() const override
    {
        return storage::writablePath();
    }

    bool isAbsolutePath(const std::string& path) const override
    {
        // Xbox drive paths are absolute to XSDK even though they do not begin
        // with '/'. The base Cocos implementation only recognizes POSIX roots.
        return path.compare(0, 5, "game:") == 0
            || path.compare(0, 5, "save:") == 0
            || cocos2d::FileUtils::isAbsolutePath(path);
    }

protected:
    bool isFileExistInternal(const std::string& filename) const override
    {
        if (filename.empty())
            return false;

        struct stat info = {};
        return stat(filename.c_str(), &info) == 0 && S_ISREG(info.st_mode);
    }
};

} // namespace

bool installFileUtils()
{
    if (!storage::isMounted())
    {
        xsdk_log_write("OpenWheels: cannot install FileUtils before the save drive is mounted");
        return false;
    }

    XboxFileUtils* fileUtils = new XboxFileUtils();
    if (!fileUtils->init())
    {
        delete fileUtils;
        xsdk_log_write("OpenWheels: Xbox FileUtils initialization failed");
        return false;
    }

    // Cocos owns the delegate from this point. setDelegate replaces and
    // deletes any platform default instance it may already have created.
    cocos2d::FileUtils::setDelegate(fileUtils);
    xsdk_log_write(
        "OpenWheels: FileUtils roots game:/assets/ and save:/OpenWheels/");
    return true;
}

} // namespace platform
} // namespace xbox360
} // namespace openwheels
