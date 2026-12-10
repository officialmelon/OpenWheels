#pragma once

#if !defined(OW_XBOX360)
#error "XboxAudioEngine.h is only for the XSDK target"
#endif

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "FAudio.h"
#include "audio/include/AudioEngine.h"
#include "base/CCRef.h"

NS_CC_BEGIN
namespace experimental {

#ifndef MAX_AUDIOINSTANCES
#define MAX_AUDIOINSTANCES 32
#endif

class CC_DLL AudioEngineImpl final : public cocos2d::Ref
{
public:
    AudioEngineImpl();
    ~AudioEngineImpl() override;

    bool init();

    int play2d(const std::string& fileFullPath, bool loop, float volume);
    void setVolume(int audioID, float volume);
    void setLoop(int audioID, bool loop);
    bool pause(int audioID);
    bool resume(int audioID);
    bool stop(int audioID);
    void stopAll();

    float getDuration(int audioID);
    float getCurrentTime(int audioID);
    bool setCurrentTime(int audioID, float time);
    void setFinishCallback(
        int audioID,
        const std::function<void(int, const std::string&)>& callback);

    void uncache(const std::string& filePath);
    void uncacheAll();
    int preload(const std::string& filePath, std::function<void(bool)> callback);
    void update(float dt);

private:
    struct DecodedSound
    {
        std::string path;
        uint32_t sampleRate = 0;
        uint32_t channels = 0;
        uint32_t frames = 0;
        std::vector<int16_t> samples;

        FAudioWaveFormatEx format() const;
    };

    struct ChannelInfo
    {
        int id = -1;
        std::string path;
        std::shared_ptr<DecodedSound> sound;
        FAudioSourceVoice* voice = nullptr;
        bool loop = false;
        bool paused = false;
        bool finished = false;
        bool failed = false;
        float volume = 1.0f;
        uint32_t startFrame = 0;
        std::function<void(int, const std::string&)> callback;
    };

    std::shared_ptr<DecodedSound> loadSound(const std::string& filePath);
    bool createVoice(ChannelInfo& info, uint32_t startFrame, bool startImmediately);
    void destroyVoice(ChannelInfo& info);
    uint32_t currentFrame(const ChannelInfo& info) const;

    FAudio* _audio = nullptr;
    FAudioMasteringVoice* _masterVoice = nullptr;
    int _nextAudioId = 1;
    std::map<int, ChannelInfo> _channels;
    std::mutex _soundsMutex;
    std::map<std::string, std::shared_ptr<DecodedSound>> _sounds;
};

} // namespace experimental
NS_CC_END
