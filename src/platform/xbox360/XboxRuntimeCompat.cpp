#define _GNU_SOURCE 1
// Xbox 360 compatibility for Cocos services not provided by XSDK.
//
// TCP/LAN game networking remains implemented by OpenWheels' net/ layer.
// Cocos HTTP requests are reported as failed until a TLS-capable HTTP
// transport is integrated; they must not silently appear successful.

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <dirent.h>
#include <ftw.h>
#include <iconv.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include "network/HttpClient.h"
#include "network/HttpRequest.h"
#include "network/HttpResponse.h"

namespace cocos2d {
namespace network {
namespace {
HttpClient*& xboxHttpClientInstance()
{
    static HttpClient* instance = nullptr;
    return instance;
}
} // namespace

HttpClient* HttpClient::getInstance()
{
    if (xboxHttpClientInstance() == nullptr)
        xboxHttpClientInstance() = new HttpClient();
    return xboxHttpClientInstance();
}

void HttpClient::destroyInstance()
{
    delete xboxHttpClientInstance();
    xboxHttpClientInstance() = nullptr;
}

HttpClient::HttpClient()
    : _isInited(true)
    , _timeoutForConnect(15)
    , _timeoutForRead(60)
    , _threadCount(0)
    , _scheduler(nullptr)
    , _cookie(nullptr)
    , _requestSentinel(new HttpRequest())
    , _clearRequestPredicate(nullptr)
    , _clearResponsePredicate(nullptr)
{
}

HttpClient::~HttpClient()
{
    if (_requestSentinel)
        _requestSentinel->release();
}

void HttpClient::enableCookies(const char*) {}
const std::string& HttpClient::getCookieFilename() { return _cookieFilename; }
void HttpClient::setSSLVerification(const std::string& path) { _sslCaFilename = path; }
const std::string& HttpClient::getSSLVerification() { return _sslCaFilename; }

void HttpClient::send(HttpRequest* request)
{
    if (request == nullptr)
        return;

    // Fail explicitly but honor Cocos' callback and request lifetime contract.
    request->retain();
    HttpResponse* response = new HttpResponse(request);
    response->setSucceed(false);
    response->setResponseCode(0);
    response->setErrorBuffer("HTTP transport is unavailable on Xbox 360");

    const ccHttpRequestCallback& callback = request->getCallback();
    if (callback)
        callback(this, response);
    else if (Ref* target = request->getTarget())
    {
        const SEL_HttpResponse selector = request->getSelector();
        if (selector)
            (target->*selector)(this, response);
    }

    response->release();
    request->release();
}

void HttpClient::sendImmediate(HttpRequest* request)
{
    send(request);
}

void HttpClient::setTimeoutForConnect(int value) { _timeoutForConnect = value; }
int HttpClient::getTimeoutForConnect() { return _timeoutForConnect; }
void HttpClient::setTimeoutForRead(int value) { _timeoutForRead = value; }
int HttpClient::getTimeoutForRead() { return _timeoutForRead; }
void HttpClient::clearResponseAndRequestQueue() {}

} // namespace network
} // namespace cocos2d

// The XSDK C runtime declares nftw through ftw.h but does not provide it.
// Implement the depth-first physical walk required by Cocos FileUtils using
// the directory and stat APIs already used by the XSDK target.
namespace {
int walkTree(const char* path,
             int (*callback)(const char*, const struct stat*, int, struct FTW*),
             int flags,
             int level,
             unsigned char entryType = DT_UNKNOWN)
{
    struct stat info = {};
    // XSDK's libc does not provide lstat(). FATX directory entries expose
    // d_type, allowing FTW_PHYS to skip symlinks without following them.
    if (entryType == DT_LNK && (flags & FTW_PHYS))
    {
        struct FTW walkInfo = {};
        const char* slash = std::strrchr(path, '/');
        walkInfo.base = slash ? static_cast<int>(slash - path + 1) : 0;
        walkInfo.level = level;
        return callback(path, &info, FTW_SL, &walkInfo);
    }
    if (stat(path, &info) != 0)
        return -1;

    struct FTW walkInfo = {};
    const char* slash = std::strrchr(path, '/');
    walkInfo.base = slash ? static_cast<int>(slash - path + 1) : 0;
    walkInfo.level = level;

    const bool directory = S_ISDIR(info.st_mode);
    const bool depthFirst = (flags & FTW_DEPTH) != 0;
    if (!directory) {
        const int type = S_ISLNK(info.st_mode) ? FTW_SL : FTW_F;
        return callback(path, &info, type, &walkInfo);
    }

    if (!depthFirst)
    {
        const int callbackResult = callback(path, &info, FTW_D, &walkInfo);
        if (callbackResult != 0)
            return callbackResult;
    }

    DIR* dir = opendir(path);
    if (dir == nullptr)
        return -1;

    int result = 0;
    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (std::strcmp(entry->d_name, ".") == 0 ||
            std::strcmp(entry->d_name, "..") == 0)
            continue;

        std::string child(path);
        if (!child.empty() && child[child.size() - 1] != '/')
            child += '/';
        child += entry->d_name;
        result = walkTree(child.c_str(), callback, flags, level + 1, entry->d_type);
        if (result != 0)
            break;
    }
    const int closeResult = closedir(dir);
    if (result != 0)
        return result;
    if (closeResult != 0)
        return -1;

    if (depthFirst)
        return callback(path, &info, FTW_DP, &walkInfo);
    return 0;
}
} // namespace

extern "C" int nftw(const char* path,
                    int (*callback)(const char*, const struct stat*, int, struct FTW*),
                    int,
                    int flags)
{
    if (path == nullptr || callback == nullptr) {
        errno = EINVAL;
        return -1;
    }
    return walkTree(path, callback, flags, 0);
}

// XSDK's C runtime has no iconv implementation. Cocos' GBK font conversion
// therefore remains unavailable; ASCII glyphs use Cocos' direct codepoint
// path, while non-ASCII conversion reports the standard iconv failure.
extern "C" iconv_t iconv_open(const char*, const char*)
{
    errno = EINVAL;
    return reinterpret_cast<iconv_t>(static_cast<intptr_t>(-1));
}

extern "C" size_t iconv(iconv_t, char**, size_t*, char**, size_t*)
{
    errno = EILSEQ;
    return static_cast<size_t>(-1);
}

extern "C" int iconv_close(iconv_t)
{
    return 0;
}
