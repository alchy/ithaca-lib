"""Testovaci trvaly pracovni proces pro testy vrstvy process (jen standardni knihovna Pythonu).

@component process-tests
@purpose Trvaly worker protokolu ithaca-job-events/1: potvrzuje prikazy, vydava stavy, umi se zaseknout, spadnout a navazat.
@depends -

Pocita `value += increment` v kazde iteraci a vydava udalost state. Prikazy cte ze stdin:
  set increment <n>      zmena parametru za behu
  set hang true          prestane cist prikazy a potvrzovat (zaseknuti)
  set crash true         okamzity pad bez udalosti result
  set <neznamy klic>     potvrzeni s ok = false, stav se nemeni
  sync {increment, value}  cely stav parametru najednou
  request echo <args>    jednorazova zadost: odpovi udalosti state s daty
  pause / resume / ping / stop
Po kazde iteraci uklada kontrolni bod do pracovni slozky a po startu na nej navaze.
"""
import json
import os
import queue
import sys
import threading
import time

PROTOCOL = "ithaca-job-events/1"
CHECKPOINT = "worker_checkpoint.json"


def emit(**fields):
    print(json.dumps(fields), flush=True)


def read_commands(commands):
    """Vlakno ctouci stdin: kazdy radek jako prikaz do fronty; konec vstupu = None."""
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            commands.put(json.loads(line))
        except ValueError:
            emit(event="log", level="warning", message="bad command line")
    commands.put(None)


def save_checkpoint(state):
    with open(CHECKPOINT + ".tmp", "w") as handle:
        json.dump(state, handle)
    os.replace(CHECKPOINT + ".tmp", CHECKPOINT)


def main():
    state = {"value": 0, "increment": 1, "iteration": 0}
    resumed = None
    if os.path.exists(CHECKPOINT):
        with open(CHECKPOINT) as handle:
            state = json.load(handle)
        resumed = {"iteration": state["iteration"], "value": state["value"]}

    emit(event="hello", protocol=PROTOCOL, job="counter", pid=os.getpid(), worker_version="test-1",
         capabilities={"device": "cpu", "train": False, "threads": os.environ.get("ITHACA_THREADS")},
         resumed=resumed)

    commands = queue.Queue()
    threading.Thread(target=read_commands, args=(commands,), daemon=True).start()

    applied = 0          # id posledniho zapracovaneho prikazu
    received = 0         # id posledniho prijateho prikazu
    seq = 0
    paused = False
    while True:
        # 1. Prijmi vsechny cekajici prikazy a kazdy HNED potvrd.
        while True:
            try:
                command = commands.get_nowait()
            except queue.Empty:
                break
            if command is None:                      # editor zavrel stdin: uloz stav a skonci
                save_checkpoint(state)
                return 0
            ident = command.get("id", 0)
            name = command.get("cmd")
            if name == "set":
                key = command.get("key")
                if key == "increment":
                    state["increment"] = int(command.get("value"))
                elif key == "hang":
                    while True:                      # zaseknuti: uz nic necte ani nepotvrzuje
                        time.sleep(1)
                elif key == "crash":
                    os._exit(7)
                else:
                    emit(event="ack", id=ident, ok=False, error="unknown key " + str(key))
                    continue
            elif name == "sync":
                new_state = command.get("state", {})
                state["increment"] = int(new_state.get("increment", state["increment"]))
                state["value"] = int(new_state.get("value", state["value"]))
            elif name == "request":
                emit(event="ack", id=ident, ok=True)
                seq += 1
                emit(event="state", seq=seq, applied=applied, iteration=state["iteration"],
                     data={"reply_to": ident, "what": command.get("what"), "args": command.get("args")})
                continue
            elif name == "pause":
                paused = True
            elif name == "resume":
                paused = False
            elif name == "stop":
                emit(event="ack", id=ident, ok=True)
                save_checkpoint(state)
                emit(event="result", path=CHECKPOINT, data={"value": state["value"]})
                return 0
            elif name != "ping":
                emit(event="ack", id=ident, ok=False, error="unknown command " + str(name))
                continue
            emit(event="ack", id=ident, ok=True)
            received = ident

        # 2. Jedna iterace vypoctu; stav nese id posledniho prikazu, ktery se v nem uz projevil.
        if not paused:
            state["value"] += state["increment"]
            state["iteration"] += 1
            applied = received
            seq += 1
            save_checkpoint(state)
            emit(event="state", seq=seq, applied=applied, iteration=state["iteration"],
                 data={"value": state["value"], "increment": state["increment"]})
        time.sleep(0.005)


if __name__ == "__main__":
    sys.exit(main())
