#!/usr/bin/env python3
# @component ap_transport-tests
# @purpose   Testovaci server TLS + WebSocket + HTTP na 127.0.0.1 jen ze standardni knihovny Pythonu: protistrana sitovych testu transportu a spojeni ap.
# @depends   -
# @thread    any
"""Testovaci server pro sitove testy ap (jen pro testy, nikdy ne do provozu).

Posloucha na nahodnych portech 127.0.0.1, kazdy port s jinym certifikatem z
tests/fixtures/ap/tls (TESTOVACI klice):

    good        platny certifikat pro localhost / 127.0.0.1, TLS 1.2 i 1.3
    tls12       tentyz certifikat, nejvys TLS 1.2
    wrong_name  certifikat na jine jmeno
    expired     certifikat s proslou platnosti
    other_root  certifikat od jine autority, nez ktere test veri
    silent      TCP, ktere spojeni prijme a mlci (zkouska casove meze)
    refused     port, na kterem nic neposloucha

Cesty (na vsech portech s TLS):

    WebSocket
      /echo                 vraci kazdou binarni zpravu
      /echo-fragmented      vraci kazdou zpravu ve trech castech, mezi nimi ping
      /ping                 posle ping "abc"; po spravnem pongu posle zpravu "pong-ok"
      /count-pings          odpovida na pingy; po druhem pingu posle zpravu "2-pings"
      /close/<kod>          hned zavre danym kodem
      /drop                 po prvni zprave utne TCP bez zaviraciho ramce
      /text                 posle textovou zpravu
      /masked               posle maskovany ramec (server maskovat nesmi)
      /big/<n>              posle binarni zpravu o n bajtech (bajt i = i % 251)
      /bad-accept           101 se spatnou hlavickou Sec-WebSocket-Accept
      /with-extension       101 s rozsirenim, o ktere klient nezadal
      /early                prvni zpravu "early" posle v tomtez zapisu jako odpoved 101
      /ap/v1/control     trubka: sparuje se s /backend/control a preposila bajty; je-li
                            serveru predan `control_backend` (test v Pythonu), obslouzi spojeni on
      /backend/control      druha strana trubky (test za ni drzi ControlServer)
      /ap/v1/leg/<uzel>  datova noha: prvni zprava = 32 B token; dve nohy tehoz uzlu se
                            propoji; token ze samych 0xEE -> 4001; druha noha neprijde -> 4002;
                            vic nez 4 KiB dat pred sparovanim -> 1009 (jako skutecny relay)
    HTTP GET
      /ap/v1/compat?client_version=x.y.z   odpoved relay (9.9.9 -> 429, 0.0.1 -> nekompatibilni)
      /http/<stav>          odpoved s danym stavem (i pro zadost o WebSocket)
      /http-chunked         telo po castech
      /http-close           telo bez delky, do konce spojeni
      /http-big/<n>         telo o n bajtech
      /echo-accept          telo {"accept": <hlavicka Accept pozadavku>}
      /doh-cf/dns-query     DoH JSON jako Cloudflare: Accept jiny nez application/dns-json -> 400;
                            jinak odpoved bez zaznamu (Status 0, bez Answer)
      /doh-broken/dns-query DoH s vadnym telem (neni JSON) -> resolver je Unavailable

Spusteni: `python tls_test_server.py` vypise radek JSON s porty a bezi do zabiti;
`run_with_test_server.py` ho spusti ve vlakne a porty preda testu v promennych prostredi.
"""

import asyncio
import base64
import collections
import hashlib
import json
import os
import socket
import ssl
import struct
import sys
import threading

FIXTURES = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "fixtures", "ap", "tls"))
WEBSOCKET_GUID = b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
HELD_LIMIT_BYTES = 4096                 # data nohy drzena do sparovani; vic = zavreni kodem 1009
CLOSE_MESSAGE_TOO_BIG = 1009


def _service_key():
    """Klic sluzby v odpovedi compat: verejny klic sveta vektoru (control-flows.json), aby k nemu
    test mel soukromy klic a mohl za serverem drzet automat relay."""
    path = os.path.join(FIXTURES, "..", "control-flows.json")
    with open(path, encoding="utf-8") as file:
        return bytes.fromhex(json.load(file)["world"]["service_key"])


SERVICE_KEY = _service_key()            # test ho smi zmenit (zmena klice sluzby relay)
PAIR_TIMEOUT_SECONDS = 1.5              # noha bez protejsku (skutecny relay: 30 s)
PIPE_TIMEOUT_SECONDS = 10.0             # trubka bez druhe strany

OP_CONTINUATION, OP_TEXT, OP_BINARY, OP_CLOSE, OP_PING, OP_PONG = 0x0, 0x1, 0x2, 0x8, 0x9, 0xA


def trace(*parts):
    """Ladici vypis na stderr (jen s AP_TEST_SERVER_TRACE=1)."""
    if os.environ.get("AP_TEST_SERVER_TRACE") == "1":
        print("[test-server]", *parts, file=sys.stderr, flush=True)


def frame(opcode, payload=b"", fin=True, mask=None):
    """Jeden ramec WebSocketu; server nemaskuje (mask jen pro zkousku chyby)."""
    head = bytearray([(0x80 if fin else 0) | opcode])
    mask_bit = 0x80 if mask is not None else 0
    size = len(payload)
    if size < 126:
        head.append(mask_bit | size)
    elif size < 65536:
        head.append(mask_bit | 126)
        head += struct.pack(">H", size)
    else:
        head.append(mask_bit | 127)
        head += struct.pack(">Q", size)
    if mask is not None:
        head += mask
        payload = bytes(byte ^ mask[index % 4] for index, byte in enumerate(payload))
    return bytes(head) + payload


def close_frame(code):
    return frame(OP_CLOSE, struct.pack(">H", code))


class WebSocket:
    """Serverova strana jednoho spojeni WebSocketu."""

    def __init__(self, reader, writer):
        self.reader = reader
        self.writer = writer
        self.pings = 0
        self.pongs = []

    def send(self, data):
        self.writer.write(data)

    def send_binary(self, payload):
        self.writer.write(frame(OP_BINARY, payload))

    def abort(self):
        self.writer.transport.abort()

    async def close(self, code):
        try:
            self.writer.write(close_frame(code))
            await self.writer.drain()
            self.writer.close()
        except (ConnectionError, OSError):
            pass

    async def receive(self):
        """Dalsi binarni zprava klienta, nebo ("close", kod) / ("eof", None)."""
        while True:
            try:
                head = await self.reader.readexactly(2)
                opcode = head[0] & 0x0F
                size = head[1] & 0x7F
                if size == 126:
                    size = struct.unpack(">H", await self.reader.readexactly(2))[0]
                elif size == 127:
                    size = struct.unpack(">Q", await self.reader.readexactly(8))[0]
                if not head[1] & 0x80:
                    return ("unmasked", None)   # klient maskovat musi
                mask = await self.reader.readexactly(4)
                payload = await self.reader.readexactly(size)
            except (asyncio.IncompleteReadError, ConnectionError, OSError, ssl.SSLError):
                return ("eof", None)
            payload = bytes(byte ^ mask[index % 4] for index, byte in enumerate(payload)) if size < 4096 else _unmask(payload, mask)
            if opcode == OP_PING:
                self.pings += 1
                self.writer.write(frame(OP_PONG, payload))
                on_ping = getattr(self, "on_ping", None)
                if on_ping is not None:
                    on_ping()
                continue
            if opcode == OP_PONG:
                self.pongs.append(payload)
                return ("pong", payload)
            if opcode == OP_CLOSE:
                code = struct.unpack(">H", payload[:2])[0] if len(payload) >= 2 else 1005
                return ("close", code)
            if opcode == OP_BINARY:
                return ("binary", payload)
            return ("other", payload)


def _unmask(payload, mask):
    """Rychle odmaskovani velke zpravy (XOR pres cela cisla)."""
    size = len(payload)
    repeated = (mask * (size // 4 + 1))[:size]
    return (int.from_bytes(payload, "big") ^ int.from_bytes(repeated, "big")).to_bytes(size, "big")


class Rendezvous:
    """Parovani dvou spojeni podle klice (trubka ridiciho spojeni, datova noha)."""

    def __init__(self):
        self.waiting = collections.defaultdict(collections.deque)

    async def meet(self, mine, other, websocket, timeout):
        queue = self.waiting[other]
        if queue:
            partner, future = queue.popleft()
            future.set_result(websocket)
            return partner
        future = asyncio.get_running_loop().create_future()
        entry = (websocket, future)
        self.waiting[mine].append(entry)
        try:
            return await asyncio.wait_for(future, timeout)
        except asyncio.TimeoutError:
            return None
        finally:
            # Cekani skoncilo bez partnera (cas, zruseni): dalsi prichozi nesmi dostat mrtve spojeni.
            try:
                self.waiting[mine].remove(entry)
            except ValueError:
                pass


class TestServer:
    def __init__(self, control_backend=None):
        # Volitelna obsluha ridiciho spojeni: korutina(websocket) bezici ve vlakne serveru.
        self.control_backend = control_backend
        self.rendezvous = Rendezvous()
        self.ports = {}
        self.servers = []
        self.silent = []

    # ---- start ----------------------------------------------------------------------------------

    async def start(self):
        certificates = {
            "good": ("server-localhost", None),
            "tls12": ("server-localhost", ssl.TLSVersion.TLSv1_2),
            "wrong_name": ("server-wrong-name", None),
            "expired": ("server-expired", None),
            "other_root": ("server-other-root", None),
        }
        for name, (stem, maximum) in certificates.items():
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(os.path.join(FIXTURES, stem + ".pem"), os.path.join(FIXTURES, stem + ".key.pem"))
            if maximum is not None:
                context.maximum_version = maximum
            server = await asyncio.start_server(self.handle, "127.0.0.1", 0, ssl=context, limit=1 << 22)
            self.servers.append(server)
            self.ports[name] = server.sockets[0].getsockname()[1]
        silent = await asyncio.start_server(self.handle_silent, "127.0.0.1", 0)
        self.servers.append(silent)
        self.ports["silent"] = silent.sockets[0].getsockname()[1]
        # Port, na kterem nic neposloucha: zabrany a hned uvolneny.
        probe = socket.socket()
        probe.bind(("127.0.0.1", 0))
        self.ports["refused"] = probe.getsockname()[1]
        probe.close()

    async def handle_silent(self, reader, writer):
        self.silent.append(writer)
        try:
            await reader.read()   # do konce spojeni; nic neodpovida
        except (ConnectionError, OSError):
            pass

    # ---- jedno spojeni --------------------------------------------------------------------------

    async def handle(self, reader, writer):
        try:
            await self.serve(reader, writer)
        except (asyncio.IncompleteReadError, asyncio.LimitOverrunError, ConnectionError, OSError, ssl.SSLError):
            pass
        finally:
            try:
                writer.close()
            except (ConnectionError, OSError):
                pass

    async def serve(self, reader, writer):
        head = (await reader.readuntil(b"\r\n\r\n")).decode("latin-1")
        lines = head.split("\r\n")
        method, target, _version = lines[0].split(" ", 2)
        headers = {}
        for line in lines[1:]:
            if ":" in line:
                name, value = line.split(":", 1)
                headers[name.strip().lower()] = value.strip()
        path, _, query = target.partition("?")
        if path.startswith("/http/"):
            await self.http(writer, int(path.split("/")[2]), b'{"error":"test"}')
            return
        if headers.get("upgrade", "").lower() == "websocket" and method == "GET":
            await self.websocket(reader, writer, path, headers)
            return
        await self.http_route(writer, path, query, headers)

    async def http(self, writer, status, body, extra=""):
        writer.write(("HTTP/1.1 %d Test\r\nContent-Type: application/json\r\nContent-Length: %d\r\n%sConnection: close\r\n\r\n"
                      % (status, len(body), extra)).encode() + body)
        await writer.drain()

    async def http_route(self, writer, path, query, headers):
        if path == "/echo-accept":
            await self.http(writer, 200, json.dumps({"accept": headers.get("accept", "")}).encode())
        elif path == "/doh-cf/dns-query":
            if headers.get("accept", "") != "application/dns-json":
                await self.http(writer, 400, b'{"error":"accept"}')
            else:
                await self.http(writer, 200, b'{"Status":0,"AD":false,"Answer":[]}')
        elif path == "/doh-broken/dns-query":
            await self.http(writer, 200, b"not json")
        elif path == "/ap/v1/compat":
            version = dict(part.partition("=")[::2] for part in query.split("&")).get("client_version", "")
            parts = version.split(".")
            if len(parts) != 3 or not all(part.isdigit() for part in parts):
                await self.http(writer, 400, b'{"error":"client_version"}')
            elif version == "9.9.9":
                await self.http(writer, 429, b'{"error":"throttled"}', "Retry-After: 1\r\n")
            else:
                answer = {"compatible": version != "0.0.1", "relay_version": "0.1.0", "minimum_client_version": "0.1.0",
                          "service_key": base64.b64encode(SERVICE_KEY).decode()}
                await self.http(writer, 200, json.dumps(answer).encode())
        elif path == "/http-chunked":
            writer.write(b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n")
            await writer.drain()
            for piece in (b'{"chunked":', b" tr", b"ue}"):
                writer.write(b"%x\r\n%s\r\n" % (len(piece), piece))
                await writer.drain()
                await asyncio.sleep(0.01)
            writer.write(b"0\r\n\r\n")
            await writer.drain()
        elif path == "/http-close":
            writer.write(b'HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n{"until":"close"}')
            await writer.drain()
        elif path.startswith("/http-big/"):
            await self.http(writer, 200, b"x" * int(path.split("/")[2]))
        else:
            await self.http(writer, 404, b'{"error":"not found"}')

    async def websocket(self, reader, writer, path, headers):
        key = headers.get("sec-websocket-key", "")
        accept = base64.b64encode(hashlib.sha1(key.encode() + WEBSOCKET_GUID).digest()).decode()
        if path == "/bad-accept":
            accept = base64.b64encode(hashlib.sha1(b"something else").digest()).decode()
        extra = "Sec-WebSocket-Extensions: permessage-deflate\r\n" if path == "/with-extension" else ""
        response = ("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                    "Sec-WebSocket-Accept: %s\r\n%s\r\n" % (accept, extra)).encode()
        if path == "/early":
            response += frame(OP_BINARY, b"early")
        writer.write(response)
        await writer.drain()
        websocket = WebSocket(reader, writer)

        if path in ("/echo", "/early"):
            await self.echo(websocket, fragmented=False)
        elif path == "/echo-fragmented":
            await self.echo(websocket, fragmented=True)
        elif path == "/ping":
            websocket.send(frame(OP_PING, b"abc"))
            kind, payload = await websocket.receive()
            websocket.send_binary(b"pong-ok" if (kind, payload) == ("pong", b"abc") else b"pong-bad")
            await self.echo(websocket, fragmented=False)
        elif path == "/count-pings":
            def on_ping():
                if websocket.pings == 2:
                    websocket.send_binary(b"2-pings")
            websocket.on_ping = on_ping
            await self.echo(websocket, fragmented=False)
        elif path.startswith("/close/"):
            await websocket.close(int(path.split("/")[2]))
            await websocket.receive()
        elif path == "/drop":
            await websocket.receive()
            websocket.abort()
        elif path == "/text":
            websocket.send(frame(OP_TEXT, b"hello"))
            await self.echo(websocket, fragmented=False)
        elif path == "/masked":
            websocket.send(frame(OP_BINARY, b"masked", mask=b"\x01\x02\x03\x04"))
            await self.echo(websocket, fragmented=False)
        elif path.startswith("/big/"):
            size = int(path.split("/")[2])
            websocket.send_binary(bytes(index % 251 for index in range(size)))
            await self.echo(websocket, fragmented=False)
        elif path == "/ap/v1/control" and self.control_backend is not None:
            await self.control_backend(websocket)
        elif path == "/ap/v1/control":
            await self.pipe(websocket, "control:client", "control:backend")
        elif path == "/backend/control":
            await self.pipe(websocket, "control:backend", "control:client")
        elif path.startswith("/ap/v1/leg/"):
            await self.leg(websocket, path.split("/")[4])
        else:
            await websocket.close(1008)

    async def echo(self, websocket, fragmented):
        while True:
            kind, payload = await websocket.receive()
            if kind == "close":
                await websocket.close(payload if payload != 1005 else 1000)
                return
            if kind == "eof" or kind == "unmasked":
                return
            if kind != "binary":
                continue
            if fragmented:
                third = len(payload) // 3
                websocket.send(frame(OP_BINARY, payload[:third], fin=False))
                websocket.send(frame(OP_PING, b"between"))
                websocket.send(frame(OP_CONTINUATION, b"", fin=False))
                websocket.send(frame(OP_CONTINUATION, payload[third:2 * third], fin=False))
                websocket.send(frame(OP_CONTINUATION, payload[2 * third:], fin=True))
            else:
                websocket.send_binary(payload)
            await websocket.writer.drain()

    async def pipe(self, websocket, mine, other):
        partner = await self.rendezvous.meet(mine, other, websocket, PIPE_TIMEOUT_SECONDS)
        if partner is None:
            await websocket.close(1013)
            return
        await self.pump(websocket, partner)

    async def leg(self, websocket, node):
        kind, token = await websocket.receive()
        trace("leg", node, "first message", kind, len(token) if token is not None and kind == "binary" else token)
        if kind != "binary" or len(token) != 32 or token == b"\xEE" * 32:
            await websocket.close(4001)
            return
        # Do sparovani server data nohy drzi (nejvys 4 KiB); vic = zavreni kodem 1009.
        meeting = asyncio.ensure_future(self.rendezvous.meet("leg:" + node, "leg:" + node, websocket, PAIR_TIMEOUT_SECONDS))
        reading = None
        held, held_size = [], 0
        while not meeting.done():
            if reading is None:
                reading = asyncio.ensure_future(websocket.receive())
            await asyncio.wait({meeting, reading}, return_when=asyncio.FIRST_COMPLETED)
            if meeting.done() or not reading.done():
                break
            kind, payload = reading.result()
            reading = None
            if kind == "binary":
                held_size += len(payload)
                held.append(payload)
                if held_size <= HELD_LIMIT_BYTES:
                    continue
            # Prilis mnoho dat, nebo noha skoncila driv, nez prisla druha.
            meeting.cancel()
            if kind == "binary":
                await websocket.close(CLOSE_MESSAGE_TOO_BIG)
            elif kind == "close":
                await websocket.close(1000)
            return
        partner = meeting.result()
        if partner is None:
            if reading is not None:
                reading.cancel()
            await websocket.close(4002)
            return
        for payload in held:
            partner.send_binary(payload)
        await self.pump(websocket, partner, reading)

    async def pump(self, websocket, partner, first=None):
        """Preposila zpravy tohoto spojeni partnerovi; konec jedne strany ukonci druhou.
        `first` = cteni prvni zpravy, ktere uz bezi (noha cetla behem cekani na partnera)."""
        while True:
            kind, payload = await (first if first is not None else websocket.receive())
            first = None
            trace("pump", id(websocket) % 1000, kind, len(payload) if kind == "binary" else payload)
            if kind == "binary":
                try:
                    partner.send_binary(payload)
                    await partner.writer.drain()
                except (ConnectionError, OSError):
                    await websocket.close(1001)
                    return
            elif kind == "close":
                # Zaviraci kod jedne strany dostane i druha (kody, ktere se smeji poslat).
                code = payload if 1000 <= payload <= 4999 and payload not in (1005, 1006) else 1000
                await partner.close(code)
                await websocket.close(code)
                return
            elif kind in ("eof", "unmasked"):
                partner.abort()   # spadla jedna strana = spadne i druha (bez zaviraciho ramce)
                return


def start_in_thread(control_backend=None):
    """Spusti server ve vlakne na pozadi a vrati slovnik portu.

    control_backend: volitelna korutina(websocket), ktera obslouzi kazde spojeni na
    /ap/v1/control (bezi ve vlakne serveru; zpravy cte websocket.receive(), posila send_binary())."""
    ready = threading.Event()
    server = TestServer(control_backend)
    failure = []

    def run():
        loop = asyncio.new_event_loop()
        asyncio.set_event_loop(loop)
        # Utnuta spojeni jsou soucast testu: jejich chyby pri uklidu se nevypisuji.
        loop.set_exception_handler(
            lambda loop, context: None if isinstance(context.get("exception"), (ConnectionError, OSError, ssl.SSLError))
            else loop.default_exception_handler(context))
        try:
            loop.run_until_complete(server.start())
        except Exception as error:   # start se nepovedl: predat hlavnimu vlaknu
            failure.append(error)
            ready.set()
            return
        ready.set()
        loop.run_forever()

    threading.Thread(target=run, name="ap-test-server", daemon=True).start()
    if not ready.wait(20) or failure:
        raise RuntimeError("test server did not start: %r" % (failure,))
    return dict(server.ports)


def environment(ports):
    """Promenne prostredi pro testy: porty, adresar s certifikaty, klic sluzby."""
    variables = {"AP_TEST_PORT_" + name.upper(): str(port) for name, port in ports.items()}
    variables["AP_TEST_TLS_DIR"] = FIXTURES
    variables["AP_TEST_SERVICE_KEY"] = SERVICE_KEY.hex()
    return variables


if __name__ == "__main__":
    print(json.dumps(start_in_thread()), flush=True)
    threading.Event().wait()
