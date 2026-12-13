"""Testovaci jednorazovy podproces pro testy vrstvy process (jen standardni knihovna Pythonu).

@component process-tests
@purpose Jednorazova uloha mluvici protokolem ithaca-job-events/1: prubeh, chyba, pad, zaseknuti, zruseni, navazani.
@depends -

Pouziti: oneshot.py <rezim> [argumenty]
Kazdy radek se tiskne s flush=True - jinak by ho Python drzel v bufferu a test by ho nevidel.
"""
import json
import os
import signal
import subprocess
import sys
import time

PROTOCOL = "ithaca-job-events/1"


def emit(**fields):
    """Vytiskne jednu udalost jako jeden radek JSON."""
    print(json.dumps(fields), flush=True)


def hello(job, **extra):
    emit(event="hello", protocol=PROTOCOL, job=job, pid=os.getpid(), worker_version="test-1",
         capabilities={"device": "cpu", "train": False}, **extra)


def exit_on_sigterm():
    """Zruseni: SIGTERM = uklid a navratovy kod 130."""
    signal.signal(signal.SIGTERM, lambda signum, frame: sys.exit(130))


def mode_ok():
    hello("ok")
    for done in range(1, 6):
        emit(event="progress", phase="count", done=done, total=5, message="item %d" % done)
    emit(event="log", level="info", message="almost done")
    print("this line is not JSON", flush=True)          # cizi knihovna tiskne na stdout
    print('{"no_event": true}', flush=True)             # JSON bez pole event = take jen text
    print("warning on stderr", file=sys.stderr, flush=True)
    emit(event="result", path="result.json", data={"answer": 42})
    return 0


def mode_error():
    hello("error")
    emit(event="error", code="input_missing", message="video not found", detail="/nowhere/video.mp4", fatal=True)
    return 1


def mode_crash():
    hello("crash")
    emit(event="progress", phase="work", done=1, total=10, message="about to crash")
    # Pad: proces zmizi bez udalosti result. Windows nema SIGKILL - skonci kodem vyjimky
    # (0xC0000005, poruseni ochrany pameti), ktery knihovna hlasi stejne jako pad signalem.
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.ExitProcess(ctypes.c_uint(0xC0000005))
    os.kill(os.getpid(), signal.SIGKILL)


def mode_exit_code():
    hello("exit_code")
    return 3                                            # nenulovy kod bez udalosti error


def mode_no_result():
    hello("no_result")
    return 0                                            # kod 0, ale chybi result


def mode_hang():
    hello("hang")
    emit(event="progress", phase="work", done=1, total=10, message="now silent")
    while True:                                         # zaseknuti: zije, ale mlci
        time.sleep(1)


def mode_no_hello():
    while True:                                         # nikdy neposle hello
        time.sleep(1)


def mode_mismatch():
    emit(event="hello", protocol="ithaca-job-events/99", job="mismatch", pid=os.getpid())
    time.sleep(30)
    return 0


def mode_slow():
    """Dlouha uloha: test ji zrusi. Na SIGTERM skonci kodem 130."""
    exit_on_sigterm()
    hello("slow")
    for done in range(1, 100000):
        emit(event="progress", phase="work", done=done, total=100000, message="step %d" % done)
        time.sleep(0.01)
    emit(event="result", path="", data={})
    return 0


def mode_tree(pid_file):
    """Spusti vnuka, ktery ignoruje SIGTERM, a zapise jeho pid. Zruseni musi ukoncit i vnuka."""
    hello("tree")
    child = subprocess.Popen([sys.executable, "-c",
                              "import signal, time\n"
                              "signal.signal(signal.SIGTERM, signal.SIG_IGN)\n"
                              "time.sleep(600)\n"])
    with open(pid_file, "w") as handle:
        handle.write(str(child.pid))
    emit(event="progress", phase="spawned", done=1, total=2, message="grandchild %d" % child.pid)
    time.sleep(600)
    return 0


def mode_orphan_pipe():
    """Skonci hned, ale potomek jeste chvili drzi stdout otevreny (vnuk drzi rouru)."""
    hello("orphan_pipe")
    subprocess.Popen([sys.executable, "-c", "import time; time.sleep(3)"])
    emit(event="result", path="", data={"done": True})
    return 0


def mode_env():
    """Vrati promenne prostredi se stropem vlaken a pracovni slozku."""
    hello("env")
    names = ["ITHACA_THREADS", "OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS",
             "VECLIB_MAXIMUM_THREADS", "NUMEXPR_NUM_THREADS", "ITHACA_TEST_EXTRA"]
    emit(event="result", path="", data={"env": {name: os.environ.get(name) for name in names},
                                        "cwd": os.path.realpath(os.getcwd())})
    return 0


def mode_hold(marker_dir):
    """Ohlasi svuj strop vlaken souborem a bezi, dokud test nezalozi soubor 'release'."""
    hello("hold")
    threads = os.environ.get("ITHACA_THREADS", "0")
    with open(os.path.join(marker_dir, "running-%d-%s" % (os.getpid(), threads)), "w") as handle:
        handle.write(threads)
    while not os.path.exists(os.path.join(marker_dir, "release")):
        time.sleep(0.005)
    os.remove(os.path.join(marker_dir, "running-%d-%s" % (os.getpid(), threads)))
    emit(event="result", path="", data={"threads": int(threads)})
    return 0


def mode_chunks():
    """Radek po castech, radek s CRLF, dlouhy radek a posledni radek bez konce radku."""
    hello("chunks")
    sys.stdout.write('{"event":"progress","phase":"a",')
    sys.stdout.flush()
    time.sleep(0.05)
    sys.stdout.write('"done":1,"total":2,"message":"split"}\n')
    sys.stdout.flush()
    # Bajty primo: textovy stdout by na Windows z "\r\n" udelal "\r\r\n".
    sys.stdout.buffer.write(b'{"event":"log","level":"warning","message":"crlf"}\r\n')
    sys.stdout.buffer.flush()
    emit(event="state", seq=1, applied=0, iteration=1, data={"blob": "x" * 200000})
    sys.stdout.write('{"event":"result","path":"","data":{"last":true}}')   # bez '\n'
    sys.stdout.flush()
    return 0


def mode_resume(total):
    """Dlouha prerusitelna uloha: po kazde polozce ulozi kontrolni bod a po spusteni na nej navaze."""
    exit_on_sigterm()
    checkpoint = "checkpoint.json"                      # v pracovni slozce ulohy
    done = 0
    if os.path.exists(checkpoint):
        with open(checkpoint) as handle:
            done = json.load(handle)["done"]
    hello("resume", resumed={"done": done})
    while done < total:
        time.sleep(0.01)                                # jedna polozka prace
        done += 1
        with open(checkpoint + ".tmp", "w") as handle:  # atomicky: docasny soubor + prejmenovani
            json.dump({"done": done}, handle)
        os.replace(checkpoint + ".tmp", checkpoint)
        emit(event="progress", phase="items", done=done, total=total, message="item %d" % done)
    emit(event="result", path=checkpoint, data={"done": done})
    return 0


def main(argv):
    mode = argv[1] if len(argv) > 1 else "ok"
    table = {
        "ok": mode_ok, "error": mode_error, "crash": mode_crash, "exit_code": mode_exit_code,
        "no_result": mode_no_result, "hang": mode_hang, "no_hello": mode_no_hello,
        "mismatch": mode_mismatch, "slow": mode_slow, "orphan_pipe": mode_orphan_pipe,
        "env": mode_env, "chunks": mode_chunks,
    }
    if mode == "tree":
        return mode_tree(argv[2])
    if mode == "hold":
        return mode_hold(argv[2])
    if mode == "resume":
        return mode_resume(int(argv[2]))
    if mode not in table:
        emit(event="error", code="internal", message="unknown mode " + mode, fatal=True)
        return 1
    return table[mode]()


if __name__ == "__main__":
    sys.exit(main(sys.argv))
