// @component apssh_c
// @purpose   Vnitrni: nepruhledne objekty fasady (apssh_device, apssh_device_session) sdilene zdrojovymi soubory C API.
// @depends   apssh_device
#pragma once

#include <ithaca/apssh/apssh_c.h>
#include <ithaca/apssh/apssh_c_extension.h>
#include <ithaca/apssh/device/device.h>

#include <memory>

struct apssh_device {
    std::unique_ptr<ithaca::apssh::device::Device>                device;
    // Zavisle objekty rozsireni C API (apssh_c_extension.h): zavrou se pred koncem zarizeni.
    std::shared_ptr<ithaca::apssh::c_extension::DeviceLink>       link = std::make_shared<ithaca::apssh::c_extension::DeviceLink>();
};

struct apssh_device_session {
    std::unique_ptr<ithaca::apssh::device::Session> session;
};
