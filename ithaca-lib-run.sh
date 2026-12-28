#!/usr/bin/env bash
# @component wrappers
# @purpose Spoustec knihovny ithaca-lib: kontrola nastroju, konfigurace, preklad, testy, logy.
# @depends -
#
# Spoustec sdilene knihovny ithaca-lib na macOS a Linuxu (CMake + Ninja nebo make, testy pres CTest).
# Protejsek pro Windows: ithaca-lib-run.ps1.
#
# Pouziti: ./ithaca-lib-run.sh [prikaz] [volby CMake ...]
#   (bez prikazu)  zkontroluje nastroje, nakonfiguruje a prelozi (jen co je potreba) a pusti testy
#   build          jen konfigurace a preklad
#   test           preklad (jen co je potreba) a testy
#   clean          smaze slozku sestaveni a vse prelozi a otestuje znovu
#   help           tato napoveda
#
# Volby CMake (napr. -DITHACA_LIB_WITH_AP=ON) se predaji konfiguraci. Bez nich plati vychozi
# sestaveni podle systemu:
#   macOS   vse zapnute (okno, zvuk, MIDI, 3D) - vychozi hodnoty CMake
#   Linux   bez okna, zvuku, MIDI a 3D (server bez grafiky); zapnout lze volbou, napr.
#           -DITHACA_LIB_WITH_GUI=ON (pak jsou potreba vyvojove balicky X11/Wayland, OpenGL, ALSA)
# Volby se pouziji jen pri prvni konfiguraci slozky; zmena se projevi po "clean".
#
# Generator: Ninja, kdyz je nainstalovany, jinak "Unix Makefiles" (make).
#
# Promenne prostredi (nepovinne):
#   ITHACA_TEST_OS_KEYSTORE=1  pusti i testy, ktere zapisuji do uloziste OS (stitek os_keystore:
#                          macOS Keychain uzivatele, Windows DPAPI/CNG); bez ni se vynechaji
#   ITHACA_JOBS            pocet vlaken prekladu a testu (vychozi: polovina jader stroje -
#                          pravidlo projektu: nejvys polovina CPU pro vsechny procesy dohromady)
#   ITHACA_LIB_BUILD_TYPE  typ sestaveni CMake (vychozi Release); zmena se projevi po "clean"
#   ITHACA_LIB_BUILD_DIR   slozka sestaveni (vychozi ./build)
#
# Slozka sestaveni: ./build/ (neni v Gitu). Preklad nic nestahuje - cizi kod je v 3rd-party/.
# Logy: ./logs/ithaca-lib-build.log (konfigurace a preklad), ./logs/ithaca-lib-test.log (testy).
# Pozn.: skript musi bezet i ve starem bash 3.2 na macOS (zadna asociativni pole apod.).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD="${ITHACA_LIB_BUILD_DIR:-$ROOT/build}"
LOGS="$ROOT/logs"
BUILD_LOG="$LOGS/ithaca-lib-build.log"
TEST_LOG="$LOGS/ithaca-lib-test.log"
SYSTEM="$(uname -s)"   # Darwin = macOS, Linux
# Vychozi pocet vlaken = polovina jader (nejmene 1). Bezi-li soubezne vic buildu, sniz ITHACA_JOBS.
# (V kontejneru s omezenym CPU hlasi system jadra hostitele - nastav ITHACA_JOBS rucne.)
CORES="$( (sysctl -n hw.ncpu 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2) | head -n 1)"
case "$CORES" in ''|*[!0-9]*) CORES=2 ;; esac
HALF=$((CORES / 2)); [ "$HALF" -ge 1 ] || HALF=1
JOBS="${ITHACA_JOBS:-${ITHACA_LIB_JOBS:-$HALF}}"
BUILD_TYPE="${ITHACA_LIB_BUILD_TYPE:-Release}"
GENERATOR=""

# Vychozi volby CMake podle systemu; volby z prikazove radky jdou za ne (posledni vyhrava).
DEFAULT_OPTIONS=""
if [ "$SYSTEM" = "Linux" ]; then
  DEFAULT_OPTIONS="-DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF"
fi

# Argumenty: jedno slovo je prikaz, vse co zacina -D jsou volby CMake (bez mezer v hodnote).
COMMAND="all"
CMAKE_OPTIONS=""
for argument in "$@"; do
  case "$argument" in
    -D*) CMAKE_OPTIONS="$CMAKE_OPTIONS $argument" ;;
    *) COMMAND="$argument" ;;
  esac
done

if [ "$SYSTEM" = "Darwin" ]; then
  export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
fi

# Rada, jak doinstalovat chybejici nastroj, podle systemu.
install_hint() {   # $1 = balicek pro brew, $2 = balicky pro dnf, $3 = balicky pro apt
  if [ "$SYSTEM" = "Darwin" ]; then
    echo "brew install $1"
  elif command -v dnf >/dev/null 2>&1; then
    echo "sudo dnf install $2"
  elif command -v apt-get >/dev/null 2>&1; then
    echo "sudo apt-get install $3"
  else
    echo "nainstaluj balicek ($2) spravcem balicku sve distribuce"
  fi
}

fail() { echo "CHYBA: $1" >&2; [ -n "${2:-}" ] && echo "  Reseni: $2" >&2; exit 1; }
stamp() { date "+%Y-%m-%d %H:%M:%S"; }

# Kontrola nastroju potrebnych k prekladu; vybere generator (Ninja, jinak make).
check_tools() {
  mkdir -p "$LOGS"
  command -v cmake >/dev/null 2>&1 || fail "chybi cmake (3.22 nebo novejsi)" "$(install_hint cmake cmake cmake)"
  if ! command -v c++ >/dev/null 2>&1 && ! command -v clang++ >/dev/null 2>&1 && ! command -v g++ >/dev/null 2>&1; then
    if [ "$SYSTEM" = "Darwin" ]; then
      fail "chybi prekladac C++ (c++, clang++ nebo g++)" "xcode-select --install"
    fi
    fail "chybi prekladac C++ (c++, g++ nebo clang++)" "$(install_hint gcc gcc-c++ g++)"
  fi
  if command -v ninja >/dev/null 2>&1; then
    GENERATOR="Ninja"
  elif command -v make >/dev/null 2>&1; then
    GENERATOR="Unix Makefiles"
  else
    fail "chybi ninja i make" "$(install_hint ninja make make)"
  fi
  [ -f "$ROOT/3rd-party/sdl3/CMakeLists.txt" ] || fail "chybi cizi kod v 3rd-party/" "git -C \"$ROOT\" checkout -- 3rd-party"
}

# Konfigurace CMake - jen kdyz slozka build/ jeste neni nakonfigurovana.
# (Zmeny v CMakeLists.txt si pri prekladu ohlida sam CMake a prekonfiguruje se.)
configure_if_needed() {
  if [ -f "$BUILD/CMakeCache.txt" ]; then
    [ -z "$CMAKE_OPTIONS" ] || echo "pozn.: slozka uz je nakonfigurovana, volby -D se pouziji az po \"clean\""
    return 0
  fi
  local options="$DEFAULT_OPTIONS$CMAKE_OPTIONS"
  echo "konfiguruji ($GENERATOR, $BUILD_TYPE${options:+, $options}) ..."
  echo "$(stamp) === konfigurace: $SYSTEM, $GENERATOR, $BUILD_TYPE, $options ===" >>"$BUILD_LOG"
  # $options se zamerne deli na slova (kazda volba -D je jedno slovo).
  # shellcheck disable=SC2086
  cmake -S "$ROOT" -B "$BUILD" -G "$GENERATOR" -DCMAKE_BUILD_TYPE="$BUILD_TYPE" $options >>"$BUILD_LOG" 2>&1 \
    || { tail -n 20 "$BUILD_LOG" >&2; fail "konfigurace CMake selhala" "viz $BUILD_LOG; pripadne ./ithaca-lib-run.sh clean"; }
}

# Preklad. Co je aktualni, se znovu nepreklada - o tom rozhoduje ninja/make, ne tento skript.
cmd_build() {
  check_tools
  configure_if_needed
  local start_seconds=$SECONDS
  local step_log="$BUILD/last-build.log"
  echo "$(stamp) === preklad, $JOBS vlaken ===" >>"$BUILD_LOG"
  if ! cmake --build "$BUILD" -j "$JOBS" >"$step_log" 2>&1; then
    cat "$step_log" >>"$BUILD_LOG"
    grep -E "error|FAILED|Error " "$step_log" | head -n 20 >&2 || true
    fail "preklad selhal" "cely vypis je v $BUILD_LOG; po oprave spust znovu, pripadne ./ithaca-lib-run.sh clean"
  fi
  cat "$step_log" >>"$BUILD_LOG"
  local elapsed=$((SECONDS - start_seconds))
  echo "$(stamp) preklad hotov za ${elapsed} s" >>"$BUILD_LOG"
  # Kdyz se nic neprekladalo ani nelinkovalo, vypis neobsahuje zadny krok "Building" / "Linking".
  if ! grep -qE "Building |Linking " "$step_log"; then
    echo "preklad: neni co prekladat, vse je aktualni"
  else
    echo "preklad: hotovo za ${elapsed} s (log: $BUILD_LOG)"
  fi
}

# Testy pres CTest; vypis jde na obrazovku i do logu.
cmd_test() {
  cmd_build
  command -v ctest >/dev/null 2>&1 || fail "chybi ctest (soucast cmake)" "$(install_hint cmake cmake cmake)"
  echo "$(stamp) === testy ===" >>"$TEST_LOG"
  local status=0
  # Testy se skutecnym ulozistem OS (stitek os_keystore, napr. macOS Keychain) jen na vyzadani.
  local keystore="-LE os_keystore"
  [ "${ITHACA_TEST_OS_KEYSTORE:-}" = "1" ] && keystore=""
  # shellcheck disable=SC2086
  ctest --test-dir "$BUILD" --output-on-failure -j "$JOBS" $keystore 2>&1 | tee -a "$TEST_LOG" || status=$?
  [ "$status" -eq 0 ] || fail "nektery test neprosel" "vypis je vyse a v $TEST_LOG; jeden test: ctest --test-dir $BUILD -R <jmeno> --output-on-failure"
  echo "testy: v poradku (log: $TEST_LOG)"
}

cmd_clean() {
  mkdir -p "$LOGS"
  echo "mazu $BUILD"
  rm -rf "${BUILD:?}"
  : >"$BUILD_LOG"
  : >"$TEST_LOG"
  cmd_test
}

case "$COMMAND" in
  all) cmd_test ;;
  build) cmd_build ;;
  test) cmd_test ;;
  clean) cmd_clean ;;
  help|-h|--help) sed -n '/^# Spoustec sdilene/,/^set -euo/p' "${BASH_SOURCE[0]}" | sed -e '$d' -e 's/^# \{0,1\}//' ;;
  *) fail "neznamy prikaz: $COMMAND" "./ithaca-lib-run.sh help" ;;
esac
