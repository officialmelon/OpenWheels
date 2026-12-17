#include "platform/xbox360/XboxSaveStore.h"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include "xsdk/log.h"
#include "xsdk/xam.h"

namespace openwheels {
namespace xbox360 {
namespace storage {
namespace {

constexpr uint32_t kWaitMilliseconds = 30000;
constexpr char kSaveDrive[] = "save";
constexpr char kSavePackage[] = "OpenWheelsData";
constexpr char kWritableDirectory[] = "save:/OpenWheels";
constexpr char kWritableDirectoryWithSlash[] = "save:/OpenWheels/";
// game: is the read-only title image. cache: is writable but temporary;
// the XAM save package above remains the persistent primary location.
constexpr char kFallbackWritableDirectory[] = "cache:/OpenWheels";
constexpr char kFallbackWritableDirectoryWithSlash[] = "cache:/OpenWheels/";

XsdkSave g_save = {};
bool g_mounted = false;
std::string g_writablePath;

bool verifyWritableDirectory(const char* path)
{
    struct stat info = {};
    if (stat(path, &info) != 0 || !S_ISDIR(info.st_mode))
        return false;

    // A successful stat only proves this is a directory. Prove create/write/
    // close/unlink work before returning it as FileUtils' writable path.
    for (uint32_t attempt = 0; attempt < 8; ++attempt)
    {
        const std::string probeDirectory =
            std::string(path) + "/.ow_write_probe_" + std::to_string(attempt);
        if (mkdir(probeDirectory.c_str(), 0700) != 0)
        {
            if (errno == EEXIST)
                continue;
            return false;
        }

        const std::string probeFile = probeDirectory + "/probe";
        FILE* file = std::fopen(probeFile.c_str(), "wb");
        bool writable = file != nullptr;
        if (file != nullptr)
        {
            if (std::fputs("OpenWheels", file) < 0)
                writable = false;
            if (std::fclose(file) != 0)
                writable = false;
        }

        const bool fileRemoved =
            file == nullptr || std::remove(probeFile.c_str()) == 0;
        const bool directoryRemoved = rmdir(probeDirectory.c_str()) == 0;
        return writable && fileRemoved && directoryRemoved;
    }

    return false;
}

void useFallbackWritablePath()
{
    // cache: is a non-persistent fallback; never claim it is writable until
    // both directory creation and a real write/read/remove cycle succeed.
    g_writablePath.clear();
    if (mkdir(kFallbackWritableDirectory, 0777) != 0 && errno != EEXIST)
    {
        xsdk_log_write(
            "OpenWheels: fallback writable directory unavailable: %s (errno %d)",
            kFallbackWritableDirectory,
            errno);
        return;
    }

    if (!verifyWritableDirectory(kFallbackWritableDirectory))
    {
        xsdk_log_write(
            "OpenWheels: fallback path is not writable: %s",
            kFallbackWritableDirectory);
        return;
    }
    g_writablePath = kFallbackWritableDirectoryWithSlash;
    xsdk_log_write("OpenWheels: using title-local fallback storage at %s",
                   g_writablePath.c_str());
}

// UTF-16 display name shown by the Xbox dashboard.
const uint16_t kDashboardName[] = {
    'O', 'p', 'e', 'n', 'W', 'h', 'e', 'e', 'l', 's', 0
};

uint32_t waitForSave(uint32_t result)
{
    // XAM may still be working after the first timeout. Keep the XsdkSave
    // and its overlapped alive until the operation reaches a terminal result.
    while (result == ERROR_IO_PENDING || result == ERROR_IO_INCOMPLETE) {
        result = xsdk_save_wait(&g_save, kWaitMilliseconds);
    }
    return result;
}

} // namespace

bool mount()
{
    if (g_mounted)
        return true;

    std::memset(&g_save, 0, sizeof(g_save));
    uint32_t result = xsdk_save_mount(
        &g_save,
        XSDK_XAM_USER_NONE,
        kSaveDrive,
        kSavePackage,
        kDashboardName);
    result = waitForSave(result);
    if (result != ERROR_SUCCESS)
    {
        xsdk_log_write(
            "OpenWheels: save package mount failed: 0x%08X",
            static_cast<unsigned>(result));
        // xsdk_save_mount records the drive name before XAM completes the
        // open. A failed open is not a mounted package and must not be passed
        // to xsdk_save_unmount() during AppDelegate teardown.
        std::memset(&g_save, 0, sizeof(g_save));
        useFallbackWritablePath();
        return false;
    }

    if (mkdir(kWritableDirectory, 0777) != 0 && errno != EEXIST)
    {
        xsdk_log_write(
            "OpenWheels: mkdir(%s) failed: errno %d",
            kWritableDirectory,
            errno);
        (void)unmount();
        useFallbackWritablePath();
        return false;
    }

    if (!verifyWritableDirectory(kWritableDirectory))
    {
        xsdk_log_write(
            "OpenWheels: save directory is not writable: %s",
            kWritableDirectory);
        (void)unmount();
        useFallbackWritablePath();
        return false;
    }

    g_mounted = true;
    g_writablePath = kWritableDirectoryWithSlash;
    xsdk_log_write(
        "OpenWheels: mounted title save package (disposition %u)",
        static_cast<unsigned>(g_save.disposition));
    return true;
}

bool unmount()
{
    if (!g_mounted && g_save.drive[0] == '\0')
        return true;

    const uint32_t returned = xsdk_save_unmount(&g_save);
    const uint32_t result = waitForSave(returned);

    const uint32_t flushResult = g_save.flush_result;
    g_mounted = false;
    std::memset(&g_save, 0, sizeof(g_save));
    useFallbackWritablePath();

    if (result != ERROR_SUCCESS || flushResult != ERROR_SUCCESS)
    {
        xsdk_log_write(
            "OpenWheels: save package unmount failed: close 0x%08X, flush 0x%08X",
            static_cast<unsigned>(result),
            static_cast<unsigned>(flushResult));
        return false;
    }

    xsdk_log_write("OpenWheels: title save package flushed and unmounted");
    return true;
}

bool isMounted()
{
    return g_mounted;
}

const char* writablePath()
{
    return g_writablePath.c_str();
}

} // namespace storage
} // namespace xbox360
} // namespace openwheels
