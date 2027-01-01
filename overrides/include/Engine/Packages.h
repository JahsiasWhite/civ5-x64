// The game's expansions and DLC: the folders in Assets/DLC with a manifest (*.Civ5Pkg), and the files they add.
// Paths start at the current folder, which has to be the game's.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>
namespace Database { class Connection; }
#include "engine_catalog.h"

namespace Engine {

enum PackageFlags {
    PACKAGE_OFFICIAL = 1,  // it has the game's own key
    PACKAGE_ENABLED = 4,
    PACKAGE_FREE = 0x10,
    PACKAGE_UPGRADE = 0x20,
    PACKAGE_BROKEN = 0x40, // files are missing
};

// The parts of a package that are switched on by themselves.
enum PackageSet { SET_ANY = -1, SET_COMMON, SET_GAMEPLAY, SET_SKIN, SET_COUNT };

// How the files that a manifest names are found.
enum FileKind {
    FILES_IN_LISTS = 0,
    FILES_OF_OFFICIAL = 1, // only if the package is official
    FILES_IN_FOLDER = 8,   // every file of the package with the name
    FILES_IN_SET = 0x80,
};

typedef std::vector<std::pair<std::string, std::string>> Attributes;

// A list of files that comes before the game's own.
class FileSet {
public:
    bool IsOpen() const { return m_list != nullptr; }
    bool IsOn() const { return m_list && m_list->IsOn(); }
    void SwitchOn(bool on);
    FileList& Get();
    void AddPacks(const std::vector<std::string>& packs);
    void PreferPacks(const std::vector<std::string>& packs, bool preferred);
    void Rank(unsigned int kinds, int rank);

private:
    FileList* m_list = nullptr;
};

struct Manifest;

class Package {
public:
    // False if it isn't a manifest.
    bool Load(const std::string& path);

    bool IsOfficial() const { return (flags & PACKAGE_OFFICIAL) != 0; }
    bool IsOn(int set) const { return (sets >> set & 1) != 0; }
    std::string PathBeside(const char* name) const;
    int GetFiles(const char* tag, std::vector<std::string>* files, unsigned int kind, int set, int place, Attributes* attributes);
    unsigned int Count(int set, bool evenIfOff) const;

    bool CheckFiles();
    bool Open(int set);
    bool SwitchOn(int set, bool on);

    std::string id; // its GUID, without punctuation
    std::string name;
    std::string path;
    int version = 1;
    int priority = 0;
    unsigned int flags = PACKAGE_ENABLED;
    unsigned int sets = ~0u;

private:
    bool Close(int set);
    int AddFile(const std::string& name, std::vector<std::string>* files, unsigned int kind, int set);

    std::shared_ptr<Manifest> m_manifest;
    FileSet m_sets[SET_COUNT];
    std::shared_ptr<std::vector<std::string>> m_folderFiles;
};

// Adds the packages' files to the base game's; OpenGameFiles comes first. The engine opens every package that is installed,
// mod packs too. With officialOnly, only the game's own.
void OpenPackages(bool officialOnly);
void ClosePackages();
std::vector<Package>& GetPackages();
// Switches the gameplay of these packages on and the others' off, and picks the interface that goes with them.
void SetActivePackages(const std::vector<std::string>& ids);
const std::vector<std::string>& GetActivePackages();
// The files that the interfaces in use name with a tag, such as "Style" or "Color", in the order they were switched on.
struct InterfaceFiles {
    size_t place;
    int kind; // 0 during a game, 1 before it
    std::vector<std::string> files;
};
std::vector<InterfaceFiles> GetInterfaceFiles(const char* tag);

void SetSpokenLanguage(const char* language, bool force);
// The files that active mods import; the database is the mods' own.
bool ImportModFiles(const Database::Connection& mods);
FileList* GetModFiles();
void ReleaseModFiles();

// Files on the disk: a folder's own first, then its subfolders'.
// With folders, those that match come before the files, with a backslash at the end.
std::vector<std::string> ListFolder(const std::string& folder, const char* pattern, bool folders = false);

}
