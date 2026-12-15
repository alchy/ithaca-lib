// @component ap_secure
// @purpose   Port DeviceListPort: co ap obal potrebuje od vrstvy identity (stav seznamu, prijeti seznamu protejsku, clenstvi).
// @depends   crypto
// @thread    any
//
// Komu se veri, rozhoduje vrstva L4 (ap::identity); L2 na ni nesmi zaviset (vrstvy jen dolu),
// proto si o rozhodnuti rika timto portem. Implementace: identity::DeviceListKeeper; v testech
// L2 staci mala falesna trida. Vlakno: port se vola z vlakna, ktere obsluhuje obal.
#pragma once

#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/crypto/p256.h>

#include <cstdint>
#include <vector>

namespace ithaca::ap::secure {

class DeviceListPort {
public:
    virtual ~DeviceListPort() = default;

    // Verze a hash seznamu, ktery strana prave drzi. Strana bez seznamu vraci verzi 0 - obal se
    // pak neotevre (ap obal maji jen registrovana zarizeni).
    virtual ListState listState() const = 0;

    // Drzeny seznam ve tvaru signed_device_list ([list_bytes, signature]) - presne prijate bajty,
    // nikdy znovu kodovane.
    virtual std::vector<uint8_t> signedDeviceList() const = 0;

    // Protejsek ohlasil vyssi verzi a poslal svuj seznam: pouzij pravidla prijeti
    // (ap-registry.md, kap. 4). Vraci true jen pri vysledku `accepted`; seznam je pak drzeny
    // (listState() vraci jeho stav). Jinak se nic nemeni.
    virtual bool acceptPeerList(ByteView signed_device_list) = 0;

    // Kontrola 6: je zarizeni s timto id a podpisovym klicem v drzenem seznamu?
    virtual bool isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const = 0;
};

// Port pro relaci mezi dvema ucty (kontakt): protejsek neni v seznamu vlastniho uctu, ale v seznamu
// uctu kontaktu, jehoz uzivatelsky klic strana zna (pripnuty). Vlastni seznam strany odchazi protejsku
// vzdy; seznam protejsku se prijme jen pravidly prijeti proti pripnutemu klici. Implementace:
// identity::ContactPeerPort nad identity::ContactDirectory.
class ContactListPort {
public:
    virtual ~ContactListPort() = default;

    // Seznam, ktery protejsek poslal v obalu: pouzij pravidla prijeti proti pripnutemu klici kontaktu.
    // false = seznam se nepouzije a relace skonci (ListRejected). Starsi seznam, nez strana drzi, je true
    // (o clenstvi pak rozhoduje drzeny, novejsi seznam).
    virtual bool acceptContactList(ByteView signed_device_list) = 0;

    // Kontrola 6 proti seznamu kontaktu, ktery strana drzi po vymene.
    virtual bool isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const = 0;
};

}  // namespace ithaca::ap::secure
