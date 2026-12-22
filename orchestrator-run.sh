#!/usr/bin/env bash
# @component wrappers
# @purpose Spoustec orchestratoru: .venv, port, start/stop/test/clean, logy.
# @depends orchestrator, tools
#
# Spoustec centralniho orchestratoru projektu Ithaca (REST API + webGUI nad SQLite).
#
# Pouziti: ./orchestrator-run.sh [--project <project.json>] [prikaz]
#   (projekt lze zadat i promennou ORCH_PROJECT=<project.json>)
#   start     (vychozi) pripravi .venv a spusti server na pozadi; vypise adresu
#   run       spusti server v popredi (Ctrl+C ukonci)
#   stop      zastavi bezici server
#   restart   stop + start
#   status    vypise, zda server bezi, port a cesty k logum
#   open      otevre webGUI v prohlizeci (pripadne server nejdriv spusti)
#   test      spusti testy orchestratoru
#   clean     zastavi server, smaze .venv a cache a vse postavi znovu (data v orchestrator_data/ NEMAZE)
#   help      tato napoveda
#
# Port: 7277; kdyz ho drzi cizi proces, pouzije se zalozni 7278 (skutecny port je ve stavu i deniku).
# S projektem (projektovy web jineho repozitare): port jen z project.json (bez zalozniho), data
# z project.json "data_dir" (vychozi slozka .orchestrator vedle project.json), logy a pid v datove slozce.
# Promenna ORCH_DATA_DIR (jen s projektem) urci datovou slozku primo a ma prednost pred "data_dir":
# tak sdili vsechny worktree jednoho repozitare jednu databazi (nastavuje ji project-web/run.sh).
# Logy: ./logs/orchestrator-build.log (priprava prostredi), ./logs/orchestrator-run.log (beh serveru).
# Pozn.: skript musi bezet i ve starem bash 3.2 na macOS (zadna asociativni pole apod.).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VENV="$ROOT/.venv"
PY="$VENV/bin/python"
DATA="$ROOT/orchestrator_data"
LOGS="$ROOT/logs"
PID_FILE="$DATA/orchestrator.pid"
BUILD_LOG="$LOGS/orchestrator-build.log"
RUN_LOG="$LOGS/orchestrator-run.log"
REQ="$ROOT/orchestrator/requirements.txt"
PORT_MAIN=7277
PORT_BACKUP=7278
SELF="./orchestrator-run.sh"

# Volitelny projekt: --project <soubor> pred prikazem, nebo ORCH_PROJECT.
PROJECT="${ORCH_PROJECT:-}"
if [ "${1:-}" = "--project" ]; then
  [ -n "${2:-}" ] || { echo "CHYBA: --project bez souboru" >&2; exit 1; }
  PROJECT="$2"
  shift 2
fi
SERVER_ARGS=""
if [ -n "$PROJECT" ]; then
  [ -f "$PROJECT" ] || { echo "CHYBA: projekt $PROJECT neexistuje" >&2; exit 1; }
  PROJECT="$(cd "$(dirname "$PROJECT")" && pwd)/$(basename "$PROJECT")"
  # Port a datova slozka z project.json (kontrolu tvaru dela server pri startu).
  PROJECT_INFO="$(python3 -c '
import json, sys
from pathlib import Path
path = Path(sys.argv[1])
raw = json.loads(path.read_text(encoding="utf-8"))
data = (path.parent / raw.get("data_dir", ".orchestrator")).resolve()
print(raw.get("port", ""))
print(data)
' "$PROJECT")" || { echo "CHYBA: project.json nelze precist: $PROJECT" >&2; exit 1; }
  PORT_MAIN="$(echo "$PROJECT_INFO" | sed -n 1p)"
  [ -n "$PORT_MAIN" ] || { echo "CHYBA: project.json nema port" >&2; exit 1; }
  PORT_BACKUP=""
  DATA="$(echo "$PROJECT_INFO" | sed -n 2p)"
  if [ -n "${ORCH_DATA_DIR:-}" ]; then
    mkdir -p "$ORCH_DATA_DIR"
    DATA="$(cd "$ORCH_DATA_DIR" && pwd)"
  fi
  LOGS="$DATA/logs"
  PID_FILE="$DATA/orchestrator.pid"
  BUILD_LOG="$LOGS/orchestrator-build.log"
  RUN_LOG="$LOGS/orchestrator-run.log"
  SERVER_ARGS="--project"
  SELF="$SELF --project $PROJECT"
fi

export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"

fail() { echo "CHYBA: $1" >&2; [ -n "${2:-}" ] && echo "  Reseni: $2" >&2; exit 1; }
stamp() { date "+%Y-%m-%d %H:%M:%S"; }

# PID bezici instance z naseho pid souboru; prazdne, kdyz nebezi.
running_pid() {
  [ -f "$PID_FILE" ] || return 0
  local pid
  pid="$(cat "$PID_FILE" 2>/dev/null || true)"
  if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then echo "$pid"; fi
}

# PID procesu, ktery nasloucha na portu (prazdne = port je volny).
port_owner() {
  lsof -nP -iTCP:"$1" -sTCP:LISTEN -t 2>/dev/null | head -n 1 || true
}

running_port() { [ -f "$DATA/port" ] && cat "$DATA/port" || echo "?"; }

# Kontrola zavislosti a priprava .venv. Prestavi se, kdyz chybi nebo se zmenil requirements.txt.
prepare_env() {
  mkdir -p "$LOGS" "$DATA"
  command -v python3 >/dev/null 2>&1 || fail "chybi python3" "brew install python"
  command -v lsof >/dev/null 2>&1 || fail "chybi lsof (kontrola portu)" "na macOS je soucasti systemu; zkontroluj PATH"
  local marker="$VENV/.requirements.stamp"
  if [ ! -x "$PY" ] || [ ! -f "$marker" ] || [ "$REQ" -nt "$marker" ]; then
    echo "$(stamp) pripravuji .venv" | tee -a "$BUILD_LOG"
    {
      [ -x "$PY" ] || python3 -m venv "$VENV"
      # Orchestrator si vystaci se standardni knihovnou; pip se vola jen kdyz requirements neco obsahuje.
      if grep -qE '^[^#[:space:]]' "$REQ" 2>/dev/null; then
        "$PY" -m pip install --disable-pip-version-check -r "$REQ"
      fi
    } >>"$BUILD_LOG" 2>&1 || fail "priprava .venv selhala" "viz $BUILD_LOG; pripadne ./orchestrator-run.sh clean"
    touch "$marker"
    echo "$(stamp) .venv pripraveno ($("$PY" --version 2>&1))" | tee -a "$BUILD_LOG"
  fi
}

# Vybere port: hlavni, a kdyz ho drzi cizi proces, zalozni (projekt zalozni nema).
choose_port() {
  local owner
  owner="$(port_owner "$PORT_MAIN")"
  if [ -z "$owner" ]; then echo "$PORT_MAIN"; return; fi
  [ -n "$PORT_BACKUP" ] || fail "port $PORT_MAIN (z project.json) drzi cizi proces (pid $owner)" "uvolni port nebo zmen port v $PROJECT"
  echo "$(stamp) port $PORT_MAIN drzi cizi proces (pid $owner), zkousim $PORT_BACKUP" >>"$BUILD_LOG"
  owner="$(port_owner "$PORT_BACKUP")"
  [ -z "$owner" ] || fail "porty $PORT_MAIN i $PORT_BACKUP jsou obsazene (pid $owner)" "ukonci proces: lsof -nP -iTCP:$PORT_MAIN -sTCP:LISTEN"
  echo "$PORT_BACKUP"
}

cmd_start() {
  local pid
  pid="$(running_pid)"
  if [ -n "$pid" ]; then
    echo "orchestrator uz bezi (pid $pid): http://127.0.0.1:$(running_port)"
    return 0
  fi
  prepare_env
  local port
  port="$(choose_port)"
  echo "$(stamp) === start, port $port ===" >>"$RUN_LOG"
  if [ -n "$SERVER_ARGS" ]; then
    nohup "$PY" "$ROOT/orchestrator/server.py" --port "$port" --data-dir "$DATA" --project "$PROJECT" >>"$RUN_LOG" 2>&1 &
  else
    nohup "$PY" "$ROOT/orchestrator/server.py" --port "$port" --data-dir "$DATA" >>"$RUN_LOG" 2>&1 &
  fi
  pid=$!
  echo "$pid" >"$PID_FILE"
  # Pockat, az server zacne naslouchat (nejvys 5 s).
  local tries=0
  while [ "$tries" -lt 25 ]; do
    if [ -n "$(port_owner "$port")" ]; then
      echo "orchestrator bezi (pid $pid): http://127.0.0.1:$port"
      [ "$port" = "$PORT_MAIN" ] || echo "POZOR: port $PORT_MAIN byl obsazeny, pouzit zalozni $port."
      return 0
    fi
    kill -0 "$pid" 2>/dev/null || break
    sleep 0.2
    tries=$((tries + 1))
  done
  rm -f "$PID_FILE"
  fail "server se nespustil" "viz $RUN_LOG"
}

cmd_run() {
  [ -z "$(running_pid)" ] || fail "orchestrator uz bezi na pozadi (pid $(running_pid))" "$SELF stop"
  prepare_env
  local port
  port="$(choose_port)"
  echo "$(stamp) === run (popredi), port $port ===" >>"$RUN_LOG"
  if [ -n "$SERVER_ARGS" ]; then
    "$PY" "$ROOT/orchestrator/server.py" --port "$port" --data-dir "$DATA" --project "$PROJECT" 2>&1 | tee -a "$RUN_LOG"
  else
    "$PY" "$ROOT/orchestrator/server.py" --port "$port" --data-dir "$DATA" 2>&1 | tee -a "$RUN_LOG"
  fi
}

cmd_stop() {
  local pid
  pid="$(running_pid)"
  if [ -z "$pid" ]; then echo "orchestrator nebezi"; rm -f "$PID_FILE"; return 0; fi
  kill "$pid" 2>/dev/null || true
  local tries=0
  while kill -0 "$pid" 2>/dev/null && [ "$tries" -lt 25 ]; do sleep 0.2; tries=$((tries + 1)); done
  kill -0 "$pid" 2>/dev/null && kill -9 "$pid" 2>/dev/null || true
  rm -f "$PID_FILE"
  echo "$(stamp) === stop (pid $pid) ===" >>"$RUN_LOG"
  echo "orchestrator zastaven (pid $pid)"
}

cmd_status() {
  local pid
  pid="$(running_pid)"
  if [ -n "$pid" ]; then
    echo "bezi: pid $pid, http://127.0.0.1:$(running_port)"
  else
    echo "nebezi"
  fi
  [ -z "$PROJECT" ] || echo "projekt: $PROJECT"
  echo "data: $DATA"
  echo "logy: $BUILD_LOG, $RUN_LOG"
}

cmd_test() {
  prepare_env
  mkdir -p "$LOGS"
  echo "$(stamp) === testy ===" >>"$BUILD_LOG"
  "$PY" -m unittest discover -s "$ROOT/orchestrator/tests" -v 2>&1 | tee -a "$BUILD_LOG"
  "$PY" -m unittest discover -s "$ROOT/tools/tests" -v 2>&1 | tee -a "$BUILD_LOG"
  # Hlavicky souboru a zavislosti (lint) a shoda ulozene mapy kodu s kodem.
  "$PY" "$ROOT/tools/codemap.py" --root "$ROOT" --lint 2>&1 | tee -a "$BUILD_LOG"
  "$PY" "$ROOT/tools/codemap.py" --root "$ROOT" --title ithaca-lib --check 2>&1 | tee -a "$BUILD_LOG"
}

cmd_clean() {
  cmd_stop
  echo "mazu .venv a cache (data v $DATA zustavaji)"
  rm -rf "${VENV:?}"
  find "$ROOT/orchestrator" -name "__pycache__" -type d -prune -exec rm -rf {} +
  : >"$BUILD_LOG"
  cmd_start
}

case "${1:-start}" in
  start) cmd_start ;;
  run) cmd_run ;;
  stop) cmd_stop ;;
  restart) cmd_stop; cmd_start ;;
  status) cmd_status ;;
  open) cmd_start; open "http://127.0.0.1:$(running_port)" ;;
  test) cmd_test ;;
  clean) cmd_clean ;;
  help|-h|--help) sed -n '/^# Spoustec/,/^set -euo/p' "${BASH_SOURCE[0]}" | sed -e '$d' -e 's/^# \{0,1\}//' ;;
  *) fail "neznamy prikaz: $1" "$SELF help" ;;
esac
