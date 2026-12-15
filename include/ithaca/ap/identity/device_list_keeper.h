// @component apssh_identity
// @purpose   DeviceListKeeper: drzeny seznam zarizeni uctu v pameti, pravidla prijeti s logem a port DeviceListPort pro apssh obal.
// @depends   core, log, apssh_secure
// @thread    any
//
// Jedno misto, ktere na zarizeni (i na relay) rozhoduje, ktery seznam plati. Kazdy seznam -
// z disku, od relay, od protejsku v apssh obalu, vlastni novy podpis - jde pres accept() a tim
// pres pravidla prijeti (apssh-registry.md, kap. 4). Trida nic neuklada: po Accepted si volajici
// (L6 pres sve uloziste) vezme signedList() a zapise ho; changeCount() rika, ze je co ukladat.
// Bez I/O. Vlakno: jedna instance patri jednomu vlaknu; mimo RT.
#pragma once

#include <ithaca/apssh/identity/device_list.h>
#include <ithaca/apssh/secure/device_list_port.h>
#include <ithaca/core/result.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <vector>

namespace ithaca::apssh::identity {

// Odkud seznam prisel (vycet list_source katalogu logu).
enum class ListSource : uint8_t {
    Local,    // nacteny z disku nebo prave podepsany timto zarizenim
    Relay,    // od relay (hello, device_list_update, device_add_result)
    Peer,     // od protejsku uvnitr apssh obalu
    Device,   // od zarizeni (pohled relay: hello, account_init, device_add_approve)
};

// "local", "relay", "peer", "device". Vlakno: libovolne, RT-SAFE.
const char* listSourceName(ListSource source) noexcept;

class DeviceListKeeper final : public secure::DeviceListPort {
public:
    // `logger` smi byt nullptr (nelogovat); jinak musi prezit tento objekt.
    explicit DeviceListKeeper(Account account, log::Logger* logger = nullptr);

    const Account& account() const noexcept { return account_; }
    // Zmeni logger (nullptr = nelogovat); novy logger musi prezit tento objekt.
    void setLogger(log::Logger* logger) noexcept { logger_ = logger; }

    // Pouzije pravidla prijeti na prijaty signed_device_list. Pri Accepted se seznam stane
    // drzenym. Zapise udalost device_list_accepted / _unchanged / _rejected (kanal apssh.identity).
    // Chyba (Result): Internal; vysledek pravidel je navratova hodnota.
    Result<ListVerdict> accept(ByteView signed_device_list, ListSource source);

    // Drzi zarizeni nejaky seznam?
    bool hasList() const noexcept { return !signed_list_.empty(); }
    // Drzeny seznam (plati jen kdyz hasList()).
    const DeviceList&           list() const noexcept { return list_; }
    const std::vector<uint8_t>& listBytes() const noexcept { return list_bytes_; }
    const std::vector<uint8_t>& signedList() const noexcept { return signed_list_; }
    const crypto::Sha256Digest& listHash() const noexcept { return list_hash_; }
    // Kolikrat se drzeny seznam zmenil (kazde Accepted); volajici podle toho uklada.
    uint64_t changeCount() const noexcept { return change_count_; }

    // ---- secure::DeviceListPort (vola apssh obal) ----
    secure::ListState    listState() const override;
    std::vector<uint8_t> signedDeviceList() const override;
    bool                 acceptPeerList(ByteView signed_device_list) override;   // accept(..., ListSource::Peer)
    bool                 isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const override;

private:
    Account              account_;
    log::Logger*         logger_ = nullptr;
    DeviceList           list_;
    std::vector<uint8_t> list_bytes_;
    std::vector<uint8_t> signed_list_;
    crypto::Sha256Digest list_hash_{};
    uint64_t             change_count_ = 0;
};

}  // namespace ithaca::apssh::identity
