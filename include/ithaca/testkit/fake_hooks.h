// @component testkit
// @purpose   Falesne zdroje hooku pro testy stranek: parametry, snimek stavu, proud stavu, fronta prikazu, sluzba, dialogy.
// @depends   hooks, view, core
// @thread    gui
//
// Stranka GUI zna jen rozhrani z ithaca/hooks. V testu se misto enginu a sluzeb dosadi tyto falesne
// zdroje: maji pevny stav, ktery test nastavi, a ZAZNAMENAVAJI, co po nich stranka chtela
// (ktery parametr nastavila, jaky prikaz poslala). Nic z toho nespousti vlakna.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/hooks/command.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/params.h>
#include <ithaca/hooks/service.h>
#include <ithaca/hooks/state.h>
#include <ithaca/view/dialogs.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::testkit {

// Sada parametru v pameti. Zaznamenava kazde volani set() a setEnabled().
class FakeParamSet final : public hooks::IParamSet {
public:
    // Jeden zaznam volani set(): index a hodnota po orezu.
    struct SetCall {
        int   index = 0;
        float value = 0.f;
    };

    std::vector<SetCall> set_calls;       // vsechna uspesna volani set() v poradi
    int                  enable_calls = 0;

    // Prida parametr s vychozi hodnotou (ta je i aktualni hodnotou). Vraci jeho index.
    // Retezce v `info` musi zit dele nez sada (literaly). Vlakno: GUI (test). Chybu nehlasi.
    int add(const hooks::ParamInfo& info, float default_value) {
        infos_.push_back(info);
        values_.push_back(default_value);
        defaults_.push_back(default_value);
        return static_cast<int>(infos_.size()) - 1;
    }
    // Jmena hodnot parametru druhu Choice (od hodnoty min). Vlakno: GUI (test). Chybu nehlasi.
    void setValueNames(int index, std::vector<const char*> names) { names_[index] = std::move(names); }
    // Zmeni vychozi hodnotu za behu (napr. "nacten jiny nastroj"). Vlakno: GUI (test).
    void setDefault(int index, float value) {
        if (index >= 0 && index < count()) defaults_[static_cast<size_t>(index)] = value;
    }
    // Zapne vypinac skupiny a nastavi jeho stav. Vlakno: GUI (test). Chybu nehlasi.
    void setHasEnable(bool has_enable, bool on = true) {
        has_enable_ = has_enable;
        enabled_ = on;
    }

    int count() const override { return static_cast<int>(infos_.size()); }
    hooks::ParamInfo info(int index) const override {
        if (index < 0 || index >= count()) return {};
        return infos_[static_cast<size_t>(index)];
    }
    int indexOf(const char* id) const override {
        if (!id) return -1;
        for (int i = 0; i < count(); ++i) {
            if (std::strcmp(infos_[static_cast<size_t>(i)].id, id) == 0) return i;
        }
        return -1;
    }
    float get(int index) const override {
        if (index < 0 || index >= count()) return 0.f;
        return values_[static_cast<size_t>(index)];
    }
    bool set(int index, float value) override {
        if (index < 0 || index >= count()) return false;
        const hooks::ParamInfo& item = infos_[static_cast<size_t>(index)];
        if (item.flags & hooks::kParamReadOnly) return false;
        const float clamped = (std::clamp)(value, item.min, item.max);
        values_[static_cast<size_t>(index)] = clamped;
        set_calls.push_back({index, clamped});
        return true;
    }
    float defaultOf(int index) const override {
        if (index < 0 || index >= count()) return 0.f;
        return defaults_[static_cast<size_t>(index)];
    }
    const char* valueName(int index, int value) const override {
        const auto it = names_.find(index);
        if (it == names_.end() || index < 0 || index >= count()) return nullptr;
        const int offset = value - static_cast<int>(infos_[static_cast<size_t>(index)].min);
        if (offset < 0 || offset >= static_cast<int>(it->second.size())) return nullptr;
        return it->second[static_cast<size_t>(offset)];
    }
    bool hasEnable() const override { return has_enable_; }
    bool enabled() const override { return enabled_; }
    void setEnabled(bool on) override {
        enabled_ = on;
        ++enable_calls;
    }

private:
    std::vector<hooks::ParamInfo> infos_;
    std::vector<float>            values_;
    std::vector<float>            defaults_;
    std::map<int, std::vector<const char*>> names_;
    bool has_enable_ = false;
    bool enabled_ = true;
};

// Zdroj stavu na pozadani: vraci kopii `state`, kterou test nastavi.
template <class State>
class FakeSnapshotSource final : public hooks::ISnapshotSource<State> {
public:
    State       state{};
    mutable int snapshot_calls = 0;   // kolikrat se stranka ptala (ma to byt jednou za snimek)

    void snapshot(State& out) const override {
        out = state;
        ++snapshot_calls;
    }
};

// Proud stavu: publish() ulozi novy nemenny snimek a zvysi verzi.
template <class State>
class FakeStateStream final : public hooks::IStateStream<State> {
public:
    // Publikuje novy snimek. Vlakno: GUI (test). Chybu nehlasi.
    void publish(State state) {
        latest_ = std::make_shared<const State>(std::move(state));
        ++version_;
    }
    std::shared_ptr<const State> latest() const override { return latest_; }
    uint64_t version() const override { return version_; }

private:
    std::shared_ptr<const State> latest_;
    uint64_t version_ = 0;
};

// Fronta prikazu: prikazy jen uklada do `posted`, aby je test mohl zkontrolovat.
template <class Command>
class FakeCommandQueue final : public hooks::ICommandQueue<Command> {
public:
    std::vector<Command> posted;

    uint64_t post(Command command) override {
        posted.push_back(std::move(command));
        return static_cast<uint64_t>(posted.size());
    }
};

// Sluzba: zadosti provede hned (zmeni stav) a pocita je.
class FakeServiceControl final : public hooks::IServiceControl {
public:
    hooks::ServiceStatus state;
    int start_calls = 0;
    int pause_calls = 0;
    int resume_calls = 0;
    int stop_calls = 0;
    Status start_result;              // co ma start() vratit (vychozi: uspech)

    Status start() override {
        ++start_calls;
        if (!start_result.ok()) return start_result;
        if (state.phase == hooks::ServicePhase::Running || state.phase == hooks::ServicePhase::Waiting) {
            return makeError(ErrorCode::Busy, "service is already running");
        }
        state.phase = hooks::ServicePhase::Running;
        state.paused = false;
        state.error.clear();
        return okStatus();
    }
    void pause() override {
        ++pause_calls;
        state.paused = true;
    }
    void resume() override {
        ++resume_calls;
        state.paused = false;
    }
    void stop() override {
        ++stop_calls;
        state.phase = hooks::ServicePhase::Stopped;
        state.paused = false;
    }
    hooks::ServiceStatus status() const override { return state; }
};

// Systemove dialogy: nic neotviraji. Test vysledek doda pres finish(); take() ho vyda prave jednou.
class FakeDialogs final : public view::Dialogs {
public:
    // Co stranka o dialogu rekla.
    struct Request {
        view::DialogId id = 0;
        std::string    kind;          // "openFile", "openFolder", "saveFile", "openFileTyped"
        std::string    start;         // vychozi slozka nebo cesta
        bool           many = false;
        std::vector<view::FileFilter> filters;
        view::FileCategory category = view::FileCategory::Any;   // jen u "openFileTyped"
    };

    std::vector<Request> requests;    // vsechny zadosti v poradi

    view::DialogId openFile(const std::vector<view::FileFilter>& filters, const std::string& start_dir, bool many) override {
        return add("openFile", start_dir, many, filters);
    }
    view::DialogId openFolder(const std::string& start_dir) override { return add("openFolder", start_dir, false, {}); }
    view::DialogId saveFile(const std::vector<view::FileFilter>& filters, const std::string& start_path) override {
        return add("saveFile", start_path, false, filters);
    }
    bool take(view::DialogId id, std::vector<std::string>& paths) override {
        const auto it = finished_.find(id);
        if (it == finished_.end()) return false;
        paths = it->second;
        finished_.erase(it);
        return true;
    }
    view::DialogId openFileTyped(const view::FileDialogRequest& request) override {
        const view::DialogId id = add("openFileTyped", request.start_dir, request.many, request.filters);
        requests.back().category = request.category;
        return id;
    }
    // Vysledek z finishFiles() ma prednost; jinak jako view::Dialogs (take + metadata souboru).
    bool takeFiles(view::DialogId id, std::vector<view::PickedFileInfo>& files) override {
        const auto it = finished_files_.find(id);
        if (it != finished_files_.end()) {
            files = it->second;
            finished_files_.erase(it);
            return true;
        }
        return view::Dialogs::takeFiles(id, files);
    }
    // "Uzivatel dialog zavrel": prazdny seznam = zrusil. Vlakno: GUI (test). Chybu nehlasi.
    void finish(view::DialogId id, std::vector<std::string> paths) { finished_[id] = std::move(paths); }
    // Totez pro takeFiles() s hotovym typem a velikosti (bez skutecnych souboru na disku).
    // Vlakno: GUI (test). Chybu nehlasi.
    void finishFiles(view::DialogId id, std::vector<view::PickedFileInfo> files) { finished_files_[id] = std::move(files); }

private:
    view::DialogId add(const char* kind, const std::string& start, bool many, const std::vector<view::FileFilter>& filters) {
        Request request;
        request.id = static_cast<view::DialogId>(requests.size()) + 1;
        request.kind = kind;
        request.start = start;
        request.many = many;
        request.filters = filters;
        requests.push_back(request);
        return request.id;
    }
    std::map<view::DialogId, std::vector<std::string>> finished_;
    std::map<view::DialogId, std::vector<view::PickedFileInfo>> finished_files_;
};

// Sestavi JobInfo pro testy seznamu uloh. Vlakno: GUI (test). Chybu nehlasi.
inline hooks::JobInfo makeJob(hooks::JobId id, const char* label, hooks::JobState state, int64_t done = 0, int64_t total = 0) {
    hooks::JobInfo job;
    job.id = id;
    job.label = label ? label : "";
    job.state = state;
    job.progress.done = done;
    job.progress.total = total;
    job.progress.running = state == hooks::JobState::Running;
    return job;
}

}  // namespace ithaca::testkit
