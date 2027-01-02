## Jak se stromy pracovat

Návrh vzniká **nejdřív jako strom**, kód ho potom potvrzuje. Popisy stojí u věcí, které popisují; strom se z nich skládá sám a ručně se nekreslí.

### Barvy

| stav | znamená |
|---|---|
| zelená | v kódu (a v návrhu, pokud to místo popisuje) |
| oranžová | jen navrženo |
| červená | v kódu navíc: návrh to místo popisuje a tohle v něm není |
| prázdný kroužek | bez popisu |

### Postup agenta

1. **Než začneš:** `project-web/run.sh client tree` a `client tree <modul>` (`--data` struktury a klíče, `--api` rozhraní ven). Zjisti, co už je, co je navržené a kdo modul používá.
2. **Nový modul, veřejný typ, funkce, metoda nebo datová položka** jde nejdřív do `docs/architecture/design/<úsek>.json` (`types`, `methods` s `purpose`, `fields`; cesty a příkazy do `interfaces`). Potom `run.sh layers`, `run.sh check`, `run.sh import` a commit.
3. **Požádej o schválení:** otázka v backlogu s odkazem na modul. Uživatel připomínkuje uzly ve stromu; přečteš je `client list feedback`. Bez odpovědi se kód nepíše.
4. **Kód s popisy:** C a C++ komentář těsně nad deklarací (u položky i za řádkem), Python docstring; soubor má `@component`, `@purpose`, `@depends`. Do popisu patří jen účel, ne jméno a parametry. Cestu REST a příkaz označ řádkem `@route GET /cesta - popis` nebo `@command jméno - popis`. Co zůstalo bez popisu, vypíše `run.sh lint --descriptions`.
5. **Po commitu:** `run.sh import` a `client tree <modul> --diff`.
   - *v kódu navíc*: doplň do návrhu s důvodem, nebo z kódu odstraň;
   - *navrženo*: zbývá udělat, uveď to v deníku;
   - *bez popisu*: doplň popis.
6. **Kód má pravdu a návrh ne:** oprav návrh ve stejném commitu a napiš proč.

Soukromé funkce do návrhu nepatří.

### Revize

Malý model dostane jen výstup `client tree <modul>` a návrh. Neumí-li říct, co modul dělá, na čem závisí a kdo ho používá, opraví se popisy.
