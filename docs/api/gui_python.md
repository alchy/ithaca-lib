# `ithaca.gui` – jednoduchá grafická okna a bezokenní testy v Pythonu

Balíček Pythonu `python/ithaca/gui` (`from ithaca import gui`) nad sdílenou knihovnou
`libithaca_gui` (cíl CMake `ithaca::gui_shared`, hlavička `include/ithaca/gui/gui_c.h`, staví se při
`ITHACA_LIB_WITH_GUI=ON`).

## Účel

`ithaca.gui` zpřístupňuje nativní grafickou vrstvu C++20 (`ithaca::gui` + `ithaca::view`) vývojářům
v Pythonu bez nutnosti znát C++, SDL3, OpenGL nebo Dear ImGui:

- **stejný klidný vzhled a písma** jako v nativních C++ aplikacích nad knihovnou (zabudovaná písma
  Inter a JetBrains Mono, 8 produkčních tmavých i světlých motivů bez oslnění očí);
- **žádný překladač při instalaci v Pythonu** – vazba běží přes `cffi` v režimu ABI přímo proti
  deklaracím v `gui_c.h`;
- **bezpečnostní funkce z krabice** – nativní ochrana okna proti screenshotům a screen-recorderům,
  citlivá schránka s automatickým vymazáním, nezavíratelné bezpečnostní bannery a standardní
  ISO/IEC 18004 QR kódy;
- **bleskové automatické UI testy bez displeje** – `gui.AppHost(..., headless=True)` vykreslí celé
  okno v paměti a nechá test klikat na tlačítka podle ID a psát do polí na CI serveru bez X11/Waylandu.

### Požadavky a načtení nativní knihovny

Jedinou závislostí v Pythonu je `cffi`:

```bash
python3 -m pip install -r python/ithaca/gui/requirements.txt
```

Sdílenou knihovnu (`libithaca_gui.dylib` na macOS, `libithaca_gui.so` na Linuxu, `ithaca_gui.dll` na
Windows) balíček najde automaticky v tomto pořadí:

1. cesta zadaná voláním `gui.use_library("/cesta/k/libithaca_gui.dylib")` před prvním použitím,
2. proměnná prostředí `ITHACA_GUI_LIBRARY` (a volitelně `ITHACA_GUI_HEADER` pro `gui_c.h`),
3. složka samotného Python balíčku `python/ithaca/gui/` (přibalená distribuce),
4. složky `build*/gui/` v kořeni repozitáře `ithaca-lib`.

Když knihovnu, hlavičku `gui_c.h` nebo balíček `cffi` nenajde, vyvolá `gui.LibraryNotFoundError`
(podtřída `gui.GuiError`); text říká, kde hledal a kterou proměnnou nastavit.

---

## 5minutový rychlý start: První okno na 10 řádků

```python
from ithaca import gui

pocet = 0

def draw(ui: gui.Ui) -> None:
    global pocet
    ui.heading("Moje první okno")
    if ui.primary_button("add_btn", f"Kliknuto: {pocet}×"):
        pocet += 1

gui.run_app(draw, title="Ukázka", width=640, height=420, theme="terracotta_dark")
```

### Jak přemýšlet v okamžitém režimu (Immediate Mode)

Pokud znáte starší knihovny (Tkinter, Qt), možná jste zvyklí nejdříve vytvořit objekty tlačítek,
registrovat jim `on_click` callbacky a pak měnit jejich text přes `label.set_text(...)`.

V `ithaca.gui` je to mnohem jednodušší:

1. **Stav drží obyčejné Python proměnné** (nejlépe `@dataclass`).
2. Funkce `draw(ui)` se zavolá **každý snímek** (~60× za sekundu) a rovnou popíše, co má být právě
   teď na obrazovce.
3. `if ui.primary_button("id", "Popisek"):` rovnou vrátí `True` v tom snímku, kdy uživatel klikl.
   Vstupy jako `ui.input_text(...)` nebo `ui.checkbox(...)` rovnou vracejí aktuální hodnotu.
4. **Každý interaktivní prvek má své stálé anglické `id`** (`"add_btn"`, `"user_input"`). Podle
   tohoto `id` prvek poznává jak knihovna, tak vaše automatické testy (`host.click("add_btn")`), i
   když se viditelný český popisek na tlačítku změní.

---

## Rozvržení a přehled widgetů

Doporučený vzor pro čistou aplikaci je uložit stav do `@dataclass`:

```python
from dataclasses import dataclass
from ithaca import gui


@dataclass
class State:
    tab: int = 0
    jmeno: str = ""
    heslo: str = ""
    souhlas: bool = False
    hlasitost: float = 0.5
    rezim: int = 0


state = State()


def draw(ui: gui.Ui) -> None:
    ui.heading("Nastavení stanice")
    state.tab = ui.tabs("hlavni_tabs", ["Obecné", "Zabezpečení"], state.tab)
    ui.spacer(6)

    if state.tab == 0:
        with ui.panel("karta_obecne", border=True):
            ui.eyebrow("PROFIL")
            state.jmeno = ui.input_text("jmeno", state.jmeno, hint="Zadejte název stanice")
            state.rezim = ui.combo("rezim", "Provozní režim", state.rezim, ["Klidný", "Výkonný"])
            state.hlasitost = ui.slider_float("hlasitost", "Úroveň", state.hlasitost)
            state.souhlas = ui.checkbox("souhlas", "Povolit automatické připojení", state.souhlas)

            ui.separator()
            with ui.row():
                with ui.disabled(not state.souhlas):
                    if ui.primary_button("ulozit", "Uložit"):
                        ui.set_title(f"Stanice – {state.jmeno or 'výchozí'}")
                if ui.danger_button("konec", "Ukončit"):
                    ui.request_quit()
    else:
        with ui.panel("karta_heslo", border=True):
            ui.muted_text("Přístupový klíč se nikdy nezapisuje do logu.")
            state.heslo = ui.input_password("heslo", state.heslo, hint="Tajný klíč")

    ui.status_bar("Připraveno", kind="ok")
```

### Souhrn metod `gui.Ui`

| Skupina | Metody | Co dělají |
|---|---|---|
| **Texty** | `heading(text)`, `eyebrow(text)`, `label(text)`, `muted_text(text)`, `wrapped_text(text, width=0)`, `monospace_text(text)` | Nadpis sekce, horní štítek skupiny, běžný text, klidný sekundární text, zalamovaný odstavec, neproporcionální písmo pro kódy a otisky |
| **Tlačítka** | `primary_button(id, label)`, `button(id, label)`, `danger_button(id, label)`, `small_button(id, label)` | Vracejí `True` při kliknutí; `primary_button` zvýrazní hlavní akci akcentem motivu, `danger_button` varovnou barvou |
| **Vstupy** | `input_text(id, val, hint="")`, `input_password(id, val, hint="")`, `checkbox(id, lbl, val)`, `toggle(id, lbl, val)`, `slider_float(id, lbl, val, min_value=0, max_value=1)`, `combo(id, lbl, idx, items)` | Vždy vracejí novou hodnotu (`str`, `bool`, `float`, `int`). Příznak změny v tomto snímku nese `ui.last_changed` |
| **Rozvržení** | `with ui.row(gap=-1):`, `same_line(gap=-1)`, `with ui.panel(id, box=None, border=True):`, `with ui.scroll(id, box=None):`, `tabs(id, labels, idx)`, `separator()`, `spacer(h=-1)`, `place(box)`, `set_next_width(w)` | Vodorovné skládání na řádek, karty s automatickou výškou nebo pevným `box=(x, y, w, h)`, rolování, záložky |
| **Stav a řízení** | `with ui.disabled(cond):`, `with ui.scope_id(prefix):`, `progress_bar(fraction, overlay=None)`, `status_bar(text, kind="info")` | Dočasné zašednutí ovládacích prvků, předpona ID pro vykreslování v cyklu `for`, ukazatel průběhu (`fraction < 0` = běžící pruh) |
| **Průvodce a bannery** | `step_header(id, steps, current_step)`, `diagnostic_banner(id, msg, kind=..., title=..., action=..., closable=...)` | Vodorovný ukazatel kroků `1..N` a stavový/bezpečnostní pruh |
| **QR kód** | `qr_code(id, payload, size=180.0)` | Vykreslí ISO/IEC 18004 QR kód čitelný telefonem |

> **Tip pro cykly `for`:** Kreslíte-li v cyklu seznam položek se stejným tlačítkem `"smazat"`, obalte
> každou položku do `with ui.scope_id(str(i)):`. Úplné ID tlačítka pak bude `"0/smazat"`,
> `"1/smazat"` atd. a prvky si nebudou kolidovat.

---

## Klidné tmavé a světlé motivy

Knihovna obsahuje 8 produkčních motivů navržených pro dlouhodobou práci (4 tmavé a 4 světlé) a 6
uměleckých motivů `n1`, `m1`, `s1`, `m2`, `m3`, `m4`:

| Klíč motivu | Varianta | Charakteristika |
|---|---|---|
| `"terracotta_dark"` / `"terracotta_light"` | tmavý / světlý | Tmavý grafit `#121316` nebo klidný papír `#E3E2DE` s teplým terakotovým akcentem (výchozí v Pythonu) |
| `"nocturno_dark"` / `"nocturno_light"` | tmavý / světlý | Chladnější noční / denní tón s ocelově modrým akcentem |
| `"niceday_dark"` / `"niceday_light"` | tmavý / světlý | Přírodní šalvějově zelený akcent |
| `"slate_dark"` / `"slate_light"` | tmavý / světlý | Neutrální břidlicový zeleno-modrý akcent |

**Ochrana zraku u světlých motivů:** Žádný z produkčních světlých motivů (`*_light`) nepoužívá
ostrou čistou bílou `#FFFFFF` – jas všech ploch a pozadí je zastropován na `#EEEEEE` (`0xEE`), což
výrazně snižuje oslnění očí na moderních displejích s vysokým jasem.

```python
gui.set_theme("terracotta_light")
print(gui.current_theme(), gui.is_dark_theme())  # terracotta_light False
gui.set_ui_scale(1.25)                           # zvetseni rozhrani na 125 %
```

---

## QR kódy a bezpečnost okna

### ISO QR kódy (`ui.qr_code` a `gui.encode_qr`)

Widget `ui.qr_code("pair_qr", payload, size=200)` vykreslí standardní **ISO/IEC 18004** QR kód (režim
Byte, automatická volba verze 1..20 až do **858 bajtů**, Reed-Solomon ECC M/L a výběr optimální
masky 0..7). Kód má vždy klidné světlé pozadí `#EEEEEE` se 4modulovou ochrannou zónou (quiet zone) a
ostré tmavé moduly `#121316` zarovnané na celé body, takže jej fotoaparát telefonu spolehlivě přečte
v tmavém i světlém motivu.

Potřebujete-li matici QR kódu zpracovat přímo v Pythonu (např. vypsat do terminálu nebo uložit
vlastním způsobem), zavolejte `gui.encode_qr`:

```python
matice = gui.encode_qr("https://example.org/overeni")
# matice je list[list[bool]] rozmeru N x N (True = tmavy modul, False = svetly)
```

Opačný směr – přečtení QR kódu (`view/qr_decode.h`, popis v [view](view.md)):

```python
obsah = gui.decode_qr_matrix(matice)               # bytes; b"https://example.org/overeni"
try:
    obsah = gui.decode_qr(rgba, sirka, vyska)      # rgba: bytes, 4 bajty na pixel; stride=0 = bez vyplne
except gui.GuiError as chyba:                      # chyba.error_name: "NotFound", "InvalidArgument", ...
    print("QR nenalezen:", chyba.error_name)
```

Chyba všech tří funkcí (`encode_qr`, `decode_qr`, `decode_qr_matrix`) je výjimka `gui.GuiError` s atributy
`error_name` (např. `"NotFound"`, `"InvalidArgument"`, `"Format"`, `"VerificationFailed"`), `code` a `detail`.
Podpisy: `gui.decode_qr(rgba: bytes, width: int, height: int, *, stride: int = 0) -> bytes` (`stride` =
bajtů na řádek, 0 = `width * 4`), `gui.decode_qr_matrix(matrix: Sequence[Sequence[bool]]) -> bytes`
(čtvercová matice, `True` = tmavý modul – přesně tvar, který vrací `encode_qr`).
Obě funkce vracejí `bytes` (text dekódujte `.decode("utf-8")`). Obsah může být tajemství
(`otpauth://`): nelogujte ho. Krátký buffer (méně bajtů, než žádá šířka, výška a `stride`) je
`InvalidArgument`, nikdy čtení mimo paměť. C funkce: `ithaca_gui_decode_qr_modules`, `ithaca_gui_decode_qr_rgba`.

### Ochrana okna proti snímání obrazovky

Zobrazuje-li okno citlivé údaje (párovací QR kód, jednorázový klíč, důvěrnou komunikaci), zapněte
ochranu proti screenshotům a nahrávání obrazovky:

- na **Windows** nastaví `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)`,
- na **macOS** nastaví `NSWindowSharingNone`,
- na platformách bez nativní podpory (X11/Wayland) nebo v `headless` režimu nikdy nespadne a vrátí
  `False`, abyste mohli uživatele pravdivě upozornit.

```python
def draw(ui: gui.Ui) -> None:
    if not ui.is_screen_capture_protected():
        podporovano = ui.set_screen_capture_protected(True)
        if not podporovano:
            # Kriticke varovani: danger_locked NIKDY nema zaviraci krizek!
            ui.diagnostic_banner(
                "capture_warn",
                "Tento systém neumí skrýt okno před záznamem obrazovky.",
                kind="danger_locked",
                title="OCHRANA OBRAZOVKY NEDOSTUPNÁ",
            )
```

### Citlivá schránka s automatickým vymazáním

Místo obyčejného `ui.set_clipboard(text)` použijte pro hesla, tokeny a kódy
`ui.set_sensitive_clipboard`:

```python
if ui.button("copy_token", "Zkopírovat jednorázový kód"):
    ui.set_sensitive_clipboard(tajny_kod, clear_after_ms=20_000)
```

Knihovna text označí příznaky proti uložení do historie správců schránky (macOS
`ConcealedType` / `TransientType`, Windows `ExcludeClipboardContentFromMonitorProcessing`) a po
uplynutí `clear_after_ms` (výchozí 30 s) schránku v rámci běhu okna **automaticky vymaže** – avšak
pouze tehdy, pokud v ní stále leží tentýž citlivý text (pokud si uživatel mezitím zkopíroval jinou
poznámku, knihovna mu ji nesmaže).

---

## Napojení na úlohy na pozadí bez zamrznutí okna

**Hlavní pravidlo:** Funkce `draw(ui)` běží na vlákně okna 60× za sekundu. **Nikdy** v ní nevolejte
`time.sleep()`, zdlouhavé výpočty ani blokující síťové požadavky – okno by po tu dobu přestalo
reagovat na myš.

Dlouhou práci spusťte ve vlákně na pozadí (`threading.Thread`), výsledek pošlete přes
`queue.SimpleQueue` a vyzvedněte jej v callbacku `on_frame`, který se volá jednou na začátku každého
snímku:

```python
import queue
import threading
import time
from dataclasses import dataclass
from ithaca import gui


@dataclass
class AppState:
    pracuje: bool = False
    vysledek: str = "Zatím nespuštěno"


state = AppState()
hotovo_fronta: queue.SimpleQueue[str] = queue.SimpleQueue()


def uloha_na_pozadi() -> None:
    time.sleep(1.5)  # simulace sitoveho dotazu nebo vypoctu mimo vlakno GUI
    hotovo_fronta.put("Spojení ověřeno za 1,5 s")


def on_frame() -> None:
    # Neblokujici vyzvednuti zprav z pracovniho vlakna pred vykreslenim snimku:
    while not hotovo_fronta.empty():
        state.vysledek = hotovo_fronta.get_nowait()
        state.pracuje = False


def draw(ui: gui.Ui) -> None:
    ui.heading("Úloha na pozadí")
    ui.label(state.vysledek)

    if state.pracuje:
        ui.progress_bar(-1.0, overlay="Probíhá ověřování…")

    with ui.disabled(state.pracuje):
        if ui.primary_button("start_btn", "Spustit kontrolu"):
            state.pracuje = True
            threading.Thread(target=uloha_na_pozadi, daemon=True).start()


# gui.run_app(draw, on_frame=on_frame, title="Živé okno")
```

Okno zůstává po celou dobu výpočtu plynulé (60 FPS) a zneaktivní se pouze tlačítko `start_btn`.

---

## Automatické bezokenní UI testy (`gui.AppHost`)

Stejnou funkci `draw(ui)` můžete otestovat v běžném `unittest` nebo `pytest` testu **bez otevírání
okna a bez grafické karty** pomocí `gui.AppHost(..., headless=True)`:

- `host.click("widget_id")` najde obdélník prvku z posledního snímku a sám provede celý 4krokový
  klik myší (`move` → `frame` → `mouse_down` → `frame` → `mouse_up` → `frame` → `frame`);
- `host.type_text("Text", widget_id="pole_id")` nejprve klikne do pole pro získání fokusu a poté do
  něj zapíše UTF-8 text;
- `host.press_key("Enter")` / `host.press_key("Escape")` simuluje stisk klávesy;
- pokud v `draw(ui)` nastane jakákoli Python výjimka (`AssertionError`, `ValueError`…), `AppHost`
  ji bezpečně přenese přes hranici C ABI a vyhodí přímo ve vašem testu.

```python
import unittest
from ithaca import gui


class MojeOknoTest(unittest.TestCase):
    def test_formular_a_tlacitko(self) -> None:
        stav = {"jmeno": "", "odeslano": 0}

        def draw(ui: gui.Ui) -> None:
            stav["jmeno"] = ui.input_text("jmeno_pole", stav["jmeno"], hint="Jméno")
            if ui.primary_button("odeslat_btn", "Odeslat"):
                stav["odeslano"] += 1

        with gui.AppHost(draw, app_id="moj-test", headless=True, theme="terracotta_light") as host:
            host.type_text("Marie", widget_id="jmeno_pole")
            self.assertEqual(stav["jmeno"], "Marie")

            host.click("odeslat_btn")
            self.assertEqual(stav["odeslano"], 1)


if __name__ == "__main__":
    unittest.main()
```

Potřebujete-li v testu na stroji s displejem vygenerovat i skutečný PNG snímek obrazovky bez
probliknutí okna na monitoru, otevřete hostitele s `headless=False, hidden=True`, odkrokujte snímky
`host.frame(3)` a zavolejte `host.save_screenshot("nahled.png")`.
