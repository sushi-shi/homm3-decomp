"""Read Luau source into a syntax tree.

The passes of names.py look at every number of a rule, so they need to know
what a number is compared with, passed to or stored in. The analyzer does not
tell that, and an author has nothing but Python. This reads the language that
the rules are written in. The analyzer has the last word on what is valid.
"""
import re

TOKEN = re.compile(r"""
    (?P<space>[ \t\r\n]+)
  | (?P<comment>--\[(?P<c>=*)\[.*?\](?P=c)\]|--[^\n]*)
  | (?P<text>\[(?P<s>=*)\[.*?\](?P=s)\]|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')
  | (?P<number>0[xX][0-9a-fA-F_]+|0[bB][01_]+|(?:\d[\d_]*(?:\.(?!\.)[\d_]*)?|\.\d[\d_]*)(?:[eE][+-]?\d+)?)
  | (?P<name>[A-Za-z_]\w*)
  | (?P<sign>\.\.\.|\.\.=|//=|==|~=|<=|>=|\+=|-=|\*=|/=|%=|\^=|->|::|\.\.|//|[-+*/%^\#<>=(){}\[\];:,.?|&@`])
""", re.S | re.X)
KEYWORDS = {"and", "break", "do", "else", "elseif", "end", "false", "for", "function", "if", "in", "local", "nil",
            "not", "or", "repeat", "return", "then", "true", "until", "while"}
BINARY = {"or": (1, 1), "and": (2, 2), "<": (3, 3), ">": (3, 3), "<=": (3, 3), ">=": (3, 3), "~=": (3, 3), "==": (3, 3),
          "..": (5, 4), "+": (6, 6), "-": (6, 6), "*": (7, 7), "/": (7, 7), "//": (7, 7), "%": (7, 7), "^": (10, 9)}
UNARY = 8
COMPOUND = {"+=", "-=", "*=", "/=", "//=", "%=", "^=", "..="}


class Node:
    """A node of the tree. `kind` names it, `at` is the place of its token.
    Statements, names and fields have a `span`: their tokens from the first one
    up to the one behind the last."""
    span = None

    def __init__(self, kind, at, **parts):
        self.kind, self.at = kind, at
        self.__dict__.update(parts)

    def __repr__(self):
        return f"Node({self.__dict__})"


def scan(source):
    """The tokens: a kind, a text and an offset. Comments come apart."""
    tokens, comments, at = [], [], 0
    while at < len(source):
        found = TOKEN.match(source, at)
        if not found:
            raise SyntaxError(f"line {source.count(chr(10), 0, at) + 1}: unexpected {source[at]!r}")
        kind, text = found.lastgroup, found.group()
        kind = {"c": "comment", "s": "text"}.get(kind, kind)
        if text == "`":
            at = _template(source, at, tokens)
            continue
        if kind == "comment":
            comments.append((text, at))
        elif kind != "space":
            tokens.append(("word" if text in KEYWORDS and kind == "name" else kind, text, at))
        at = found.end()
    tokens.append(("end", "", at))
    return tokens, comments


def _template(source, at, tokens):
    """An interpolated string: its texts, and its expressions between them."""
    tokens.append(("sign", "`", at))
    at += 1
    start = at
    while source[at] != "`":
        if source[at] == "\\":
            at += 2
        elif source[at] == "{":
            tokens.append(("text", source[start:at], start))
            depth, end = 1, at + 1
            while depth:
                depth += {"{": 1, "}": -1}.get(source[end], 0)
                end += 1
            inner, _ = scan(source[at + 1:end - 1])
            tokens.append(("sign", "{", at))
            tokens.extend((k, t, at + 1 + o) for k, t, o in inner[:-1])
            tokens.append(("sign", "}", end - 1))
            at = start = end
        else:
            at += 1
    tokens.append(("text", source[start:at], start))
    tokens.append(("sign", "`", at))
    return at + 1


def number(text):
    text = text.replace("_", "").lower()
    if text.startswith(("0x", "0b")):
        return int(text, 0)
    return float(text) if "." in text or "e" in text else int(text)


class Parser:
    def __init__(self, source):
        self.tokens, self.comments = scan(source)
        self.source, self.i = source, 0
        self.types = []                              # the tokens that only declare

    # ------------------------------------------------------------- tokens

    @property
    def text(self):
        return self.tokens[self.i][1] if self.tokens[self.i][0] != "text" else None

    @property
    def kind(self):
        return self.tokens[self.i][0]

    @property
    def at(self):
        return self.tokens[self.i][2]

    def line(self, at=None):
        return self.source.count("\n", 0, self.at if at is None else at) + 1

    def ahead(self, n=1):
        kind, text, _ = self.tokens[min(self.i + n, len(self.tokens) - 1)]
        return text if kind != "text" else None

    def next(self):
        token = self.tokens[self.i]
        self.i += 1
        return token

    def take(self, text):
        if self.text == text:
            self.i += 1
            return True
        return False

    def want(self, text):
        if not self.take(text):
            raise SyntaxError(f"line {self.line()}: expected {text} before {self.tokens[self.i][1]!r}")

    def name(self):
        if self.kind != "name":
            raise SyntaxError(f"line {self.line()}: expected a name before {self.tokens[self.i][1]!r}")
        return self.next()[1]

    # --------------------------------------------------------- statements

    def chunk(self):
        body = self.block()
        if self.kind != "end":
            raise SyntaxError(f"line {self.line()}: unexpected {self.tokens[self.i][1]!r}")
        return body

    def block(self):
        out = []
        while self.kind != "end" and self.text not in ("end", "else", "elseif", "until"):
            if self.take(";"):
                continue
            first = self.i
            out.append(self.statement())
            out[-1].span = first, self.i
        return out

    def body(self):
        out = self.block()
        self.want("end")
        return out

    def statement(self):
        at, text, following = self.at, self.text, self.ahead()
        if self.kind == "word":
            if text == "do":
                self.next()
                return Node("do", at, body=self.body())
            if text == "while":
                self.next()
                test = self.expression()
                self.want("do")
                return Node("while", at, test=test, body=self.body())
            if text == "repeat":
                self.next()
                body = self.block()
                self.want("until")
                return Node("repeat", at, body=body, test=self.expression())
            if text == "if":
                return self.condition()
            if text == "for":
                return self.loop()
            if text == "function":
                self.next()
                target = Node("name", self.at, name=self.name())
                while self.text in (".", ":"):
                    method = self.next()[1] == ":"
                    target = Node("field", self.at, of=target, name=self.name(), method=method)
                return Node("function", at, target=target, value=self.function(at))
            if text == "local":
                self.next()
                if self.take("function"):
                    name = Node("name", self.at, name=self.name())
                    return Node("localFunction", at, target=name, value=self.function(at))
                names = [self.binding()]
                while self.take(","):
                    names.append(self.binding())
                values = self.expressions() if self.take("=") else []
                return Node("local", at, names=names, values=values)
            if text == "return":
                self.next()
                ends = self.kind == "end" or self.text in ("end", "else", "elseif", "until", ";")
                return Node("return", at, values=[] if ends else self.expressions())
            if text == "break":
                self.next()
                return Node("break", at)
        if text == "continue" and following not in ("=", ".", "[", "(", ",", ":"):
            self.next()
            return Node("continue", at)
        exported = text == "export" and following == "type"
        if exported or text == "type" and self.tokens[self.i + 1][0] == "name":
            self.i += 2 if exported else 1
            return self.alias(at, exported)
        target = self.primary()
        if self.text in ("=", ","):
            targets = [target]
            while self.take(","):
                targets.append(self.primary())
            self.want("=")
            return Node("assign", at, targets=targets, values=self.expressions())
        if self.text in COMPOUND:
            sign = self.next()[1]
            return Node("compound", at, target=target, sign=sign[:-1], value=self.expression())
        if target.kind != "call":
            raise SyntaxError(f"line {self.line(at)}: this expression does nothing")
        return Node("perform", at, call=target)

    def condition(self):
        at = self.at
        self.next()
        test = self.expression()
        self.want("then")
        body, other = self.block(), None
        if self.text == "elseif":
            other = [self.condition()]
        elif self.take("else"):
            other = self.body()
        else:
            self.want("end")
        return Node("if", at, test=test, body=body, other=other)

    def loop(self):
        at = self.next()[2]
        names = [self.binding()]
        if self.take("="):
            first = self.expression()
            self.want(",")
            last = self.expression()
            step = self.expression() if self.take(",") else None
            self.want("do")
            return Node("count", at, name=names[0], first=first, last=last, step=step, body=self.body())
        while self.take(","):
            names.append(self.binding())
        self.want("in")
        values = self.expressions()
        self.want("do")
        return Node("each", at, names=names, values=values, body=self.body())

    def binding(self):
        at, name = self.at, self.name()
        return Node("binding", at, name=name, type=self.declared(self.type) if self.text == ":" else None)

    def declared(self, read):
        """A sign and the type behind it."""
        first = self.i
        self.next()
        kind = read()
        self.types.append((first, self.i))
        return kind

    def alias(self, at, exported):
        name = self.name()
        generics = self.generics()
        self.want("=")
        return Node("alias", at, name=name, generics=generics, type=self.type(), exported=exported)

    def generics(self):
        names, first = [], self.i
        if self.take("<"):
            while not self.take(">"):
                names.append(self.name())
                self.take("...")
                if self.take("="):
                    self.type()
                self.take(",")
            self.types.append((first, self.i))
        return names

    def function(self, at):
        generics = self.generics()
        self.want("(")
        params, rest = [], False
        while not self.take(")"):
            if self.take("..."):
                rest = True
                if self.text == ":":
                    self.declared(self.type)
            else:
                params.append(self.binding())
            self.take(",")
        result = self.declared(self.results) if self.text == ":" else None
        return Node("lambda", at, generics=generics, params=params, rest=rest, result=result, body=self.body())

    # -------------------------------------------------------- expressions

    def expressions(self):
        out = [self.expression()]
        while self.take(","):
            out.append(self.expression())
        return out

    def expression(self, limit=0):
        at, text = self.at, self.text
        if text in ("not", "-", "#"):
            self.next()
            left = Node("unary", at, sign=text, of=self.expression(UNARY))
        else:
            left = self.simple()
            while self.text == "::":
                left = Node("cast", at, of=left, type=self.declared(self.type))
        while self.text in BINARY and BINARY[self.text][0] > limit:
            at, sign = self.at, self.next()[1]
            left = Node("binary", at, sign=sign, left=left, right=self.expression(BINARY[sign][1]))
        return left

    def simple(self):
        at, kind, text = self.at, self.kind, self.text
        if kind == "number":
            return Node("number", at, value=number(self.next()[1]))
        if kind == "text":
            return Node("text", at, value=self.next()[1][1:-1])
        if text == "`":
            self.next()
            parts = []
            while not self.take("`"):
                if self.take("{"):
                    parts.append(self.expression())
                    self.want("}")
                else:
                    self.next()
            return Node("template", at, parts=parts)
        if text in ("true", "false"):
            self.next()
            return Node("flag", at, value=text == "true")
        if text == "nil":
            self.next()
            return Node("nil", at)
        if text == "...":
            self.next()
            return Node("rest", at)
        if text == "{":
            return self.table()
        if text == "function":
            self.next()
            return self.function(at)
        if text == "if":
            return self.choice()
        return self.primary()

    def choice(self):
        """An `if` with a value. An `elseif` of it reads like one of its own."""
        at = self.next()[2]
        test = self.expression()
        self.want("then")
        then = self.expression()
        if self.text == "elseif":
            other = self.choice()
        else:
            self.want("else")
            other = self.expression()
        return Node("choice", at, test=test, then=then, other=other)

    def primary(self):
        at, first = self.at, self.i
        if self.take("("):
            left = Node("group", at, of=self.expression())
            self.want(")")
        else:
            left = Node("name", at, name=self.name())
        while True:
            at, left.span = self.at, (first, self.i)
            if self.take("."):
                left = Node("field", self.at, of=left, name=self.name(), method=False)
            elif self.take("["):
                left = Node("index", at, of=left, key=self.expression())
                self.want("]")
            elif self.text == ":":
                self.next()
                left = Node("field", self.at, of=left, name=self.name(), method=True)
                left = Node("call", at, of=left, args=self.arguments())
            elif self.text in ("(", "{") or self.kind == "text":
                left = Node("call", at, of=left, args=self.arguments())
            else:
                return left

    def arguments(self):
        if self.kind == "text":
            return [self.simple()]
        if self.text == "{":
            return [self.table()]
        self.want("(")
        args = [] if self.text == ")" else self.expressions()
        self.want(")")
        return args

    def table(self):
        at = self.next()[2]
        fields = []
        while not self.take("}"):
            here, first = self.at, self.i
            if self.take("["):
                key = self.expression()
                self.want("]")
                self.want("=")
                fields.append(Node("keyed", here, key=key, value=self.expression()))
            elif self.kind == "name" and self.ahead() == "=":
                name = self.name()
                self.next()
                fields.append(Node("named", here, name=name, value=self.expression()))
            else:
                fields.append(Node("listed", here, value=self.expression()))
            fields[-1].span = first, self.i
            if not self.take(","):
                self.take(";")
        return Node("table", at, fields=fields)

    # -------------------------------------------------------------- types

    def type(self):
        self.take("|")
        at, left = self.at, self.intersection()
        if self.text == "|":
            options = [left]
            while self.take("|"):
                options.append(self.intersection())
            return Node("union", at, options=options)
        return left

    def intersection(self):
        at = self.at
        self.take("&")
        left = self.optional()
        if self.text == "&":
            parts = [left]
            while self.take("&"):
                parts.append(self.optional())
            return Node("union", at, options=parts)
        return left

    def optional(self):
        left = self.plain()
        while self.take("?"):
            left = Node("optional", left.at, of=left)
        return left

    def results(self):
        """What a function returns: one type or some in parentheses."""
        if self.text == "(":
            start = self.i
            self.next()
            types = []
            while not self.take(")"):
                if self.take("..."):
                    self.type()
                else:
                    if self.kind == "name" and self.ahead() == ":":
                        self.i += 2
                    types.append(self.type())
                self.take(",")
            if self.text not in ("->", "?", "|", "&"):
                return types
            self.i = start
        elif self.take("..."):
            self.type()
            return []
        return [self.type()]

    def plain(self):
        at, text = self.at, self.text
        if self.kind == "text" or text in ("nil", "true", "false"):
            self.next()
            return Node("literal", at)
        if text == "{":
            return self.tableType()
        if text in ("(", "<"):
            generics = self.generics()
            self.want("(")
            params, rest = [], False
            while not self.take(")"):
                if self.take("..."):
                    self.type()
                    rest = True
                else:
                    if self.kind == "name" and self.ahead() == ":":
                        self.i += 2
                    params.append(self.type())
                self.take(",")
            if self.take("->"):
                return Node("functionType", at, generics=generics, params=params, result=self.results())
            if len(params) != 1 or rest:
                raise SyntaxError(f"line {self.line(at)}: expected ->")
            return params[0]
        if text == "typeof" and self.ahead() == "(":
            self.i += 2
            value = self.expression()
            self.want(")")
            return Node("typeof", at, of=value)
        module, name = None, self.name()
        if self.take("."):
            module, name = name, self.name()
        args = []
        if self.take("<"):
            while not self.take(">"):
                args.append(self.type())
                self.take(",")
        return Node("typeName", at, module=module, name=name, args=args)

    def tableType(self):
        at = self.next()[2]
        fields, key, item = {}, None, None
        while not self.take("}"):
            if self.text in ("read", "write") and self.ahead() not in (":", "}", ","):
                self.next()
            if self.kind == "name" and self.ahead() == ":":
                name = self.name()
                self.next()
                fields[name] = self.type()
            elif self.text == "[":
                self.next()
                if self.kind == "text":
                    name = self.next()[1][1:-1]
                    self.want("]")
                    self.want(":")
                    fields[name] = self.type()
                else:
                    key = self.type()
                    self.want("]")
                    self.want(":")
                    item = self.type()
            else:
                item = self.type()
            if not self.take(","):
                self.take(";")
        return Node("tableType", at, fields=fields, key=key, item=item)


def parse(source):
    """The statements of a file, and the parser for its comments and lines."""
    parser = Parser(source)
    return parser.chunk(), parser
