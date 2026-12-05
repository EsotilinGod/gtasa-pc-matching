// The player's modloader folder (see modloader.h). A scan of the folder and a
// small GTA IMG writer: the game already knows how to read an image, so loose
// models need no streaming code of their own, and the files it opens by name
// are diverted by the platform's fopen/CreateFileA hooks.
#include "modloader.h"

#include "platform.h"

#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

// the compat header renames these to the port's own; this file works with the
// CRT's directly (it is not the game, and its paths are already POSIX)
#undef fopen
#undef chdir
#undef mkdir

namespace {

// The game's own top-level folders: a mod folder's path from one of these on is
// the game path it replaces (modloader/MyMod/data/handling.cfg -> data/handling.cfg)
const char *const gameFolders[] = {"models", "data", "audio", "anim", "text", "movies"};

// The extensions the game streams out of an IMG. The rest of a mod is a file
// the game opens itself and the overrides handle.
bool ArchiveFile(const std::string &name)
{
    size_t dot = name.rfind('.');
    if (dot == std::string::npos)
        return false;
    std::string extension = name.substr(dot + 1);
    return extension == "dff" || extension == "txd" || extension == "col" || extension == "ipl" ||
           extension == "ifp" || extension == "rrr";
}

// PC code: an ASI plugin (modloader's, CLEO's, Silent's ASI Loader's) or a
// CLEO script. arm64 Android can't run x86 Windows DLLs, so these are counted
// and reported rather than loaded.
bool PluginFile(const std::string &name)
{
    size_t dot = name.rfind('.');
    if (dot == std::string::npos)
        return false;
    std::string extension = name.substr(dot + 1);
    return extension == "asi" || extension == "cs" || extension == "cm" || extension == "cleo";
}

struct ImageEntry {
    std::string name;  // the archive's directory name, lowercase
    std::string path;  // the mod's file
    unsigned long long bytes;
    unsigned long sector;  // where the data starts, in 2048-byte sectors
    unsigned long count;   // its size in sectors
};

struct Mods {
    std::map<std::string, std::string> byPath;   // "data/handling.cfg" -> mod file
    std::map<std::string, std::string> byBase;   // "handling.cfg" -> mod file
    std::map<std::string, std::string> models;   // "infernus.dff" -> mod file
    std::string image;                           // what PortModLoaderImageName returns
    bool ready;

    Mods() : ready(false) {}
};

Mods &TheMods()
{
    static Mods mods;
    return mods;
}

std::string BaseName(const std::string &path)
{
    size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// The game's path as written (any case, backslashes) in the form the maps use:
// forward slashes, lowercase
std::string Normalise(const std::string &path)
{
    std::string result;
    result.reserve(path.size());
    for (size_t i = 0; i < path.size(); i++) {
        char c = path[i];
        if (c == '\\')
            c = '/';
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        result += c;
    }
    while (result.size() > 2 && result[0] == '.' && result[1] == '/')
        result.erase(0, 2);
    return result;
}

bool PathBefore(const std::string &a, const std::string &b)
{
    int order = strcasecmp(a.c_str(), b.c_str());
    return order != 0 ? order < 0 : a < b;
}

void CollectFiles(const std::string &folder, std::vector<std::string> &files)
{
    DIR *dir = opendir(folder.c_str());
    if (!dir)
        return;
    while (struct dirent *entry = readdir(dir)) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        std::string path = folder + "/" + entry->d_name;
        struct stat info;
        if (lstat(path.c_str(), &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode))
            CollectFiles(path, files);
        else if (S_ISREG(info.st_mode))
            files.push_back(path);
    }
    closedir(dir);
}

void Mix(unsigned long long &hash, const std::string &text)
{
    for (size_t i = 0; i < text.size(); i++) {
        hash ^= (unsigned char)text[i];
        hash *= 1099511628211ULL;
    }
    hash ^= (unsigned char)'\n';
    hash *= 1099511628211ULL;
}

void Mix(unsigned long long &hash, unsigned long long value)
{
    for (int i = 0; i < 8; i++) {
        hash ^= (value >> (i * 8)) & 0xff;
        hash *= 1099511628211ULL;
    }
}

// The game path a mod file replaces, or "": the path from the first component
// that names one of the game's folders (".../data/maps/x.ipl" -> "data/maps/x.ipl")
std::string GamePathOf(const std::string &underModloader)
{
    std::string path = Normalise(underModloader);
    size_t start = 0;
    while (start < path.size()) {
        size_t end = path.find('/', start);
        std::string part = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        for (size_t i = 0; i < sizeof(gameFolders) / sizeof(gameFolders[0]); i++)
            if (part == gameFolders[i])
                return path.substr(start);
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return std::string();
}

void Put32(unsigned char *to, uint32_t value)
{
    to[0] = (unsigned char)(value & 0xff);
    to[1] = (unsigned char)((value >> 8) & 0xff);
    to[2] = (unsigned char)((value >> 16) & 0xff);
    to[3] = (unsigned char)((value >> 24) & 0xff);
}

void Put16(unsigned char *to, unsigned int value)
{
    to[0] = (unsigned char)(value & 0xff);
    to[1] = (unsigned char)((value >> 8) & 0xff);
}

bool StampMatches(const std::string &image, const std::string &signature)
{
    struct stat info;
    if (stat(image.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size == 0)
        return false;
    std::string stamp = image + ".stamp";
    FILE *file = fopen(stamp.c_str(), "rb");
    if (!file)
        return false;
    char text[64] = "";
    size_t got = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    text[got] = '\0';
    return signature == text;
}

bool WriteStamp(const std::string &image, const std::string &signature)
{
    std::string stamp = image + ".stamp";
    FILE *file = fopen(stamp.c_str(), "wb");
    if (!file)
        return false;
    bool ok = fwrite(signature.c_str(), 1, signature.size(), file) == signature.size();
    fclose(file);
    if (!ok)
        unlink(stamp.c_str());
    return ok;
}

// Writes the mods' models as a GTA IMG: VER2, the directory, then each file at
// a 2048-byte sector boundary. Uncompressed entries leave "size in archive"
// zero, as gta3.img's do, so the streaming code reads directory size as the
// sector count (FileLoader_overlay.cpp, LoadCdDirectory).
bool WriteImage(const std::string &path, const std::map<std::string, std::string> &models)
{
    std::vector<ImageEntry> entries;
    for (std::map<std::string, std::string>::const_iterator it = models.begin(); it != models.end(); ++it) {
        struct stat info;
        if (stat(it->second.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0)
            continue;
        if (it->first.size() >= 24) {
            fprintf(stderr, "modloader: %s: name too long for an IMG entry, skipped\n", it->first.c_str());
            continue;
        }
        ImageEntry entry;
        entry.name = it->first;
        entry.path = it->second;
        entry.bytes = (unsigned long long)info.st_size;
        entry.sector = 0;
        entry.count = (unsigned long)((entry.bytes + 2047) / 2048);
        if (entry.count == 0 || entry.count > 0xffff) {
            fprintf(stderr, "modloader: %s: %llu bytes is too big for one IMG entry, skipped\n", entry.name.c_str(),
                    entry.bytes);
            continue;
        }
        entries.push_back(entry);
    }

    if (entries.empty())
        return false;

    unsigned long long dataStart = 8 + (unsigned long long)entries.size() * 32;
    dataStart = (dataStart + 2047) & ~2047ULL;
    unsigned long long offset = dataStart;
    for (size_t i = 0; i < entries.size(); i++) {
        entries[i].sector = (unsigned long)(offset / 2048);
        offset += (unsigned long long)entries[i].count * 2048;
    }
    if (offset > 0xffffffffULL) {
        fprintf(stderr, "modloader: the models add up to more than 4 GB, no image written\n");
        return false;
    }

    std::string temporary = path + ".tmp";
    FILE *out = fopen(temporary.c_str(), "wb");
    if (!out) {
        fprintf(stderr, "modloader: cannot write %s: %s\n", temporary.c_str(), strerror(errno));
        return false;
    }

    bool ok = true;
    unsigned char header[8];
    memcpy(header, "VER2", 4);
    Put32(header + 4, (uint32_t)entries.size());
    if (fwrite(header, 1, sizeof(header), out) != sizeof(header))
        ok = false;

    for (size_t i = 0; ok && i < entries.size(); i++) {
        unsigned char item[32];
        memset(item, 0, sizeof(item));
        Put32(item, (uint32_t)entries[i].sector);
        Put16(item + 4, (unsigned int)entries[i].count);
        Put16(item + 6, 0);  // size in archive: 0, the file is not compressed
        memcpy(item + 8, entries[i].name.c_str(), entries[i].name.size());
        if (fwrite(item, 1, sizeof(item), out) != sizeof(item))
            ok = false;
    }

    // the directory ends at the first sector
    static const unsigned char zeros[2048] = {0};
    unsigned long long written = 8 + (unsigned long long)entries.size() * 32;
    while (ok && written < dataStart) {
        size_t chunk = (size_t)(dataStart - written);
        if (chunk > sizeof(zeros))
            chunk = sizeof(zeros);
        if (fwrite(zeros, 1, chunk, out) != chunk)
            ok = false;
        written += chunk;
    }

    for (size_t i = 0; ok && i < entries.size(); i++) {
        FILE *in = fopen(entries[i].path.c_str(), "rb");
        if (!in) {
            fprintf(stderr, "modloader: cannot read %s: %s\n", entries[i].path.c_str(), strerror(errno));
            ok = false;
            break;
        }
        char buffer[65536];
        unsigned long long copied = 0;
        while (ok) {
            size_t got = fread(buffer, 1, sizeof(buffer), in);
            if (got == 0)
                break;
            if (fwrite(buffer, 1, got, out) != got)
                ok = false;
            copied += got;
        }
        fclose(in);
        if (copied != entries[i].bytes) {
            fprintf(stderr, "modloader: %s changed while it was being packed\n", entries[i].path.c_str());
            ok = false;
        }
        unsigned long long padded = (unsigned long long)entries[i].count * 2048;
        while (ok && copied < padded) {
            size_t chunk = (size_t)(padded - copied);
            if (chunk > sizeof(zeros))
                chunk = sizeof(zeros);
            if (fwrite(zeros, 1, chunk, out) != chunk)
                ok = false;
            copied += chunk;
        }
    }

    if (fclose(out) != 0)
        ok = false;
    if (!ok) {
        unlink(temporary.c_str());
        return false;
    }
    if (rename(temporary.c_str(), path.c_str()) != 0) {
        fprintf(stderr, "modloader: cannot put %s in place: %s\n", path.c_str(), strerror(errno));
        unlink(temporary.c_str());
        return false;
    }
    return true;
}

void RemoveOldImage(const std::string &image)
{
    unlink(image.c_str());
    unlink((image + ".stamp").c_str());
}

}  // namespace

void PortModLoaderInitialise()
{
    Mods &mods = TheMods();
    mods.byPath.clear();
    mods.byBase.clear();
    mods.models.clear();
    mods.image.clear();
    mods.ready = false;

    char working[4096];
    if (!getcwd(working, sizeof(working))) {
        fprintf(stderr, "modloader: cannot read the working folder: %s\n", strerror(errno));
        return;
    }
    std::string base(working);

    // the folder as it is on disk (any case), made absolute
    std::string found = ResolvePath("modloader");
    if (found.empty() || (found.size() == 1 && found[0] == '/')) {
        mods.ready = true;
        return;
    }
    std::string root = found[0] == '/' ? found : base + "/" + found;

    DIR *test = opendir(root.c_str());
    if (!test) {
        mods.ready = true;
        return;
    }
    closedir(test);

    std::vector<std::string> files;
    CollectFiles(root, files);
    std::sort(files.begin(), files.end(), PathBefore);

    unsigned long long signature = 1469598103934665603ULL;
    Mix(signature, "gtasa-port-modloader-1");

    int plugins = 0;
    for (size_t i = 0; i < files.size(); i++) {
        std::string rel = files[i].substr(root.size() + 1);
        std::string name = BaseName(files[i]);
        std::string lower = Normalise(name);

        if (PluginFile(lower)) {
            plugins++;
            continue;
        }

        std::string gamePath = GamePathOf(rel);
        if (!gamePath.empty())
            mods.byPath[gamePath] = files[i];
        // a mod's own layout isn't the game's: match the file name too, as PC
        // modloader does for the folders that don't mirror the game's
        mods.byBase[lower] = files[i];
        if (ArchiveFile(lower))
            mods.models[lower] = files[i];

        struct stat info;
        if (stat(files[i].c_str(), &info) == 0) {
            Mix(signature, files[i]);
            Mix(signature, (unsigned long long)info.st_size);
            Mix(signature, (unsigned long long)info.st_mtime);
        }
    }

    char stamp[64];
    snprintf(stamp, sizeof(stamp), "%016llx", signature);
    std::string signatureText(stamp);

    std::string modelsFolder = ResolvePath("models");
    if (modelsFolder.empty() || modelsFolder == "models")
        modelsFolder = base + "/models";
    else if (modelsFolder[0] != '/')
        modelsFolder = base + "/" + modelsFolder;
    std::string primary = modelsFolder + "/modloader.img";

    if (mods.models.empty()) {
        // a previous start's image must not keep loading mods the player removed
        RemoveOldImage(primary);
        mods.ready = true;
        if (!files.empty())
            fprintf(stderr, "modloader: %d files, no models to pack\n", (int)files.size());
        if (plugins > 0)
            fprintf(stderr, "modloader: %d PC .asi/CLEO plugin%s skipped (x86 Windows code cannot run on arm64)\n",
                    plugins, plugins == 1 ? "" : "s");
        return;
    }

    // The image is registered as "MODELS\\MODLOADER.IMG": CStreamingFile's name
    // holds 40 characters, so it has to live in the game's folder, relative (an
    // absolute path in the user folder would overflow it).
    if (StampMatches(primary, signatureText)) {
        mods.image = "MODELS\\MODLOADER.IMG";
    } else if (WriteImage(primary, mods.models)) {
        mods.image = "MODELS\\MODLOADER.IMG";
        if (!WriteStamp(primary, signatureText))
            fprintf(stderr, "modloader: cannot write %s.stamp: the image is made again next start\n", primary.c_str());
    } else {
        fprintf(stderr, "modloader: cannot write %s: loose models are not loaded\n", primary.c_str());
    }

    mods.ready = true;
    fprintf(stderr, "modloader: %d files, %d models%s%s\n", (int)files.size(), (int)mods.models.size(),
            mods.image.empty() ? "" : ", image ", mods.image.empty() ? "" : mods.image.c_str());
    if (plugins > 0)
        fprintf(stderr, "modloader: %d PC .asi/CLEO plugin%s skipped (x86 Windows code cannot run on arm64)\n", plugins,
                plugins == 1 ? "" : "s");
}

extern "C" const char *PortModLoaderImageName()
{
    Mods &mods = TheMods();
    return mods.ready && !mods.image.empty() ? mods.image.c_str() : NULL;
}

const char *PortModLoaderFile(const char *path)
{
    Mods &mods = TheMods();
    if (!mods.ready || !path || !*path)
        return NULL;

    std::string key = Normalise(path);
    if (key.size() >= 10 && key.compare(0, 10, "modloader/") == 0)
        return NULL;
    // the image the scan itself writes is never a mod's replacement
    if (key == "models/modloader.img")
        return NULL;
    if (!mods.image.empty() && key == Normalise(mods.image))
        return NULL;

    std::map<std::string, std::string>::const_iterator it = mods.byPath.find(key);
    if (it != mods.byPath.end())
        return it->second.c_str();

    std::string name = BaseName(key);
    it = mods.byBase.find(name);
    if (it != mods.byBase.end())
        return it->second.c_str();
    return NULL;
}
