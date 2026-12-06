// @component midi_port
// @purpose   Falesny MIDI vstup v pameti pro testy knihovny i aplikaci (bez ovladace).
// @depends   -
// @thread    any
//
// Pouziti v testu: nastav seznam portu, predej FakeMidiBackend misto skutecneho adapteru
// a zpravy posilej metodou send(). Trida neni vlaknove bezpecnejsi nez skutecny adapter:
// open/close vola jedno vlakno, send() smi volat jine vlakno jen mezi open a close.
#pragma once

#include <ithaca/midi/midi_backend.h>
#include <ithaca/midi/port_names.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::midi {

class FakeMidiBackend final : public IMidiBackend {
public:
    // Nastavi surova jmena portu, ktera "hlasi system" (duplicity se zjednoznacni jako
    // u skutecneho adapteru). Vlakno: testovaci. Chyba: zadna.
    void setPorts(std::vector<std::string> raw_names) { raw_ports_ = std::move(raw_names); }

    // Zapne nebo vypne podporu virtualniho portu (vychozi zapnuto; Windows ji nema).
    // Vlakno: testovaci. Chyba: zadna.
    void setVirtualSupported(bool supported) { virtual_supported_ = supported; }

    // Doruci zpravu prijemci otevreneho portu, jako by prisla z ovladace.
    // Vlakno: libovolne mezi open a close. Chyba: vraci false, kdyz port neni otevreny.
    bool send(const uint8_t* bytes, size_t count, double delta_s = 0.0) {
        if (sink_ == nullptr) return false;
        sink_->onMidi(bytes, count, delta_s);
        ++sent_count_;
        return true;
    }

    // Zkratka pro tribajtovou zpravu, napr. sendMessage(0x90, 60, 100).
    // Vlakno: libovolne mezi open a close. Chyba: vraci false, kdyz port neni otevreny.
    bool sendMessage(uint8_t status, uint8_t data1, uint8_t data2) {
        const uint8_t bytes[3] = {status, data1, data2};
        return send(bytes, 3);
    }

    // Pocet zprav dorucenych od vytvoreni objektu. Vlakno: testovaci. Chyba: zadna.
    int sentCount() const { return sent_count_; }

    // Kolikrat se volalo ports() - test tim overi, ze aplikace nevycita porty kazdy snimek.
    // Vlakno: testovaci. Chyba: zadna.
    int portsCallCount() const { return ports_call_count_; }

    // --- IMidiBackend (popis metod je u rozhrani v midi_backend.h) ----------------------
    std::vector<std::string> ports() override {
        ++ports_call_count_;
        return uniqueNames(raw_ports_);
    }

    bool open(const std::string& name, IMidiSink& sink) override {
        close();
        if (findPort(uniqueNames(raw_ports_), name) < 0) return false;
        sink_ = &sink;
        port_name_ = name;
        return true;
    }

    bool openVirtual(const std::string& name, IMidiSink& sink) override {
        close();
        if (!virtual_supported_) return false;
        sink_ = &sink;
        port_name_ = name + " (virtual)";
        return true;
    }

    void close() override {
        sink_ = nullptr;
        port_name_.clear();
    }

    bool isOpen() const override { return sink_ != nullptr; }
    std::string portName() const override { return port_name_; }

private:
    std::vector<std::string> raw_ports_;
    bool virtual_supported_ = true;
    IMidiSink* sink_ = nullptr;
    std::string port_name_;
    int sent_count_ = 0;
    int ports_call_count_ = 0;
};

} // namespace ithaca::midi
