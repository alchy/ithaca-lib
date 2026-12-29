# `ithaca::render_api` a `ithaca::render` – rozhraní rendereru a OpenGL 3.3

Dva cíle CMake:

- **`ithaca::render_api`** (INTERFACE, staví se vždy) – rozhraní `IRenderer` (včetně virtuální
  metody `nativeHandle(TextureId)` a inline pomocníka `nativeTextureHandle`) bez typů grafického API
  a renderer v paměti `MemoryRenderer`. Používá ho `gui` (`ithaca::gui_core`, `ithaca::gui`,
  `ithaca::gui_embedded`), `testkit` a `view3d`.
- **`ithaca::render`** (STATIC, jen s `ITHACA_LIB_WITH_GUI`) – implementace nad OpenGL 3.3 core.

Stav: **milník M6**, sítě a 3D kreslení (`createMesh`, `drawMesh`, `drawPoints`, `drawLines`) od **M8**
(používá je [`view3d::Viewport`](view3d.md)).
Návrh: [`architecture.md`](../architecture.md), kap. 6.4.

## Účel

Aplikace **nevolají OpenGL**. Vše, co potřebuje grafickou kartu, jde přes `render::IRenderer`:

- **textury** – vytvoření z `io::Image` (`Gray8`, `Rgb8`, `Rgba8`), nahrazení celé, **nahrání části**
  (průběžně se měnící plátno), zrušení;
- **sítě** – nahrání trojúhelníkové sítě s UV **po rozích** trojúhelníků, nové polohy bez nové
  topologie (deformace každý snímek), kreslení s materiálem a drátěným překryvem, body a úsečky ve 3D;
- **cíle kreslení mimo obrazovku** – kreslení do textury (3D viewport) a **přečtení
  výsledku jako obrázku** (snímek okna, náhledy, testy);
- **základní stavy** – výřez kreslení, míchání barev, test hloubky;
- **počítadla** – živé textury a cíle, nahrané bajty (testy úniku zdrojů, rozpočet nahrávání).

Rozhraní je záměrně bez typů OpenGL: zdroje jsou neprůhledná čísla (`TextureId`, `TargetId`),
kreslení do cíle je ohraničené `beginTarget` / `endTarget`, chyby se vracejí přes `Result` / `Status`.
Druhá implementace (například nad SDL3 GPU) se tak dá doplnit beze změny volajících. Stránky
aplikací renderer nepotřebují vůbec – obrázky dostávají přes [`gui::Images`](gui.md) jako
`view::ImageId`.

## Závislosti

- `render_api`: `core` (`Result`), `io` (`io::Image`). Žádná cizí knihovna, žádná grafika.
- `render`: navíc `log` a OpenGL – na macOS systémové hlavičky a framework `OpenGL`, jinde zavaděč
  `glad` z `3rd-party` (soukromě; hlavičky OpenGL vkládá jediný soubor `src/render/gl_headers.h`).
- Kontext OpenGL renderer **nevytváří** – dostane ho od okna (vrstva `gui` přes SDL).
- Připojení: `ithaca::gui` linkuje `ithaca::render` sám; `ithaca::gui_core`, `ithaca::gui_embedded`
  (Metal na macOS, Direct3D 11 na Windows) i ostatní kód psaný jen proti rozhraní linkují pouze
  `ithaca::render_api` – nativní handle textury pro OpenGL, Metal i Direct3D 11 získají přes
  `IRenderer::nativeHandle` / `render::nativeTextureHandle` bez linkování OpenGL cíle
  `ithaca::render`.

## Vlákna a real-time

Všechna volání `IRenderer` patří **vláknu, které vlastní grafický kontext** (vlákno GUI). Nic není
`RT-SAFE`. Pracovní vlákna renderer nikdy nevolají: data pro textury odevzdávají přes
`gui::Images::postUpdate` / `postRegion` a nahraje je vlákno GUI v rámci rozpočtu snímku
([gui.md](gui.md)). `readTarget` blokuje do dokončení kreslení – je určen pro snímky, náhledy a
testy, ne pro každý snímek.

## Hlavičky

| Hlavička | Komponenta | K čemu je |
|---|---|---|
| `ithaca/render/renderer.h` | `render_api` | `IRenderer` (včetně `nativeHandle(TextureId)`), inline `nativeTextureHandle`, `TextureId`, `TargetId`, `MeshId`, `MeshDesc`, `Material`, `DrawMesh`, `DrawPoints`, `DrawLines`, `TextureOptions`, `BlendMode`, `PixelSize`, `RendererStats` |
| `ithaca/render/memory_renderer.h` | `render_api` | `MemoryRenderer` – renderer bez grafiky: drží pixely textur v paměti, hlídá argumenty, počítá zdroje (běh bez okna, základ `testkit::FakeRenderer`) |
| `ithaca/render/opengl.h` | `render` | `createOpenGlRenderer(loader)`; vkládá `ithaca/render/renderer.h`, takže zachovává plnou zpětnou kompatibilitu pro volající `nativeTextureHandle` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### Textury

- `createTexture(image, options)` – `TextureOptions` volí filtr (`Linear` / `Nearest`) a chování
  mimo rozsah (`Clamp` / `Repeat`). Šedá textura (`Gray8`) se kreslí jako `(r, r, r, 1)`.
- `updateTexture(id, image)` – nahradí celý obsah; **jiný rozměr nebo formát založí texturu znovu
  pod stejným číslem** (kdo číslo drží, nic nepozná).
- `updateTextureRegion(id, x, y, part)` – nahraje výřez; formát musí souhlasit a výřez nesmí
  přesahovat. Řádky obrázku smějí mít mezery (`stride`).
- Obrázky mají řádky **shora dolů**; renderer si orientaci hlídá sám (i u `readTarget`).
- `IRenderer::nativeHandle(TextureId)` a inline pomocník `render::nativeTextureHandle(const IRenderer&, TextureId)`
  jsou přímo v `ithaca/render/renderer.h` (`ithaca::render_api`). Vracejí neprůhledné 64bitové číslo
  textury pro kreslicí backend rozhraní napříč grafickými API (OpenGL `GLuint`, Metal
  `id<MTLTexture>`, Direct3D 11 `ID3D11ShaderResourceView*`; u rendererů bez grafiky jako
  `MemoryRenderer` a `FakeRenderer` hodnotu `TextureId`, neznámé číslo = `0`). Díky přesunu do
  `renderer.h` získá vrstva `gui` (`ithaca::gui_core` a `ithaca::gui_embedded`) nativní handle
  textury pro OpenGL, Metal i Direct3D 11 bez linkování OpenGL cíle `ithaca::render`; existující
  volající vkládající `ithaca/render/opengl.h` zůstávají plně zpětně kompatibilní, protože
  `opengl.h` vkládá `renderer.h`.

### Cíle kreslení

`createTarget(width, height, depth)` → `beginTarget(id, clear)` → kreslení → `endTarget()` →
`targetTexture(id)` (ukázat jako obrázek) nebo `readTarget(id)` (dostat `io::Image`). Cíle se
nevnořují (`Busy`). `resizeTarget` zahodí obsah. Textura cíle patří cíli: nejde zrušit zvlášť a
nepočítá se do `RendererStats::textures`. `setViewport` omezí kreslení na část cíle (polovina = jedno
oko stereo náhledu).

Takto vzniká **snímek okna**: `gui` vykreslí stejná data jako na obrazovku do cíle a přečte ho –
funguje to i u skrytého okna.

### Sítě a 3D kreslení (M8)

- `createMesh(MeshDesc)` – polohy (3 na vrchol, metry), indexy trojúhelníků, volitelně normály (jinak se
  spočítají z ploch – hladké stínování) a **UV po rozích** (2 na roh: tentýž vrchol smí mít v různých
  trojúhelnících jiné UV, švy textury nevyžadují zdvojení vrcholů). Renderer si data zkopíruje.
- `updateMeshPositions(id, positions, n)` – nové polohy (stejný počet vrcholů), normály se přepočítají,
  topologie a UV se znovu nenahrávají.
- **Orientace UV (konvence knihovny).** Obrázky (`io::Image`) mají řádky **shora dolů** a textura se
  nahrává ve stejném pořadí. Výchozí `MeshDesc::uv_origin = UvOrigin::TopLeft` znamená: `u = 0` je levý
  sloupec, `v = 0` je **horní** řádek obrázku a `v` roste dolů (jako glTF a DirectX). Data s `v`
  rostoucím **nahoru** (`v = 0` = spodní řádek: OpenGL, OBJ, Blender, kontrakt UV editoru avatara) se
  předají s `uv_origin = UvOrigin::BottomLeft` – renderer je při nahrání sítě jednou převrátí
  (`v' = 1 - v`), aplikace nic nepřevrací. Obrázek textury se nepřevrací nikdy. Totéž pole má
  `view3d::MeshView`. Ověřuje `test_view3d_render` (textura 1 × 2 se zeleným horním a modrým spodním
  řádkem, UV s `v` nahoru: s `BottomLeft` je nahoře zelená, s `TopLeft` modrá).
- `drawMesh(DrawMesh)` – matice `model`, `view`, `proj` (sloupcové, jako `view3d::Mat4`), materiál
  `Lit` (barva se stínováním, světlo od kamery, obě strany povrchu), `Unlit` (plná barva), `Textured`
  (textura × barva, bez stínování), `surface` (false = jen drát), `wireframe` (hrany trojúhelníků přes
  povrch, barva a šířka v pixelech). Test hloubky a míchání podle `setDepthTest` / `setBlend`.
- `drawPoints(DrawPoints)` – body jako kolečka s tmavým okrajem (nebo čtverce), barva a velikost
  v pixelech na bod; `depth_test` (false = vidět i za sítí), `depth_bias` (bod ležící na povrchu nezmizí).
- `drawLines(DrawLines)` – úsečky (6 čísel na úsečku) se šířkou v pixelech, `depth_test`, `depth_bias`.
- `RendererStats::meshes` (živé sítě, test úniku) a `draw_calls`.

Implementace OpenGL kreslí síť **po rozích** (každý trojúhelník má vlastní tři vrcholy s polohou, normálou,
UV a barycentrickou souřadnicí). Drátěný překryv se kreslí ve fragment shaderu z barycentrických
souřadnic – OpenGL core na macOS neumí čáry širší než 1 pixel a překryv tak nepotřebuje posun hloubky
(hrana je součástí téhož povrchu, nemůže s ním „zápasit“ o hloubku). Body a úsečky jsou čtverce
roztažené ve vertex shaderu na velikost v pixelech (instancované kreslení). Shadery vznikají až při
prvním 3D kreslení. Textura cíle má řádky **zdola nahoru** – při zobrazení jako obrázek se svislá
souřadnice převrací (výřez `{0, 1, 1, -1}`); `readTarget` orientaci opravuje sám.

### Bez grafiky

`MemoryRenderer` se chová jako skutečný renderer ve všem, co jde ověřit bez grafické karty, a navíc
vydá pixely textury (`pixelsOf`). `testkit::FakeRenderer` k němu přidává záznam volání
([testkit.md](testkit.md)). Kód psaný proti `IRenderer&` se tak testuje bez okna.

### Windows a další platformy – NEOVĚŘENO

Na tomto stroji je ověřen jen macOS (OpenGL 4.1 core přes systémové hlavičky). Pro Windows je
připraveno, ale **nepřeloženo a nespuštěno**:

- `src/render/gl_headers.h` vkládá mimo macOS `<glad/gl.h>` a `src/render/CMakeLists.txt` linkuje
  `ithaca::3p_glad`;
- `createOpenGlRenderer(loader)` zavolá `gladLoadGL(loader)`; `gui` předává `SDL_GL_GetProcAddress`
  (kontext WGL vytváří SDL podle atributů „3.3 core“);
- co ověřit: typ ukazatele zavaděče (`GLADloadfunc` proti `SDL_FunctionPointer`), kontext 3.3 core na
  ovladačích Intel/AMD/NVIDIA, `glTexParameteriv(GL_TEXTURE_SWIZZLE_RGBA)` a test
  `test_render_gl_renderer`.

## Chyby

| Situace | Kód |
|---|---|
| neplatný obrázek, nekladný rozměr, jiný formát výřezu, výřez přesahuje texturu | `InvalidArgument` |
| síť bez poloh či trojúhelníků, index mimo rozsah, `updateMeshPositions` s jiným počtem vrcholů | `InvalidArgument` |
| neznámé číslo textury, cíle nebo sítě (i textura patřící cíli u `updateTexture`) | `NotFound` |
| `beginTarget`, když je otevřený jiný cíl | `Busy` |
| grafické API zdroj nevytvořilo, kontext starší než 3.3, `glReadPixels` selhal | `Device` |

`destroyTexture`, `destroyTarget` a `textureSize` s neznámým číslem chybu nehlásí (nic neudělají,
rozměr `0 × 0`). Zdroje, které volající nezrušil, uvolní destruktor rendereru a zapíše varování do logu.

## Příklad

Stejný kód se překládá a spouští jako test `test_render_example` (`tests/render/example_render.cpp`).

```cpp
#include <ithaca/io/image.h>
#include <ithaca/render/memory_renderer.h>
#include <ithaca/render/renderer.h>

using namespace ithaca;

// Kod pise proti rozhrani IRenderer: stejne funguje nad OpenGL (render::createOpenGlRenderer)
// i bez grafiky (render::MemoryRenderer) - proto jde otestovat bez okna.
static Status drawPreview(render::IRenderer& renderer, render::TextureId& texture_out) {
    // 1. Textura z obrazku v pameti.
    const io::Image canvas = io::makeImage(256, 256, io::PixelFormat::Rgba8);
    Result<render::TextureId> texture = renderer.createTexture(canvas);
    if (!texture.ok()) return texture.error();
    texture_out = texture.value();

    // 2. Prubezna zmena: jen pruh 256 x 16 pixelu od radku 32 (zbytek textury zustava).
    io::Image strip = io::makeImage(256, 16, io::PixelFormat::Rgba8);
    for (uint8_t& byte : strip.pixels) byte = 255;
    const Status updated = renderer.updateTextureRegion(texture_out, 0, 32, strip);
    if (!updated.ok()) return updated;

    // 3. Kresleni mimo obrazovku a precteni vysledku jako obrazku (nahled, test).
    Result<render::TargetId> target = renderer.createTarget(128, 128, false);
    if (!target.ok()) return target.error();
    const float clear[4] = {0.f, 0.f, 0.f, 1.f};
    const Status began = renderer.beginTarget(target.value(), clear);
    if (!began.ok()) return began;
    // ... sem patri kresleni (view3d::Viewport, backend rozhrani) ...
    renderer.endTarget();
    const Result<io::Image> image = renderer.readTarget(target.value());
    renderer.destroyTarget(target.value());
    return image.ok() ? okStatus() : image.error();
}
```

## Hooky

Vrstva `render` žádné hooky aplikace nemá a aplikaci nikdy nevolá. Místa, kde se dosazuje jiné
chování:

| Místo | Kdo dosazuje | K čemu |
|---|---|---|
| `IRenderer` | `render` (OpenGL), `MemoryRenderer`, `testkit::FakeRenderer`, později další backend | výměna grafického API beze změny `gui` a `view3d` |
| `GlLoader` v `createOpenGlRenderer` | okno (`gui` předá `SDL_GL_GetProcAddress`) | načtení funkcí OpenGL mimo macOS |
| `IRenderer::nativeHandle` / `nativeTextureHandle` (`ithaca/render/renderer.h`) | implementují jednotlivé renderery (OpenGL, Metal, Direct3D 11, výchozí `id.value`), čte jen `gui` | předání textury kreslicímu backendu ImGui bez linkování OpenGL cíle `ithaca::render` |

Testy: `test_render_example` (bez okna), `test_testkit_fake_renderer` (bez okna),
`test_render_gl_renderer` (skryté okno; bez displeje se přeskočí kódem 77; od M8 i sítě s UV po rozích,
deformace, drátěný překryv, body a úsečky ověřené na pixelech).
