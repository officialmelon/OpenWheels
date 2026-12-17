#include "platform/xbox360/XboxFileUtils.h"

#include <algorithm>
#include <cctype>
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
        const std::string writablePath = storage::writablePath();
        if (writablePath.empty()) {
            xsdk_log_write(
                "OpenWheels: no writable save or fallback directory is available");
            return false;
        }
        _writablePath = writablePath;
        return cocos2d::FileUtils::init();
    }

    std::string getWritablePath() const override
    {
        return storage::writablePath();
    }


    std::string fullPathForFilename(const std::string& filename) const override
    {
        const std::string resolved =
            cocos2d::FileUtils::fullPathForFilename(filename);
        struct stat info = {};
        if (stat(resolved.c_str(), &info) == 0 && S_ISREG(info.st_mode))
            return resolved;

        // Runtime-generated tables (gametext.tsv and soundlist.tsv) are
        // installed beside the XEX by some package layouts. Cocos' default
        // resource root is game:/assets/, so its normal lookup never checks
        // the title root. Keep absolute drive paths untouched and fall back
        // to the XEX directory for relative resources.
        if (!isAbsolutePath(filename)) {
            const std::string titleRootResolved = std::string("game:/") + filename;
            if (stat(titleRootResolved.c_str(), &info) == 0 && S_ISREG(info.st_mode))
                return titleRootResolved;
        }

        // The Xbox FAudio backend decodes Ogg Vorbis. Asset staging
        // transcodes common source formats to same-stem OGG files; preserve
        // the original game-side path and resolve its OGG counterpart.
        const size_t dot = filename.find_last_of('.');
        if (dot != std::string::npos && dot + 1 < filename.size()) {
            std::string extension = filename.substr(dot);
            std::transform(extension.begin(), extension.end(), extension.begin(),
                           [](unsigned char ch) {
                               return static_cast<char>(std::tolower(ch));
                           });
            const bool convertible =
                extension == ".mp3" || extension == ".wav" ||
                extension == ".flac" || extension == ".m4a" ||
                extension == ".aac" || extension == ".wma";
            if (convertible) {
                std::string oggName = filename;
                oggName.replace(dot, std::string::npos, ".ogg");
                // Re-enter this resolver so the title-root fallback also
                // applies when converted audio was staged beside the XEX.
                const std::string oggResolved = fullPathForFilename(oggName);
                if (stat(oggResolved.c_str(), &info) == 0 && S_ISREG(info.st_mode))
                    return oggResolved;
            }
        }

        return resolved;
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
    // XboxSaveStore supplies either the mounted save package path or a
    // title-local fallback when persistent storage is unavailable.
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
        "OpenWheels: FileUtils roots game:/assets/ and %s", storage::writablePath());
    return true;
}

} // namespace platform
} // namespace xbox360
} // namespace openwheels
