#include "SoundList.h"

#include "cocos2d.h"

#include <cerrno>
#include <cstdlib>
#include <sstream>

// @006158ec
// The original constructor is ~100 KB of inline inserts (326 sounds): for every sound id it appends
// the sound name to _sfxArray and stores name -> file base name in _sfxDictionary; _sfxLookup is left
// empty. That table is game data, so it is not reproduced here: tools/re/extract_soundlist.py runs
// the original constructor (arm64 emulator, player's own libMyGame.so) at build time and writes
// soundlist.tsv ("<id>\t<sound name>\t<file base name>" per line, id order), which is read back here.
SoundList::SoundList()
{
    std::string data = cocos2d::FileUtils::getInstance()->getStringFromFile("soundlist.tsv");
    if (data.empty())
    {
        cocos2d::log("SoundList: soundlist.tsv missing - supply it beside the XEX or in assets/, or generate with tools/prepare_xbox_assets.py --game-lib");
        return;
    }

    std::istringstream in(data);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line[line.size() - 1] == '\r')
        {
            line.erase(line.size() - 1);
        }
        size_t nameStart = line.find('\t');
        if (nameStart == std::string::npos)
        {
            continue;
        }
        size_t fileStart = line.find('\t', nameStart + 1);
        if (fileStart == std::string::npos)
        {
            continue;
        }
        const std::string idText = line.substr(0, nameStart);
        char* end = nullptr;
        errno = 0;
        const unsigned long parsedId = std::strtoul(idText.c_str(), &end, 10);
        // The original table contains 326 entries. Allow generous headroom for
        // future data, but never let a corrupt TSV request an unbounded resize.
        constexpr unsigned long kMaximumSoundEntries = 4096;
        if (errno != 0 || end == idText.c_str() || *end != '\0' ||
            parsedId >= kMaximumSoundEntries)
        {
            cocos2d::log("SoundList: ignoring invalid sound id row");
            continue;
        }

        const size_t soundId = static_cast<size_t>(parsedId);
        std::string soundName = line.substr(nameStart + 1, fileStart - nameStart - 1);
        std::string fileName = line.substr(fileStart + 1);
        if (soundName.empty() || fileName.empty())
        {
            cocos2d::log("SoundList: ignoring empty sound name or file name at id %lu", parsedId);
            continue;
        }

        if (soundId >= _sfxArray.size())
            _sfxArray.resize(soundId + 1);
        _sfxArray[soundId] = soundName;
        _sfxDictionary[soundName] = fileName;
    }
}

// @0062e6d4
SoundList::~SoundList()
{
}

// @0062e7d8
std::string SoundList::soundFileNameForId(unsigned int soundId)
{
    if (soundId >= _sfxArray.size())
    {
        cocos2d::log("SoundList: sound id %u is unavailable (table has %lu entries)",
                     soundId, static_cast<unsigned long>(_sfxArray.size()));
        return std::string();
    }

    const std::string& soundName = _sfxArray[soundId];
    const auto file = _sfxDictionary.find(soundName);
    if (soundName.empty() || file == _sfxDictionary.end())
    {
        cocos2d::log("SoundList: no file mapping for sound id %u", soundId);
        return std::string();
    }
    return file->second;
}
