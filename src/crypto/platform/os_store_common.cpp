// @component crypto_platform
// @purpose   Spolecne pomocne funkce vnitrniho portu uloziste OS (vsechny platformy): cteni soukromeho souboru znacky a vyhodnoceni, zda je par klicu cely.
// @depends   io
// @thread    any
//
// Proc ne v io: readPrivateSmallFile jen mapuje volna prava na VerificationFailed (smlouva
// crypto_platform); cteni samo je io::readPrivateFile. Verejna funkce v io by kvuli mapovani kodu
// chyby pridala API, C ABI i Python bez noveho chovani.
#include "os_store.h"

#include <ithaca/io/private_file.h>

#include <string>
#include <vector>

namespace ithaca::crypto::platform {

Result<std::vector<uint8_t>> readPrivateSmallFile(const std::string& path, size_t max_bytes) {
    const Result<bool> is_private = io::isPrivateFile(path);
    if (!is_private.ok()) return is_private.error();
    // Predbezna kontrola jen kvuli kodu chyby: volna prava = VerificationFailed (io vraci Io).
    if (!is_private.value()) return makeError(ErrorCode::VerificationFailed, "file is not private to the user: " + path);
    // Samotne cteni (bez nasledovani odkazu, mez velikosti) dela io::readPrivateFile (cteni soukromeho souboru z main).
    return io::readPrivateFile(path, max_bytes);
}

Status classifyPairPresence(const Status& sign, const Status& agree, std::string_view kind) {
    if (sign.ok() && agree.ok()) return okStatus();
    const bool sign_missing = !sign.ok() && sign.code == ErrorCode::NotFound;
    const bool agree_missing = !agree.ok() && agree.code == ErrorCode::NotFound;
    if (sign_missing && agree_missing) return makeError(ErrorCode::NotFound, std::string(kind) + ": key not found");
    // Pulka paru (pad mezi zalozenim klicu): Format, ne NotFound - jinak by open() zakladal druhy klic
    // se stejnym jmenem. Uklidi ji deleteKeys.
    if ((sign_missing && agree.ok()) || (agree_missing && sign.ok())) {
        return makeError(ErrorCode::Format, std::string(kind) + ": partial key pair (call deleteKeys)");
    }
    return !sign.ok() && !sign_missing ? sign : agree;   // jina chyba (Device, Unsupported) ma prednost
}

}  // namespace ithaca::crypto::platform
