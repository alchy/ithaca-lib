// @component ap_c
// @purpose   Vnitrni: nepruhledne objekty fasady (ap_device, ap_device_session) sdilene zdrojovymi soubory C API.
// @depends   ap_device
#pragma once

#include <ithaca/ap/ap_c.h>
#include <ithaca/ap/ap_c_extension.h>
#include <ithaca/ap/device/device.h>

#include "json_values.h"

#include <memory>

struct ap_device {
    std::unique_ptr<ithaca::ap::device::Device>                device;
    // Zavisle objekty rozsireni C API (ap_c_extension.h): zavrou se pred koncem zarizeni.
    std::shared_ptr<ithaca::ap::c_extension::DeviceLink>       link = std::make_shared<ithaca::ap::c_extension::DeviceLink>();
};

struct ap_device_session {
    std::unique_ptr<ithaca::ap::device::Session> session;
};

namespace ithaca::ap::c_api {
// Udalost fasady jako objekt JSON, jak ji vraci ap_device_wait_events (vnitrni, pro testy).
Json deviceEventJson(const device::Event& event);
}  // namespace ithaca::ap::c_api
