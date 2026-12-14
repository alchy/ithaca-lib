// @component apssh_control
// @purpose   Vnitrni: pomocne funkce spolecne klientu i serveru ridiciho spojeni (duvod konce z `bye`, hledani zarizeni v seznamu, prazdne ID do logu).
// @depends   apssh_events, apssh_identity
// @thread    any
#pragma once

#include <ithaca/apssh/control/common.h>
#include <ithaca/apssh/control/messages.h>
#include <ithaca/apssh/events/event.h>
#include <ithaca/apssh/identity/device_list.h>

#include <cstdint>
#include <span>

namespace ithaca::apssh::control::detail {

// Duvod `bye` -> duvod konce spojeni (vycet close_reason katalogu logu).
inline CloseReason byeCloseReason(ByeReason reason) noexcept {
    switch (reason) {
        case ByeReason::Shutdown: return CloseReason::ByeShutdown;
        case ByeReason::Replaced: return CloseReason::ByeReplaced;
        case ByeReason::Revoked:  return CloseReason::ByeRevoked;
        case ByeReason::Invalid:  return CloseReason::ByeInvalid;
        case ByeReason::Expired:  return CloseReason::ByeExpired;
    }
    return CloseReason::ByeInvalid;
}

// Zaznam zarizeni v seznamu, nebo nullptr.
inline const identity::DeviceEntry* findDevice(const identity::DeviceList& list, const secure::DeviceId& device_id) noexcept {
    for (const identity::DeviceEntry& entry : list.devices) {
        if (entry.device_id == device_id) return &entry;
    }
    return nullptr;
}

// Prazdne pole bajtu misto ID, ktere v udalosti logu neni.
inline events::Field emptyId() { return events::Field::bytes(std::span<const uint8_t>()); }

}  // namespace ithaca::apssh::control::detail
