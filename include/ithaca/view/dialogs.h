// @component view
// @purpose   Rozhrani asynchronnich systemovych dialogu (otevrit soubor, slozku, ulozit) bez SDL; vyber souboru s druhem, typem MIME a velikosti.
// @depends   -
// @thread    gui
//
// Systemovy dialog NEBLOKUJE: stranka o nej pozada, dostane cislo a v dalsich snimcich se pta
// take(), zda uz uzivatel vybral. Dialogy uvnitr okna (potvrzeni, zprava, prohlizec slozek) jsou
// widgety Ui::beginModal a Ui::folderBrowser.
//
// Implementace: ithaca::gui (SDL, milnik M7); testkit::FakeDialogs (testy bez okna).
#pragma once

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace ithaca::view {

// Filtr souboru: jmeno pro uzivatele a pripony oddelene strednikem ("WAV recordings", "wav;wave").
struct FileFilter {
    std::string name;
    std::string pattern;
};

// Cislo otevreneho dialogu. 0 = zadny.
using DialogId = uint32_t;

// Druh vybiraneho souboru. Je to jen napoveda pro platformu (napr. vyber fotek); pripony filtruje
// vyhradne FileDialogRequest::filters, ktere dodava volajici.
enum class FileCategory : uint8_t { Any = 0, Image = 1, Audio = 2 };

// Zadost o vyber souboru pro openFileTyped.
struct FileDialogRequest {
    std::vector<FileFilter> filters;
    std::string start_dir;
    bool many = false;
    FileCategory category = FileCategory::Any;
};

// Vybrany soubor: cesta v UTF-8, typ MIME podle pripony a velikost v bajtech v okamziku vyzvednuti.
struct PickedFileInfo {
    std::string path;
    std::string mime_type;            // "application/octet-stream", kdyz pripona neni znama
    uint64_t    size_bytes = 0;       // 0 i tehdy, kdyz soubor nejde precist (volajici ho pak otevre a chybu uvidi)
};

// Typ MIME podle pripony souboru (bez ohledu na velikost pismen). Obsah souboru se necte.
// Vlakno: libovolne. Chybu nehlasi (neznama pripona = "application/octet-stream").
inline std::string mimeTypeForPath(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "application/octet-stream";
    std::string ext = path.substr(dot + 1);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    struct Entry { const char* ext; const char* mime; };
    static constexpr Entry kTable[] = {
        {"png", "image/png"},   {"jpg", "image/jpeg"},  {"jpeg", "image/jpeg"}, {"gif", "image/gif"},
        {"webp", "image/webp"}, {"heic", "image/heic"}, {"bmp", "image/bmp"},   {"mp3", "audio/mpeg"},
        {"m4a", "audio/mp4"},   {"aac", "audio/aac"},   {"wav", "audio/wav"},   {"ogg", "audio/ogg"},
        {"opus", "audio/ogg"},  {"flac", "audio/flac"}, {"pdf", "application/pdf"}, {"txt", "text/plain"},
        {"zip", "application/zip"},
    };
    for (const Entry& entry : kTable) {
        if (ext == entry.ext) return entry.mime;
    }
    return "application/octet-stream";
}

// Doplni k cestam typ MIME a velikost ze souboroveho systemu. Cesty jsou UTF-8 (na Windows se
// prevadeji pres char8_t, ne pres kodovou stranku). Vlakno: libovolne. Chybu nehlasi (viz PickedFileInfo).
inline std::vector<PickedFileInfo> describePickedFiles(const std::vector<std::string>& paths) {
    std::vector<PickedFileInfo> files;
    files.reserve(paths.size());
    for (const std::string& path : paths) {
        PickedFileInfo info;
        info.path = path;
        info.mime_type = mimeTypeForPath(path);
        std::error_code ec;
        const std::filesystem::path native(std::u8string(reinterpret_cast<const char8_t*>(path.data()), path.size()));
        const std::uintmax_t size = std::filesystem::file_size(native, ec);
        if (!ec) info.size_bytes = static_cast<uint64_t>(size);
        files.push_back(std::move(info));
    }
    return files;
}

class Dialogs {
public:
    virtual ~Dialogs() = default;

    // Otevre dialog vyberu souboru (`many` = vice souboru). Vlakno: GUI; neblokuje.
    // Chyba: 0, kdyz dialog nejde otevrit.
    virtual DialogId openFile(const std::vector<FileFilter>& filters, const std::string& start_dir, bool many) = 0;
    // Otevre dialog vyberu slozky. Vlakno: GUI; neblokuje. Chyba: 0, kdyz dialog nejde otevrit.
    virtual DialogId openFolder(const std::string& start_dir) = 0;
    // Otevre dialog ulozeni souboru. Vlakno: GUI; neblokuje. Chyba: 0, kdyz dialog nejde otevrit.
    virtual DialogId saveFile(const std::vector<FileFilter>& filters, const std::string& start_path) = 0;
    // Vyzvedne vysledek: vraci true PRAVE JEDNOU, az uzivatel dialog zavre. Prazdny seznam `paths`
    // = uzivatel zrusil. Cesty jsou v UTF-8. Vlakno: GUI, kazdy snimek; neblokuje.
    // Chybu nehlasi (nezname cislo vraci false).
    virtual bool take(DialogId id, std::vector<std::string>& paths) = 0;

    // Otevre vyber souboru podle zadosti (druh je napoveda platforme). Vychozi implementace vola
    // openFile(filters, start_dir, many). Vlakno: GUI; neblokuje. Chyba: 0, kdyz dialog nejde otevrit.
    virtual DialogId openFileTyped(const FileDialogRequest& request) {
        return openFile(request.filters, request.start_dir, request.many);
    }
    // Jako take(), ale s typem MIME a velikosti kazdeho souboru. Vychozi implementace vola take()
    // a doplni udaje pres describePickedFiles(). Vraci true PRAVE JEDNOU; prazdny `files` = zruseno.
    // Vlakno: GUI, kazdy snimek; neblokuje (cte jen metadata souboru). Chybu nehlasi.
    virtual bool takeFiles(DialogId id, std::vector<PickedFileInfo>& files) {
        std::vector<std::string> paths;
        if (!take(id, paths)) return false;
        files = describePickedFiles(paths);
        return true;
    }
};

}  // namespace ithaca::view
