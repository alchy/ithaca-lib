# Orchestrátor – co musí agent vědět, než začne

Přečti vždy, než v projektu cokoli zapíšeš. Je to stručný výtah; podrobnosti má návod projektu
`docs/portal-agents.md`, postup a architektonické principy `docs/bootstrap.md`, pravidla `docs/rules.md`.

## Co to je

Orchestrátor je lokální portál projektu: pasivní tabule s plánem, deníkem, úkoly, otázkami na uživatele,
rozhodnutími, nálezy a výsledky kontrol. Nic nespouští. Zdrojem pravdy pro návrh, pravidla a plán jsou
soubory v repu; portál je zobrazuje. Ovládá se skriptem `project-web/run.sh` v repu projektu.

## Odkud se bere a kdy si ho přizpůsobit

- Orchestrátor si **nainstaluješ z repozitáře ithaca-lib** (složka `orchestrator/`; postup v `README.md` této
  složky) a používáš ho tak, jak je.
- Když projektu v něčem nevyhovuje, **smíš si ho přizpůsobit**. Nejdřív zkus nastavení (`project-web/project.json`),
  vlastní dokumenty a vlastní generátory. Když to nestačí, založ si místní instanci:
  `project-web/run.sh localize` zkopíruje nástroj do `project-web/orchestrator/`.
- Od té chvíle pracuješ s **místní instancí**: `run.sh` ji používá sám, upravuješ ji v repozitáři projektu
  a commituješ ji tam. **Do ithaca-lib se její změny necommitují** a do knihovny nezasahuješ.
- Po úpravě pusť její testy (`python3 project-web/orchestrator/orchestrator.py test`), portál restartuj
  (`project-web/run.sh restart`) a změnu zapiš do deníku. Co jsi změnil a proč, patří i do návodu projektu.

## Než začneš

```
project-web/run.sh status || project-web/run.sh start   # status končí kódem 0, když portál běží, jinak 1
export ITHACA_ORCH_ACTOR=<tvoje jméno>     # bez jména portál každý zápis odmítne
S=<tvůj úsek>; C() { project-web/run.sh client "$@"; }
C summary                                  # stav, otevřené otázky; v záhlaví webu ověř repozitář a složku
C list streams order=asc                   # plán: fáze; pole "id" je <id fáze> pro stream=…
C list journal limit=20                    # co se dělo naposledy
C list backlog status=open                 # otevřené úkoly a otázky
```

Jméno a úsek máš v zadání nebo v `docs/portal-agents.md`, kapitola 0. Proměnné nastav v každém novém shellu.

**Port portálu si nevymýšlej.** Každý repozitář má vlastní port a na stroji běží portály více projektů.
Port je zapsaný na jednom místě: klíč `port` v `project-web/project.json` (zapíše ho `init --port`); odtud ho
čte portál i klient. Když port neznáš (zakládáš portál, nebo v `project.json` chybí), zeptej se uživatele.
Port přiděluje uživatel a sám ho doplní do popisu repozitáře (README); teprve pak s ním pracuj. Koordinátor
po dotazu na uživatele vyplní i ostatní místa `<doplň>` v `docs/portal-agents.md`, kapitola 0 (cizí porty,
na které se nesahá, intervaly, konvence). Nezkoušej volné porty a nikdy nepiš do portálu, u kterého sis
v záhlaví neověřil jméno repozitáře a složku.

**Id fáze** (`stream=<id fáze>`) je číslo `id` z výpisu `C list streams order=asc`, ne `key`
z `docs/roadmap.json` (klíč je jen začátek názvu fáze před ` · `).

## Pět pravidel

1. **Zapisuj jen do svého úseku** (`section=$S`) a jen pod svým jménem. Zápis do cizího úseku portál odmítne.
   Co chceš změnit jinde, pošli jako zpětnou vazbu do svého úseku.
2. **Nejdřív commit, potom zápis.** Záznam o práci nese commit a větev, které odpovídají tomu, co popisuje.
3. **„Hotovo“ nepíšeš ty.** Práci předáš (`handed_over`, vždy s polem `commit`), přijme ji koordinátor po
   ověření a sloučení. Výsledky testů a brány zapisuje jen generátor z výstupu nástrojů (`run.sh junit`;
   testy nespouští, pusť je před ním nad aktuálním commitem).
4. **Když ti chybí informace od uživatele, doptej se. Nehádej.** Platí to pro všechno, co nemáš v zadání
   ani v repu: port, jméno a úsek, rozsah, priority, cíl úkolu, přístupy. Je-li uživatel v rozhovoru, zeptej
   se ho přímo; jinak založ otázku v portálu. Jedna otázka na záznam, s variantami a výchozí volbou, podle
   které budeš pokračovat. Mezitím dělej práci, která na odpovědi nezávisí. Mlčení není souhlas a domněnku
   nikdy nezapisuj jako rozhodnutí uživatele.
5. **Žádná tajemství**: hesla, klíče, tokeny, osobní údaje ani skutečná jména serverů do portálu ani do repa.
   Záznamy se nemažou. Složky s výstupy testů a sestavení (např. `build/`) obsahují jméno stroje a místní
   cesty: necommituj je a nezveřejňuj.

## Běžný den

| Kdy | Příkaz |
|---|---|
| Začínám úlohu | `C post journal section=$S task=<úloha> stream=<id fáze> status=started commit=<hash> branch=<větev> text="…"` |
| Než sáhnu do modulu | `C tree` (přehled) a `C tree <id modulu>` (skladba a kdo ho používá); `--data`, `--api` |
| Nový modul, veřejná metoda, položka nebo cesta | nejdřív do návrhu (strom), schválení otázkou v backlogu, teprve potom kód; po commitu `run.sh import` a `C tree <id modulu> --diff` |
| Beru úkol | `C patch backlog <id> status=in_progress` |
| Ověřený mezivýsledek | totéž co začátek, `status=progress` |
| Potřebuji rozhodnutí | `C post backlog section=$S kind=question blocking=1 title="…" text=@otazka.md`, pak deník `status=blocked` |
| Našel jsem chybu | `C post findings section=$S code=<ZKRATKA ÚSEKU>-<pořadí> priority=high title="…" location="soubor:řádek" text="…"` |
| Chci změnu cizího modulu | `C post feedback section=$S target_kind=module target=<id modulu> title="…" text="…"` |
| Předávám práci | `C patch backlog <id> status=handed_over commit=<hash>` (bez `commit` portál předání odmítne; práce bez commitu: `commit="bez commitu: <důvod>"`) a deník `status=done` s tím, co je neověřené a nehotové |
| Zapisuji výsledky testů | pusť testy nad aktuálním commitem, potom `project-web/run.sh junit "<běh>" $S <JUnit XML> --command "<příkaz>"`; `--command` se jen zaznamená, XML starší než poslední commit příkaz odmítne |
| Revizor: ověřuji opravu nálezu | `C patch findings <id> status=verified evidence="<příkaz nebo test, výsledek, commit>"`; bez `evidence` portál zápis odmítne |
| Spustil jsem aplikaci | `C state app:<jméno> <port>`; po ukončení `C state app:<jméno> ""` |

Před commitem: `project-web/run.sh check` (dokumenty a návrh) a `project-web/run.sh lint` (hlavičky
souborů a závislosti). Každý zdrojový soubor s kódem má hlavičku `@component`, `@purpose`, `@depends`;
prázdný soubor (např. prázdný `__init__.py`) hlavičku nemá a lint ho přeskočí.

**Návrh vzniká nejdřív jako strom.** Popisy stojí u věcí, které popisují (komentář nad deklarací, docstring,
`@route`, `@command`), a portál z nich strom skládá sám. Celý postup je v [docs/trees.md](docs/trees.md).

## Když portál odmítne zápis

- **403** říká, proč a co udělat místo toho: chybí jméno („zapis bez jmena odmitnut“ – nastav
  `ITHACA_ORCH_ACTOR`; klient to napíše i sám), jméno projekt nezná („zapisujici '<jméno>' nema v projektu
  zadnou roli“), cizí úsek, nebo krok, který patří jiné roli (přijetí úkolu a rozhodnutí koordinátorovi, stav
  nálezu `verified` revizorovi, výsledky testů generátoru).
- **400** je neznámé pole, nepovolená hodnota nebo chybějící údaj (např. předání nebo přijetí bez commitu,
  `verified` bez důkazu v `evidence`, duplicita bez odkazu na původní záznam, kód nálezu, který už existuje,
  změna rozhodnutí – to se mění novým rozhodnutím se `supersedes=<id>`). Nic se nezapsalo.
- Výstup příkazu nefiltruj tak, aby chybu skryl. Když portál neběží nebo zápis selže, informaci neztrať
  a nezapisuj ji jinam: oznam to koordinátorovi a záznam dopiš po obnovení.

## Role

Koordinátor (vlastník výchozího úseku) plánuje, rozhoduje a přijímá práci. Agent úseku zapisuje jen do svého
úseku. Revizor (jméno začíná `review-`) kontroluje, neopravuje, a jako jediný zapisuje „ověřeno“ u nálezů.
Generátor zapisuje výsledky nástrojů. Uživatel píše z webu a má poslední slovo. Jméno je jen deklarace:
pravidla chrání před omylem, ne před úmyslem.

## Kde je víc

| Potřebuji | Kde |
|---|---|
| Všechny příkazy podle situace, role podrobně | `docs/portal-agents.md` v repu projektu |
| Vrstvy, moduly, hlavičky souborů, plachty | `docs/bootstrap.md`, kapitola 2 |
| Kontroly, revize, audit | `docs/checks.md`, `docs/review-manifest.md`, `docs/audit.md` |
| Pole a povolené hodnoty každého záznamu | `C meta`, úplná reference v záložce Dokumentace portálu |
| Založení portálu v novém repu | `README.md` v této složce |
