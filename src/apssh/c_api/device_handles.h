// @component apssh_c
// @purpose   Vnitrni: nepruhledne objekty fasady (apssh_device, apssh_device_session, apssh_chat) sdilene zdrojovymi soubory C API.
// @depends   apssh_device, apssh_chat
#pragma once

#include <ithaca/apssh/apssh_c.h>
#include <ithaca/apssh/chat/chat_service.h>
#include <ithaca/apssh/device/device.h>

#include <memory>

struct apssh_device {
    std::unique_ptr<ithaca::apssh::device::Device> device;
};

struct apssh_device_session {
    std::unique_ptr<ithaca::apssh::device::Session> session;
};

struct apssh_chat {
    std::unique_ptr<ithaca::apssh::chat::ChatService> service;
};
