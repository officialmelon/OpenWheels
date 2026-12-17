#include "platform/xbox360/XboxAudioEngine.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "base/CCDirector.h"
#include "base/CCScheduler.h"
#include "platform/CCFileUtils.h"
#include "platform/CCPlatformMacros.h"

// FAudio's bundled stb_vorbis.h uses these private allocation macros. Match
// FAudio_internal.h's SDL3-backed definitions locally rather than including
// FAudio's private engine header in this application translation unit.
#include <SDL3/SDL_stdinc.h>
#ifndef FAudio_alloca
#define FAudio_alloca(size) SDL_stack_alloc(uint8_t, size)
#endif
#ifndef FAudio_dealloca
#define FAudio_dealloca(ptr) SDL_stack_free(ptr)
#endif

// stb_vorbis defines short internal macros (notably R); include it only in
// this translation unit and immediately remove both its and FAudio's macros.
#include "stb_vorbis.h"
#ifdef R
#undef R
#endif
#undef FAudio_alloca
#undef FAudio_dealloca

USING_NS_CC;

namespace cocos2d {
namespace experimental {
namespace {

constexpr uint32_t kMasterChannels = 6;
constexpr uint32_t kMasterSampleRate = 48000;
constexpr uint32_t kMaxFrequencyRatio = 2;

bool isSuccessful(uint32_t result)
{
    if (result == FAUDIO_OK)
        return true;

    CCLOGERROR("OpenWheels Xbox audio: FAudio error 0x%08X",
               static_cast<unsigned>(result));
    return false;
}

} // namespace

AudioEngineImpl::AudioEngineImpl()
{
}

AudioEngineImpl::~AudioEngineImpl()
{
    if (auto director = Director::getInstance()) {
        if (director->getScheduler())
            director->getScheduler()->unscheduleAllForTarget(this);
    }
    stopAll();

    if (_audio) {
        FAudio_StopEngine(_audio);
        if (_masterVoice) {
            FAudioVoice_DestroyVoice(_masterVoice);
            _masterVoice = nullptr;
        }
        FAudio_Release(_audio);
        _audio = nullptr;
    }
}

bool AudioEngineImpl::init()
{
    if (!isSuccessful(FAudioCreate(&_audio, 0, FAUDIO_DEFAULT_PROCESSOR)))
        return false;

    if (!isSuccessful(FAudio_CreateMasteringVoice(
            _audio, &_masterVoice, kMasterChannels, kMasterSampleRate,
            0, 0, nullptr))) {
        FAudio_Release(_audio);
        _audio = nullptr;
        return false;
    }

    if (!isSuccessful(FAudio_StartEngine(_audio))) {
        FAudioVoice_DestroyVoice(_masterVoice);
        _masterVoice = nullptr;
        FAudio_Release(_audio);
        _audio = nullptr;
        return false;
    }

    auto scheduler = Director::getInstance()->getScheduler();
    if (scheduler)
        scheduler->schedule(schedule_selector(AudioEngineImpl::update), this, 0.05f, false);

    CCLOG("OpenWheels Xbox audio: FAudio engine ready (6ch, 48 kHz)");
    return true;
}

FAudioWaveFormatEx AudioEngineImpl::DecodedSound::format() const
{
    FAudioWaveFormatEx result = {};
    result.wFormatTag = FAUDIO_FORMAT_PCM;
    result.nChannels = static_cast<uint16_t>(channels);
    result.nSamplesPerSec = sampleRate;
    result.wBitsPerSample = 16;
    result.nBlockAlign = static_cast<uint16_t>(channels * sizeof(int16_t));
    result.nAvgBytesPerSec = sampleRate * result.nBlockAlign;
    result.cbSize = 0;
    return result;
}

std::shared_ptr<AudioEngineImpl::DecodedSound> AudioEngineImpl::loadSound(
    const std::string& filePath)
{
    std::lock_guard<std::mutex> lock(_soundsMutex);
    const std::string fullPath =
        FileUtils::getInstance()->fullPathForFilename(filePath);
    const auto cached = _sounds.find(fullPath);
    if (cached != _sounds.end())
        return cached->second;

    Data encoded = FileUtils::getInstance()->getDataFromFile(fullPath);
    const ssize_t encodedSize = encoded.getSize();
    if (encoded.isNull() || encodedSize <= 0 ||
        static_cast<uint64_t>(encodedSize) >
            static_cast<uint64_t>(std::numeric_limits<int>::max())) {
        CCLOGERROR("OpenWheels Xbox audio: unable to read %s", fullPath.c_str());
        return nullptr;
    }

    int decodeError = 0;
    stb_vorbis* decoder = stb_vorbis_open_memory(
        encoded.getBytes(), static_cast<int>(encodedSize), &decodeError, nullptr);
    if (!decoder) {
        CCLOGERROR(
            "OpenWheels Xbox audio: Ogg Vorbis decode open failed for %s (error %d)",
            fullPath.c_str(), decodeError);
        return nullptr;
    }

    const stb_vorbis_info info = stb_vorbis_get_info(decoder);
    const uint32_t totalFrames = stb_vorbis_stream_length_in_samples(decoder);
    if (info.channels == 0 || info.channels > 2 || info.sample_rate == 0 ||
        totalFrames == 0) {
        stb_vorbis_close(decoder);
        CCLOGERROR("OpenWheels Xbox audio: unsupported Ogg stream %s", fullPath.c_str());
        return nullptr;
    }

    const uint64_t sampleCount =
        static_cast<uint64_t>(totalFrames) * static_cast<uint64_t>(info.channels);
    // stb_vorbis' interleaved decoder accepts its output capacity as int.
    // Bound the total sample count before allocating or passing that capacity.
    if (sampleCount > static_cast<uint64_t>(std::numeric_limits<int>::max()) ||
        sampleCount > std::numeric_limits<size_t>::max() / sizeof(int16_t)) {
        stb_vorbis_close(decoder);
        CCLOGERROR("OpenWheels Xbox audio: decoded stream is too large: %s", fullPath.c_str());
        return nullptr;
    }

    auto sound = std::make_shared<DecodedSound>();
    sound->path = fullPath;
    sound->sampleRate = info.sample_rate;
    sound->channels = static_cast<uint32_t>(info.channels);
    sound->frames = totalFrames;
    sound->samples.resize(static_cast<size_t>(sampleCount));

    uint32_t decodedFrames = 0;
    while (decodedFrames < totalFrames) {
        const uint32_t remainingFrames = totalFrames - decodedFrames;
        const int roomInSamples = static_cast<int>(
            remainingFrames * sound->channels);
        const int decoded = stb_vorbis_get_samples_short_interleaved(
            decoder,
            static_cast<int>(sound->channels),
            sound->samples.data() +
                static_cast<size_t>(decodedFrames) * sound->channels,
            roomInSamples);
        if (decoded <= 0)
            break;
        decodedFrames += static_cast<uint32_t>(decoded);
    }

    stb_vorbis_close(decoder);
    if (decodedFrames == 0) {
        CCLOGERROR("OpenWheels Xbox audio: Ogg stream contained no PCM: %s", fullPath.c_str());
        return nullptr;
    }

    sound->frames = decodedFrames;
    sound->samples.resize(
        static_cast<size_t>(decodedFrames) * sound->channels);
    _sounds[fullPath] = sound;
    return sound;
}

bool AudioEngineImpl::createVoice(
    ChannelInfo& info,
    uint32_t startFrame,
    bool startImmediately)
{
    if (!_audio || !info.sound || startFrame >= info.sound->frames)
        return false;

    destroyVoice(info);
    const FAudioWaveFormatEx format = info.sound->format();
    if (!isSuccessful(FAudio_CreateSourceVoice(
            _audio, &info.voice, &format, 0, static_cast<float>(kMaxFrequencyRatio),
            nullptr, nullptr, nullptr))) {
        info.voice = nullptr;
        return false;
    }

    const uint32_t remainingFrames = info.sound->frames - startFrame;
    const uint64_t byteCount =
        static_cast<uint64_t>(remainingFrames) *
        info.sound->channels * sizeof(int16_t);
    if (byteCount == 0 || byteCount > std::numeric_limits<uint32_t>::max()) {
        FAudioVoice_DestroyVoice(info.voice);
        info.voice = nullptr;
        return false;
    }

    FAudioBuffer buffer = {};
    buffer.Flags = FAUDIO_END_OF_STREAM;
    buffer.AudioBytes = static_cast<uint32_t>(byteCount);
    buffer.pAudioData = reinterpret_cast<const uint8_t*>(
        info.sound->samples.data() +
        static_cast<size_t>(startFrame) * info.sound->channels);
    buffer.PlayBegin = 0;
    buffer.PlayLength = remainingFrames;
    buffer.LoopBegin = 0;
    buffer.LoopLength = 0;
    buffer.LoopCount = info.loop ? FAUDIO_LOOP_INFINITE : 0;
    buffer.pContext = nullptr;

    if (!isSuccessful(FAudioSourceVoice_SubmitSourceBuffer(info.voice, &buffer, nullptr)) ||
        !isSuccessful(FAudioVoice_SetVolume(info.voice, info.volume, FAUDIO_COMMIT_NOW))) {
        destroyVoice(info);
        return false;
    }

    info.startFrame = startFrame;
    info.finished = false;
    info.failed = false;
    if (startImmediately && !isSuccessful(
            FAudioSourceVoice_Start(info.voice, 0, FAUDIO_COMMIT_NOW))) {
        destroyVoice(info);
        return false;
    }
    return true;
}

void AudioEngineImpl::destroyVoice(ChannelInfo& info)
{
    if (!info.voice)
        return;

    (void)FAudioSourceVoice_Stop(info.voice, 0, FAUDIO_COMMIT_NOW);
    (void)FAudioSourceVoice_FlushSourceBuffers(info.voice);
    FAudioVoice_DestroyVoice(info.voice);
    info.voice = nullptr;
}

uint32_t AudioEngineImpl::currentFrame(const ChannelInfo& info) const
{
    if (!info.voice || !info.sound)
        return info.startFrame;

    FAudioVoiceState state = {};
    FAudioSourceVoice_GetState(info.voice, &state, 0);
    const uint32_t availableFrames =
        info.sound->frames > info.startFrame
            ? info.sound->frames - info.startFrame
            : 0;
    uint64_t frameOffset = state.SamplesPlayed;
    // The FAudio buffer starts at startFrame and loops over that suffix only.
    // SamplesPlayed is cumulative, so wrap within the submitted buffer length.
    if (info.loop && availableFrames != 0)
        frameOffset %= availableFrames;
    const uint64_t frame =
        static_cast<uint64_t>(info.startFrame) + frameOffset;
    return static_cast<uint32_t>(
        std::min<uint64_t>(frame, info.sound->frames));
}

int AudioEngineImpl::play2d(
    const std::string& fileFullPath,
    bool loop,
    float volume)
{
    std::shared_ptr<DecodedSound> sound = loadSound(fileFullPath);
    if (!sound)
        return AudioEngine::INVALID_AUDIO_ID;

    ChannelInfo info;
    // Avoid signed overflow and never reuse an ID that is still active.
    int audioId = _nextAudioId;
    while (audioId <= 0 || _channels.find(audioId) != _channels.end())
        audioId = audioId == std::numeric_limits<int>::max() ? 1 : audioId + 1;
    _nextAudioId =
        audioId == std::numeric_limits<int>::max() ? 1 : audioId + 1;
    info.id = audioId;
    info.path = fileFullPath;
    info.sound = std::move(sound);
    info.loop = loop;
    info.volume = std::max(0.0f, std::min(1.0f, volume));

    if (!createVoice(info, 0, true))
        return AudioEngine::INVALID_AUDIO_ID;

    const int id = info.id;
    _channels.emplace(id, std::move(info));
    return id;
}

void AudioEngineImpl::setVolume(int audioID, float volume)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end())
        return;

    ChannelInfo& info = it->second;
    info.volume = std::max(0.0f, std::min(1.0f, volume));
    if (info.voice && !isSuccessful(
            FAudioVoice_SetVolume(info.voice, info.volume, FAUDIO_COMMIT_NOW))) {
        info.finished = true;
        info.failed = true;
        info.paused = false;
    }
}

void AudioEngineImpl::setLoop(int audioID, bool loop)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end() || it->second.loop == loop)
        return;

    ChannelInfo& info = it->second;
    const int id = info.id;
    const uint32_t frame = currentFrame(info);
    const bool shouldResume = info.voice && !info.paused;
    info.loop = loop;

    const bool needsRestart = frame >= info.sound->frames
        ? loop
        : true;
    if (!needsRestart)
        return;

    const uint32_t restartFrame = frame >= info.sound->frames ? 0 : frame;
    if (!createVoice(info, restartFrame, shouldResume)) {
        CCLOGERROR("OpenWheels Xbox audio: could not recreate voice for audio ID %d", id);
        // AudioEngine::setLoop() still updates its registry iterator after
        // this method returns, so defer removing the ID until update().
        info.finished = true;
        info.failed = true;
        info.paused = false;
    }
}

bool AudioEngineImpl::pause(int audioID)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end() || !it->second.voice || it->second.finished)
        return false;
    ChannelInfo& info = it->second;
    if (!isSuccessful(FAudioSourceVoice_Stop(info.voice, 0, FAUDIO_COMMIT_NOW))) {
        info.finished = true;
        info.failed = true;
        info.paused = false;
        return false;
    }
    info.paused = true;
    return true;
}

bool AudioEngineImpl::resume(int audioID)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end() || !it->second.voice || it->second.finished)
        return false;
    ChannelInfo& info = it->second;
    if (!isSuccessful(FAudioSourceVoice_Start(info.voice, 0, FAUDIO_COMMIT_NOW))) {
        info.finished = true;
        info.failed = true;
        info.paused = false;
        return false;
    }
    info.paused = false;
    return true;
}

bool AudioEngineImpl::stop(int audioID)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end())
        return false;
    destroyVoice(it->second);
    _channels.erase(it);
    return true;
}

void AudioEngineImpl::stopAll()
{
    for (auto& pair : _channels)
        destroyVoice(pair.second);
    _channels.clear();
}

float AudioEngineImpl::getDuration(int audioID)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end() || !it->second.sound)
        return AudioEngine::TIME_UNKNOWN;
    return static_cast<float>(it->second.sound->frames) /
        static_cast<float>(it->second.sound->sampleRate);
}

float AudioEngineImpl::getCurrentTime(int audioID)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end() || !it->second.sound)
        return AudioEngine::TIME_UNKNOWN;

    const uint32_t frame = currentFrame(it->second);
    return static_cast<float>(frame) /
        static_cast<float>(it->second.sound->sampleRate);
}

bool AudioEngineImpl::setCurrentTime(int audioID, float time)
{
    auto it = _channels.find(audioID);
    if (it == _channels.end() || !it->second.sound ||
        !std::isfinite(time) || time < 0.0f)
        return false;

    ChannelInfo& info = it->second;
    const uint32_t frame = static_cast<uint32_t>(std::min<double>(
        static_cast<double>(time) * info.sound->sampleRate,
        static_cast<double>(info.sound->frames - 1)));
    const int id = info.id;
    const bool shouldResume = info.voice && !info.paused;
    if (createVoice(info, frame, shouldResume))
        return true;

    CCLOGERROR("OpenWheels Xbox audio: could not seek audio ID %d", id);
    // A failed voice replacement leaves no live FAudio voice. Defer channel
    // removal to update() so every Cocos wrapper call has fully unwound.
    info.finished = true;
    info.failed = true;
    info.paused = false;
    return false;
}

void AudioEngineImpl::setFinishCallback(
    int audioID,
    const std::function<void(int, const std::string&)>& callback)
{
    auto it = _channels.find(audioID);
    if (it != _channels.end())
        it->second.callback = callback;
}

void AudioEngineImpl::uncache(const std::string& filePath)
{
    const std::string fullPath =
        FileUtils::getInstance()->fullPathForFilename(filePath);
    std::lock_guard<std::mutex> lock(_soundsMutex);
    _sounds.erase(fullPath);
}

void AudioEngineImpl::uncacheAll()
{
    std::lock_guard<std::mutex> lock(_soundsMutex);
    _sounds.clear();
}

int AudioEngineImpl::preload(
    const std::string& filePath,
    std::function<void(bool)> callback)
{
    const bool loaded = static_cast<bool>(loadSound(filePath));
    if (callback)
        callback(loaded);
    return loaded ? 0 : AudioEngine::INVALID_AUDIO_ID;
}

void AudioEngineImpl::update(float)
{
    struct FinishedEvent
    {
        int id;
        std::string path;
        std::function<void(int, const std::string&)> callback;
        bool notify;
    };
    std::vector<FinishedEvent> finished;

    for (auto& pair : _channels) {
        ChannelInfo& info = pair.second;
        if (info.finished && !info.voice) {
            // Failed voice recreation is finalized here, outside the
            // AudioEngine wrapper that may still be updating its ID registry.
            finished.push_back({info.id, info.path, info.callback, !info.failed});
            continue;
        }
        if (!info.voice || info.paused || info.loop || info.finished)
            continue;

        FAudioVoiceState state = {};
        FAudioSourceVoice_GetState(info.voice, &state, 0);
        if (state.BuffersQueued == 0) {
            destroyVoice(info);
            info.finished = true;
            // Keep the path alive across the callback: game callbacks may stop
            // this ID synchronously, erasing the ChannelInfo that owns path.
            finished.push_back({info.id, info.path, info.callback, !info.failed});
        }
    }

    for (const FinishedEvent& event : finished) {
        if (event.notify && event.callback)
            event.callback(event.id, event.path);

        // Cocos AudioEngine owns a separate ID/path/profile registry. Remove
        // the ID even when a caller did not install a finish callback. This is
        // also safe if the callback already stopped the same ID.
        AudioEngine::stop(event.id);
    }
}

} // namespace experimental
} // namespace cocos2d
