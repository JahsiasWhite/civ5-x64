// The player's mods: their database Civ5ModsDatabase.db, the folders they are found in, and switching them on.
// Paths are UTF-8.
#pragma once
#include "Engine/GameDatabases.h"

namespace Engine {

class LuaHost;

struct ModId {
    std::string id;
    int version;
    bool operator==(const ModId& other) const;
};
typedef std::vector<ModId> ModList;

// Without blanks at its ends, "." and ".."
std::string CleanPath(const std::string& path);

class ModsDatabase {
public:
    // Makes the file if it is missing or another version's. No mod is active after this.
    // What mods save goes to the folder userData.
    bool Open(const std::wstring& path, const std::string& userData, LogFunction log);

    ModList GetActivated() const;
    ModList GetEnabled() const;
    bool Activate(const ModId& mod);
    bool Enable(const ModId& mod);
    bool Disable(const ModId& mod);
    void DeactivateAll();
    bool HasActivated() const;
    // Whether every, or any, mod that is on has a property with this value
    bool AllActivatedHave(const char* property, const char* value) const;
    bool AnyActivatedHas(const char* property, const char* value) const;
    bool AllEnabledHave(const char* property, const char* value) const;
    bool AnyEnabledHas(const char* property, const char* value) const;

    int GetLatestVersion(const char* id) const; // -1 if there is none
    bool HasPublishedFile(const ModId& mod) const;
    bool ReadModFile(const ModId& mod, const std::string& path, std::string& text) const;
    // The map scripts of the active mods
    std::vector<std::string> GetMapScripts() const;

    // The values a mod saves. A new file is made unless it must exist.
    bool OpenUserData(const ModId& mod, Database::Connection& data, bool mustExist);
    bool DeleteUserData(const ModId& mod) const;

    // Does what the active mods want done at an event, such as "OnModActivated".
    bool PerformActions(const char* event);

    Database::Connection connection;
    // The actions of a mod: takes its ID, its version and the place.
    Database::Results actions;
    int changes = 0; // goes up when mods were added or removed
    Database::Connection* rules = nullptr; // what UpdateDatabase changes
    std::string library; // the gameplay DLL that a mod asked for, after the event "OnGetDLLPath"

private:
    bool OpenFile(const std::wstring& path);
    bool Create(const std::wstring& path);
    ModList Select(const char* query) const;
    bool Change(const char* statement, const ModId& mod);
    bool AllHave(const char* count, const char* having, const char* property, const char* value) const;
    bool AnyHas(const char* query, const char* property, const char* value) const;
    bool CreateUserData(const ModId& mod);
    bool RunAction(const std::string& action, const char* event, const ModId& mod, const std::string& file);
    bool LoadInto(Database::Connection& target, const std::string& file, std::string& text);

    std::string m_userData;
    LogFunction m_log = nullptr;
};

class ModFolders {
public:
    explicit ModFolders(ModsDatabase& mods) : m_mods(mods) {}
    // False if the folder or one above it is there already. Mods can be deleted from the player's own folder.
    bool Add(const std::string& folder, bool own = false);
    bool Remove(const std::string& folder);
    // Adds the scenarios of the packages that are on, and removes the others'.
    bool UpdatePackages();
    // Reads every *.modinfo that is new or changed, and forgets the mods that are gone.
    void FindMods();
    // Whether FindMods saw a mod that is still packed (*.civ5mod).
    bool HasPacked() const { return m_hasPacked; }
    // Whether all of a mod's files are in the player's own folder
    bool CanDelete(const ModId& mod) const;

private:
    struct Folder {
        std::string path;
        bool own;
    };
    struct FileTime {
        int high, low;
    };
    static void FindFiles(const std::string& folder, const char* pattern, std::vector<std::string>& files);
    static bool GetTime(const std::string& path, FileTime& time);
    static bool IsUnchanged(Database::Results& known, const std::string& path);
    void DropChanged(const std::vector<std::string>& descriptions, const std::vector<std::string>& packed);
    bool AddMod(const std::string& text, const std::string& path);

    ModsDatabase& m_mods;
    std::vector<Folder> m_folders;
    bool m_hasPacked = false;
};

// What mods need, refer to and don't go with. Packages are written like mods, with their dashes and version 1.
class ModQueries {
public:
    ModQueries(const Database::Connection& mods, const ModList& installed, const ModList& usual);

    // 0 if these mods can be on together. 1: one blocks another, 2: one is there twice, 3: one needs what isn't there,
    // 4: one wants to be alone, 5: wrong version of the game.
    int Check(const ModList& mods);
    // Those of the list that a mod needs, directly or through others
    ModList GetNeeded(const ModId& mod, const ModList& mods) { return Follow(mod, mods, false); }
    // The same, with those it refers to
    ModList GetReferences(const ModId& mod, const ModList& mods) { return Follow(mod, mods, true); }
    ModList GetOrder(const ModList& mods);
    // The packages that go with these mods
    ModList GetPackages(const ModList& mods);

private:
    ModList Follow(const ModId& mod, const ModList& mods, bool references);
    bool HasEverything(const ModList& mods, int& error);
    bool IsBlocked(const ModList& mods, int& error);
    bool IsExclusive(const ModList& mods, int& error);

    const Database::Connection& m_mods;
    const ModList& m_installed;
    const ModList& m_usual;
    Database::Results m_gameBlocks, m_packageBlocks, m_modBlocks, m_gameNeeds, m_packageNeeds, m_modNeeds, m_exclusive, m_references, m_scenario;
};

// The mods of a running program, and which of them and of the packages are on.
class Mods {
public:
    Mods() : folders(database) {}
    // Opens the database in the cache folder and looks for mods in the player's folder, the tutorials and the packages.
    // Comes after OpenPackages.
    bool Start(const std::wstring& cacheFolder, const std::wstring& modsFolder, const std::wstring& userData, LogFunction log);

    // The installed packages, each as a mod
    static ModList GetInstalledPackages();
    // The packages of the player: all that are the game's own, less those switched off
    std::vector<std::string> GetUsualPackages() const;

    // Starts again from the plain rules, then adds these packages and mods. Nothing happens if they are on already, unless always.
    bool SetActive(const std::vector<std::string>& packages, const ModList& mods, bool always);
    // The rules have the usual packages already, and no mods.
    void AssumeUsual() { m_packages = GetUsualPackages(); }
    bool ActivateMod(const ModId& mod);
    bool ActivateEnabledMods();
    bool DeactivateMods();
    void PostProcessActions();
    bool SaveRules() const;

    ModsDatabase database;
    ModFolders folders;

    // The program's part
    LuaHost* lua = nullptr;
    std::string userMaps;
    std::vector<std::string> switchedOff; // IDs of packages
    void (*leaveGame)() = nullptr;        // before the rules go away
    void (*reloadInterface)() = nullptr;
    void (*reloadGameCore)() = nullptr;   // the gameplay DLL reads the rules again

private:
    bool ActivateWithPackages(const ModList& mods);
    void ReadMapScripts(const std::vector<std::string>& scripts);

    std::string m_cacheFolder;
    LogFunction m_log = nullptr;
    std::vector<std::string> m_packages;
    ModList m_mods;
};

// Attaches the texts to the rules, and starts the dictionary again with them.
bool AttachTexts(Database::Connection& rules, const std::string& cacheFolder, const char* language, bool noFallback, LogFunction log);
// Loads the rules again, with the same language and without what packages and mods added; the saved ones are made anew first.
bool ReloadRules(Database::Connection& rules, const std::string& cacheFolder, LogFunction log);

}
