"""Testy ThrottledWriter a Watcher.

@component artifact-python-tests
@purpose Test omezeni cetnosti zapisu (falesne hodiny) a sledovani zmen (zmena, smazani, poskozeni, cteni jen pri zmene souboru).
@depends artifact-python
"""
import os
import tempfile
import time
import unittest

import ithaca_artifact as ia
from ithaca_artifact import throttled_writer, watcher

# Interval tak dlouhy, ze pracovni vlakno samo behem testu nic neprecte; testy volaji scan_now().
NEVER_MS = 3600 * 1000


class FakeClock:
    def __init__(self):
        self.now_ms = 1000

    def __call__(self) -> int:
        return self.now_ms


def make_counter(state: dict):
    def make(header, attachments):
        header.format = "ithaca-step"
        header.version = 1
        header.data = {"counter": state["counter"]}
        attachments.append(ia.bytes_attachment("raw", ".bin", b"%d" % state["counter"]))
    return make


class ThrottledWriterTest(unittest.TestCase):
    def setUp(self):
        self._scratch = tempfile.TemporaryDirectory(prefix="ithaca-artifact-test-")
        self.path = os.path.join(self._scratch.name, "out.artifact.json")
        self.clock = FakeClock()

    def tearDown(self):
        self._scratch.cleanup()

    def test_default_interval_is_two_seconds(self):
        self.assertEqual(throttled_writer.DEFAULT_INTERVAL_MS, 2000)

    def test_first_offer_writes_then_waits_for_the_interval(self):
        state = {"counter": 1}
        writer = ia.ThrottledWriter(self.path, 2000, self.clock)
        writer.offer(make_counter(state))
        self.assertEqual((writer.write_count, writer.revision, writer.pending), (1, 1, False))

        for counter in (2, 3, 4):   # iterace rychlejsi nez odstup: nic se nezapise
            state["counter"] = counter
            self.clock.now_ms += 100
            writer.offer(make_counter(state))
        self.assertEqual((writer.write_count, writer.pending), (1, True))
        self.assertEqual(ia.read_header(self.path).data, {"counter": 1})

        self.clock.now_ms += 1699   # 1999 ms od zapisu
        writer.tick()
        self.assertEqual(writer.write_count, 1)
        self.clock.now_ms += 1      # prave 2000 ms: zapise se POSLEDNI stav
        writer.tick()
        self.assertEqual((writer.write_count, writer.pending), (2, False))
        header = ia.read_header(self.path)
        self.assertEqual((header.data, header.status, header.revision), ({"counter": 4}, ia.DRAFT, 2))
        self.assertEqual(writer.last_header, header)

    def test_flush_and_flush_final(self):
        state = {"counter": 1}
        writer = ia.ThrottledWriter(self.path, 2000, self.clock)
        writer.flush()   # nic neceka
        self.assertEqual(writer.write_count, 0)
        writer.offer(make_counter(state))
        state["counter"] = 2
        writer.offer(make_counter(state))
        writer.flush()
        self.assertEqual(ia.read_header(self.path).data, {"counter": 2})
        state["counter"] = 3
        writer.offer(make_counter(state))
        state["counter"] = 4
        writer.flush_final(make_counter(state))
        header = ia.read_header(self.path)
        self.assertEqual((header.data, header.status), ({"counter": 4}, ia.FINAL))
        self.assertFalse(writer.pending)

    def test_failed_write_keeps_the_state_pending(self):
        writer = ia.ThrottledWriter(self.path, 2000, self.clock)

        def broken(header, attachments):
            header.format = ""   # neplatna hlavicka

        with self.assertRaises(ia.ArtifactError):
            writer.offer(broken)
        self.assertTrue(writer.pending)
        self.assertEqual(writer.write_count, 0)
        writer.offer(make_counter({"counter": 9}))
        self.assertEqual((writer.write_count, writer.pending), (1, False))


class WatcherTest(unittest.TestCase):
    def setUp(self):
        self._scratch = tempfile.TemporaryDirectory(prefix="ithaca-artifact-test-")
        self.path = os.path.join(self._scratch.name, "in.artifact.json")
        self.clock = FakeClock()
        self.watcher = ia.Watcher(NEVER_MS, self.clock)

    def tearDown(self):
        self.watcher.close()
        self._scratch.cleanup()

    def write(self, counter: int) -> ia.Header:
        return ia.write(self.path, ia.Header(format="ithaca-step", version=1, data={"counter": counter}))

    def drain(self) -> list:
        changes = []
        while True:
            change = self.watcher.poll()
            if change is None:
                return changes
            changes.append(change)

    def scan(self) -> list:
        self.watcher.scan_now()
        return self.drain()

    def test_defaults(self):
        self.assertEqual(watcher.DEFAULT_POLL_INTERVAL_MS, 500)
        self.assertEqual(watcher.SETTLE_MS, 3000)

    def test_update_remove_invalid(self):
        self.watcher.watch(self.path)
        self.assertEqual(self.scan(), [])   # jeste neexistuje: zadna udalost
        written = self.write(1)
        changes = self.scan()
        self.assertEqual([(c.path, c.kind) for c in changes], [(self.path, watcher.UPDATED)])
        self.assertEqual(changes[0].header, written)
        self.assertEqual(self.scan(), [])   # beze zmeny nic

        self.write(2)
        self.write(3)
        changes = self.scan()               # vice zmen = jen posledni stav
        self.assertEqual([c.header.revision for c in changes], [3])

        with open(self.path, "w") as handle:
            handle.write("{ broken")
        changes = self.scan()
        self.assertEqual([c.kind for c in changes], [watcher.INVALID])
        self.assertEqual(changes[0].error.code, ia.FORMAT)
        self.assertEqual(self.scan(), [])   # tyz poskozeny soubor jen jednou

        os.remove(self.path)
        self.assertEqual([c.kind for c in self.scan()], [watcher.REMOVED])
        self.assertEqual(self.scan(), [])

    def test_header_is_read_only_when_the_file_changed(self):
        # Pozn.: po watch() udela jeden pruchod i pracovni vlakno (nevime presne kdy), proto test
        # pocita cteni jen v mistech, kde na tom nezalezi.
        self.write(1)
        self.watcher.watch(self.path)
        self.watcher.scan_now()
        self.assertEqual([c.kind for c in self.drain()], [watcher.UPDATED])

        # Doba ustaleni: po zmene se hlavicka cte pri kazdem dotazu.
        before = self.watcher.read_count
        self.watcher.scan_now()
        self.assertGreater(self.watcher.read_count, before)

        # Po ustaleni se nezmeneny soubor necte vubec - at se pta kdokoli a kolikrat chce.
        self.clock.now_ms += watcher.SETTLE_MS
        self.watcher.scan_now()   # pripadny rozbehnuty pruchod pracovniho vlakna tim dobehl
        settled = self.watcher.read_count
        for _ in range(50):
            self.watcher.scan_now()
        self.assertEqual(self.watcher.read_count, settled)
        self.assertEqual(self.drain(), [])

        # Zmena souboru: cte se znovu a zmena se ohlasi.
        self.write(2)
        changes = self.scan()
        self.assertGreater(self.watcher.read_count, settled)
        self.assertEqual([c.header.revision for c in changes], [2])

    def test_worker_thread_reports_changes(self):
        self.watcher.close()
        self.watcher = ia.Watcher(5)
        self.watcher.watch(self.path)
        self.write(1)
        deadline = time.monotonic() + 20
        change = None
        while change is None and time.monotonic() < deadline:
            change = self.watcher.poll()
            time.sleep(0.002)
        self.assertIsNotNone(change)
        self.assertEqual((change.kind, change.header.revision), (watcher.UPDATED, 1))

    def test_unwatch_drops_the_waiting_change(self):
        self.write(1)
        self.watcher.watch(self.path)
        self.watcher.scan_now()
        self.watcher.unwatch(self.path)
        self.assertEqual(self.drain(), [])
        self.assertEqual(self.scan(), [])


if __name__ == "__main__":
    unittest.main()
