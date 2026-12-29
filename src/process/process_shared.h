// @component process
// @purpose   Vnitrni pomucky podprocesu spolecne pro POSIX i Windows: deleni vystupu na radky a soubor logu.
// @depends   -
// @thread    worker
//
// Vnitrni hlavicka (neni na vkladaci ceste aplikaci).
#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::process::detail {

#if !defined(_WIN32)
// Rozliseni kandidatu cesty k programu podle PATH pred fork() (pro POSIX zalohu fork+chdir+execve).
std::vector<std::string> resolveExecCandidates(const std::string& program, const std::vector<std::string>& env);

// Testovaci prepinac (POSIX): vynuti cestu fork+chdir+execve i na systemech s posix_spawn_file_actions_addchdir_np.
void setForceForkChdirForTests(bool enable) noexcept;
bool forceForkChdirForTests() noexcept;
#endif

// Nejdelsi radek, ktery se drzi v pameti. Delsi "radek" (proces tiskne bez '\n') se preda po castech.
inline constexpr size_t kMaxLineBytes = 1024 * 1024;

// Sklada prichozi bajty do radku. Radek se preda bez '\n' a bez koncoveho '\r'.
class LineBuffer {
public:
    // Prida data a pro kazdy hotovy radek zavola `emit(std::string_view)`.
    template <class Emit>
    void append(const char* data, size_t size, Emit&& emit) {
        for (size_t i = 0; i < size; ++i) {
            const char c = data[i];
            if (c == '\n') {
                flush(emit);
            } else {
                pending_.push_back(c);
                if (pending_.size() >= kMaxLineBytes) flush(emit);
            }
        }
    }

    // Preda rozepsany radek bez '\n' (konec vystupu). Prazdny zbytek nepredava.
    template <class Emit>
    void finish(Emit&& emit) {
        if (!pending_.empty()) flush(emit);
    }

private:
    template <class Emit>
    void flush(Emit&& emit) {
        if (!pending_.empty() && pending_.back() == '\r') pending_.pop_back();
        emit(std::string_view(pending_));
        pending_.clear();
    }

    std::string pending_;
};

// Soubor s uplnym vystupem procesu. Radky stderr maji predponu "[stderr] ".
class OutputLog {
public:
    ~OutputLog() { close(); }
    OutputLog() = default;
    OutputLog(const OutputLog&) = delete;
    OutputLog& operator=(const OutputLog&) = delete;

    // Otevre (prepise) soubor. Vraci false, kdyz to nejde.
    bool open(const std::string& path);
    // Zapise radek a hned ho vyprazdni na disk (log ma byt citelny i po padu).
    void line(std::string_view text, bool is_stderr);
    void close();

private:
    std::FILE* file_ = nullptr;
};

}  // namespace ithaca::process::detail
