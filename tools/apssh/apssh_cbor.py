"""Deterministicke CBOR pro referencni generator vektoru apssh.

@component tools
@purpose Deterministicky koder CBOR (RFC 8949, 4.2.1) a prisny dekoder pro zlate vektory apssh.
@depends -
"""

import struct


class CborError(ValueError):
    """Vstup neni platne deterministicke CBOR v podmnozine apssh."""


def _head(major, value):
    if value < 24:
        return bytes([(major << 5) | value])
    if value < 1 << 8:
        return bytes([(major << 5) | 24, value])
    if value < 1 << 16:
        return bytes([(major << 5) | 25]) + struct.pack(">H", value)
    if value < 1 << 32:
        return bytes([(major << 5) | 26]) + struct.pack(">I", value)
    if value < 1 << 64:
        return bytes([(major << 5) | 27]) + struct.pack(">Q", value)
    raise CborError("cislo je mimo rozsah")


def encode(value):
    """Zakoduje hodnotu: bool, nezaporne cele cislo, bytes, str, list, dict s textovymi klici."""
    if value is True:
        return b"\xf5"
    if value is False:
        return b"\xf4"
    if isinstance(value, int):
        if value < 0:
            raise CborError("zaporna cisla protokol nepouziva")
        return _head(0, value)
    if isinstance(value, (bytes, bytearray)):
        return _head(2, len(value)) + bytes(value)
    if isinstance(value, str):
        raw = value.encode("utf-8")
        return _head(3, len(raw)) + raw
    if isinstance(value, (list, tuple)):
        return _head(4, len(value)) + b"".join(encode(item) for item in value)
    if isinstance(value, dict):
        pairs = []
        for key, item in value.items():
            if not isinstance(key, str):
                raise CborError("klic mapy musi byt text")
            pairs.append((encode(key), encode(item)))
        # Razeni podle bajtu zakodovaneho klice (RFC 8949, 4.2.1).
        pairs.sort(key=lambda pair: pair[0])
        return _head(5, len(pairs)) + b"".join(key + item for key, item in pairs)
    raise CborError("typ %s protokol nepouziva" % type(value).__name__)


class _Reader:
    def __init__(self, data):
        self.data = bytes(data)
        self.position = 0

    def take(self, count):
        if self.position + count > len(self.data):
            raise CborError("vstup konci uprostred polozky")
        chunk = self.data[self.position:self.position + count]
        self.position += count
        return chunk

    def head(self):
        initial = self.take(1)[0]
        major, info = initial >> 5, initial & 0x1F
        if info < 24:
            return major, info
        if info > 27:
            raise CborError("neurcita delka nebo rezervovana hodnota")
        size = 1 << (info - 24)
        value = int.from_bytes(self.take(size), "big")
        # Nejkratsi tvar: hodnota se nesmi vejit do kratsiho zapisu.
        minimum = 24 if size == 1 else 1 << (4 * size)
        if value < minimum:
            raise CborError("cislo nebo delka neni v nejkratsim tvaru")
        return major, value

    def item(self, depth=0):
        if depth > 8:
            raise CborError("prilis hluboke zanoreni")
        if self.position < len(self.data) and self.data[self.position] in (0xF4, 0xF5):
            return self.take(1)[0] == 0xF5
        major, value = self.head()
        if major == 0:
            return value
        if major == 2:
            return self.take(value)
        if major == 3:
            try:
                return self.take(value).decode("utf-8")
            except UnicodeDecodeError:
                raise CborError("text neni platne UTF-8")
        if major == 4:
            return [self.item(depth + 1) for _ in range(value)]
        if major == 5:
            result = {}
            previous = None
            for _ in range(value):
                start = self.position
                key = self.item(depth + 1)
                if not isinstance(key, str):
                    raise CborError("klic mapy musi byt text")
                encoded_key = self.data[start:self.position]
                if previous is not None and encoded_key <= previous:
                    raise CborError("klice mapy nejsou serazene nebo se opakuji")
                previous = encoded_key
                result[key] = self.item(depth + 1)
            return result
        raise CborError("typ (major %d) protokol nepouziva" % major)


def decode(data):
    """Prisne dekoduje jednu polozku; cokoli mimo deterministicky tvar je chyba."""
    reader = _Reader(data)
    value = reader.item()
    if reader.position != len(reader.data):
        raise CborError("za polozkou jsou dalsi bajty")
    return value
