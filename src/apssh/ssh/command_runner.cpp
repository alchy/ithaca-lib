// @component apssh_ssh
// @purpose   Adapter portu CommandRunner: prikaz `exec` vykona shell uctu jako podproces (komponenta process), vystup jako surove bajty.
// @depends   util
// @thread    worker
#include <ithaca/apssh/ssh/command_runner.h>

#include <ithaca/util/utf8_path.h>

#include <cstdlib>
#include <filesystem>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <pwd.h>
#  include <unistd.h>
#endif

namespace ithaca::apssh::ssh {

namespace {

#if defined(_WIN32)
// Je program k nalezeni v PATH?
bool inPath(const wchar_t* program) {
    wchar_t buffer[4];
    return SearchPathW(nullptr, program, nullptr, 4, buffer, nullptr) != 0;
}

std::string narrow(const wchar_t* wide) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return {};
    std::string text(static_cast<size_t>(size - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, text.data(), size, nullptr, nullptr);
    return text;
}

std::string homeDirectory() {
    wchar_t buffer[32768];
    const DWORD size = GetEnvironmentVariableW(L"USERPROFILE", buffer, 32768);
    return size > 0 && size < 32768 ? narrow(buffer) : std::string();
}
#else
// Zaznam uctu procesu: shell a domovska slozka.
void accountEntry(std::string& shell, std::string& home) {
    std::vector<char> buffer(4096);
    passwd  entry{};
    passwd* found = nullptr;
    if (getpwuid_r(geteuid(), &entry, buffer.data(), buffer.size(), &found) == 0 && found != nullptr) {
        if (found->pw_shell != nullptr) shell = found->pw_shell;
        if (found->pw_dir != nullptr) home = found->pw_dir;
    }
}
#endif

class ProcessCommand final : public RunningCommand {
public:
    Status start(const std::string& command) {
        process::ProcessSpec spec;
        spec.args = shellCommandLine(command);
        spec.open_stdin = true;
        spec.kill_grace_ms = 2000;
        std::string home;
#if defined(_WIN32)
        home = homeDirectory();
#else
        std::string shell;
        accountEntry(shell, home);
#endif
        std::error_code ignored;
        if (!home.empty() && std::filesystem::is_directory(util::u8path(home), ignored)) spec.working_dir = home;
        return process_.start(spec);
    }

    bool pump(process::IByteSink& sink, int timeout_ms) override { return process_.pumpBytes(&sink, timeout_ms); }
    Status writeInput(std::span<const uint8_t> data) override { return process_.write(data); }
    void   closeInput() override { process_.closeStdin(); }
    void   terminate() override { process_.terminate(); }
    int    exitStatus() const override {
        const process::ProcessExit exit = process_.exitInfo();
        // Kod prikazu jako u ssh: 0-255. Windows vraci 32 bitu (pady 0xC000...): vse mimo rozsah = 255.
        if (exit.code < 0 || exit.code > 255) return 255;
        return exit.code;
    }

private:
    process::Process process_;
};

class ShellRunner final : public CommandRunner {
public:
    Result<std::unique_ptr<RunningCommand>> start(const std::string& command) override {
        auto         running = std::make_unique<ProcessCommand>();
        const Status started = running->start(command);
        if (!started.ok()) return started;
        return std::unique_ptr<RunningCommand>(std::move(running));
    }
};

}  // namespace

std::vector<std::string> shellCommandLine(const std::string& command) {
#if defined(_WIN32)
    // Vystup v UTF-8 bez BOM; za prikazem navratovy kod posledniho programu (jinak PowerShell
    // vraci jen 0 / 1). Prikaz je na vlastnich radcich, aby mu nevadil komentar na konci.
    const std::string script = "[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false); $OutputEncoding = [Console]::OutputEncoding\n" +
                               command +
                               "\nif (-not $?) { if ($LASTEXITCODE) { exit $LASTEXITCODE }; exit 1 }; exit 0";
    return {inPath(L"pwsh.exe") ? "pwsh.exe" : "powershell.exe", "-NoLogo", "-NoProfile", "-NonInteractive", "-Command", script};
#else
    std::string shell;
    std::string home;
    accountEntry(shell, home);
    if (shell.empty() || access(shell.c_str(), X_OK) != 0) shell = "/bin/sh";
    return {shell, "-c", command};
#endif
}

std::unique_ptr<CommandRunner> shellCommandRunner() { return std::make_unique<ShellRunner>(); }

}  // namespace ithaca::apssh::ssh
