// @component gui
// @purpose   Implementace CameraCapture nad SDL3 SDL_Camera s automatickou konverzi do RGBA8 pro zivy nahled a offline dekodovani QR kodu.
// @depends   -
// @thread    gui
#include <ithaca/gui/camera.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_camera.h>

#include <cstring>
#include <utility>

namespace ithaca::gui {

namespace {

bool ensureCameraSubsystemInitialized() noexcept {
    if ((SDL_WasInit(SDL_INIT_CAMERA) & SDL_INIT_CAMERA) != 0) {
        return true;
    }
    return SDL_InitSubSystem(SDL_INIT_CAMERA);
}

}  // namespace

struct CameraCapture::Impl {
    SDL_Camera* camera = nullptr;
    std::string name;
};

CameraCapture::CameraCapture() : impl_(std::make_unique<Impl>()) {}

CameraCapture::~CameraCapture() {
    close();
}

CameraCapture::CameraCapture(CameraCapture&&) noexcept = default;
CameraCapture& CameraCapture::operator=(CameraCapture&&) noexcept = default;

std::vector<CameraDeviceInfo> CameraCapture::listDevices() {
    std::vector<CameraDeviceInfo> out;
    if (!ensureCameraSubsystemInitialized()) {
        return out;
    }
    int count = 0;
    SDL_CameraID* devs = SDL_GetCameras(&count);
    if (devs == nullptr || count <= 0) {
        if (devs != nullptr) SDL_free(devs);
        return out;
    }
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const char* cname = SDL_GetCameraName(devs[i]);
        out.push_back(CameraDeviceInfo{
            static_cast<uint32_t>(devs[i]),
            cname != nullptr ? std::string(cname) : ("Camera " + std::to_string(i + 1)),
        });
    }
    SDL_free(devs);
    return out;
}

Status CameraCapture::open(uint32_t device_id, int preferred_width, int preferred_height) {
    close();
    if (!ensureCameraSubsystemInitialized()) {
        return makeError(ErrorCode::Device, std::string("SDL_INIT_CAMERA failed: ") + SDL_GetError());
    }

    SDL_CameraID target_id = static_cast<SDL_CameraID>(device_id);
    if (target_id == 0) {
        int count = 0;
        SDL_CameraID* devs = SDL_GetCameras(&count);
        if (devs == nullptr || count <= 0) {
            if (devs != nullptr) SDL_free(devs);
            return makeError(ErrorCode::NotFound, "No camera device available");
        }
        target_id = devs[0];
        SDL_free(devs);
    }

    SDL_CameraSpec desired{};
    desired.format = SDL_PIXELFORMAT_RGBA32;
    desired.colorspace = SDL_COLORSPACE_SRGB;
    desired.width = preferred_width > 0 ? preferred_width : 640;
    desired.height = preferred_height > 0 ? preferred_height : 480;
    desired.framerate_numerator = 30;
    desired.framerate_denominator = 1;

    SDL_Camera* cam = SDL_OpenCamera(target_id, &desired);
    if (cam == nullptr) {
        return makeError(ErrorCode::Device, std::string("SDL_OpenCamera failed: ") + SDL_GetError());
    }
    const char* cname = SDL_GetCameraName(target_id);
    impl_->camera = cam;
    impl_->name = cname != nullptr ? std::string(cname) : std::string("Camera");
    return {};
}

void CameraCapture::close() noexcept {
    if (impl_ != nullptr && impl_->camera != nullptr) {
        SDL_CloseCamera(impl_->camera);
        impl_->camera = nullptr;
        impl_->name.clear();
    }
}

bool CameraCapture::isOpen() const noexcept {
    return impl_ != nullptr && impl_->camera != nullptr;
}

CameraPermission CameraCapture::permission() const noexcept {
    if (!isOpen()) return CameraPermission::Denied;
    const int perm = SDL_GetCameraPermissionState(impl_->camera);
    if (perm > 0) return CameraPermission::Approved;
    if (perm < 0) return CameraPermission::Denied;
    return CameraPermission::Pending;
}

std::string CameraCapture::deviceName() const {
    return impl_ != nullptr ? impl_->name : std::string{};
}

bool CameraCapture::pollFrame(io::Image& out_rgba) {
    if (!isOpen()) return false;
    if (SDL_GetCameraPermissionState(impl_->camera) <= 0) return false;

    Uint64 timestamp_ns = 0;
    SDL_Surface* latest = nullptr;
    // Odber vsech mezisnimku ve fronte SDL tak, aby nahled i QR dekoder dostaly vzdy nejcerstvejsi obraz.
    while (true) {
        SDL_Surface* next = SDL_AcquireCameraFrame(impl_->camera, &timestamp_ns);
        if (next == nullptr) break;
        if (latest != nullptr) {
            SDL_ReleaseCameraFrame(impl_->camera, latest);
        }
        latest = next;
    }
    if (latest == nullptr) return false;

    SDL_Surface* converted = nullptr;
    const SDL_Surface* src = latest;
    if (latest->format != SDL_PIXELFORMAT_RGBA32) {
        converted = SDL_ConvertSurface(latest, SDL_PIXELFORMAT_RGBA32);
        src = converted;
    }

    bool ok = false;
    if (src != nullptr && src->w > 0 && src->h > 0 && src->pixels != nullptr) {
        out_rgba.width = src->w;
        out_rgba.height = src->h;
        out_rgba.stride = src->w * 4;
        out_rgba.format = io::PixelFormat::Rgba8;
        const size_t row_bytes = static_cast<size_t>(src->w) * 4u;
        out_rgba.pixels.resize(row_bytes * static_cast<size_t>(src->h));
        for (int y = 0; y < src->h; ++y) {
            const auto* row_ptr = static_cast<const uint8_t*>(src->pixels) +
                                  static_cast<size_t>(y) * static_cast<size_t>(src->pitch);
            std::memcpy(out_rgba.pixels.data() + static_cast<size_t>(y) * row_bytes, row_ptr, row_bytes);
        }
        ok = true;
    }

    if (converted != nullptr) {
        SDL_DestroySurface(converted);
    }
    SDL_ReleaseCameraFrame(impl_->camera, latest);
    return ok;
}

}  // namespace ithaca::gui
