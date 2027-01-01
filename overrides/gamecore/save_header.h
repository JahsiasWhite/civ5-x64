// The start of a saved game (.Civ5Save), which the load menu reads by itself.
#pragma once
#include <string>
#include <vector>

struct SavedPackage {
    GUID id;
    std::string name;
    int version;
};
struct SavedMod {
    std::string id;
    std::string name;
    int version;
};

struct SaveHeader {
    int fileVersion;
    int turn;
    int gameType;
    std::string appVersion, appBuild;
    std::string civilization, handicap, currentEra, startEra, gameSpeed, worldSize; // their types
    std::string mapScript;
    std::vector<SavedPackage> packages;
    std::vector<SavedMod> mods;
    std::string civilizationName, leaderName, playerColor;
    GUID dll;
    std::string dllVersion;
    GUID other; // always the same; its use isn't known
    int last;   // always 0; its use isn't known
};

// 007988d0: from the running game
void FillSaveHeader(SaveHeader& header);
void WriteSaveHeader(FDataStream& stream, const SaveHeader& header);
// A replay's own start, from the running game
void WriteReplayHeader(FDataStream& stream);
// False if it isn't a saved game.
bool ReadSaveHeader(FDataStream& stream, SaveHeader& header);
// False if it isn't a replay.
bool ReadReplayHeader(FDataStream& stream, SaveHeader& header);
// Whether the packages and the mods that a save was made with are the active ones
bool HasActivePackages(const SaveHeader& header);
