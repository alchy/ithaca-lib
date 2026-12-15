// @component apssh_secure
// @purpose   Port DeviceListPort: co apssh obal potrebuje od vrstvy identity (stav seznamu, prijeti seznamu protejsku, clenstvi).
// @depends   crypto
// @thread    any
//
// Komu se veri, rozhoduje vrstva L4 (apssh::identity); L2 na ni nesmi zaviset (vrstvy jen dolu),
// proto si o rozhodnuti rika timto portem. Implementace: identity::DeviceListKeeper; v testech
// L2 staci mala falesna trida. Vlakno: port se vola z vlakna, ktere obsluhuje obal.
#pragma once

#include <ithaca/apssh/secure/auth_frame.h>
#include <ithaca/apssh/secure/types.h>
#include <ithaca/crypto/p256.h>

#include <cstdint>
#include <vector>

namespace ithaca::apssh::secure {

class DeviceListPort {
public:
    virtual ~DeviceListPort() = default;

    // Verze a hash seznamu, ktery strana prave drzi. Strana bez seznamu vraci verzi 0 - obal se
    // pak neotevre (apssh obal maji jen registrovana zarizeni).
    virtual ListState listState() const = 0;

    // Drzeny seznam ve tvaru signed_device_list ([list_bytes, signature]) - presne prijate bajty,
    // nikdy znovu kodovane.
    virtual std::vector<uint8_t> signedDeviceList() const = 0;

    // Protejsek ohlasil vyssi verzi a poslal svuj seznam: pouzij pravidla prijeti
    // (apssh-registry.md, kap. 4). Vraci true jen pri vysledku `accepted`; seznam je pak drzeny
    // (listState() vraci jeho stav). Jinak se nic nemeni.
    virtual bool acceptPeerList(ByteView signed_device_list) = 0;

    // Kontrola 6: je zarizeni s timto id a podpisovym klicem v drzenem seznamu?
    virtual bool isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const = 0;
};

}  // namespace ithaca::apssh::secure
