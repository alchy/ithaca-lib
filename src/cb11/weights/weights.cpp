// @component cb11_weights
// @purpose   Implementace SHA-256 a zero-copy parseru 64B-zarovnaneho formatu .cb11bin.
// @depends   -
// @thread    any
#include <ithaca/cb11/weights.h>

#include <cstring>
#include <nlohmann/json.hpp>

namespace ithaca::cb11 {

namespace {

inline uint32_t rotr32(uint32_t x, uint32_t n) noexcept {
    return (x >> n) | (x << (32u - n));
}

inline uint32_t readU32LE(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

inline uint64_t readU64LE(const uint8_t* p) noexcept {
    return static_cast<uint64_t>(readU32LE(p))
         | (static_cast<uint64_t>(readU32LE(p + 4)) << 32);
}

constexpr std::array<uint32_t, 64> kSha256K = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

void sha256Compress(std::array<uint32_t, 8>& h, const uint8_t block[64]) noexcept {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = (static_cast<uint32_t>(block[i * 4 + 0]) << 24)
             | (static_cast<uint32_t>(block[i * 4 + 1]) << 16)
             | (static_cast<uint32_t>(block[i * 4 + 2]) << 8)
             |  static_cast<uint32_t>(block[i * 4 + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        const uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];

    for (int i = 0; i < 64; ++i) {
        const uint32_t s1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        const uint32_t ch = (e & f) ^ ((~e) & g);
        const uint32_t t1 = hh + s1 + ch + kSha256K[static_cast<std::size_t>(i)] + w[i];
        const uint32_t s0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        const uint32_t t2 = s0 + maj;

        hh = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

}  // namespace

std::array<uint8_t, 32> sha256(std::span<const uint8_t> data) noexcept {
    std::array<uint32_t, 8> h = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
    };

    const uint8_t* ptr = data.data();
    std::size_t rem = data.size();
    while (rem >= 64) {
        sha256Compress(h, ptr);
        ptr += 64;
        rem -= 64;
    }

    uint8_t tail[128] = {};
    if (rem > 0) std::memcpy(tail, ptr, rem);
    tail[rem] = 0x80u;
    const std::size_t padLen = (rem < 56) ? 64u : 128u;
    const uint64_t bitLen = static_cast<uint64_t>(data.size()) * 8u;
    for (int i = 0; i < 8; ++i) {
        tail[padLen - 8 + static_cast<std::size_t>(i)] = static_cast<uint8_t>((bitLen >> (56 - 8 * i)) & 0xFFu);
    }

    sha256Compress(h, tail);
    if (padLen == 128u) sha256Compress(h, tail + 64);

    std::array<uint8_t, 32> out{};
    for (std::size_t i = 0; i < 8; ++i) {
        out[i * 4 + 0] = static_cast<uint8_t>((h[i] >> 24) & 0xFFu);
        out[i * 4 + 1] = static_cast<uint8_t>((h[i] >> 16) & 0xFFu);
        out[i * 4 + 2] = static_cast<uint8_t>((h[i] >> 8) & 0xFFu);
        out[i * 4 + 3] = static_cast<uint8_t>(h[i] & 0xFFu);
    }
    return out;
}

ithaca::Result<Cb11BinView> Cb11BinView::parse(std::span<const std::byte> buffer, bool verifySha256) {
    if (buffer.size() < kCb11BinHeaderSize) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: truncated header");
    }

    const auto* raw = reinterpret_cast<const uint8_t*>(buffer.data());
    static constexpr uint8_t kMagic[8] = {'C', 'B', '1', '1', 'B', 'I', 'N', '\0'};
    if (std::memcmp(raw, kMagic, 8) != 0) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: invalid magic bytes");
    }

    const uint32_t version = readU32LE(raw + 8);
    if (version != kCb11BinVersion) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: unsupported format version");
    }

    const uint32_t modelKindRaw = readU32LE(raw + 12);
    const uint64_t jsonLen = readU64LE(raw + 16);
    const uint64_t dataOffset = readU64LE(raw + 24);

    if (dataOffset < kCb11BinHeaderSize + jsonLen || dataOffset > buffer.size()) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: invalid json_len or data_offset");
    }
    if ((dataOffset % kCb11BinAlignment) != 0) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: data_offset is not 64-byte aligned");
    }

    Cb11BinView view;
    if (modelKindRaw == 1u) view.modelKind_ = ModelKind::Kg2Net;
    else if (modelKindRaw == 2u) view.modelKind_ = ModelKind::SearchViewNet;
    else if (modelKindRaw == 3u) view.modelKind_ = ModelKind::AstNet;
    else view.modelKind_ = ModelKind::Unknown;

    std::memcpy(view.dataSha256_.data(), raw + 32, 32);

    const std::size_t dataSize = buffer.size() - static_cast<std::size_t>(dataOffset);
    const uint8_t* dataBase = raw + static_cast<std::size_t>(dataOffset);

    if (verifySha256) {
        const auto actualSha = sha256(std::span<const uint8_t>(dataBase, dataSize));
        if (actualSha != view.dataSha256_) {
            return ithaca::makeError(ithaca::ErrorCode::VerificationFailed, "cb11bin: SHA-256 mismatch");
        }
    }

    const std::string_view jsonStr(reinterpret_cast<const char*>(raw + kCb11BinHeaderSize),
                                   static_cast<std::size_t>(jsonLen));
    const auto meta = nlohmann::json::parse(jsonStr.begin(), jsonStr.end(), nullptr, /*allow_exceptions=*/false);
    if (meta.is_discarded() || !meta.is_object()) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: invalid metadata JSON");
    }

    if (meta.contains("config") && meta["config"].is_object()) {
        view.configJson_ = meta["config"].dump();
    } else {
        view.configJson_ = "{}";
    }

    if (!meta.contains("tensors") || !meta["tensors"].is_array()) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: metadata missing tensors array");
    }

    const auto& tensors = meta["tensors"];
    view.entries_.reserve(tensors.size());
    view.indexByName_.reserve(tensors.size());

    for (const auto& t : tensors) {
        if (!t.is_object() || !t.contains("name") || !t.contains("dtype") ||
            !t.contains("shape") || !t.contains("offset") || !t.contains("nbytes")) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: malformed tensor entry");
        }
        const std::string dtype = t["dtype"].get<std::string>();
        if (dtype != "f32") {
            return ithaca::makeError(ithaca::ErrorCode::Unsupported, "cb11bin: only f32 tensors are supported");
        }

        const uint64_t offset = t["offset"].get<uint64_t>();
        const uint64_t nbytes = t["nbytes"].get<uint64_t>();
        if ((offset % kCb11BinAlignment) != 0) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: tensor offset is not 64-byte aligned");
        }
        if ((nbytes % sizeof(float)) != 0) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: tensor nbytes not divisible by 4");
        }
        if (offset > dataSize || nbytes > dataSize - offset) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: tensor out of bounds");
        }

        Entry entry;
        entry.name = t["name"].get<std::string>();
        uint64_t expectedNumel = 1;
        for (const auto& dim : t["shape"]) {
            const int64_t d = dim.get<int64_t>();
            if (d < 0) {
                return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: negative tensor dimension");
            }
            entry.shape.push_back(d);
            expectedNumel *= static_cast<uint64_t>(d);
        }
        if (expectedNumel * sizeof(float) != nbytes) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "cb11bin: tensor shape/nbytes mismatch");
        }

        entry.ptr = reinterpret_cast<const float*>(dataBase + static_cast<std::size_t>(offset));
        entry.numel = static_cast<std::size_t>(expectedNumel);

        const std::size_t idx = view.entries_.size();
        view.indexByName_[entry.name] = idx;
        view.entries_.push_back(std::move(entry));
    }

    return view;
}

bool Cb11BinView::hasTensor(std::string_view name) const noexcept {
    return indexByName_.find(std::string(name)) != indexByName_.end();
}

ithaca::Result<TensorView> Cb11BinView::tensor(std::string_view name) const {
    const auto it = indexByName_.find(std::string(name));
    if (it == indexByName_.end()) {
        return ithaca::makeError(ithaca::ErrorCode::NotFound, "cb11bin: missing tensor " + std::string(name));
    }
    const Entry& e = entries_[it->second];
    return TensorView{
        .name = e.name,
        .shape = e.shape,
        .data = std::span<const float>(e.ptr, e.numel),
    };
}

std::vector<std::string> Cb11BinView::tensorNames() const {
    std::vector<std::string> names;
    names.reserve(entries_.size());
    for (const auto& e : entries_) names.push_back(e.name);
    return names;
}

}  // namespace ithaca::cb11
