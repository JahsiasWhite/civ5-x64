// SQLite file layer for WASM: files live in memory and are gone when the page closes.
// A file that exists is read in when first opened. Databases are written back if the host lets the program write files.
#include "sqlite3.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <memory>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>

namespace {

struct File {
    std::vector<unsigned char> data;
    int shared = 0;                  // handles holding any lock
    const void* reserved = nullptr;  // handle holding RESERVED or higher
    bool pending = false;            // no new SHARED locks
    bool onHost = false;             // the host has it too, so others can change or delete it there
};

struct Handle {
    sqlite3_file base;
    std::shared_ptr<File>* file;
    std::string* deleteOnClose;
    std::string* saveAs;  // null for journals and temporary files
    int lock;
};

std::map<std::string, std::shared_ptr<File>>& Files()
{
    static std::map<std::string, std::shared_ptr<File>> files;
    return files;
}

// Null if there is no such file.
std::shared_ptr<File> ReadIn(const char* name)
{
    FILE* in = std::fopen(name, "rb");
    if (!in)
        return nullptr;
    auto file = std::make_shared<File>();
    file->onHost = true;
    unsigned char part[4096];
    while (const size_t count = std::fread(part, 1, sizeof(part), in))
        file->data.insert(file->data.end(), part, part + count);
    const bool ok = !std::ferror(in);
    std::fclose(in);
    return ok ? file : nullptr;
}

Handle* H(sqlite3_file* file) { return reinterpret_cast<Handle*>(file); }
File& F(sqlite3_file* file) { return **H(file)->file; }

int Unlock(sqlite3_file* file, int level)
{
    Handle* handle = H(file);
    File& f = F(file);
    if (handle->lock <= level)
        return SQLITE_OK;
    if (f.reserved == handle && level < SQLITE_LOCK_RESERVED) {
        f.reserved = nullptr;
        f.pending = false;
    }
    if (level == SQLITE_LOCK_NONE)
        --f.shared;
    handle->lock = level;
    return SQLITE_OK;
}

int Lock(sqlite3_file* file, int level)
{
    Handle* handle = H(file);
    File& f = F(file);
    if (handle->lock >= level)
        return SQLITE_OK;
    if (handle->lock == SQLITE_LOCK_NONE) {
        if (f.pending)
            return SQLITE_BUSY;
        ++f.shared;
        handle->lock = SQLITE_LOCK_SHARED;
    }
    if (level == SQLITE_LOCK_SHARED)
        return SQLITE_OK;
    if (f.reserved != nullptr && f.reserved != handle)
        return SQLITE_BUSY;
    f.reserved = handle;
    if (level == SQLITE_LOCK_EXCLUSIVE) {
        f.pending = true;
        if (f.shared > 1) {
            handle->lock = SQLITE_LOCK_PENDING;
            return SQLITE_BUSY;
        }
    }
    handle->lock = level;
    return SQLITE_OK;
}

int CheckReservedLock(sqlite3_file* file, int* out)
{
    *out = F(file).reserved != nullptr;
    return SQLITE_OK;
}

int Close(sqlite3_file* file)
{
    Handle* handle = H(file);
    Unlock(file, SQLITE_LOCK_NONE);
    if (handle->deleteOnClose) {
        Files().erase(*handle->deleteOnClose);
        delete handle->deleteOnClose;
    }
    delete handle->saveAs;
    delete handle->file;
    file->pMethods = nullptr;
    return SQLITE_OK;
}

int Read(sqlite3_file* file, void* out, int amount, sqlite3_int64 offset)
{
    const auto& data = F(file).data;
    const sqlite3_int64 available = std::max<sqlite3_int64>(0, (sqlite3_int64)data.size() - offset);
    const int count = (int)std::min<sqlite3_int64>(amount, available);
    if (count > 0)
        std::memcpy(out, data.data() + offset, count);
    if (count == amount)
        return SQLITE_OK;
    std::memset(static_cast<char*>(out) + count, 0, amount - count);
    return SQLITE_IOERR_SHORT_READ;
}

int Write(sqlite3_file* file, const void* in, int amount, sqlite3_int64 offset)
{
    auto& data = F(file).data;
    if ((sqlite3_int64)data.size() < offset + amount)
        data.resize(offset + amount);
    std::memcpy(data.data() + offset, in, amount);
    return SQLITE_OK;
}

int Truncate(sqlite3_file* file, sqlite3_int64 size)
{
    F(file).data.resize(size);
    return SQLITE_OK;
}

int Sync(sqlite3_file* file, int)
{
    const std::string* name = H(file)->saveAs;
    FILE* out = name ? std::fopen(name->c_str(), "wb") : nullptr;
    if (!out)
        return SQLITE_OK;
    const auto& data = F(file).data;
    const bool ok = std::fwrite(data.data(), 1, data.size(), out) == data.size();
    F(file).onHost = true;
    return std::fclose(out) == 0 && ok ? SQLITE_OK : SQLITE_IOERR_FSYNC;
}

int FileSize(sqlite3_file* file, sqlite3_int64* out)
{
    *out = F(file).data.size();
    return SQLITE_OK;
}

int FileControl(sqlite3_file*, int, void*) { return SQLITE_NOTFOUND; }
int SectorSize(sqlite3_file*) { return 512; }
int DeviceCharacteristics(sqlite3_file*) { return 0; }

const sqlite3_io_methods kMethods = {
    1, Close, Read, Write, Truncate, Sync, FileSize, Lock, Unlock,
    CheckReservedLock, FileControl, SectorSize, DeviceCharacteristics,
};

int Open(sqlite3_vfs*, const char* name, sqlite3_file* file, int flags, int* outFlags)
{
    Handle* handle = H(file);
    std::memset(handle, 0, sizeof(*handle));
    std::shared_ptr<File> found;
    if (name) {
        auto it = Files().find(name);
        if (it != Files().end() && it->second->onHost && it->second.use_count() == 1) {
            Files().erase(it);  // nobody has it open: the host's counts
            it = Files().end();
        }
        if (it != Files().end()) {
            if ((flags & SQLITE_OPEN_CREATE) && (flags & SQLITE_OPEN_EXCLUSIVE))
                return SQLITE_CANTOPEN;
            found = it->second;
        } else if ((found = ReadIn(name))) {
            Files()[name] = found;
        } else if (flags & SQLITE_OPEN_CREATE) {
            found = Files()[name] = std::make_shared<File>();
            // As on Windows, a new database is there before anything is saved to it.
            FILE* created = flags & SQLITE_OPEN_MAIN_DB ? std::fopen(name, "wb") : nullptr;
            found->onHost = created && std::fclose(created) == 0;
        } else {
            return SQLITE_CANTOPEN;
        }
        if (flags & SQLITE_OPEN_DELETEONCLOSE)
            handle->deleteOnClose = new std::string(name);
        else if (flags & SQLITE_OPEN_MAIN_DB)
            handle->saveAs = new std::string(name);
    } else {
        found = std::make_shared<File>();
    }
    handle->file = new std::shared_ptr<File>(found);
    handle->base.pMethods = &kMethods;
    if (outFlags)
        *outFlags = flags;
    return SQLITE_OK;
}

int Delete(sqlite3_vfs*, const char* name, int)
{
    return Files().erase(name) ? SQLITE_OK : SQLITE_IOERR_DELETE_NOENT;
}

int Access(sqlite3_vfs*, const char* name, int, int* out)
{
    *out = Files().count(name) != 0;
    return SQLITE_OK;
}

int FullPathname(sqlite3_vfs*, const char* name, int size, char* out)
{
    // One spelling per file, the same as for other files
    sqlite3_snprintf(size, out, "%s", name);
    std::replace(out, out + std::strlen(out), '\\', '/');
    return SQLITE_OK;
}

int Randomness(sqlite3_vfs*, int size, char* out)
{
    for (int i = 0; i < size; i += 256)  // getentropy's limit per call
        if (getentropy(out + i, std::min(256, size - i)) != 0)
            return i;
    return size;
}

int Sleep(sqlite3_vfs*, int microseconds)
{
    usleep(microseconds);
    return microseconds;
}

int CurrentTimeInt64(sqlite3_vfs*, sqlite3_int64* out)
{
    timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    // Milliseconds since the Julian epoch.
    *out = 210866760000000LL + (sqlite3_int64)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    return SQLITE_OK;
}

int CurrentTime(sqlite3_vfs* vfs, double* out)
{
    sqlite3_int64 ms;
    CurrentTimeInt64(vfs, &ms);
    *out = ms / 86400000.0;
    return SQLITE_OK;
}

int GetLastError(sqlite3_vfs*, int, char*) { return 0; }

}  // namespace

extern "C" int sqlite3_os_init(void)
{
    static sqlite3_vfs vfs = {
        2, sizeof(Handle), 512, nullptr, "memory", nullptr,
        Open, Delete, Access, FullPathname,
        nullptr, nullptr, nullptr, nullptr,
        Randomness, Sleep, CurrentTime, GetLastError, CurrentTimeInt64,
        nullptr, nullptr, nullptr,
    };
    return sqlite3_vfs_register(&vfs, 1);
}

extern "C" int sqlite3_os_end(void)
{
    return SQLITE_OK;
}
