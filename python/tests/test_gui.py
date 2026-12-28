"""Testy Python balicku `ithaca.gui` nad sdilenou knihovnou `libithaca_gui`.

@component gui-python-tests
@purpose Overuje Python vazbu ithaca.gui v bezokennim rezimu (headless=True): motivy, klikani, vstup textu, QR kod, diagnosticky banner, citlivou schranku, systemovou integraci (notifikace, necinnost, udalosti) a cistotu C ABI.
@depends gui-python
"""
from __future__ import annotations

import os
import subprocess
import sys
import unittest
from dataclasses import dataclass

import ithaca.gui as gui
from ithaca.gui import _native


class GuiAbiSurfaceTests(unittest.TestCase):
    def test_header_declares_each_function_once_and_all_exist_in_library(self) -> None:
        _, lib_inst, lib_path, hdr_path = _native.get_native()
        names = _native.function_names(hdr_path.read_text(encoding="utf-8"))
        self.assertGreaterEqual(len(names), 40)
        self.assertEqual(len(names), len(set(names)))
        for fn_name in names:
            self.assertTrue(hasattr(lib_inst, fn_name), f"missing symbol in {lib_path}: {fn_name}")

    def test_library_exports_only_ithaca_gui_symbols(self) -> None:
        if sys.platform != "darwin":
            return
        _, _, lib_path, _ = _native.get_native()
        proc = subprocess.run(
            ["nm", "-gU", str(lib_path)],
            check=True,
            capture_output=True,
            text=True,
        )
        exported = []
        for line in proc.stdout.splitlines():
            parts = line.split()
            if len(parts) >= 3 and parts[1] in ("T", "D", "S"):
                sym = parts[2].lstrip("_")
                exported.append(sym)
        self.assertTrue(exported)
        leaked = [s for s in exported if not s.startswith("ithaca_gui_")]
        self.assertEqual(leaked, [], f"unexpected exported symbols: {leaked}")

    def test_auto_discovery_without_env_vars(self) -> None:
        env = {
            k: v
            for k, v in os.environ.items()
            if k not in ("ITHACA_GUI_LIBRARY", "ITHACA_GUI_HEADER")
        }
        proc = subprocess.run(
            [
                sys.executable,
                "-B",
                "-c",
                "from ithaca import gui; m = gui.encode_qr('auto'); assert len(m) == 21",
            ],
            env=env,
            check=True,
            capture_output=True,
            text=True,
        )
        self.assertEqual(proc.returncode, 0)


class QrAndThemesTests(unittest.TestCase):
    def tearDown(self) -> None:
        gui.set_theme("n1")
        gui.set_ui_scale(1.0)

    def test_encode_qr_short_and_800b_payload(self) -> None:
        matrix = gui.encode_qr("https://example.org/device-pair/42")
        self.assertEqual(len(matrix), 29)
        self.assertTrue(all(len(row) == 29 for row in matrix))
        # Finder pattern 7x7 v levem hornim rohu: okraj a stred jsou True, vnitrni ramecek False.
        for i in range(7):
            self.assertTrue(matrix[0][i])
            self.assertTrue(matrix[6][i])
            self.assertTrue(matrix[i][0])
            self.assertTrue(matrix[i][6])
        self.assertFalse(matrix[1][1])
        self.assertTrue(matrix[3][3])

        # Dlouhy ~800B payload (automaticky verze 20, 97x97 modulu).
        big = gui.encode_qr("X" * 800)
        self.assertEqual(len(big), 97)
        self.assertEqual(len(big[0]), 97)

        with self.assertRaises(gui.GuiError):
            gui.encode_qr("")
        with self.assertRaises(gui.GuiError):
            gui.encode_qr("Y" * 900)

    def test_decode_qr_matrix_and_rgba_round_trip_and_errors(self) -> None:
        uri = "otpauth://totp/Example:bob?secret=GEZDGNBVGY3TQOJQ&issuer=Example"
        matrix = gui.encode_qr(uri)
        self.assertEqual(gui.decode_qr_matrix(matrix), uri.encode("utf-8"))

        # RGBA obraz: 4 moduly tiche zony, 5 px na modul.
        scale, quiet = 5, 4
        side = (len(matrix) + 2 * quiet) * scale
        rgba = bytearray(b"\xeb" * (side * side * 4))
        for y in range(side):
            for x in range(side):
                mx, my = x // scale - quiet, y // scale - quiet
                if 0 <= mx < len(matrix) and 0 <= my < len(matrix) and matrix[my][mx]:
                    offset = (y * side + x) * 4
                    rgba[offset:offset + 3] = b"\x19\x19\x19"
        self.assertEqual(gui.decode_qr(bytes(rgba), side, side), uri.encode("utf-8"))

        with self.assertRaises(gui.GuiError) as short_buffer:
            gui.decode_qr(bytes(rgba[:-1]), side, side)   # buffer o bajt kratsi: odmitnout, necist mimo
        self.assertEqual(short_buffer.exception.error_name, "InvalidArgument")
        with self.assertRaises(gui.GuiError) as blank:
            gui.decode_qr(b"\xff" * (100 * 100 * 4), 100, 100)
        self.assertEqual(blank.exception.error_name, "NotFound")
        with self.assertRaises(gui.GuiError):
            gui.decode_qr_matrix([[False] * 20] * 20)

    def test_production_themes_and_switching(self) -> None:
        available = dict(gui.themes())
        for key in (
            "terracotta_dark",
            "terracotta_light",
            "nocturno_dark",
            "nocturno_light",
            "niceday_dark",
            "niceday_light",
            "slate_dark",
            "slate_light",
            "autumn_dark",
            "autumn_light",
        ):
            self.assertIn(key, available)

        gui.set_theme("terracotta_dark")
        self.assertEqual(gui.current_theme(), "terracotta_dark")
        self.assertTrue(gui.is_dark_theme())

        gui.set_theme("terracotta_light")
        self.assertEqual(gui.current_theme(), "terracotta_light")
        self.assertFalse(gui.is_dark_theme())

        with self.assertRaises(gui.GuiError):
            gui.set_theme("non_existent_theme")


class HeadlessAppHostTests(unittest.TestCase):
    def tearDown(self) -> None:
        gui.set_theme("n1")
        gui.set_ui_scale(1.0)

    def test_headless_window_widgets_click_input_qr_and_banners(self) -> None:
        @dataclass
        class AppState:
            frames: int = 0
            clicks: int = 0
            danger_actions: int = 0
            warning_closed: bool = False
            username: str = ""
            secret: str = "init"
            agreed: bool = False
            enabled: bool = True
            level: float = 0.4
            mode: int = 0
            tab: int = 0
            step: int = 1
            win_size: tuple[float, float] = (0.0, 0.0)

        state = AppState()

        def on_frame() -> None:
            state.frames += 1

        def draw(ui: gui.Ui) -> None:
            state.win_size = ui.window_size()
            ui.heading("Průvodce nastavením")
            ui.eyebrow("BEZPEČNOST A PÁROVÁNÍ")
            ui.step_header("wizard_steps", ["Připojení", "Ověření QR", "Hotovo"], state.step)

            danger_res = ui.diagnostic_banner(
                "sec_banner",
                "Ověřte otisk klíče před schválením nového zařízení.",
                kind="danger_locked",
                title="KRITICKÁ KONTROLA",
                action="Potvrdit otisk",
                closable=True,  # u danger_locked se musi ignorovat
            )
            if danger_res.action_clicked:
                state.danger_actions += 1
                state.step = 2
            self.assertFalse(danger_res.closed)

            if not state.warning_closed:
                warn_res = ui.diagnostic_banner(
                    "warn_banner",
                    "Spojení přes záložní trasu má vyšší odezvu.",
                    kind="warning",
                    closable=True,
                )
                if warn_res.closed:
                    state.warning_closed = True

            state.tab = ui.tabs("main_tabs", ["Přehled", "Pokročilé"], state.tab)

            with ui.panel("form_card", border=True):
                ui.label("Zadejte označení zařízení:")
                ui.muted_text("Viditelné pouze v podepsaném seznamu vašich zařízení.")
                state.username = ui.input_text("user_input", state.username, hint="Např. Pracovní stanice")
                state.secret = ui.input_password("pass_input", state.secret, hint="Heslo")
                state.agreed = ui.checkbox("agree_chk", "Souhlasím s podmínkami", state.agreed)
                state.enabled = ui.toggle("active_tgl", "Aktivní spojení", state.enabled)
                state.level = ui.slider_float("level_sld", "Citlivost", state.level, min_value=0.0, max_value=1.0)
                state.mode = ui.combo("mode_cmb", "Režim", state.mode, ["Standardní", "Úsporný"])
                ui.progress_bar(0.65, overlay="65 %")

                with ui.row():
                    if ui.primary_button("add_btn", "Přidat"):
                        state.clicks += 1
                    if ui.button("light_btn", "Světlý motiv"):
                        ui.set_theme("terracotta_light")
                    if ui.danger_button("quit_btn", "Konec"):
                        ui.request_quit()

            ui.separator()
            ui.monospace_text("FINGERPRINT: 7F2A-99C1-B804")
            ui.qr_code("pair_qr", "pair://device-verify?fp=7F2A99C1B804", size=160.0)
            ui.status_bar("Připraveno", kind="ok")

        with gui.AppHost(
            draw,
            app_id="python-gui-test",
            width=1024,
            height=768,
            headless=True,
            theme="terracotta_light",
            on_frame=on_frame,
        ) as host:
            self.assertEqual(gui.current_theme(), "terracotta_light")
            self.assertFalse(gui.is_dark_theme())

            host.frame(2)
            self.assertEqual(state.frames, 2)
            self.assertEqual(state.win_size, (1024.0, 768.0))
            self.assertIsNotNone(host.last_box("pair_qr"))

            # Prepnuti na terracotta_dark a kliknuti na tlacitko, ktere vrati terracotta_light.
            gui.set_theme("terracotta_dark")
            self.assertEqual(gui.current_theme(), "terracotta_dark")
            self.assertTrue(gui.is_dark_theme())
            host.click("light_btn")
            self.assertEqual(gui.current_theme(), "terracotta_light")

            # Kliknuti na primarni tlacitko a zaskrtavaci policko.
            host.click("add_btn")
            self.assertEqual(state.clicks, 1)
            host.click("agree_chk")
            self.assertTrue(state.agreed)

            # Vlozeni textu s diakritikou do textoveho pole.
            host.type_text("Stanice Praha", widget_id="user_input")
            self.assertEqual(state.username, "Stanice Praha")

            # DangerLocked nema zaviraci tlacitko, ale ma akcni tlacitko; Warning jde zavrit.
            self.assertIsNone(host.last_box("sec_banner/close"))
            host.click("sec_banner/action")
            self.assertEqual(state.danger_actions, 1)
            self.assertEqual(state.step, 2)

            self.assertIsNotNone(host.last_box("warn_banner/close"))
            host.click("warn_banner/close")
            self.assertTrue(state.warning_closed)

            # Bezpecnostni sluzby v headless rezimu: ochrana snimani vrati False, citliva schranka se vymaze.
            self.assertFalse(host.set_screen_capture_protected(True))
            self.assertFalse(host.is_screen_capture_protected())
            host.set_sensitive_clipboard("jednorazovy-kod-7788", clear_after_ms=40)
            self.assertEqual(host.get_clipboard(), "jednorazovy-kod-7788")
            host.frame(4)
            self.assertEqual(host.get_clipboard(), "")

            # Neexistujici widget vyhodi srozumitelnou WidgetNotFoundError.
            with self.assertRaises(gui.WidgetNotFoundError):
                host.click("missing_widget_id")

            # Klik na Konec ukonci smycku (frame() vrati False).
            host.click("quit_btn")
            self.assertFalse(host.frame())

    def test_python_exception_inside_draw_is_propagated(self) -> None:
        def broken_draw(_ui: gui.Ui) -> None:
            raise ValueError("expected error from draw callback")

        with gui.AppHost(broken_draw, app_id="python-err-test", headless=True) as host:
            with self.assertRaisesRegex(ValueError, "expected error from draw callback"):
                host.frame()


class SystemIntegrationTests(unittest.TestCase):
    """Notifikace, necinnost, zamceni relace a udalosti pres C ABI (beh bez okna = prazdny port)."""

    def test_headless_unsupported_and_injected_events(self) -> None:
        with gui.AppHost(lambda ui: ui.label("x"), app_id="python-system-test", headless=True) as host:
            # Bez okna se nic neukaze: notifikace UNSUPPORTED, necinnost a zamceni nehlaseny.
            with self.assertRaises(gui.GuiError) as caught:
                host.show_notification("Titulek", "text", id="n1", privacy=gui.NotificationPrivacy.GENERIC)
            self.assertEqual(caught.exception.error_name, "Unsupported")
            with self.assertRaises(ValueError):
                host.show_notification("Titulek", privacy=9)
            self.assertIsNone(host.user_idle_ms())
            self.assertIsNone(host.session_locked())
            self.assertIsNone(host.next_system_event())

            host.inject_system_event(gui.SystemEventKind.SESSION_LOCKED)
            host.inject_system_event(gui.SystemEventKind.NOTIFICATION_CLICKED, "chat-7")
            host.frame()
            self.assertEqual(host.next_system_event(), gui.SystemEvent(gui.SystemEventKind.SESSION_LOCKED, ""))
            self.assertEqual(host.next_system_event(), gui.SystemEvent(gui.SystemEventKind.NOTIFICATION_CLICKED, "chat-7"))
            self.assertIsNone(host.next_system_event())
            self.assertTrue(host.session_locked())
            host.set_window_visible(False)
            host.set_window_visible(True)


if __name__ == "__main__":
    unittest.main()
