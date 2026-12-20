"""Jednoduchy Python balicek `ithaca.gui` nad sdilenou knihovnou `libithaca_gui`.

@component gui-python
@purpose Jednoduche, primo pouzitelne Python rozhrani pro tvorbu oken, bezokenni UI testy (AppHost) a generovani ISO QR kodu.
@depends -

Rychly priklad (prvni okno na par radku):
    >>> from ithaca import gui
    >>> count = 0
    >>> def draw(ui: gui.Ui) -> None:
    ...     global count
    ...     ui.heading("Moje aplikace")
    ...     if ui.primary_button("add", f"Kliknuto: {count}"):
    ...         count += 1
    >>> # gui.run_app(draw, title="Ukazka", theme="terracotta_dark")
"""
from __future__ import annotations

from contextlib import contextmanager
from dataclasses import dataclass
from enum import IntEnum
from pathlib import Path
from typing import Callable, Iterator, NamedTuple, Sequence

from ._native import (
    GuiError,
    LibraryNotFoundError,
    WidgetNotFoundError,
    c_str,
    check,
    get_native,
    take_buffer,
    use_library,
)


class DiagnosticKind(IntEnum):
    """Zavaznost diagnostickeho banneru."""

    INFO = 0
    SUCCESS = 1
    WARNING = 2
    DANGER_LOCKED = 3


class NotificationPrivacy(IntEnum):
    """Kolik textu notifikace smi videt operacni system (shodne s gui::NotificationPrivacy)."""

    FULL = 0        # titulek i text
    TITLE_ONLY = 1  # titulek; misto textu generic_body
    GENERIC = 2     # misto titulku generic_title (prazdne = titulek aplikace), misto textu generic_body


class SystemEventKind(IntEnum):
    """Druh systemove udalosti (shodne s gui::SystemEventKind)."""

    WINDOW_FOCUS_GAINED = 0
    WINDOW_FOCUS_LOST = 1
    WINDOW_MINIMIZED = 2
    WINDOW_RESTORED = 3
    SESSION_LOCKED = 4
    SESSION_UNLOCKED = 5
    TRAY_ITEM_SELECTED = 6
    NOTIFICATION_CLICKED = 7


@dataclass(frozen=True)
class SystemEvent:
    """Systemova udalost; `id` jen u TRAY_ITEM_SELECTED a NOTIFICATION_CLICKED."""

    kind: SystemEventKind
    id: str = ""


class StatusKind(IntEnum):
    """Druh zpravy ve stavovem radku."""

    INFO = 0
    OK = 1
    WARN = 2
    ERROR = 3
    BUSY = 4


_DIAG_NAMES: dict[str, DiagnosticKind] = {
    "info": DiagnosticKind.INFO,
    "success": DiagnosticKind.SUCCESS,
    "ok": DiagnosticKind.SUCCESS,
    "warning": DiagnosticKind.WARNING,
    "warn": DiagnosticKind.WARNING,
    "danger_locked": DiagnosticKind.DANGER_LOCKED,
    "danger": DiagnosticKind.DANGER_LOCKED,
}

_STATUS_NAMES: dict[str, StatusKind] = {
    "info": StatusKind.INFO,
    "ok": StatusKind.OK,
    "warn": StatusKind.WARN,
    "warning": StatusKind.WARN,
    "error": StatusKind.ERROR,
    "busy": StatusKind.BUSY,
}

_QR_ECC_NAMES: dict[str, int] = {
    "auto": 0,
    "low": 1,
    "l": 1,
    "medium": 2,
    "m": 2,
}


_NOT_FOUND = 2
_UNSUPPORTED = 5


class Box(NamedTuple):
    """Obdelnik v logickych bodech okna `(x, y, w, h)`."""

    x: float
    y: float
    w: float
    h: float

    @property
    def center(self) -> tuple[float, float]:
        return (self.x + self.w * 0.5, self.y + self.h * 0.5)


@dataclass(frozen=True)
class BannerResult:
    """Vysledek interakce s `ui.diagnostic_banner(...)` v aktualnim snimku."""

    action_clicked: bool = False
    closed: bool = False

    def __bool__(self) -> bool:
        return self.action_clicked or self.closed


def _to_c_box(ffi_inst, box: Box | tuple[float, float, float, float] | None):
    cbox = ffi_inst.new("ithaca_gui_box*")
    if box is not None:
        cbox.x, cbox.y, cbox.w, cbox.h = float(box[0]), float(box[1]), float(box[2]), float(box[3])
    return cbox[0]


# ---- Globalni funkce pro motivy, meritko a samostatny QR koder ------------------------------------


def set_theme(theme: str) -> None:
    """Prepne barevny motiv rozhrani podle klice (napr. `'terracotta_dark'`, `'terracotta_light'`)."""
    ffi_inst, lib_inst, _, _ = get_native()
    check(lib_inst.ithaca_gui_set_theme(c_str(ffi_inst, theme)))


def current_theme() -> str:
    """Vrati klic prave aktivniho motivu (napr. `'terracotta_dark'`)."""
    ffi_inst, lib_inst, _, _ = get_native()
    raw = lib_inst.ithaca_gui_current_theme()
    return ffi_inst.string(raw).decode("utf-8") if raw != ffi_inst.NULL else ""


def is_dark_theme() -> bool:
    """`True`, pokud je aktualni motiv tmavy."""
    _, lib_inst, _, _ = get_native()
    return bool(lib_inst.ithaca_gui_is_dark_theme())


def themes() -> list[tuple[str, str]]:
    """Vrati seznam vsech dostupnych motivu jako dvojice `(key, label)`."""
    ffi_inst, lib_inst, _, _ = get_native()
    count = int(lib_inst.ithaca_gui_theme_count())
    out: list[tuple[str, str]] = []
    for index in range(count):
        k = ffi_inst.string(lib_inst.ithaca_gui_theme_key_at(index)).decode("utf-8")
        lbl = ffi_inst.string(lib_inst.ithaca_gui_theme_label_at(index)).decode("utf-8")
        out.append((k, lbl))
    return out


def set_ui_scale(scale: float) -> None:
    """Nastavi uzivatelske meritko rozhrani (0.5 az 3.0, vychozi 1.0)."""
    _, lib_inst, _, _ = get_native()
    lib_inst.ithaca_gui_set_ui_scale(float(scale))


def ui_scale() -> float:
    """Vrati aktualni meritko rozhrani."""
    _, lib_inst, _, _ = get_native()
    return float(lib_inst.ithaca_gui_ui_scale())


def encode_qr(payload: str | bytes, *, ecc: str = "auto") -> list[list[bool]]:
    """Zakoduje text nebo bajty do standardni ISO/IEC 18004 QR matice `list[list[bool]]`.

    `True` znamena tmavy modul, `False` svetly modul. Automaticky voli verzi 1..20 (az 858 B).
    """
    ffi_inst, lib_inst, _, _ = get_native()
    raw = payload.encode("utf-8") if isinstance(payload, str) else bytes(payload)
    ecc_key = ecc.strip().lower()
    if ecc_key not in _QR_ECC_NAMES:
        raise ValueError(f"unknown QR ECC mode '{ecc}'; expected one of {sorted(_QR_ECC_NAMES)}")
    out_size = ffi_inst.new("int32_t*")
    out_buf = ffi_inst.new("ithaca_gui_buffer*")
    check(lib_inst.ithaca_gui_encode_qr(raw, len(raw), _QR_ECC_NAMES[ecc_key], out_size, out_buf))
    flat = take_buffer(ffi_inst, lib_inst, out_buf)
    side = int(out_size[0])
    return [
        [flat[row * side + col] != 0 for col in range(side)]
        for row in range(side)
    ]


def decode_qr_matrix(matrix: Sequence[Sequence[bool]]) -> bytes:
    """Precte obsah QR z matice modulu (`True` = tmavy), napr. z `encode_qr`. Vraci bajty obsahu.

    Matice musi byt ctvercova, strana 17 + 4 * verze (verze 1..20). Chyba = `GuiError`
    (InvalidArgument, Format, VerificationFailed, Unsupported).
    """
    ffi_inst, lib_inst, _, _ = get_native()
    side = len(matrix)
    flat = bytes(1 if cell else 0 for row in matrix for cell in row)
    out_buf = ffi_inst.new("ithaca_gui_buffer*")
    check(lib_inst.ithaca_gui_decode_qr_modules(flat, len(flat), side, out_buf))
    return take_buffer(ffi_inst, lib_inst, out_buf)


def decode_qr(rgba: bytes, width: int, height: int, *, stride: int = 0) -> bytes:
    """Najde a precte QR kod v obrazu RGBA8 (napr. snimek kamery nebo nacteny soubor).

    `stride` = bajtu na radek (0 = `width * 4`). Strana obrazu 21..4096 px. Vraci bajty obsahu;
    chyba = `GuiError` (NotFound: v obraze QR neni; InvalidArgument, Format, VerificationFailed).
    Obsah muze byt tajemstvi (otpauth://): nelogovat.
    """
    ffi_inst, lib_inst, _, _ = get_native()
    data = bytes(rgba)
    out_buf = ffi_inst.new("ithaca_gui_buffer*")
    check(lib_inst.ithaca_gui_decode_qr_rgba(data, len(data), width, height, stride, out_buf))
    return take_buffer(ffi_inst, lib_inst, out_buf)


# ---- Kontext kresleni jednoho snimku (Ui) ---------------------------------------------------------


class Ui:
    """Okamzite rozhrani pro skladani widgetu v callbacku `draw(ui)`.

    Objekt `ui` plati pouze behem prave kresleneho snimku; neukladej si jej mimo `draw`.
    """

    def __init__(self, ffi_inst, lib_inst, raw_ui) -> None:
        self._ffi = ffi_inst
        self._lib = lib_inst
        self._raw = raw_ui
        self.last_changed: bool = False

    def _require_alive(self) -> None:
        if self._raw is None:
            raise GuiError(1, "InvalidArgument", "Ui object cannot be used outside the draw(ui) callback")

    # -- Nadpisy a texty --

    def heading(self, text: str) -> None:
        """Vykresli vyrazny nadpis sekce nebo stranky."""
        self._require_alive()
        self._lib.ithaca_gui_ui_heading(self._raw, c_str(self._ffi, text))

    def eyebrow(self, text: str) -> None:
        """Vykresli maly nadpis skupiny (horni stitek)."""
        self._require_alive()
        self._lib.ithaca_gui_ui_eyebrow(self._raw, c_str(self._ffi, text))

    def label(self, text: str) -> None:
        """Vykresli bezny text."""
        self._require_alive()
        self._lib.ithaca_gui_ui_label(self._raw, c_str(self._ffi, text))

    def muted_text(self, text: str) -> None:
        """Vykresli klidny sekundarni (tlumeny) text."""
        self._require_alive()
        self._lib.ithaca_gui_ui_muted_text(self._raw, c_str(self._ffi, text))

    def wrapped_text(self, text: str, *, width: float = 0.0) -> None:
        """Vykresli vice-radkovy text automaticky zalamovany na sirku kontejneru (nebo `width`)."""
        self._require_alive()
        self._lib.ithaca_gui_ui_wrapped_text(self._raw, c_str(self._ffi, text), float(width))

    def monospace_text(self, text: str) -> None:
        """Vykresli neproporcionalni text (vhodne pro otisky klicu, kody a logy)."""
        self._require_alive()
        self._lib.ithaca_gui_ui_monospace_text(self._raw, c_str(self._ffi, text))

    # -- Tlacitka --

    def button(self, widget_id: str, label: str) -> bool:
        """Bezne tlacitko; vraci `True` v okamziku kliknuti."""
        self._require_alive()
        return bool(self._lib.ithaca_gui_ui_button(self._raw, c_str(self._ffi, widget_id), c_str(self._ffi, label)))

    def primary_button(self, widget_id: str, label: str) -> bool:
        """Zvyraznene hlavni tlacitko v barve akcentu motivu; vraci `True` pri kliknuti."""
        self._require_alive()
        return bool(
            self._lib.ithaca_gui_ui_primary_button(self._raw, c_str(self._ffi, widget_id), c_str(self._ffi, label))
        )

    def danger_button(self, widget_id: str, label: str) -> bool:
        """Varovne/destruktivni tlacitko (napr. Odpojit, Smazat); vraci `True` pri kliknuti."""
        self._require_alive()
        return bool(
            self._lib.ithaca_gui_ui_danger_button(self._raw, c_str(self._ffi, widget_id), c_str(self._ffi, label))
        )

    def small_button(self, widget_id: str, label: str) -> bool:
        """Male kompaktni tlacitko do radku textu; vraci `True` pri kliknuti."""
        self._require_alive()
        return bool(
            self._lib.ithaca_gui_ui_small_button(self._raw, c_str(self._ffi, widget_id), c_str(self._ffi, label))
        )

    # -- Vstupy a ovladace --

    def input_text(self, widget_id: str, value: str, *, hint: str = "", width: float = 0.0) -> str:
        """Jednoradkove textove pole. Vraci aktualni (pripadne upraveny) retezec."""
        self._require_alive()
        if width > 0.0:
            self._lib.ithaca_gui_ui_set_next_width(self._raw, float(width))
        out_buf = self._ffi.new("ithaca_gui_buffer*")
        out_changed = self._ffi.new("int32_t*")
        check(
            self._lib.ithaca_gui_ui_input_text(
                self._raw,
                c_str(self._ffi, widget_id),
                c_str(self._ffi, value),
                c_str(self._ffi, hint) if hint else self._ffi.NULL,
                out_buf,
                out_changed,
            )
        )
        if out_changed[0] != 0:
            self.last_changed = True
            return take_buffer(self._ffi, self._lib, out_buf).decode("utf-8", "replace")
        self.last_changed = False
        return value

    def input_password(self, widget_id: str, value: str, *, hint: str = "", width: float = 0.0) -> str:
        """Maskovane pole pro heslo nebo tajny token. Vraci aktualni retezec."""
        self._require_alive()
        if width > 0.0:
            self._lib.ithaca_gui_ui_set_next_width(self._raw, float(width))
        out_buf = self._ffi.new("ithaca_gui_buffer*")
        out_changed = self._ffi.new("int32_t*")
        check(
            self._lib.ithaca_gui_ui_input_password(
                self._raw,
                c_str(self._ffi, widget_id),
                c_str(self._ffi, value),
                c_str(self._ffi, hint) if hint else self._ffi.NULL,
                out_buf,
                out_changed,
            )
        )
        if out_changed[0] != 0:
            self.last_changed = True
            return take_buffer(self._ffi, self._lib, out_buf).decode("utf-8", "replace")
        self.last_changed = False
        return value

    def checkbox(self, widget_id: str, label: str, checked: bool) -> bool:
        """Zaskrtavaci policko; vraci novy stav `bool`."""
        self._require_alive()
        val = self._ffi.new("int32_t*", 1 if checked else 0)
        changed = self._lib.ithaca_gui_ui_checkbox(
            self._raw, c_str(self._ffi, widget_id), c_str(self._ffi, label), val
        )
        self.last_changed = bool(changed)
        return bool(val[0])

    def toggle(self, widget_id: str, label: str, enabled: bool) -> bool:
        """Moderni pilulkovy prepinac; vraci novy stav `bool`."""
        self._require_alive()
        val = self._ffi.new("int32_t*", 1 if enabled else 0)
        changed = self._lib.ithaca_gui_ui_toggle(
            self._raw, c_str(self._ffi, widget_id), c_str(self._ffi, label), val
        )
        self.last_changed = bool(changed)
        return bool(val[0])

    def slider_float(
        self,
        widget_id: str,
        label: str,
        value: float,
        *,
        min_value: float = 0.0,
        max_value: float = 1.0,
        fmt: str = "%.2f",
    ) -> float:
        """Ciselny posuvnik; vraci novou hodnotu `float`."""
        self._require_alive()
        val = self._ffi.new("float*", float(value))
        changed = self._lib.ithaca_gui_ui_slider_float(
            self._raw,
            c_str(self._ffi, widget_id),
            c_str(self._ffi, label),
            val,
            float(min_value),
            float(max_value),
            c_str(self._ffi, fmt),
        )
        self.last_changed = bool(changed)
        return float(val[0])

    def combo(self, widget_id: str, label: str | None, selected_index: int, items: Sequence[str]) -> int:
        """Rozbalovaci seznam moznosti; vraci index vybrane polozky (`0 .. len(items)-1`)."""
        self._require_alive()
        if not items:
            self.last_changed = False
            return selected_index
        encoded = [self._ffi.new("char[]", item.encode("utf-8")) for item in items]
        c_items = self._ffi.new("const char*[]", encoded)
        idx = self._ffi.new("int32_t*", int(selected_index))
        changed = self._lib.ithaca_gui_ui_combo(
            self._raw,
            c_str(self._ffi, widget_id),
            c_str(self._ffi, label),
            idx,
            c_items,
            len(encoded),
        )
        self.last_changed = bool(changed)
        return int(idx[0])

    def progress_bar(self, fraction: float, *, overlay: str | None = None, width: float = 0.0) -> None:
        """Ukazatel prubehu `0.0 .. 1.0` (zaporna hodnota = animovany pruh s neznamym koncem)."""
        self._require_alive()
        self._lib.ithaca_gui_ui_progress_bar(self._raw, float(fraction), c_str(self._ffi, overlay), float(width))

    # -- Rozvrzeni a kontejnery --

    def row_begin(self, gap: float = -1.0) -> None:
        """Zacne vodorovny radek (dalsi prvky se skladaji vedle sebe). Preferuj `with ui.row():`."""
        self._require_alive()
        self._lib.ithaca_gui_ui_row_begin(self._raw, float(gap))

    def row_end(self) -> None:
        """Ukonci vodorovny radek."""
        self._require_alive()
        self._lib.ithaca_gui_ui_row_end(self._raw)

    @contextmanager
    def row(self, *, gap: float = -1.0) -> Iterator[None]:
        """Kontextovy blok pro vodorovne skladani widgetu vedle sebe na jeden radek."""
        self.row_begin(gap)
        try:
            yield
        finally:
            self.row_end()

    def same_line(self, gap: float = -1.0) -> None:
        """Umisti bezprostredne nasledujici widget na stejny radek."""
        self._require_alive()
        self._lib.ithaca_gui_ui_same_line(self._raw, float(gap))

    def panel_begin(
        self,
        panel_id: str,
        *,
        box: Box | tuple[float, float, float, float] | None = None,
        border: bool = True,
        auto_height: bool | None = None,
    ) -> bool:
        """Otevre panel (kartu); vraci `True`, pokud je viditelny (pak je nutne zavolat `panel_end`)."""
        self._require_alive()
        if auto_height is None:
            auto_height = box is None or box[3] <= 0.0
        return bool(
            self._lib.ithaca_gui_ui_panel_begin(
                self._raw,
                c_str(self._ffi, panel_id),
                _to_c_box(self._ffi, box),
                1 if border else 0,
                1 if auto_height else 0,
            )
        )

    def panel_end(self) -> None:
        """Uzavre panel otevreny pres `panel_begin`."""
        self._require_alive()
        self._lib.ithaca_gui_ui_panel_end(self._raw)

    @contextmanager
    def panel(
        self,
        panel_id: str,
        *,
        box: Box | tuple[float, float, float, float] | None = None,
        border: bool = True,
        auto_height: bool | None = None,
    ) -> Iterator[bool]:
        """Kontextovy blok pro kartu / panel (automaticky uzavre `panel_end`)."""
        visible = self.panel_begin(panel_id, box=box, border=border, auto_height=auto_height)
        try:
            yield visible
        finally:
            if visible:
                self.panel_end()

    def scroll_begin(
        self,
        scroll_id: str,
        *,
        box: Box | tuple[float, float, float, float] | None = None,
    ) -> bool:
        """Otevre rolovaci oblast; vraci `True`, pokud je viditelna."""
        self._require_alive()
        return bool(
            self._lib.ithaca_gui_ui_scroll_begin(
                self._raw, c_str(self._ffi, scroll_id), _to_c_box(self._ffi, box)
            )
        )

    def scroll_end(self) -> None:
        """Uzavre rolovaci oblast otevrenou pres `scroll_begin`."""
        self._require_alive()
        self._lib.ithaca_gui_ui_scroll_end(self._raw)

    @contextmanager
    def scroll(
        self,
        scroll_id: str,
        *,
        box: Box | tuple[float, float, float, float] | None = None,
    ) -> Iterator[bool]:
        """Kontextovy blok pro svisle rolovatelny obsah."""
        visible = self.scroll_begin(scroll_id, box=box)
        try:
            yield visible
        finally:
            if visible:
                self.scroll_end()

    def tabs(self, widget_id: str, labels: Sequence[str], selected_index: int) -> int:
        """Lista zalozek; vraci index aktivni zalozky (`0 .. len(labels)-1`)."""
        self._require_alive()
        if not labels:
            self.last_changed = False
            return selected_index
        encoded = [self._ffi.new("char[]", lbl.encode("utf-8")) for lbl in labels]
        c_labels = self._ffi.new("const char*[]", encoded)
        sel = self._ffi.new("int32_t*", int(selected_index))
        changed = self._lib.ithaca_gui_ui_tabs(
            self._raw, c_str(self._ffi, widget_id), c_labels, len(encoded), sel
        )
        self.last_changed = bool(changed)
        return int(sel[0])

    def separator(self) -> None:
        """Vodorovna oddelovaci linka."""
        self._require_alive()
        self._lib.ithaca_gui_ui_separator(self._raw)

    def spacer(self, height: float = -1.0) -> None:
        """Svisla mezera v bodech (`< 0` = vychozi mezera motivu)."""
        self._require_alive()
        self._lib.ithaca_gui_ui_spacer(self._raw, float(height))

    def set_next_width(self, width: float) -> None:
        """Nastavi sirku nasledujiciho widgetu v logickych bodech."""
        self._require_alive()
        self._lib.ithaca_gui_ui_set_next_width(self._raw, float(width))

    def place(self, box: Box | tuple[float, float, float, float]) -> None:
        """Umisti nasledujici widget na presny obdelnik `(x, y, w, h)`."""
        self._require_alive()
        self._lib.ithaca_gui_ui_place(self._raw, _to_c_box(self._ffi, box))

    def available(self) -> tuple[float, float]:
        """Vrati zbyvajici sirku a vysku v aktualnim kontejneru `(w, h)`."""
        self._require_alive()
        w = self._ffi.new("float*")
        h = self._ffi.new("float*")
        self._lib.ithaca_gui_ui_available(self._raw, w, h)
        return (float(w[0]), float(h[0]))

    def window_size(self) -> tuple[float, float]:
        """Vrati velikost celeho okna v logickych bodech `(width, height)`."""
        self._require_alive()
        w = self._ffi.new("float*")
        h = self._ffi.new("float*")
        self._lib.ithaca_gui_ui_window_size(self._raw, w, h)
        return (float(w[0]), float(h[0]))

    @contextmanager
    def disabled(self, is_disabled: bool = True) -> Iterator[None]:
        """Docasne zasedi a zneaktivni skupinu widgetu uvnitr bloku."""
        self._require_alive()
        self._lib.ithaca_gui_ui_begin_disabled(self._raw, 1 if is_disabled else 0)
        try:
            yield
        finally:
            self._lib.ithaca_gui_ui_end_disabled(self._raw)

    @contextmanager
    def scope_id(self, prefix: str) -> Iterator[None]:
        """Prida predponu do cesty ID widgetu (uzitecne pri vykreslovani polozek v cyklu `for`)."""
        self._require_alive()
        self._lib.ithaca_gui_ui_push_id(self._raw, c_str(self._ffi, prefix))
        try:
            yield
        finally:
            self._lib.ithaca_gui_ui_pop_id(self._raw)

    def status_bar(self, text: str, *, kind: str | StatusKind = "info") -> None:
        """Vykresli stavovy radek s barevnou kontrolkou."""
        self._require_alive()
        if isinstance(kind, StatusKind):
            code = int(kind)
        else:
            code = int(_STATUS_NAMES.get(kind.strip().lower(), StatusKind.INFO))
        self._lib.ithaca_gui_ui_status_bar(self._raw, c_str(self._ffi, text), code)

    # -- Genericke sdilene komponenty --

    def diagnostic_banner(
        self,
        widget_id: str,
        message: str,
        *,
        kind: str | DiagnosticKind = "info",
        title: str | None = None,
        action: str | None = None,
        closable: bool = False,
    ) -> BannerResult:
        """Vykresli diagnosticky pruh (`info`, `success`, `warning`, `danger_locked`).

        Varianta `danger_locked` slouzi pro kriticka bezpecnostni varovani a **nikdy** neobsahuje
        zaviraci tlacitko (ani pri `closable=True`).
        """
        self._require_alive()
        if isinstance(kind, DiagnosticKind):
            kind_code = int(kind)
        else:
            key = kind.strip().lower()
            if key not in _DIAG_NAMES:
                raise ValueError(f"unknown diagnostic kind '{kind}'; expected one of {sorted(_DIAG_NAMES)}")
            kind_code = int(_DIAG_NAMES[key])

        out_action = self._ffi.new("int32_t*")
        out_closed = self._ffi.new("int32_t*")
        check(
            self._lib.ithaca_gui_ui_diagnostic_banner(
                self._raw,
                c_str(self._ffi, widget_id),
                kind_code,
                c_str(self._ffi, title),
                c_str(self._ffi, message),
                c_str(self._ffi, action),
                1 if closable else 0,
                out_action,
                out_closed,
            )
        )
        return BannerResult(action_clicked=bool(out_action[0]), closed=bool(out_closed[0]))

    def step_header(self, widget_id: str, steps: Sequence[str], current_step: int) -> None:
        """Vykresli vodorovny ukazatel kroku pruvodce (`current_step` je index 0..N-1)."""
        self._require_alive()
        encoded = [self._ffi.new("char[]", s.encode("utf-8")) for s in steps]
        c_steps = self._ffi.new("const char*[]", encoded)
        check(
            self._lib.ithaca_gui_ui_step_header(
                self._raw, c_str(self._ffi, widget_id), c_steps, len(encoded), int(current_step)
            )
        )

    def qr_code(self, widget_id: str, payload: str, *, size: float = 180.0) -> None:
        """Vykresli standardni ISO QR kod s klidnym pozadim `#EEEEEE` a ostrymi moduly `#121316`."""
        self._require_alive()
        check(
            self._lib.ithaca_gui_ui_qr_code(
                self._raw, c_str(self._ffi, widget_id), c_str(self._ffi, payload), float(size)
            )
        )

    # -- Motivy a sluzby okna --

    def set_theme(self, theme: str) -> None:
        """Prepne barevny motiv."""
        set_theme(theme)

    def current_theme(self) -> str:
        """Vrati klic aktualniho motivu."""
        return current_theme()

    def set_title(self, title: str) -> None:
        """Zmeni titulek okna."""
        self._require_alive()
        self._lib.ithaca_gui_ui_set_title(self._raw, c_str(self._ffi, title))

    def set_clipboard(self, text: str) -> None:
        """Vlozi text do schranky."""
        self._require_alive()
        self._lib.ithaca_gui_ui_set_clipboard(self._raw, c_str(self._ffi, text))

    def set_sensitive_clipboard(self, text: str, *, clear_after_ms: int = 30000) -> None:
        """Vlozi citlivy text do schranky a automaticky jej po `clear_after_ms` vymaze."""
        self._require_alive()
        self._lib.ithaca_gui_ui_set_sensitive_clipboard(self._raw, c_str(self._ffi, text), int(clear_after_ms))

    def get_clipboard(self) -> str:
        """Precte text ze schranky."""
        self._require_alive()
        buf = self._ffi.new("ithaca_gui_buffer*")
        check(self._lib.ithaca_gui_ui_get_clipboard(self._raw, buf))
        return take_buffer(self._ffi, self._lib, buf).decode("utf-8", "replace")

    def set_screen_capture_protected(self, enabled: bool = True) -> bool:
        """Zapne/vypne ochranu okna proti screenshotum a screen-recorderum. Vraci `True`, pokud ji OS podporuje."""
        self._require_alive()
        return bool(self._lib.ithaca_gui_ui_set_screen_capture_protected(self._raw, 1 if enabled else 0))

    def is_screen_capture_protected(self) -> bool:
        """`True`, pokud je ochrana okna proti snimani obrazovky aktualne aktivni."""
        self._require_alive()
        return bool(self._lib.ithaca_gui_ui_is_screen_capture_protected(self._raw))

    def request_quit(self) -> None:
        """Pozada o ciste ukonceni okna po aktualnim snimku."""
        self._require_alive()
        self._lib.ithaca_gui_ui_request_quit(self._raw)


# ---- Vnitrni most pro CFFI callbacky s bezpecnym prenosem Python vyjimek ---------------------------


class _CallbackBridge:
    def __init__(
        self,
        ffi_inst,
        lib_inst,
        draw: Callable[[Ui], None],
        on_frame: Callable[[], None] | None,
    ) -> None:
        self.ffi = ffi_inst
        self.lib = lib_inst
        self.draw = draw
        self.on_frame = on_frame
        self.pending_error: BaseException | None = None
        self.request_stop: Callable[[], None] | None = None

        @ffi_inst.callback("void(void*)")
        def c_on_frame(_userdata) -> None:
            if self.pending_error is not None or self.on_frame is None:
                return
            try:
                self.on_frame()
            except BaseException as exc:  # noqa: BLE001
                self.pending_error = exc
                if self.request_stop is not None:
                    self.request_stop()

        @ffi_inst.callback("void(void*, ithaca_gui_ui*)")
        def c_on_draw(_userdata, raw_ui) -> None:
            if self.pending_error is not None:
                self.lib.ithaca_gui_ui_request_quit(raw_ui)
                return
            ui_wrapper = Ui(self.ffi, self.lib, raw_ui)
            try:
                self.draw(ui_wrapper)
            except BaseException as exc:  # noqa: BLE001
                self.pending_error = exc
                self.lib.ithaca_gui_ui_request_quit(raw_ui)
            finally:
                ui_wrapper._raw = None

        self.c_on_frame = c_on_frame
        self.c_on_draw = c_on_draw

    def reraise_if_needed(self) -> None:
        if self.pending_error is not None:
            err = self.pending_error
            self.pending_error = None
            raise err


def _make_config(
    ffi_inst,
    lib_inst,
    *,
    app_id: str,
    title: str,
    width: int,
    height: int,
    theme: str,
    resizable: bool,
    hidden: bool,
    headless: bool,
    remember_window: bool | None,
    config_dir: str | Path | None,
):
    cfg = ffi_inst.new("ithaca_gui_app_config*")
    lib_inst.ithaca_gui_app_config_init(cfg)
    keepalive: list[object] = []

    def bind_str(text: str | None):
        if text is None:
            return ffi_inst.NULL
        buf = ffi_inst.new("char[]", text.encode("utf-8"))
        keepalive.append(buf)
        return buf

    if remember_window is None:
        remember_window = not (headless or hidden)

    cfg.app_id = bind_str(app_id)
    cfg.title = bind_str(title)
    cfg.width = int(width)
    cfg.height = int(height)
    cfg.min_width = min(640, int(width))
    cfg.min_height = min(420, int(height))
    cfg.resizable = 1 if resizable else 0
    cfg.hidden = 1 if hidden else 0
    cfg.headless = 1 if headless else 0
    cfg.remember_window = 1 if remember_window else 0
    cfg.config_dir = bind_str(str(config_dir)) if config_dir is not None else ffi_inst.NULL
    cfg.theme = bind_str(theme)
    return cfg, keepalive


# ---- Krokovatelny AppHost (pro bezokenni UI testy i pokrocile rizeni smycky) ----------------------


class AppHost:
    """Krokovatelny hostitel GUI aplikace (skutecne okno, `hidden=True` nebo `headless=True`).

    Idealni pro automaticke testy v `with gui.AppHost(draw, headless=True) as host:`:
      * `host.frame()` vykresli jeden snimek,
      * `host.click("btn_id")` najde tlacitko a provede plny 4-krokovy klik mysi,
      * `host.type_text("Ahoj", widget_id="field_id")` klikne do pole a vlozi text,
      * `host.save_screenshot("screen.png")` ulozi PNG (u viditelneho nebo `hidden=True` okna).
    """

    def __init__(
        self,
        draw: Callable[[Ui], None],
        *,
        app_id: str = "test-app",
        title: str = "Ithaca",
        width: int = 1100,
        height: int = 720,
        theme: str = "terracotta_dark",
        headless: bool = False,
        hidden: bool = False,
        resizable: bool = True,
        remember_window: bool | None = None,
        config_dir: str | Path | None = None,
        on_frame: Callable[[], None] | None = None,
    ) -> None:
        self._ffi, self._lib, _, _ = get_native()
        self._bridge = _CallbackBridge(self._ffi, self._lib, draw, on_frame)
        cfg, self._keepalive = _make_config(
            self._ffi,
            self._lib,
            app_id=app_id,
            title=title,
            width=width,
            height=height,
            theme=theme,
            resizable=resizable,
            hidden=hidden,
            headless=headless,
            remember_window=remember_window,
            config_dir=config_dir,
        )
        out_host = self._ffi.new("ithaca_gui_host**")
        check(
            self._lib.ithaca_gui_host_open(
                cfg,
                self._bridge.c_on_draw,
                self._bridge.c_on_frame if on_frame is not None else self._ffi.NULL,
                self._ffi.NULL,
                out_host,
            )
        )
        self._host = out_host[0]
        self._bridge.request_stop = self.request_quit
        self._frames_done = 0
        self._closed = False

    def __enter__(self) -> AppHost:
        return self

    def __exit__(self, exc_type, exc_val, exc_tb) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:  # noqa: BLE001
            pass

    def _require_open(self) -> None:
        if self._closed or self._host is None:
            raise GuiError(1, "InvalidArgument", "AppHost is already closed")

    def frame(self, count: int = 1) -> bool:
        """Provede `count` snimku (vychozi 1). Vraci `True`, dokud aplikace bezi."""
        self._require_open()
        running = self._ffi.new("int32_t*", 1)
        alive = True
        for _ in range(max(1, int(count))):
            check(self._lib.ithaca_gui_host_frame(self._host, running))
            self._frames_done += 1
            self._bridge.reraise_if_needed()
            alive = bool(running[0])
            if not alive:
                break
        return alive

    def last_box(self, widget_id: str) -> Box | None:
        """Vrati obdelnik `Box(x, y, w, h)` widgetu z posledniho snimku, nebo `None`."""
        self._require_open()
        cbox = self._ffi.new("ithaca_gui_box*")
        found = self._ffi.new("int32_t*")
        check(self._lib.ithaca_gui_host_last_box(self._host, c_str(self._ffi, widget_id), cbox, found))
        if not found[0]:
            return None
        return Box(float(cbox.x), float(cbox.y), float(cbox.w), float(cbox.h))

    def click(self, widget_id: str) -> Box:
        """Najde widget podle `widget_id` a provede 4-krokovy klik levym tlacitkem mysi."""
        self._require_open()
        if self._frames_done == 0:
            self.frame()
        box = self.last_box(widget_id)
        if box is None:
            raise WidgetNotFoundError(widget_id)
        cx, cy = box.center
        check(self._lib.ithaca_gui_host_inject_mouse_move(self._host, cx, cy))
        self.frame()
        check(self._lib.ithaca_gui_host_inject_mouse_button(self._host, 0, 1))
        self.frame()
        check(self._lib.ithaca_gui_host_inject_mouse_button(self._host, 0, 0))
        self.frame()
        self.frame()
        return box

    def type_text(self, text: str, *, widget_id: str | None = None) -> None:
        """Vlozi UTF-8 text do aktivniho pole (nebo nejprve klikne na `widget_id` pro ziskani fokusu)."""
        self._require_open()
        if widget_id is not None:
            self.click(widget_id)
        elif self._frames_done == 0:
            self.frame()
        check(self._lib.ithaca_gui_host_inject_text(self._host, c_str(self._ffi, text)))
        self.frame(2)

    def press_key(self, key: str) -> None:
        """Stiskne a uvolni klavesu podle jmena (napr. `'Enter'`, `'Escape'`, `'Tab'`, `'Backspace'`, `'F5'`)."""
        self._require_open()
        if self._frames_done == 0:
            self.frame()
        c_name = c_str(self._ffi, key)
        check(self._lib.ithaca_gui_host_inject_key_name(self._host, c_name, 1))
        self.frame()
        check(self._lib.ithaca_gui_host_inject_key_name(self._host, c_name, 0))
        self.frame()

    def save_screenshot(self, path: str | Path) -> Path:
        """Ulozi posledni vykresleny snimek okna jako PNG (vyzaduje skutecne nebo `hidden=True` okno)."""
        self._require_open()
        if self._frames_done == 0:
            self.frame()
        out = Path(path)
        check(self._lib.ithaca_gui_host_capture_frame_png(self._host, c_str(self._ffi, str(out))))
        return out

    # -- Sluzby okna na hostiteli --

    def set_title(self, title: str) -> None:
        self._require_open()
        check(self._lib.ithaca_gui_host_set_title(self._host, c_str(self._ffi, title)))

    def set_clipboard(self, text: str) -> None:
        self._require_open()
        check(self._lib.ithaca_gui_host_set_clipboard(self._host, c_str(self._ffi, text)))

    def set_sensitive_clipboard(self, text: str, *, clear_after_ms: int = 30000) -> None:
        self._require_open()
        check(
            self._lib.ithaca_gui_host_set_sensitive_clipboard(
                self._host, c_str(self._ffi, text), int(clear_after_ms)
            )
        )

    def get_clipboard(self) -> str:
        self._require_open()
        buf = self._ffi.new("ithaca_gui_buffer*")
        check(self._lib.ithaca_gui_host_get_clipboard(self._host, buf))
        return take_buffer(self._ffi, self._lib, buf).decode("utf-8", "replace")

    def set_screen_capture_protected(self, enabled: bool = True) -> bool:
        self._require_open()
        active = self._ffi.new("int32_t*")
        check(self._lib.ithaca_gui_host_set_screen_capture_protected(self._host, 1 if enabled else 0, active))
        return bool(active[0])

    def is_screen_capture_protected(self) -> bool:
        self._require_open()
        active = self._ffi.new("int32_t*")
        check(self._lib.ithaca_gui_host_is_screen_capture_protected(self._host, active))
        return bool(active[0])

    # -- Systemova integrace (notifikace, necinnost, zamceni relace, udalosti) --

    def show_notification(
        self,
        title: str,
        body: str = "",
        *,
        id: str = "",
        privacy: NotificationPrivacy = NotificationPrivacy.FULL,
        generic_title: str = "",
        generic_body: str = "",
    ) -> None:
        """Ukaze lokalni notifikaci; text se skryje podle `privacy` driv, nez ho dostane OS.

        Vyjimka GuiError: UNSUPPORTED (beh bez okna, skryte okno, macOS mimo .app, Linux),
        INVALID_ARGUMENT (prilis dlouhe id/titulek/text, prazdny titulek), DEVICE.
        """
        self._require_open()
        check(
            self._lib.ithaca_gui_host_show_notification(
                self._host,
                c_str(self._ffi, id),
                c_str(self._ffi, title),
                c_str(self._ffi, body),
                int(NotificationPrivacy(privacy)),
                c_str(self._ffi, generic_title),
                c_str(self._ffi, generic_body),
            )
        )

    def user_idle_ms(self) -> int | None:
        """Milisekundy od posledniho vstupu uzivatele v celem systemu; None = system to nehlasi."""
        self._require_open()
        out = self._ffi.new("uint64_t*")
        code = self._lib.ithaca_gui_host_user_idle_ms(self._host, out)
        if code == _UNSUPPORTED:
            return None
        check(code)
        return int(out[0])

    def session_locked(self) -> bool | None:
        """Zamcena relace OS; None = system zamceni nehlasi (zamek aplikace nesmi predpokladat odemceno)."""
        self._require_open()
        out = self._ffi.new("int32_t*")
        code = self._lib.ithaca_gui_host_session_locked(self._host, out)
        if code == _UNSUPPORTED:
            return None
        check(code)
        return bool(out[0])

    def set_window_visible(self, visible: bool) -> None:
        """Skryje nebo ukaze okno (zavreni do oznamovaci oblasti); smycka snimku bezi dal."""
        self._require_open()
        check(self._lib.ithaca_gui_host_set_window_visible(self._host, 1 if visible else 0))

    def next_system_event(self) -> SystemEvent | None:
        """Vyzvedne nejstarsi systemovou udalost (doruci je frame()); None = zadna neni.

        Hostitel drzi nejvys 256 udalosti, starsi zahodi - volejte po kazdem frame().
        """
        self._require_open()
        kind = self._ffi.new("int32_t*")
        buf = self._ffi.new("ithaca_gui_buffer*")
        code = self._lib.ithaca_gui_host_next_system_event(self._host, kind, buf)
        if code == _NOT_FOUND:
            return None
        check(code)
        return SystemEvent(SystemEventKind(kind[0]), take_buffer(self._ffi, self._lib, buf).decode("utf-8", "replace"))

    def inject_system_event(self, kind: SystemEventKind, id: str = "") -> None:
        """Test: podstrci systemovou udalost; dojde v dalsim frame()."""
        self._require_open()
        check(self._lib.ithaca_gui_host_inject_system_event(self._host, int(SystemEventKind(kind)), c_str(self._ffi, id)))

    def request_quit(self) -> None:
        if not self._closed and self._host is not None:
            self._lib.ithaca_gui_host_request_quit(self._host)

    def close(self) -> None:
        """Ukonci aplikaci a uvolni vsechny nativni zdroje hostitele."""
        if not self._closed and self._host is not None:
            self._closed = True
            self._lib.ithaca_gui_host_close(self._host)
            self._lib.ithaca_gui_host_free(self._host)
            self._host = None
            self._keepalive.clear()


def run_app(
    draw: Callable[[Ui], None],
    *,
    app_id: str = "python-app",
    title: str = "Ithaca",
    width: int = 1100,
    height: int = 720,
    theme: str = "terracotta_dark",
    on_frame: Callable[[], None] | None = None,
    resizable: bool = True,
    hidden: bool = False,
    remember_window: bool | None = None,
    config_dir: str | Path | None = None,
) -> None:
    """Otevre nativni okno aplikace a bezi ve smycce snimku az do jeho zavreni."""
    with AppHost(
        draw,
        app_id=app_id,
        title=title,
        width=width,
        height=height,
        theme=theme,
        headless=False,
        hidden=hidden,
        resizable=resizable,
        remember_window=remember_window,
        config_dir=config_dir,
        on_frame=on_frame,
    ) as host:
        while host.frame():
            pass


__all__ = [
    "AppHost",
    "BannerResult",
    "Box",
    "DiagnosticKind",
    "GuiError",
    "LibraryNotFoundError",
    "NotificationPrivacy",
    "StatusKind",
    "SystemEvent",
    "SystemEventKind",
    "Ui",
    "WidgetNotFoundError",
    "current_theme",
    "decode_qr",
    "decode_qr_matrix",
    "encode_qr",
    "is_dark_theme",
    "run_app",
    "set_theme",
    "set_ui_scale",
    "themes",
    "ui_scale",
    "use_library",
]
