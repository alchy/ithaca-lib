// @component ap_identity
// @purpose   ContactDirectory: registr kontaktu na zarizeni - pripnuty uzivatelsky klic a podepsany seznam zarizeni kazdeho kontaktu; port ap obalu pro relace mezi ucty.
// @depends   core, crypto, ap_secure
// @thread    any
//
// Aplikace, ktera kontakty nabizi (chat), zaznam vyplni po osobnim parovani: `pin(klic, seznam)` z baliku
// pozvanky (klic je pripnuty, `user_id` a `realm` se berou z PODEPSANEHO seznamu, ne z cizich udaju). Dal
// se seznam kontaktu obnovuje jen pravidly prijeti proti pripnutemu klici (`update`: podpis, vyssi verze,
// retez u +1, stejna verze jen shodne bajty, nizsi se zahodi). Knihovna z registru rozhoduje o prichozich a
// odchozich relacich s ucty kontaktu a obal v relaci jim overuje protejsek (ContactPeerPort). Nezna
// jmeno aplikace ani stavy kontaktu (aktivni / zablokovany): aplikace zaznam smaze, kdyz kontakt konci.
//
// Pravidla registru (docs/api/ap_identity.md): zarizeni smi patrit jedinemu kontaktu (seznam, jehoz
// zarizeni uz drzi jiny kontakt, se odmitne); zmena pripnuteho klice stejneho `user_id` se nepripusti
// (aplikace musi kontakt smazat a pripnout vedome znovu). Disjunktnost s vlastnimi seznamy a dalsi
// pravidla zaznamu kontaktu (vlastni ucet, zablokovani) hlida aplikace.
// Vlakno: libovolne (vnitrni zamek); metody vraci kopie. Bez I/O.
#pragma once

#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/device_list_port.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/p256.h>

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::identity {

// Jeden kontakt: pripnuty klic a posledni prijaty podepsany seznam (presne prijate bajty).
struct ContactRecord {
    std::string           user_id;                // z podepsaneho seznamu
    std::string           realm;                  // z podepsaneho seznamu
    crypto::P256PublicKey user_public_key{};      // pripnuty klic
    std::vector<uint8_t>  signed_device_list;
    std::vector<uint8_t>  list_bytes;
    crypto::Sha256Digest  list_hash{};
    DeviceList            list;                   // rozebrany obsah seznamu
};

class ContactDirectory {
public:
    // Pripne klic a prvni seznam kontaktu. Chyba: VerificationFailed (podpis neplati, seznam neprosel
    // pravidly, pripnuty klic stejneho `user_id` je jiny), InvalidArgument (zarizeni drzi jiny kontakt),
    // Format (obal nebo obsah seznamu). Totez znovu se stejnym klicem = update (vrati zaznam).
    Result<ContactRecord> pin(const crypto::P256PublicKey& user_public_key, ByteView signed_device_list);

    // Novejsi seznam kontaktu proti pripnutemu klici. Vysledek pravidel prijeti (Accepted = zaznam
    // se zmenil). Chyba: NotFound (kontakt neni), InvalidArgument (zarizeni novych verzi drzi jiny kontakt).
    Result<ListVerdict> update(std::string_view user_id, ByteView signed_device_list);

    // Smaze kontakt (pripnuty klic i seznam). Vrati, zda tam byl.
    bool remove(std::string_view user_id);

    std::optional<ContactRecord> find(std::string_view user_id) const;
    // Kontakt, v jehoz drzenem seznamu je zarizeni (bez ohledu na podpisovy klic).
    std::optional<ContactRecord> findByDevice(const DeviceId& device_id) const;
    std::vector<ContactRecord>   list() const;
    // Kolikrat se registr zmenil (pin / zmena seznamu / smazani).
    uint64_t changeCount() const;

private:
    Result<ContactRecord> accept(const crypto::P256PublicKey& user_public_key, ByteView signed_device_list,
                                 const ContactRecord* held, ListVerdict& verdict);
    bool overlaps(const DeviceList& list, std::string_view except_user) const;

    mutable std::mutex                  mutex_;
    std::map<std::string, ContactRecord> contacts_;
    uint64_t                            changes_ = 0;
};

// Port ap obalu pro relaci s jednim kontaktem (ContactListPort): seznam, ktery protejsek v obalu poslal,
// projde `ContactDirectory::update`; clenstvi se meri proti drzenemu seznamu. Zapamatuje si, jestli obal
// prinesl novejsi seznam (aby ho aplikace mohla ulozit).
class ContactPeerPort final : public secure::ContactListPort {
public:
    ContactPeerPort(ContactDirectory& directory, std::string user_id);

    bool acceptContactList(ByteView signed_device_list) override;
    bool isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const override;

    const std::string& userId() const noexcept { return user_id_; }
    // Kolikrat obal prinesl novejsi seznam (Accepted); `signedList()` a `version()` jsou posledni z nich.
    uint64_t                    changeCount() const noexcept { return changes_; }
    const std::vector<uint8_t>& signedList() const noexcept { return signed_list_; }
    uint32_t                    version() const noexcept { return version_; }

private:
    ContactDirectory&    directory_;
    std::string          user_id_;
    uint64_t             changes_ = 0;
    std::vector<uint8_t> signed_list_;
    uint32_t             version_ = 0;
};

}  // namespace ithaca::ap::identity
