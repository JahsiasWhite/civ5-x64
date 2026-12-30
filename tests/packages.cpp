// Checks which packages of the installed game pass the engine's check.
#include "Engine/GameDatabases.h"
#include <algorithm>
#include <cstdio>
#include <iterator>

int main(int argc, char** argv)
{
    static const char* const official[] = {
        "293C1EE3117644F6AC1F59663826DE74", "B685D5DE7CCA4E7581B42F60754E6330", "ECF7C605BA114CAC8D80D71306AAC471",
        "B3030D39C0D84BC791B17AD1CAF585AB", "112C22B2530842B6B734171CCAB3037B", "BBB0D085A0B14475B0073E549CF3ADC3",
        "EA67AED558594875BF3A360FE9E55D1B", "7459BA32576444AE8E9501AD0E0EFD48", "3F49DF5468B644D1A930A168628FAA59",
        "46EAEFFC7B1D443DBFC8F825DFEFB094", "4255F5F7D3AB4E55ACEE4670082040ED", "0E3751A1F8404E1B9706519BF484E59D",
        "6DA0763641234018B6436575B4EC336B", "8871E74829A449108C578C99E32D0167", "CBE91AF606834326BC7758BB489E509F",
    };
    if (argc != 2)
        return 2;
    int passed = 0;
    bool good = true;
    const Engine::GameFiles files(argv[1], false);
    for (const Engine::Package& package : files.Packages()) {
        const bool expected = std::any_of(std::begin(official), std::end(official), [&](const char* id) { return package.id == id; });
        if (package.official != expected) {
            std::printf("FAILED: %s\n", package.folder.c_str());
            good = false;
        }
        passed += package.official;
    }
    std::printf("%d official packages\n", passed);
    return good && passed > 0 ? 0 : 1;
}
