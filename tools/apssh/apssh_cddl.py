"""Prisny validator podmnoziny CDDL pro schema zprav apssh.

@component tools
@purpose Overi hodnotu proti pravidlu z apssh-messages.cddl (podmnozina CDDL, kterou schema pouziva).
@depends -

Podmnozina: pravidla jmeno = typ, volby "/", mapy s textovymi klici a "?", pole s vyskytem n*m,
literaly, rozsahy a..b, uint / bstr / tstr / bool, ridici operatory .size, .le, .regexp (cela shoda,
jak chce RFC 8610) a .cbor. Mapa je uzavrena: klic mimo schema je chyba.
"""

import re

import apssh_cbor

_TOKEN = re.compile(r'\s+|;[^\n]*|"([^"]*)"|(\d+)|([a-z_][a-z_0-9]*)|(\.\.)|(\.[a-z]+)|([={}\[\](),:?*/])')


class CddlError(ValueError):
    """Schema pouziva neco mimo podporovanou podmnozinu."""


def _tokens(text):
    position, result = 0, []
    while position < len(text):
        match = _TOKEN.match(text, position)
        if match is None:
            raise CddlError("neznamy znak ve schematu na pozici %d" % position)
        position = match.end()
        string, number, name, dots, control, symbol = match.groups()
        if string is not None:
            result.append(("string", string))
        elif number is not None:
            result.append(("number", int(number)))
        elif name is not None:
            result.append(("name", name))
        elif dots or symbol:
            result.append(("symbol", dots or symbol))
        elif control is not None:
            result.append(("control", control))
    return result


class Schema:
    def __init__(self, text):
        self.tokens = _tokens(text)
        self.position = 0
        self.rules = {}
        while self.position < len(self.tokens):
            kind, name = self._next()
            if kind != "name" or self._next() != ("symbol", "="):
                raise CddlError("cekam pravidlo 'jmeno = typ'")
            if name in self.rules:
                raise CddlError("pravidlo %s je dvakrat" % name)
            self.rules[name] = self._type()
        for name in self._references():
            if name not in self.rules and name not in ("uint", "bstr", "tstr", "bool"):
                raise CddlError("pravidlo %s neni definovane" % name)

    # --- rozbor ---

    def _peek(self, offset=0):
        index = self.position + offset
        return self.tokens[index] if index < len(self.tokens) else (None, None)

    def _next(self):
        token = self._peek()
        self.position += 1
        return token

    def _expect(self, symbol):
        if self._next() != ("symbol", symbol):
            raise CddlError("cekam '%s'" % symbol)

    def _type(self):
        choices = [self._type1()]
        while self._peek() == ("symbol", "/"):
            self._next()
            choices.append(self._type1())
        return choices[0] if len(choices) == 1 else ("choice", choices)

    def _type1(self):
        base = self._type2()
        if self._peek() == ("symbol", ".."):
            self._next()
            upper = self._type2()
            if base[0] != "literal" or upper[0] != "literal":
                raise CddlError("rozsah musi byt mezi cisly")
            return ("range", base[1], upper[1])
        if self._peek()[0] == "control":
            control = self._next()[1]
            if control not in (".size", ".le", ".regexp", ".cbor"):
                raise CddlError("ridici operator %s neni podporovany" % control)
            return ("control", control, base, self._type1() if control == ".size" else self._type2())
        return base

    def _type2(self):
        kind, value = self._next()
        if kind in ("string", "number"):
            return ("literal", value)
        if kind == "name":
            return ("name", value)
        if (kind, value) == ("symbol", "("):
            inner = self._type()
            self._expect(")")
            return inner
        if (kind, value) in (("symbol", "{"), ("symbol", "[")):
            close = "}" if value == "{" else "]"
            entries = []
            while self._peek() != ("symbol", close):
                entries.append(self._entry())
                if self._peek() == ("symbol", ","):
                    self._next()
            self._next()
            return ("map" if value == "{" else "array", entries)
        raise CddlError("necekany prvek schematu: %r" % (value,))

    def _entry(self):
        minimum, maximum = 1, 1
        if self._peek() == ("symbol", "?"):
            self._next()
            minimum = 0
        elif self._peek()[0] == "number" and self._peek(1) == ("symbol", "*"):
            minimum = self._next()[1]
            self._next()
            maximum = self._next()[1]
        key = None
        if self._peek()[0] in ("string", "name") and self._peek(1) == ("symbol", ":"):
            key = self._next()[1]
            self._next()
        return (minimum, maximum, key, self._type())

    def _references(self):
        return {value for kind, value in self.tokens if kind == "name"}

    # --- overeni ---

    def valid(self, rule, value):
        """Odpovida hodnota pravidlu? rule je jmeno pravidla nebo text typu."""
        if rule in self.rules:
            return self._match(self.rules[rule], value)
        extra = Schema.__new__(Schema)
        extra.tokens, extra.position, extra.rules = _tokens(rule), 0, self.rules
        return self._match(extra._type(), value)

    def _match(self, node, value):
        kind = node[0]
        integer = isinstance(value, int) and not isinstance(value, bool)
        if kind == "literal":
            return type(value) is type(node[1]) and value == node[1]
        if kind == "range":
            return integer and node[1] <= value <= node[2]
        if kind == "choice":
            return any(self._match(choice, value) for choice in node[1])
        if kind == "name":
            name = node[1]
            if name in self.rules:
                return self._match(self.rules[name], value)
            return {"uint": integer and value >= 0, "bstr": isinstance(value, bytes),
                    "tstr": isinstance(value, str), "bool": isinstance(value, bool)}[name]
        if kind == "control":
            _, control, base, argument = node
            if not self._match(base, value):
                return False
            if control == ".le":
                return value <= argument[1]
            if control == ".size":
                size = len(value.encode("utf-8")) if isinstance(value, str) else len(value)
                return self._match(argument, size)
            if control == ".regexp":
                return re.fullmatch(argument[1], value) is not None
            try:
                return self._match(argument, apssh_cbor.decode(value))
            except apssh_cbor.CborError:
                return False
        if kind == "map":
            if not isinstance(value, dict):
                return False
            known = set()
            for minimum, _, key, item in node[1]:
                known.add(key)
                if key in value:
                    if not self._match(item, value[key]):
                        return False
                elif minimum > 0:
                    return False
            return set(value) <= known
        if kind == "array":
            if not isinstance(value, list):
                return False
            index = 0
            for minimum, maximum, _, item in node[1]:
                count = 0
                while count < maximum and index < len(value) and self._match(item, value[index]):
                    count += 1
                    index += 1
                if count < minimum:
                    return False
            return index == len(value)
        raise CddlError("neznamy uzel %s" % kind)
