#!/usr/bin/env python3
"""Orchestrator: pasivni projektovy portal pro vyvoj rizeny AI agenty. Jediny vstupni bod nastroje.

    python3 orchestrator/orchestrator.py [--project <project.json>] <prikaz> [argumenty]

Portal nic nespousti: prijima a zobrazuje zaznamy (plan, denik, ukoly, otazky, nalezy, vysledky kontrol).
Prikazy nad projektem berou konfiguraci z --project (pred prikazem i za nim) nebo z promenne ORCH_PROJECT;
init, doctor, test a help projekt nepotrebuji. Seznam prikazu vypise prikaz help (tabulka COMMANDS).

Pozadavky: Python 3.9 nebo novejsi, jen standardni knihovna; zadne balicky ani virtualni prostredi.
Moduly (server, klient, spoustec, zalozeni kostry, lint) zustavaji samostatne a tento soubor je jen vola.

@component orchestrator
@purpose Jediny vstupni bod nastroje: rozbor prikazove radky a volani modulu (sluzba, klient, kostra, lint, testy).
@depends -
"""

import argparse
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import client  # noqa: E402
import codemap  # noqa: E402
import launcher  # noqa: E402
import project  # noqa: E402
import provision  # noqa: E402

LIBRARY = HERE.parent  # koren knihovny, ve ktere nastroj lezi (hlavicky pro krok "pouziti knihovny")
TESTS = HERE / "tests"
SELF_LAYERS = HERE / "layers.json"  # mapa vrstev samotneho nastroje (prikaz test)
PROJECT_ENV = "ORCH_PROJECT"


class UsageError(Exception):
    """Chybne zadani; prikaz skonci kodem 1 se zpravou a radou."""

    def __init__(self, message, hint=""):
        super().__init__(message)
        self.hint = hint


def say(text):
    print(text, flush=True)


def fail(message, hint=""):
    print(f"CHYBA: {message}", file=sys.stderr)
    if hint:
        print(f"  Reseni: {hint}", file=sys.stderr)
    return 1


def parser_for(name, description):
    """Rozbor argumentu jednoho prikazu; --project lze uvest i za prikazem."""
    parser = argparse.ArgumentParser(prog=f"orchestrator.py {name}", description=description)
    parser.add_argument("--project", default=None, help="cesta k project.json (nebo promenna ORCH_PROJECT)")
    return parser


def resolve_project(context, args=None):
    """Cesta k project.json z --project (za prikazem ma prednost) nebo z ORCH_PROJECT; bez ni UsageError."""
    path = (getattr(args, "project", None) if args is not None else None) or context["project"]
    if not path:
        raise UsageError(f"prikaz {context['command']} potrebuje projekt: portal bezi jen nad konfiguraci project.json",
                         f"orchestrator.py --project <cesta>/project.json {context['command']} (nebo promenna "
                         f"{PROJECT_ENV}); v repozitari projektu project-web/run.sh {context['command']}")
    path = Path(path).expanduser()
    if not path.is_file():
        raise UsageError(f"projekt {path} neexistuje", "zadej cestu k existujicimu project.json")
    return path.resolve()


def instance(context, rest, description):
    """Spolecny zacatek prikazu sluzby: zadne dalsi argumenty, projekt -> launcher.Target."""
    args = parser_for(context["command"], description).parse_args(rest)
    return launcher.target(resolve_project(context, args))


def project_data_dir(path):
    return launcher.data_dir(project.load_project(path))


# --- sluzba -----------------------------------------------------------------

def command_serve(context, rest):
    return launcher.serve(instance(context, rest, "Server v popredi (Ctrl+C ukonci)."))


def command_start(context, rest):
    target = instance(context, rest, "Spusti portal na pozadi a vypise adresu.")
    pid, started = launcher.start(target)
    # Bezici instance muze byt jeste na starem portu (project.json zmeneny za behu): adresu rekne status.
    url = target.url if started else launcher.status(target)["url"]
    say(f"orchestrator {'bezi' if started else 'uz bezi'} (pid {pid}): {url}")
    return 0


def command_stop(context, rest):
    target = instance(context, rest, "Zastavi portal spusteny timto nastrojem (podle pid souboru).")
    state, pid = launcher.stop(target)
    if state == "stopped":
        say(f"orchestrator zastaven (pid {pid})")
    elif state == "unresponsive":
        raise launcher.unresponsive_error(target, pid)
    elif state == "foreign":
        say(f"orchestrator nebezi; proces {pid} ze stareho pid souboru neni portal tohoto projektu, nechavam ho byt")
    else:
        say("orchestrator nebezi")
    return 0


def command_restart(context, rest):
    target = instance(context, rest, "Zastavi a znovu spusti portal.")
    say(f"orchestrator bezi (pid {launcher.restart(target)}): {target.url}")
    return 0


def command_status(context, rest):
    info = launcher.status(instance(context, rest, "Vypise, zda portal bezi, adresu a cesty; kod 0 = bezi, 1 = nebezi."))
    if info["pid"] is not None:
        say(f"bezi: pid {info['pid']}, {info['url']}")
    elif info.get("unresponsive") is not None:
        say(f"nebezi (neodpovida): {launcher.unresponsive_text(info['unresponsive'], info['url'])}")
        say(f"  co s tim: {launcher.unresponsive_hint(info['unresponsive'], info['log'])}")
    elif info["port_busy"]:
        say(f"nebezi (port z project.json je obsazeny jinym procesem: {info['url']})")
    else:
        say("nebezi")
    say(f"projekt: {info['project']}")
    say(f"data: {info['data']}")
    say(f"log: {info['log']}")
    # Kod 0 jen kdyz portal bezi a odpovida: "status || start" spusti portal, ktery nebezi.
    return 0 if info["pid"] is not None else 1


def command_open(context, rest):
    target = instance(context, rest, "Spusti portal, pokud nebezi, a otevre ho v prohlizeci.")
    pid, opened = launcher.open_browser(target)
    say(f"orchestrator bezi (pid {pid}): {target.url}" + ("" if opened else " (prohlizec se nepodarilo otevrit)"))
    return 0


# --- klient -----------------------------------------------------------------

def command_client(context, rest):
    """Argumenty klienta se predavaji beze zmeny; konfiguraci projektu dostane v ITHACA_ORCH_CONFIG."""
    if context["explicit_project"]:
        os.environ["ITHACA_ORCH_CONFIG"] = str(resolve_project(context))
    elif context["project"] and not os.environ.get("ITHACA_ORCH_URL"):
        os.environ.setdefault("ITHACA_ORCH_CONFIG", str(resolve_project(context)))
    client.main(rest)  # konci sam (sys.exit)
    return 0


# --- kostra projektu a generatory ---------------------------------------------

def split_list(text):
    return [part.strip() for part in text.split(",") if part.strip()]


def command_init(context, rest):
    parser = argparse.ArgumentParser(prog="orchestrator.py init", description="Zalozi konfiguraci portalu a kostru projektu.")
    parser.add_argument("--project", default=None, help=argparse.SUPPRESS)  # run.sh ho predava vzdy; init ho nepotrebuje
    parser.add_argument("--target", required=True, help="koren repozitare projektu")
    parser.add_argument("--title", required=True, help="nazev projektu v zahlavi portalu")
    parser.add_argument("--port", required=True, type=int, help="port portalu; prideluje ho uzivatel, kazdy projekt jiny")
    parser.add_argument("--sections", default="main", help="useky oddelene carkou; prvni patri koordinatorovi")
    parser.add_argument("--layers", default="", help="vrstvy od nejnizsi, oddelene carkou (lze doplnit pozdeji)")
    parser.add_argument("--web-dir", default="project-web", help="slozka portalu v repozitari")
    args = parser.parse_args(rest)
    created, kept = provision.init(args.target, args.title, split_list(args.sections), args.port, args.web_dir,
                                   split_list(args.layers))
    for path in created:
        say(f"vytvoreno  {path}")
    for path in kept:
        say(f"ponechano  {path} (uz existuje)")
    say(f"hotovo: {len(created)} vytvoreno, {len(kept)} ponechano. Dal: {args.web_dir}/run.sh doctor, "
        f"start, import, check; postup je v docs/bootstrap.md")
    return 0


def command_check(context, rest):
    args = parser_for("check", "Kontrola konfigurace a dokumentu kostry; kazde varovani je chyba.").parse_args(rest)
    path = resolve_project(context, args)
    problems = provision.check(path)
    for problem in problems:
        say(f"VAROVANI: {problem}")
    for name, count in provision.unfilled(path):
        say(f"DOPLNIT: {name}: {count} nevyplnenych mist")
    say("kontrola kostry: " + ("OK" if not problems else f"{len(problems)} problemu"))
    return 1 if problems else 0


def command_import(context, rest):
    parser = parser_for("import", "Nahraje navrh architektury a faze z repa, vygeneruje plachty.")
    parser.add_argument("--library", default=None, help="koren knihovny s hlavickami (vychozi: knihovna, ve ktere nastroj lezi)")
    args = parser.parse_args(rest)
    path = resolve_project(context, args)
    steps = provision.import_all(path, project_data_dir(path), args.library or LIBRARY)
    for name, state, detail in steps:
        say(f"{state:10} {name}: {detail}")
    return 1 if any(state == "CHYBA" for _name, state, _detail in steps) else 0


def command_layers(context, rest):
    args = parser_for("layers", "Vygeneruje docs/layers.json (mapa pro lint) z navrhu architektury.").parse_args(rest)
    path, count, changed = provision.write_layers(resolve_project(context, args))
    say(f"mapa pro lint: {path.name}, {count} komponent ({'zapsano' if changed else 'beze zmeny'})")
    return 0


def command_lint(context, rest):
    """Hlavicky zdrojovych souboru a zavislosti v repozitari projektu; dalsi argumenty jdou nastroji codemap."""
    args, extra = parser_for("lint", "Lint hlavicek a zavislosti; nezname volby se predaji nastroji codemap.").parse_known_args(rest)
    try:
        codemap.main(provision.lint_arguments(resolve_project(context, args)) + extra)
    except SystemExit as done:
        return done.code if isinstance(done.code, int) else (1 if done.code else 0)
    return 0


def command_junit(context, rest):
    parser = parser_for("junit", "Generator: zapise vysledky testu z JUnit XML a branu tests (pod jmenem generator). "
                                 "Testy nespousti: nejdriv je spust sam, XML musi byt novejsi nez posledni commit.")
    parser.add_argument("run", help="jmeno behu, napr. 'pred slouceni 2026-01-05'")
    parser.add_argument("section", help="usek, ke kteremu testy patri")
    parser.add_argument("path", help="soubor JUnit XML nebo slozka se soubory *.xml")
    parser.add_argument("--feature", default="", help="id funkce z katalogu, ke ktere se vysledek vaze")
    parser.add_argument("--platform", default="", help="platforma (jen s --feature)")
    parser.add_argument("--command", dest="command_line", default="",
                        help="prikaz, kterym testy bezely; jen se zaznamena k vysledku, NESPOUSTI se")
    parser.add_argument("--allow-stale", action="store_true",
                        help="zapsat i XML starsi nez posledni commit: oznaci se v textu a brana je nejvys partial")
    args = parser.parse_args(rest)
    state, count = provision.import_junit(resolve_project(context, args), args.run, args.section, args.path,
                                          args.feature, args.platform, args.command_line, args.allow_stale)
    say(f"vysledky testu: {count} sad zapsano, brana tests: {state}")
    return 0 if state != "fail" else 1


def command_backup(context, rest):
    parser = parser_for("backup", "Konzistentni kopie databaze a nahledu.")
    parser.add_argument("destination", nargs="?", default=None, help="cilova slozka (vychozi ~/Backups/<projekt>-portal/<cas>)")
    args = parser.parse_args(rest)
    path = resolve_project(context, args)
    say(f"zaloha: {provision.backup(path, project_data_dir(path), args.destination)}")
    return 0


def command_localize(context, rest):
    parser_for("localize", "Zkopiruje nastroj do slozky portalu projektu jako mistni instanci.").parse_args(rest)
    target = provision.localize(resolve_project(context))
    say(f"mistni instance: {target}")
    say("run.sh ji od ted pouziva misto knihovny. Upravuj ji a commituj v repozitari projektu; "
        "do ithaca-lib se jeji zmeny necommituji. Po zmene kodu portal restartuj (run.sh restart).")
    return 0


def command_doctor(context, rest):
    rows = provision.doctor()
    for tool, found, required, purpose in rows:
        say(f"{'ok' if found else ('CHYBI' if required else 'chybi (volitelne)'):18} {tool}: {purpose}")
    return 1 if any(required and not found for _tool, found, required, _purpose in rows) else 0


def command_test(context, rest):
    """Testy samotneho nastroje a lint jeho zdrojovych souboru (hlavicky a zavislosti)."""
    tests = subprocess.call([sys.executable, "-m", "unittest", "discover", "-s", str(TESTS)] + list(rest))
    lint = subprocess.call([sys.executable, str(HERE / "codemap.py"), "--root", str(HERE), "--lint",
                            "--layers", str(SELF_LAYERS)])
    say(f"testy: {'OK' if tests == 0 else 'CHYBA'}, lint: {'OK' if lint == 0 else 'CHYBA'}")
    return 0 if tests == 0 and lint == 0 else 1


def command_help(context, rest):
    say(help_text())
    # S projektem i to, odkud se nastroj bere a kde jsou data (hodi se pri hledani chyb v project-web/run.sh).
    if context["project"] and Path(context["project"]).expanduser().is_file():
        say(f"knihovna: {LIBRARY}")
        try:
            say(f"data: {project_data_dir(context['project'])}")
        except project.ProjectError as exc:
            say(f"data: (project.json nelze nacist: {exc})")
    return 0


# Prikaz -> (funkce, argumenty v napovede, popis). Poradi je poradi v napovede.
COMMANDS = {
    "serve": (command_serve, "", "server v popredi (Ctrl+C ukonci)"),
    "start": (command_start, "", "spusti portal na pozadi a vypise adresu"),
    "stop": (command_stop, "", "zastavi portal spusteny timto nastrojem"),
    "restart": (command_restart, "", "stop a start"),
    "status": (command_status, "", "bezi portal? adresa, projekt, datova slozka, log; kod 0 = bezi, 1 = nebezi"),
    "open": (command_open, "", "spusti portal, pokud nebezi, a otevre ho v prohlizeci"),
    "client": (command_client, "<prikaz klienta>", "cteni a zapis: summary, meta, list, get, history, post, patch, state, tree, wait"),
    "init": (command_init, "--target <repo> --title \"<nazev>\" --port <port> [--sections a,b] [--layers x,y] [--web-dir d]",
             "zalozi konfiguraci portalu a kostru projektu (bez projektu)"),
    "check": (command_check, "", "kontrola konfigurace a dokumentu kostry; varovani = kod 1"),
    "import": (command_import, "[--library <koren knihovny>]", "navrh architektury a faze z repa do portalu, plachty"),
    "layers": (command_layers, "", "vygeneruje docs/layers.json (mapa pro lint) z navrhu architektury"),
    "lint": (command_lint, "", "hlavicky zdrojovych souboru a zavislosti podle docs/layers.json"),
    "junit": (command_junit, "\"<beh>\" <usek> <xml|slozka> [--feature ID --platform P --command \"…\" --allow-stale]",
              "generator: vysledky testu z JUnit XML a brana tests; testy nespousti (--command se jen zaznamena), "
              "XML starsi nez posledni commit odmitne"),
    "backup": (command_backup, "[cil]", "konzistentni kopie databaze a nahledu"),
    "localize": (command_localize, "", "zkopiruje nastroj do slozky portalu jako mistni instanci projektu (pro upravy)"),
    "doctor": (command_doctor, "", "co na stroji chybi (bez projektu)"),
    "test": (command_test, "", "testy a lint samotneho nastroje (bez projektu)"),
    "help": (command_help, "", "tato napoveda (bez projektu)"),
}


def help_text():
    lines = ["Orchestrator: pasivni projektovy portal pro vyvoj rizeny AI agenty. Nic nespousti; jen prijima",
             "a zobrazuje zaznamy. Potrebuje Python 3.9+ (jen standardni knihovna).", "",
             "Pouziti: python3 orchestrator/orchestrator.py [--project <project.json>] <prikaz> [argumenty]",
             f"  Projekt: --project (pred prikazem i za nim) nebo promenna {PROJECT_ENV}; v repozitari projektu",
             "  vola tento vstupni bod skript project-web/run.sh a projekt doplni sam.", "", "Prikazy:"]
    for name, (_function, arguments, summary) in COMMANDS.items():
        lines.append(f"  {name:8} {summary}")
        if arguments:
            lines.append(f"  {'':8}   {name} {arguments}")
    lines += ["", "Datova slozka: promenna ORCH_DATA_DIR, jinak data_dir z project.json, jinak .orchestrator vedle nej.",
              "Navod: orchestrator/README.md; pro agenty orchestrator/AGENTS.md."]
    return "\n".join(lines)


def split_arguments(argv):
    """(projekt z --project pred prikazem, prikaz, zbytek); bez prikazu help."""
    explicit, index = None, 0
    while index < len(argv) and argv[index].startswith("-"):
        argument = argv[index]
        if argument in ("-h", "--help"):
            return explicit, "help", []
        if argument == "--project":
            if index + 1 >= len(argv):
                raise UsageError("--project bez souboru", "orchestrator.py --project <cesta>/project.json <prikaz>")
            explicit, index = argv[index + 1], index + 2
        elif argument.startswith("--project="):
            explicit, index = argument.split("=", 1)[1], index + 1
        else:
            raise UsageError(f"neznama volba pred prikazem: {argument}", "orchestrator.py help")
    if index >= len(argv):
        return explicit, "help", []
    return explicit, argv[index], argv[index + 1:]


def main(argv=None):
    argv = sys.argv[1:] if argv is None else list(argv)
    try:
        explicit, command, rest = split_arguments(argv)
        if command not in COMMANDS:
            raise UsageError(f"neznamy prikaz: {command}", "seznam prikazu: orchestrator.py help")
        context = {"command": command, "project": explicit or os.environ.get(PROJECT_ENV) or None,
                   "explicit_project": bool(explicit)}
        return COMMANDS[command][0](context, rest)
    except UsageError as exc:
        return fail(str(exc), exc.hint)
    except launcher.LauncherError as exc:
        return fail(str(exc), exc.hint)
    except (provision.ProvisionError, project.ProjectError) as exc:
        return fail(str(exc))
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(main())
