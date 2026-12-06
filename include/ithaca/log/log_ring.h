// @component log
// @purpose   Kruhovy buffer poslednich zaznamu logu pro stranku logu v GUI (bez zavislosti na GUI).
// @depends   -
// @thread    any
//
// Pouziti:
//   ithaca::log::LogRing ring(256);
//   ring.attach(ithaca::log::Logger::instance());   // od ted se do bufferu sypou zaznamy
//   ...
//   std::vector<LogEntry> lines = ring.snapshot();  // GUI vlakno si precte kopii
//
// Zapisuje libovolne vlakno, ktere loguje (pres odberatele loggeru), cte typicky GUI vlakno.
// Vse je chraneno jednim kratkym zamkem.
#pragma once

#include <ithaca/log/log.h>

#include <mutex>
#include <vector>

namespace ithaca::log {

class LogRing {
public:
    // Vytvori buffer na `capacity` zaznamu (nejmene 1). Vlakno: libovolne mimo RT (alokuje).
    explicit LogRing(int capacity = 256);
    // Odhlasi se od loggeru (pokud je pripojen). Vlakno: libovolne mimo RT, ne z odberatele.
    ~LogRing();
    LogRing(const LogRing&) = delete;
    LogRing& operator=(const LogRing&) = delete;

    // Pripoji buffer k loggeru jako odberatele; predchozi pripojeni zrusi. Logger musi zit dele
    // nez toto pripojeni (pred znicenim loggeru zavolej detach). Vlakno: libovolne mimo RT, ne
    // z odberatele. Chyba: vraci false, kdyz logger pripojeni odmitl.
    bool attach(Logger& logger);
    // Odpoji buffer od loggeru; ulozene zaznamy zustavaji. Po navratu uz do bufferu nikdo nepise.
    // Vlakno: libovolne mimo RT, ne z odberatele. Chybu nehlasi.
    void detach();

    // Zapise zaznam; pri plnem bufferu prepise nejstarsi. Vlakno: libovolne mimo RT (zamek, kopie
    // retezcu). Chybu nehlasi.
    void push(const LogEntry& entry);

    // Zkopiruje nejvys max_count NEJNOVEJSICH zaznamu do `out` v casovem poradi (nejstarsi prvni).
    // Vraci pocet zkopirovanych. Vlakno: libovolne mimo RT. Chyba: max_count <= 0 nebo out == nullptr -> 0.
    int snapshot(LogEntry* out, int max_count) const;
    // Vsechny ulozene zaznamy v casovem poradi. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
    std::vector<LogEntry> snapshot() const;

    // Pocet ulozenych zaznamu (0 az capacity). Vlakno: libovolne mimo RT. Chybu nehlasi.
    int size() const;
    // Kapacita bufferu. Vlakno: libovolne. Chybu nehlasi.
    int capacity() const noexcept;
    // Zahodi vsechny ulozene zaznamy. Vlakno: libovolne mimo RT. Chybu nehlasi.
    void clear();

private:
    mutable std::mutex    mutex_;
    std::vector<LogEntry> entries_;       // pevna delka = kapacita
    int                   head_ = 0;      // index pro dalsi zapis
    int                   size_ = 0;      // pocet platnych zaznamu

    Logger*              attached_logger_ = nullptr;
    Logger::SubscriberId subscriber_id_ = 0;
};

}  // namespace ithaca::log
