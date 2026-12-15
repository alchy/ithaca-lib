// @component apssh_c
// @purpose   Vnitrni: nepruhledne objekty fasady (apssh_device, apssh_device_session, apssh_chat) sdilene zdrojovymi soubory C API.
// @depends   apssh_device, apssh_chat
#pragma once

#include <ithaca/apssh/apssh_c.h>
#include <ithaca/apssh/chat/chat_service.h>
#include <ithaca/apssh/device/device.h>

#include <memory>
#include <mutex>
#include <set>

// Vazba zarizeni na sluzby nad nim: apssh_device_free nejdriv zavre chaty (pak uz na zarizeni nesahnou).
struct apssh_device_link {
    std::mutex             mutex;
    bool                   alive = true;
    std::set<apssh_chat*>  chats;
};

struct apssh_device {
    std::unique_ptr<ithaca::apssh::device::Device> device;
    std::shared_ptr<apssh_device_link>              link = std::make_shared<apssh_device_link>();
};

struct apssh_device_session {
    std::unique_ptr<ithaca::apssh::device::Session> session;
};

struct apssh_chat {
    std::shared_ptr<apssh_device_link>                link;
    std::unique_ptr<ithaca::apssh::chat::ChatService> service;
};
