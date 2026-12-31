"""Copies the gameplay DLL source from the Civ V SDK into the build folder and fixes what
modern compilers reject. The SDK itself is never changed.

usage: prepare_gamecore.py <CvGameCoreSource> <output folder>
"""
import re
import sys
from fnmatch import fnmatch
from pathlib import Path

FOLDERS = [
    "CvGameCoreDLL_Expansion2", "CvGameCoreDLLUtil", "CvGameDatabase", "CvLocalization",
    "CvWorldBuilderMap", "FirePlace",
]
SUFFIXES = {".cpp", ".h", ".inl"}
CORE = "CvGameCoreDLL_Expansion2/"
FIREWORKS = "FirePlace/include/FireWorks/"

# (file or folder/*.cpp, regex, replacement). Each must match at least once.
FIXES = [
    # A default argument that names a parameter the template doesn't have.
    (FIREWORKS + "FFastAllocator.h", r"BaseVector< T, bPODType >(?=::FDefaultFastVectorAllocator\s*>\s*class FFixed)",
     "BaseVector< T, true >"),
    # Copy constructors and friends written with a typedef's name.
    (FIREWORKS + "FFastList.h", r"explicit TYPE\( const TYPE& rhs \)", "FFastList( const TYPE& rhs )"),
    (FIREWORKS + "FFastList.h", r"friend class TYPE;", "friend TYPE;"),
    # Class named by mistake.
    (FIREWORKS + "FFastAllocator.h", r"(> class FFixedBlockAllocator[\s\S]*?operator = \(const )FFastAllocator&",
     r"\1FFixedBlockAllocator&"),
    # ## around a name that isn't being joined to anything.
    (FIREWORKS + "Flua/include/FLuaTypeExposure.h", r"<##CLASS##>", "<CLASS>"),
    # Member function pointers are bigger than plain ones outside Visual C++.
    (FIREWORKS + "Flua/include/FLuaCommon.h",
     r"FLUA_COMPILE_TIME_CONDITION\(sizeof\(TIn\) == sizeof\(TOut\), CantUseUnsafeCast\);\s*union \{ TIn inVal; TOut outVal; \} u;\s*u\.inVal = inVal;\s*return u\.outVal;",
     "TOut outVal = TOut(); memcpy(&outVal, &inVal, sizeof(TIn) < sizeof(TOut) ? sizeof(TIn) : sizeof(TOut)); return outVal;"),
    # A keyword used as a name.
    (CORE + "CvDatabaseUtility.h", r"\bT default\b", "T defaultValue"),
    (CORE + "CvDatabaseUtility.h", r"count, default\)", "count, defaultValue)"),
    # A CvString can't turn into a Localization::String by itself.
    (CORE + "*.cpp", r"(Localization::String \w+) = (GetLocalizedText\(.*\));", r"\1((\2).c_str());"),
    # Reading needs a variable, not a temporary.
    (CORE + "*.cpp", r"kStream >> (ArrayWrapper<\w+>)\((.*)\);", r"{ \1 kArray(\2); kStream >> kArray; }"),
    (CORE + "CvPlayer.cpp", r"aTeamCityCount\.assign\(0\)", "aTeamCityCount.fill(0)"),
    # Built an unused object; the base constructor has already run.
    (CORE + "CvAStar.cpp", r"\n\s*CvAStar::CvAStar\(\);", ""),
    # long has no overload of its own. It is 32 bits in the original.
    (CORE + "CvGame.cpp", r"\blong (?=iHours|iMinutes|nilSize)", "int "),
    # Methods inherited from CvPlayer are passed as CvPlayerAI methods.
    ("CvGameCoreDLLUtil/include/CvLuaMethodWrapper.h", r"(//regular variations \(const\))", r"""template<class Base, typename ret, typename... Args>
	static typename std::enable_if<!std::is_same<Base, InstanceType>::value, int>::type
	BasicLuaMethod(lua_State* L, ret (Base::*func)(Args...) const)
	{
		return BasicLuaMethod(L, static_cast<ret (InstanceType::*)(Args...) const>(func));
	}
	template<class Base, typename ret, typename... Args>
	static typename std::enable_if<!std::is_same<Base, InstanceType>::value, int>::type
	BasicLuaMethod(lua_State* L, ret (Base::*func)(Args...))
	{
		return BasicLuaMethod(L, static_cast<ret (InstanceType::*)(Args...)>(func));
	}

	\1"""),
    # static after a plain declaration, which Visual C++ let every file define.
    (CORE + "CvPreGame.h", r"\bstatic (TeamTypes\s+teamType\()", r"inline \1"),
    # x86 assembly nothing here needs.
    (FIREWORKS + "FTimer.h", r"!defined\(_WIN64\)", "defined(_M_IX86)"),
    # The string's buffer was gone before the string, which then freed it from the stack.
    (FIREWORKS + "FString.h", r"(FString[AW]?) varname; (\S+<size>) FStringFixedBuffer_##varname\(varname\);",
     r"alignas(\2) char varname##_buffer[sizeof(\2)]; \1 varname; new (varname##_buffer) \2(varname);"),
    # Team -1 is asked for when nobody is winning. In 32 bits that is the byte before the array; here it was 4 GB after it.
    (FIREWORKS + "FArray.h", r"\bm_akItems\[ i \]", "m_akItems[ static_cast<int>(i) ]"),
    # Map keys are const.
    (FIREWORKS + "FInputDevice.h", r"std::pair<uint, uint>", "std::pair<const uint, uint>"),
    # std::sort may compare const objects.
    (CORE + "CvStartPositioner.h", r"(bool operator<\(const \w+& \w+\))", r"\1 const"),
    # Each standard library orders ties its own way, so x64 and web would play differently.
    (CORE + "*.cpp", r"\bstd::sort\(", "std::stable_sort("),
    ("CvGameCoreDLLUtil/include/CvWeightedVector.h", r"\bstd::sort\(", "std::stable_sort("),
    (FIREWORKS + "FArray.h", r"\bstd::sort\(", "std::stable_sort("),
    # The web build has no exceptions, and nothing catches these.
    (FIREWORKS + "FObjectPool.h", r"\bthrow\b[^;]*;", "abort();"),
]

def write_if_changed(target, data):
    if not target.exists() or target.read_bytes() != data:
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def main():
    source, output = Path(sys.argv[1]), Path(sys.argv[2])
    replacements = Path(__file__).parent.parent / "compat" / "gamecore" / "replace"
    fixes = [[name, re.compile(pattern), new, 0] for name, pattern, new in FIXES]

    for folder in FOLDERS:
        for path in (source / folder).rglob("*"):
            if path.suffix.lower() not in SUFFIXES:
                continue
            name = path.relative_to(source).as_posix()
            if (replacements / path.name).exists():
                text = (replacements / path.name).read_text("utf-8")
            else:
                text = path.read_bytes().decode("cp1252", "replace").replace("\r\n", "\n")
                for fix in fixes:
                    if fnmatch(name, fix[0]):
                        text, count = fix[1].subn(fix[2], text)
                        fix[3] += count
            write_if_changed(output / name, text.encode("utf-8"))

    unused = [f"{name}: {pattern.pattern}" for name, pattern, _, count in fixes if count == 0]
    if unused:
        sys.exit("Fixes that no longer apply:\n" + "\n".join(unused))


if __name__ == "__main__":
    main()
