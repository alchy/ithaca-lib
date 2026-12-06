// @component gui
// @purpose   ImageStore: obrazky nad rendererem a fronta aktualizaci z jinych vlaken s rozpoctem na snimek.
// @depends   log, io
// @thread    gui
//
// Fronta je jedina cast sdilena mezi vlakny (kratky zamek jen na vlozeni a vybrani polozek).
// Vse ostatni - tabulka obrazku i volani rendereru - patri vlaknu GUI.
#include <ithaca/gui/images.h>

#include <ithaca/io/native_vfs.h>
#include <ithaca/log/log.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <deque>
#include <mutex>
#include <unordered_map>

namespace ithaca::gui {

namespace {

// Jedna cekajici aktualizace.
struct Pending {
    uint32_t image = 0;
    bool     full = false;                       // true = cely obrazek, false = oblast
    PixelRect region;
    std::shared_ptr<const io::Image> data;
    int      next_row = 0;                       // u cele aktualizace po pruzich: kolik radku uz je nahrano
};

struct Entry {
    render::TextureId texture;
    int      width = 0;
    int      height = 0;
    io::PixelFormat format = io::PixelFormat::Rgba8;
    uint64_t version = 1;
    bool     borrowed = false;     // textura patri nekomu jinemu (wrapTexture): nerusi se a nemeni
};

uint64_t bytesOf(int width, int height, io::PixelFormat format) {
    return static_cast<uint64_t>(width) * static_cast<uint64_t>(height) * static_cast<uint64_t>(io::bytesPerPixel(format));
}

// Vodorovny pruh obrazku jako samostatny obrazek (kopie radku [first_row, first_row + rows)).
io::Image copyRows(const io::Image& source, int first_row, int rows) {
    io::Image out = io::makeImage(source.width, rows, source.format);
    const size_t row_bytes = static_cast<size_t>(out.stride);
    for (int row = 0; row < rows; ++row) {
        std::memcpy(&out.pixels[static_cast<size_t>(row) * row_bytes],
                    &source.pixels[static_cast<size_t>(first_row + row) * static_cast<size_t>(source.stride)], row_bytes);
    }
    return out;
}

}  // namespace

struct ImageStore::State {
    explicit State(render::IRenderer& renderer_ref) : renderer(renderer_ref) {}

    render::IRenderer& renderer;
    std::unordered_map<uint32_t, Entry> entries;       // jen vlakno GUI
    uint32_t next_id = 1;
    uint64_t budget_bytes = 8ull * 1024ull * 1024ull;  // 0 = bez omezeni
    float    budget_ms = 4.f;                          // <= 0 = bez omezeni

    std::mutex mutex;                                   // chrani jen `inbox`
    std::deque<Pending> inbox;                          // sem zapisuji ostatni vlakna
    std::deque<Pending> queue;                          // jen vlakno GUI: prevzate, jeste nenahrane
};

ImageStore::ImageStore(render::IRenderer& renderer) : state_(std::make_unique<State>(renderer)) {}

ImageStore::~ImageStore() {
    for (const auto& entry : state_->entries) {
        if (!entry.second.borrowed) state_->renderer.destroyTexture(entry.second.texture);
    }
}

Result<view::ImageId> ImageStore::load(const std::string& path) {
    Result<io::Image> image = io::loadImage(io::nativeVfs(), path);
    if (!image.ok()) return image.error();
    return create(image.value());
}

Result<view::ImageId> ImageStore::create(const io::Image& image) {
    Result<render::TextureId> texture = state_->renderer.createTexture(image);
    if (!texture.ok()) return texture.error();
    Entry entry;
    entry.texture = texture.value();
    entry.width = image.width;
    entry.height = image.height;
    entry.format = image.format;
    const view::ImageId id{state_->next_id++};
    state_->entries[id.value] = entry;
    return id;
}

Result<view::ImageId> ImageStore::wrapTexture(render::TextureId texture) {
    const render::PixelSize size = state_->renderer.textureSize(texture);
    if (!texture.valid() || size.width <= 0) return makeError(ErrorCode::InvalidArgument, "Images::wrapTexture: unknown texture");
    Entry entry;
    entry.texture = texture;
    entry.width = size.width;
    entry.height = size.height;
    entry.borrowed = true;
    const view::ImageId id{state_->next_id++};
    state_->entries[id.value] = entry;
    return id;
}

Status ImageStore::update(view::ImageId id, const io::Image& image) {
    const auto it = state_->entries.find(id.value);
    if (it == state_->entries.end() || it->second.borrowed) return makeError(ErrorCode::NotFound, "Images::update: unknown image");
    const Status status = state_->renderer.updateTexture(it->second.texture, image);
    if (!status.ok()) return status;
    it->second.width = image.width;
    it->second.height = image.height;
    it->second.format = image.format;
    ++it->second.version;
    return okStatus();
}

void ImageStore::release(view::ImageId id) {
    const auto it = state_->entries.find(id.value);
    if (it == state_->entries.end()) return;
    if (!it->second.borrowed) state_->renderer.destroyTexture(it->second.texture);
    state_->entries.erase(it);
    // Cekajici aktualizace zruseneho obrazku se zahodi pri nahravani (nezname cislo).
}

view::Vec ImageStore::size(view::ImageId id) const {
    const auto it = state_->entries.find(id.value);
    if (it == state_->entries.end()) return {};
    if (it->second.borrowed) {
        // Cizi textura muze zmenit rozmer (cil kresleni po resizeTarget): zeptat se rendereru.
        const render::PixelSize size = state_->renderer.textureSize(it->second.texture);
        return {static_cast<float>(size.width), static_cast<float>(size.height)};
    }
    return {static_cast<float>(it->second.width), static_cast<float>(it->second.height)};
}

void ImageStore::postUpdate(view::ImageId id, std::shared_ptr<const io::Image> full_image) {
    Pending pending;
    pending.image = id.value;
    pending.full = true;
    pending.data = std::move(full_image);
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->inbox.push_back(std::move(pending));
}

void ImageStore::postRegion(view::ImageId id, PixelRect region, std::shared_ptr<const io::Image> part) {
    Pending pending;
    pending.image = id.value;
    pending.full = false;
    pending.region = region;
    pending.data = std::move(part);
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->inbox.push_back(std::move(pending));
}

uint64_t ImageStore::version(view::ImageId id) const {
    const auto it = state_->entries.find(id.value);
    return it == state_->entries.end() ? 0 : it->second.version;
}

void ImageStore::setUploadBudget(int max_megabytes_per_frame, float max_ms_per_frame) {
    state_->budget_bytes = max_megabytes_per_frame > 0 ? static_cast<uint64_t>(max_megabytes_per_frame) * 1024ull * 1024ull : 0;
    state_->budget_ms = max_ms_per_frame;
}

UploadReport ImageStore::pumpUploads() {
    State& s = *state_;
    UploadReport report;

    // 1. Prevzit nove polozky. Nova CELA aktualizace rusi vse starsi pro tentyz obrazek - i
    //    rozpracovanou (jeji pruhy by stejne prepsala).
    std::deque<Pending> arrived;
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        arrived.swap(s.inbox);
    }
    for (Pending& pending : arrived) {
        if (pending.full) {
            const uint32_t image = pending.image;
            s.queue.erase(std::remove_if(s.queue.begin(), s.queue.end(), [image](const Pending& old) { return old.image == image; }),
                          s.queue.end());
        }
        s.queue.push_back(std::move(pending));
    }

    // 2. Nahravat od nejstarsi, dokud zbyva rozpocet. Prvni nahrani snimku probehne vzdy.
    const auto started = std::chrono::steady_clock::now();
    auto overBudget = [&]() {
        if (report.uploads == 0) return false;
        if (s.budget_bytes > 0 && report.bytes >= s.budget_bytes) return true;
        if (s.budget_ms > 0.f) {
            const float elapsed_ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - started).count();
            if (elapsed_ms >= s.budget_ms) return true;
        }
        return false;
    };

    while (!s.queue.empty() && !overBudget()) {
        Pending& pending = s.queue.front();
        const auto it = s.entries.find(pending.image);
        if (it == s.entries.end() || it->second.borrowed || !pending.data || !pending.data->valid()) {
            LOG_WARN("gui", "image update dropped: %s", it == s.entries.end() || it->second.borrowed ? "unknown image" : "invalid data");
            s.queue.pop_front();
            continue;
        }
        Entry& entry = it->second;
        const io::Image& data = *pending.data;

        if (!pending.full) {
            // Oblast: cela najednou.
            const bool fits = pending.region.width == data.width && pending.region.height == data.height;
            const Status status = fits ? s.renderer.updateTextureRegion(entry.texture, pending.region.x, pending.region.y, data)
                                       : makeError(ErrorCode::InvalidArgument, "region size differs from the image part");
            if (status.ok()) {
                ++report.uploads;
                report.bytes += bytesOf(data.width, data.height, data.format);
                ++entry.version;
            } else {
                LOG_WARN("gui", "image region update dropped: %s", errorText(status).c_str());
            }
            s.queue.pop_front();
            continue;
        }

        const bool same_shape = data.width == entry.width && data.height == entry.height && data.format == entry.format;
        if (!same_shape) {
            // Zmena rozmeru nebo formatu: textura se zalozi znovu, proto najednou.
            const Status status = s.renderer.updateTexture(entry.texture, data);
            if (status.ok()) {
                ++report.uploads;
                report.bytes += bytesOf(data.width, data.height, data.format);
                entry.width = data.width;
                entry.height = data.height;
                entry.format = data.format;
                ++entry.version;
            } else {
                LOG_WARN("gui", "image update dropped: %s", errorText(status).c_str());
            }
            s.queue.pop_front();
            continue;
        }

        // Cela aktualizace se stejnym tvarem: po pruzich, kolik se vejde do zbytku rozpoctu.
        const uint64_t row_bytes = bytesOf(data.width, 1, data.format);
        int rows = data.height - pending.next_row;
        if (s.budget_bytes > 0) {
            const uint64_t left = s.budget_bytes > report.bytes ? s.budget_bytes - report.bytes : 0;
            const int affordable = static_cast<int>(std::min<uint64_t>(left / row_bytes, static_cast<uint64_t>(rows)));
            rows = std::max(affordable, report.uploads == 0 ? 1 : 0);
        }
        if (rows <= 0) break;                          // do rozpoctu se uz nevejde ani radek
        Status status;
        if (pending.next_row == 0 && rows == data.height) {
            status = s.renderer.updateTexture(entry.texture, data);
        } else {
            status = s.renderer.updateTextureRegion(entry.texture, 0, pending.next_row, copyRows(data, pending.next_row, rows));
        }
        if (!status.ok()) {
            LOG_WARN("gui", "image update dropped: %s", errorText(status).c_str());
            s.queue.pop_front();
            continue;
        }
        ++report.uploads;
        report.bytes += row_bytes * static_cast<uint64_t>(rows);
        pending.next_row += rows;
        if (pending.next_row >= data.height) {
            ++entry.version;
            s.queue.pop_front();
        }
    }

    report.pending = static_cast<int>(s.queue.size());
    return report;
}

render::TextureId ImageStore::textureOf(view::ImageId id) const {
    const auto it = state_->entries.find(id.value);
    return it == state_->entries.end() ? render::TextureId{} : it->second.texture;
}

int ImageStore::count() const { return static_cast<int>(state_->entries.size()); }

}  // namespace ithaca::gui
