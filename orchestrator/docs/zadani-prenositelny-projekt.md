# Zadání: projekt přenositelný i s portálem a správce portálu

Stav: 🟡 zadání, neimplementováno. První zkouška běží ručně v jednom projektu.

## Cíl

Projekt pracuje s **vlastním orchestrátorem jako odvozenou instancí**. Do svého repozitáře si bere všechno: nástroj, konfiguraci, dokumenty i data (deník, úkoly, otázky, rozhodnutí, plán, diagramy). Po naklonování jinde spustí `project-web/run.sh start` stejný portál se stejným stavem, beze změn. O portál pečuje **jeden vyhrazený agent, správce**.

## Co už existuje a nepíše se znovu

| potřeba | existuje |
|---|---|
| vlastní instance nástroje v repu projektu | `run.sh localize` ([README, kap. 9](../README.md)), pravidla úprav v [návodu, kap. 18](../templates/portal-agents.md.tmpl) |
| role a jména, i nová | `actors` v `project.json` ([api.md](api.md#role-a-právo-zápisu)) |
| zápis práce s commitem | deník a úkoly, `handed_over` a `accepted` vyžadují `commit` |
| převzetí práce jiným agentem | předávací listy `docs/handoff/` (kap. 16) |
| události o změnách | `GET /api/events?since_id=N` |
| kopie databáze | příkaz `backup` |

## Co se tím mění proti dnešním pravidlům

Dnes datová složka v gitu **není** (`README.md`, `gitignore.tmpl`, návod kap. 3, `api.md` „Co se necommituje“). Nově jde o **volbu projektu**, výchozí chování zůstává.

## Požadavky

1. **Přenositelný režim** (volba při `init`, např. `--portable`, i dodatečně): `.gitignore` propustí data, mimo git zůstane `orchestrator.pid`, `port`, `logs/` a soubory `-wal`, `-shm`.
2. **Konzistentní databáze v gitu.** Nástroj před commitem zapíše žurnál do databáze (`wal_checkpoint`), ideálně jedním příkazem.
3. **Beze změn po přenesení.** V datech nejsou absolutní cesty ani jméno stroje. Ověří test: čistý klon, `start`, stejné počty záznamů.
4. **Jeden zapisovatel.** Data commituje jen koordinátor z hlavního checkoutu; pracovní větve je neobsahují, jinak vznikne neřešitelný konflikt binárního souboru.
5. **Správce** (jméno `spravce`):
   - zná pravidla portálu (`docs/portal-agents.md`);
   - dostane zprávu po každém předání práce; dokud agenti běží, kontroluje navíc nejpozději po 15 minutách;
   - nejdřív sám porovná git s deníkem a úkoly, na rozdíly se ptá **řídícího agenta**, ne každého běžícího;
   - udržuje instanci (testy, srovnání s novější knihovnou); kód mění jen po schválení uživatele.
6. **Oznamování.** Agent oznamuje změnu zápisem v deníku s commitem. Druhý kanál se nezavádí; správce probouzí koordinátor.
7. **Levná kontrola strojem.** Příkaz vypíše, co nesedí (commity bez záznamu v deníku, rozpracované úkoly bez pohybu, necommitnutá data). Agent se spouští nad jeho výstupem. Dnešní `client wait` k tomu nestačí: čeká jen na zápisy uživatele.
8. **Bezpečnost.** Co je v datech v gitu, zůstane v historii. Žádná tajemství, osobní data ani jména skutečných serverů. Před zveřejněním repozitáře se rozhodne, zda deník smí ven.

## K rozhodnutí

| otázka | možnosti | doporučení |
|---|---|---|
| tvar dat v gitu | soubor databáze / textový výpis (řádek na záznam), ze kterého se databáze obnoví | začít databází (funguje hned); výpis doplnit, až vadí velikost historie, nečitelné rozdíly nebo víc zapisovatelů. Výpis potřebuje i příkaz obnovy, který zatím chybí |
| role správce | `reviewer` (zapisuje deník, nálezy, zpětnou vazbu; úkoly ne) / nová role | `reviewer`: správce hlásí, opravu zapíše vlastník |
| nástroj v repu | celá kopie (`localize`) / jen odkaz na verzi knihovny | celá kopie: projekt jde přenést bez knihovny |

## Zjištění z prvního zavedení

Projekt měl před zavedením vlastní pravidla, předávací dokument a plán.

- `init` založil 21 souborů, z nichž část zdvojuje existující dokumenty. Chybí režim „převzít existující“.
- `lint` vyžaduje `@component`, `@purpose`, `@depends`; projekt s jiným zvykem hlaviček dostane stovky chyb.
- `run.sh test` v místní instanci: 1 z 252 testů padá (`test_library_step_runs_only_when_the_design_depends_on_the_library`), zřejmě proto, že instance nemá vedle sebe knihovnu.
- Chybí příkaz na obnovu ze zálohy.
- Test `test_concurrent_writes` občas padá na `Connection reset by peer`: server má frontu spojení jen 5 (`ThreadingHTTPServer.request_queue_size`). Zápis se k serveru nedostane a klient dostane chybu. Návrh: frontu zvětšit.
- Správce na malém modelu spotřeboval na jednu kontrolu asi 70 tisíc tokenů a našel otázky bez variant a nenastavené pole `blocking`. Obojí umí zkontrolovat stroj (požadavek 7); pak se agent spouští jen nad nálezy.
