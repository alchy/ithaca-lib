// @component gui
// @purpose   Vnitrni tovarny portu systemove integrace a pravidla nad portem: kontrola ikony v oznamovaci oblasti a skryti textu notifikace podle urovne soukromi.
// @depends   core
// @thread    gui
//
// Pravidla bezi v AppHost NAD portem, takze plati pro kazdy adapter i pro FakeSystemPort stejne:
// port dostane jen overenou ikonu a uz skryty text notifikace.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/gui/system.h>

#include <memory>
#include <string>

namespace ithaca::gui {

// Adapter OS: macOS (system_macos.mm), Windows (system_windows.cpp); jinde prazdny port.
// Vola se jen pro viditelne okno, po SDL_Init. Vlakno: GUI. Chybu nehlasi (co nejde, hlasi port
// pri pouziti jako Unsupported nebo Device).
std::unique_ptr<SystemPort> makeNativeSystemPort();

// Prazdny port: ikona a notifikace Unsupported, necinnost a zamceni nullopt, zadne udalosti.
// Vlakno: libovolne. Chybu nehlasi.
std::unique_ptr<SystemPort> makeNullSystemPort();

// Prenese okno aktualniho procesu do popredi OS (dulezite na macOS pro pomocne procesy jako ap-totp,
// kde samotne SDL_RaiseWindow neprevezme fokus nad aktivnim rodicovskym oknem). Vlakno: GUI.
void activateCurrentProcessWindow();

// Nastavi ikonu procesu v Docku / prepinaci aplikaci OS (na macOS pres NSApp.applicationIconImage;
// na ostatnich platformach ikonu resi SDL_SetWindowIcon). Vlakno: GUI.
void setProcessApplicationIcon(const io::Image& icon);

// Zkontroluje ikonu pred predanim portu (RGBA8 16..256 bodu, tooltip, pocet polozek, neprazdna a
// jedinecna id a texty polozek). Vlakno: libovolne. Chyba: InvalidArgument.
Status validateTrayIcon(const TrayIcon& tray);

// Uplatni uroven soukromi: vrati jen to, co smi videt OS. Prazdny titulek po skryti nahradi
// `app_title`. Vlakno: libovolne. Chyba: InvalidArgument (prilis dlouhe id, titulek nebo text,
// prazdny titulek i po nahrade).
Result<SystemNotification> applyNotificationPrivacy(const Notification& notification, const std::string& app_title);

}  // namespace ithaca::gui
