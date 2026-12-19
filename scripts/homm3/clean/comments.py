"""homm3.clean.comments - which comments the clean tree keeps.

Most comments in the matching tree record reconstruction evidence; some
explain the game. This module groups comments into units and classifies
each one by an explicit rule table.
"""
from __future__ import annotations

import re
from dataclasses import dataclass, field

from homm3.core.cpp_tokens import tokens


@dataclass
class Unit:
    """One comment as a reader sees it: a run of `//` lines, a block comment,
    or a trailing comment (with any aligned continuation lines)."""
    start: int                    # offset of the first comment token
    end: int                      # offset just past the last comment token
    kind: str                     # "run", "trailing", "block", "inline-block"
    raws: list[str]               # the comment tokens' texts
    column: int                   # column of the first comment token
    line: int                     # 1-based line of the first comment token
    before: str = ""              # code on the first line before the comment
    after: str = ""               # the next line holding code after the unit
    directive: bool = False       # sits on a preprocessor directive line

    @property
    def lines(self) -> list[str]:
        """The comment's text lines without comment markers."""
        out: list[str] = []
        for raw in self.raws:
            if raw.startswith("//"):
                out.append(raw[2:].lstrip("/").rstrip())
            else:
                body = raw[2:-2]
                for line in body.split("\n"):
                    line = line.strip()
                    if line.startswith("*") and not line.startswith("*/"):
                        line = line[1:]
                    out.append(line.rstrip())
        while out and not out[0].strip():
            out.pop(0)
        while out and not out[-1].strip():
            out.pop()
        return out

    @property
    def text(self) -> str:
        return " ".join(line.strip() for line in self.lines if line.strip())


def _line_bounds(text: str, offset: int) -> tuple[int, int]:
    start = text.rfind("\n", 0, offset) + 1
    end = text.find("\n", offset)
    return start, len(text) if end < 0 else end


def find_units(text: str) -> list[Unit]:
    """Group the comments of `text` into units, in order."""
    items = list(tokens(text))
    units: list[Unit] = []
    index = 0
    line_number = 1
    counted_to = 0

    def line_of(offset: int) -> int:
        nonlocal line_number, counted_to
        line_number += text.count("\n", counted_to, offset)
        counted_to = offset
        return line_number

    while index < len(items):
        token = items[index]
        if token.kind != "comment":
            index += 1
            continue
        line_start, line_end = _line_bounds(text, token.start)
        before = text[line_start:token.start]
        column = token.start - line_start
        own_line = before.strip() == ""
        directive = text[line_start:line_end].lstrip().startswith("#")
        raws = [token.text]
        end = token.end
        index += 1
        if token.text.startswith("/*"):
            tail = text[token.end:_line_bounds(text, token.end)[1]]
            kind = "block" if own_line and tail.strip() == "" else "inline-block"
            if not own_line and tail.strip() == "":
                kind = "trailing"
        else:
            kind = "run" if own_line else "trailing"
            # Absorb following own-line `//` comments on consecutive lines; a
            # trailing comment absorbs only lines aligned with it.
            while index + 1 < len(items):
                space, nxt = items[index], items[index + 1]
                if not (space.kind == "space" and space.text.count("\n") == 1
                        and nxt.kind == "comment" and nxt.text.startswith("//")):
                    break
                nxt_column = len(space.text) - space.text.index("\n") - 1
                if kind == "trailing" and nxt_column != column:
                    break
                if kind == "run" and text[_line_bounds(text, nxt.start)[0]:nxt.start].strip():
                    break
                raws.append(nxt.text)
                end = nxt.end
                index += 2
        after = ""
        scan = index
        while scan < len(items) and items[scan].kind in ("space", "comment"):
            scan += 1
        if scan < len(items):
            s, e = _line_bounds(text, items[scan].start)
            after = text[s:e].strip()
        units.append(Unit(token.start, end, kind, raws, column, line_of(token.start),
                          before.strip(), after, directive))
    return units


# --------------------------------------------------------------------------
# The rule table.
#
# EVIDENCE markers name what makes a piece of comment text matching
# evidence or process rather than an explanation of the game. A piece (a
# sentence, a clause or a short tag) that hits any of them is dropped, and
# the first hit is recorded as the reason. NEUTRAL patterns are blanked
# before the scan: ordinary uses of a word that is a marker elsewhere (an
# MFC device context is a "DC", a "Retail bug:" heading is a keep marker).
# --------------------------------------------------------------------------

def _rx(pattern: str, flags: int = 0) -> re.Pattern:
    return re.compile(pattern, flags)


_I = re.I

# (rule, pattern, flags). Several rows may share a rule name; the table is
# scanned in order and the first hit names the reason for a drop.
EVIDENCE_TABLE: tuple[tuple[str, str, int], ...] = (
    # Where the bytes live: code and data addresses, layout offsets.
    ("address", r"0x0*[0-9a-fA-F]{5,}\b|\b0x00[0-9a-fA-F]{6}\b", 0),
    ("offset", r"(?<![\w)\]])[+@-]\s?0x[0-9a-fA-F]+\b|\bsp\s*\+|\boffset\s+\+?0x|\bat 0x[0-9a-fA-F]+\b"
               r"|(?<![\w)\]])@\d+\b", 0),
    # Dreamcast source paths, line numbers and line ranges.
    ("dc-path", r"[A-Za-z]:\\\\?gamedcs|\bgamedcs\b", 0),
    ("source-line", r"\b\d{3,}\s?\.\.\s?\d{3,}\b|\b[\w-]+\.(?:cpp|h|c|hpp|obj)[:\s]\s?\d+\b"
                    r"|\b(?:lines?|DC_LOC)\s+\d+|\bDC\s?\d{2,}\b|\bline table\b|\bbreakpoint row\b",
     0),
    # The native builds as a source of proof.
    ("dreamcast", r"\bDreamcast\b|\bDC\b|\bdc\b|\bdc-[\w-]+|\bSH-?4\b|\bCodeView\b|\bNB1[01]\b"
                  r"|\bLF_[A-Z]+\b|\bfieldlist\b|\bcompgenx\b", 0),
    ("mac", r"\bMac\b|\bCodeWarrior\b|\bCW\b|\bPowerPC\b|\bPPC\b|\bPEF\b|\bTOC\b", 0),
    ("mac", r"\b(?:lwz|lwbrx|stwu?|rlwinm|slwi|srwi|subfic|subf|addi|mflr|mtctr|bctrl|blr)\b", 0),
    ("loki", r"\bLoki\b|\bh3maped\b|\bh3ccmped\b|\bg\+\+|\bHD\b", 0),
    ("retail", r"\bretail(?:'s)?\b|\bpinned\b", _I),
    # Compiler, linker and object code.
    ("compiler", r"\bVC[456]\b|\bMSVC\b|\bVisual C\+\+|\bclang\b|(?<!\w)/(?:O[12bgityxs]\w*"
                 r"|Od\b|Z[7i]|Gr|Gz|Gd|GX|OPT\b)|\bod:0x", 0),
    ("compiler", r"\bcode ?gen(?:eration)?\b|\bobject code\b|\bcompiler(?:-generated)?\b"
                 r"|\bcomp(?:iler)?gen\b|\boptimi[sz](?:er|ation|ed)\b|\bscheduling\b|\bspill",
     _I),
    ("build-variant", r"\b(?:Android|unoptimized|unoptimised|GOG)\b"
                      r"|\bSoD\b(?! (?:maps?|saves?|campaigns?|combination|format|expansion)\b)"
                      r"|\bComplete\b(?! (?:maps?|saves?|campaigns?|installation|format|edition)\b)"
                      r"|\b(?:AV|P)T[A-Z]\w*@@", 0),
    ("build-variant", r"\b(?:Retail-only|hd-crossbuild)\b", 0),
    ("linker", r"\bICF\b|\bCOMDAT\b|\bCRT\b|\bRTTI\b|\bVA instance\b|\b\w+\.obj\b", 0),
    ("linker", r"\bfunclets?\b|\bunwind|\bthunks?\b|\blinker\b|\blink[- ]?order\b"
               r"|\brelocations?\b|\brelocs?\b|\bfold(?:ed|s|ing)?\b|\.(?:rdata|data|bss|text)\b"
               r"|\bimport (?:table|thunk)\b|\bv(?:f)?table\b|\bvptr\b|\bdeleting destructor\b"
               r"|\bscalar deleting\b|\bdeleting wrapper\b"
               r"|\b(?:no|its own|a) (?:separate |standalone |distinct )?(?:body|bodies)\b", _I),
    ("inline", r"\binlin(?:e|ed|er|es|ing)\b|\bexpan(?:d|ds|ded|ding)\b"
               r"|\b(?:inline|macro|body) expansions?\b|\bout[- ]of[- ]line\b"
               r"|\bauto[_-]inline\b|\binline_depth\b", _I),
    ("register", r"\bE[ABCD]X\b|\bE[SD]I\b|\bE[BS]P\b|\be[abcd]x\b|\be[sd]i\b|\be[bs]p\b"
                 r"|\[(?:ebp|esp|ecx|eax)|\bin (?:al|cl|dl|bl|ax|cx|dx)\b", 0),
    ("register", r"`(?:mov|movsx|movzx|lea|cmp|test|jmp|j[a-z]{1,3}|call|push|pop|set[a-z]+"
                 r"|imul|idiv|cdq|sar|shl|shr|sub|add|xor|and|or|inc|dec|ret|fld|fstp|fild"
                 r"|rep|stos|neg|sbb|adc)\b|\bjump[- ]tables?\b|\bCFG\b|\bbasic blocks?\b"
                 r"|\b(?:shared |function |stack |common |copy |frame |constructor |zeroing )"
                 r"(?:epi|pro)logue\b|\b(?:epi|pro)logue(?:'s)? (?:bytes?|parameter|copies)\b"
                 r"|\bstack slots?\b|\binstructions?\b|\bopcodes?\b"
                 r"|\bthiscall\b|\bcdecl\b|\bstdcall\b|\bfastcall\b|\bret (?:0x[0-9a-fA-F]+|\d+)\b"
                 r"|\bABI\b|\bstack footprint\b"
                 r"|\b(?:in|into|from) (?:a|the) register\b", _I),
    # Scores and the matching process.
    # Leave percentages for morale, spell chances, damage and bonuses alone.
    # Matching notes often record a pair of results or a score in parentheses.
    ("score", r"\b(?:MAX|CUR|HIST)\b|\b\d+(?:\.\d+)?%?\s*->\s*\d+(?:\.\d+)?%?"
              r"|\b\d+\.\d+%?/\d+\.\d+%?|\([+-]?\d{2}\.\d+%\)"
              r"|\b(?:scores?|falls to|drops to|[A-Za-z]+[A-Z]\w*) \d{2}\.\d+%", 0),
    ("score", r"\bscor(?:e|es|ed|ing) (?:\d|of \d|at \d|drops?|rises?|moves?|falls?|flat|neutral)"
              r"|\b\d+(?:\.\d+)?%? scores?\b|\bscores? (?:it|them|this|that) (?:at|as)\b"
              r"|\bresidual\b|\b(?:two|one|single|three)[- ](?:statement|expression) (?:form|body)\b"
              r"|\bbyte[- ](?:exact|flat|identical|proven|read)\b"
              r"|\bexact(?:ly)? (?:match|body)|\bmatch(?:es|ed|ing)? (?:retail|exactly)\b"
              r"|\bmatching (?:tree|build|source)\b|\bsimilarity\b|\bscore-neutral\b", _I),
    ("process", r"\bFLAGGED\b|\bPROVEN\b|\bTODO\b|\bFIXME\b|\bXXX\b"
                r"|\bunnamed-domain-compare\b|\bgenab run\b|\bod-structure\.md\b", 0),
    # A match outcome: "Exact in both images", "keeps it exact", "is flat",
    # "lowers six functions", "reproduces all 83 bytes", a docs/ path.
    ("process", r"\bExact (?:in|with|for|as|on|at)\b|\bexact (?:in (?:both|the)|game|editor"
                r"|bod(?:y|ies)|functions?|match)\b"
                r"|\b(?:keeps?|leaves?|stays?|remains?|makes?|gives?|preserv\w*) (?:\w+ ){0,3}exact\b(?! [a-z])"
                r"|\b(?:is|are|was|were|stays?|stay|leaves? \w+|keeps? \w+) flat\b"
                r"|\bflat or (?:lower|worse|higher)\b|\b(?:lower|worse) or flat\b|[:;] flat\b"
                r"|\b(?:is|are|was|were) (?:lower|worse)\b|\blowers? (?:the (?:game|editor)|both"
                r"|\w+ functions?)\b|\bfalls? below\b"
                r"|\breproduc\w* (?:all |every )?(?:\d+ )?(?:\w+ )?bytes?\b"
                r"|\b\d+ bytes and \d+ blocks\b", 0),
    ("process", r"\bprob(?:e|es|ed|ing)\b|\bmeasured (?:at|form|alternatives?|variants?|\d)"
                r"|\bmeasures \d|\bwas measured\b|\bthe candidate\b|\blevers?\b"
                r"|\bbudget\b|\btuples?\b|\bC1's\b|\blane\b|\bcommit [0-9a-f]{7,}|\bhomm3 |\bobjdiff\b"
                r"|\bdelink|\b(?:source|symbol|address|body|paired|function|macro|another|this) claims?\b"
                r"|\bclaimed (?:extent|bod(?:y|ies)|functions?|addresses?)\b|\bclaim (?:block|owns|header)\b"
                r"|\banchor-[\w-]+|\border-map\b|\bcensus\b"
                r"|\bprov(?:e|es|ed|en|ing)\b|\bproof\b|\bevidenc(?:e|ed)\b|\bcorroborat"
                r"|\battest|\brecover(?:s|ed|y)?\b|\breconstruct|\bprovisional\b|\binvented\b"
                r"|\bspellings?\b|\bplaceholder names?\b(?!\s+(?:its|the|a|an|his|her|their)\b)"
                r"|\bhypothes[ie]s\b|\bregress"
                r"|\b20\d\d-\d\d-\d\d\b|\brole-derived\b|\bname is\b.*\bunknown\b"
                r"|\bnames? (?:are|is) (?:invented|provisional|ours|unknown)\b"
                r"|\bno (?:native )?(?:name|counterpart)\b|\bcounterparts?\b|\bxrefs?\b"
                r"|\bwhole-function\b|\bself-recursive\b|\bcaller[- ]identity\b"
                r"|\bsource[- ](?:order|shape|line|statement)s?\b|\bstatement shape\b"
                r"|\bcanonical\b|\bretain(?:s|ed)?\b|\bcompiland\b|\bcross-TU\b|\btranslation unit\b"
                r"|\baccess-only\b|\broster\b|\bpasted\b|\bnormali[sz]ation\b"
                r"|\bbyte-(?!sized|order|swap)[a-z]+\b|\blexical (?:block|scope)\b"
                r"|\bprocedure scope\b|\bours\b|\bour (?:name|names|spelling|source|body|form)\b"
                r"|\b(?:declaration|name|body|call|symbol|record|location)s? surviv"
                r"|\bsource location\b|\bdebug primitive\b|\blowered (?:bool|as|to|into)\b"
                r"|\blowering\b|\b(?:source|helper|function|call|inline) boundar(?:y|ies)\b"
                r"|\bartificial\b|\bsource-real\b|\bheader boundar(?:y|ies)\b"
                r"|\b(?:is|are|stays?|remains?) exact\b|\b(?:is|are) (?:worse|better)\b"
                r"|\bcosts? \d|\bnames? (?:are|is) placeholders?\b|\bstays? ordinal\b"
                r"|\bexact as written\b|\$S\d+|\$SG\d+"
                r"|\bprior role\b|\bformerly\b|\bpreviously named\b"
                r"|\bearlier (?:\w+ )?(?:placeholder|spelling|form|name|candidate|model)\b"
                r"|\bparameter's slot\b|\b(?:home|frame) slots?\b"
                r"|\b(?:project-)?inferred\b|\bnative-public\b|\bnamespace-qualified call\b"
                r"|\bthe project's\b|\bproject(?:-owned)? (?:names?|spellings?|boundary)\b"
                r"|\b(?:const-reference|const|by-value|recorded) interface\b"
                r"|\bbody shared\b|\bshares? (?:the|a|one|its) (?:empty |same )?body\b"
                r"|\b(?:\d+|[a-z]+)-byte (?:body|bodies|function|helper|thunk|stub|_\w+)\b"
                r"|\b(?:coordinate|final|scratch|callee-saved|saved) registers?\b", _I),
    # Native names: original spellings, mangled and decorated names.
    ("native-name", r"\bOriginal(?::| \?| (?:[A-Z]\w+::|nested \w+|publics?\b))", 0),
    ("native-name", r"\boriginal(?:'s)? (?:\w+ )?(?:names?|spellings?|sources?|DC|declarations?"
                    r"|headers?|files?|signatures?|types?)\b|\bnames? (?:is|are) not known\b"
                    r"|\boriginal (?:\w+ )?[A-Za-z]\w*(?:_|::)\w*"
                    r"|\bnative (?:evidence|helper|symbol|call|caller|name|reference|body|bodies"
                    r"|source)s?\b|\bmangl|\bdecorated\b|\bundecorated\b|\bsymbol names?\b", _I),
    ("native-name", r"\?\w+@\w*@@|@@[A-Z]\w*|(?<!\w)_N\b|@Z\b", 0),
    # The annotation macros themselves.
    ("annotation", r"\b(?:VA|VA_AT|VA_COMPGEN|VA_COMPGEN_AT|DC_ADDRESS|MAC_ADDRESS"
                   r"|MAC_COMPGEN_ADDRESS|DATA_COMPGEN|DATA_COMPGEN_GUARD|MAC_ABSTRACTION_FROM"
                   r"|HOMM3_RELEASE_VERIFY|INLINE_GATE|HOMM3_ENUM_CAST_REVISION_BOUNDARY|DC_LOC|OD_ADDRESS)\b"
                   r"|\bDATA\(|\bSIZE\(|@carcass", 0),
)
EVIDENCE: tuple[tuple[str, re.Pattern], ...] = tuple(
    (name, re.compile(pattern, flags)) for name, pattern, flags in EVIDENCE_TABLE)

NEUTRAL: tuple[tuple[str, re.Pattern], ...] = (
    # The keep heading for a reproduced original defect.
    ("retail-bug heading", _rx(r"\bRetail (?:bug|quirk)\b:?")),
    # Gameplay uses of words that also describe compiler decisions.
    ("game budget", _rx(r"(?i)\b(?:resource|movement|treasure|gold|time|point) budget\b"
                        r"|\b(?:can|must) budget for\b")),
    # An MFC/GDI device context, in the editors' drawing code.
    ("device context", _rx(
        r"\b(?:memory|client|window|screen|compatible|device|paint|printer|back-buffer)\s+DCs?\b"
        r"|\ba DC's\b|\b(?:to|into|from|onto) the DC\b(?!'s (?:name|line))")),
)

# A piece opening with a connective continues the evidence before it; one
# opening with a pronoun does when it is short (a long one usually goes on to
# explain its subject). Both are dropped only after a dropped piece.
# Instructions to the matcher are always dropped.
CONNECTIVE = _rx(r"(?i)^(?:Both|Then|Later|Here|So|Thus|Hence|Otherwise|Neither|Either"
                 r"|The same|Same|Also|And|But|Earlier|Instead|Likewise|Similarly|Again"
                 r"|Elsewhere|Which|Whereas|Nothing else)\b")
PRONOUN = _rx(r"(?i)^(?:It|Its|It's|This|That|These|Those|They|Their|Them|Each|All|None"
              r"|Only|Where|Above|Below|There)\b")
PRONOUN_WORDS = 6
INSTRUCTION = _rx(r"(?i)^(?:Keep|Do not|Don't|Preserve|Restore|Retain|Leave|See|Compare|Try"
                  r"|Avoid|Match|Prefer|Recover|Treat)\b.*\b(?:candidate|canonical|matching"
                  r"|source|helper|recovered|inliner|optimizer|compiler|builds?|version"
                  r"|original|assembler|codegen|retail|body|\.obj)\b")

# Whole-unit keep rules.
LICENCE = _rx(r"\bcopyright\b|\blicen[cs]e[ds]?\b|\(c\)\s*\d{4}|\ball rights reserved\b", re.I)
NAMESPACE_CLOSER = _rx(r"^(?:end(?: of)? )?(?:anonymous |unnamed )?namespace(?: [\w:]+)?\.?$",
                       re.I)
FALL_THROUGH = _rx(r"^(?:intentional(?:ly)?|deliberate(?:ly)?)?\s*(?:fall(?:s|ing)?[- ]?"
                   r"thr(?:ough|u)|no break|FALLTHROUGH)\b[\s:,.-]*", re.I)
RETAIL_BUG = _rx(r"\bRetail bug\b")
# A lever note runs from its marker to the end of its paragraph.
LEVER = _rx(r"\bFLAGGED FOR CLEANUP\b")
EVIDENCE_PARAGRAPH = _rx(r"Evidence:")
# The decompilation records the build and address supporting each dead
# code note. The standalone tree describes only the code a reader sees.
DEAD_IN_RETAIL = _rx(r"\bDead in retail \(([^()]*)\):")
_DEAD_LEAD = _rx(DEAD_IN_RETAIL.pattern + r"(\s*)(\S*)")
SOD_REPLACED = _rx(r"\bSoD 3\.1 \(replaced in Complete\):")
KEEP_HEADING = _rx(r"\bRetail bug\b|\bDead in retail \([^()]*\):")
HEADING_TEXT = _rx(r"\bRetail (?:bug|quirk)\b:?|\bDead in retail \([^()]*\):")
_NO_BREAK = "\x04"


def normalize_headings(lines: list[str]) -> list[str]:
    """Remove superseded version notes and leave the reason for unused code."""
    result = []
    history = False
    for line in lines:
        if not line.strip() or KEEP_HEADING.search(line):
            history = False
        start = SOD_REPLACED.search(line)
        if start:
            if line[:start.start()].strip():
                result.append(line[:start.start()].rstrip())
            history = True
        elif not history:
            result.append(line)

    def brief(match: re.Match) -> str:
        reason = re.split("[;,]", match[1], maxsplit=1)[0].strip().lower()
        if reason not in ("never called", "never read", "never used", "never reached",
                          "redundant", "debug build only"):
            reason = "unused"
        return {"never read": "Never read.", "never called": "Never called.",
                "never reached": "Unreachable.", "redundant": "Redundant.",
                "debug build only": "Debug only."}.get(reason, "Unused.")

    joined = "\n".join(result)
    if not DEAD_IN_RETAIL.search(joined):
        return result

    def replace(match: re.Match) -> str:
        # Keep the indentation in the prose and any diagrams below it.
        label = brief(match)
        return label + match[2] + _capitalize(match[3])

    return _DEAD_LEAD.sub(replace, joined).split("\n")


GUARD_CLOSER = _rx(r"^!?\s*(?:defined\s*\(?\s*)?[A-Za-z_]\w*\s*\)?$")
DIRECTIVE_CLOSER = _rx(r"^\s*#\s*(?:endif|else|elif)\b")
SEPARATOR = _rx(r"^[-=*/#~_+]{4,}$")

# A comment trailing a line that holds only an annotation macro.
ANNOTATION_LINE = _rx(r"^(?:VA|VA_AT|VA_COMPGEN|VA_COMPGEN_AT|DC_ADDRESS|MAC_ADDRESS"
                      r"|MAC_COMPGEN_ADDRESS|DATA_COMPGEN_GUARD|SIZE|DC_LOC|OD_ADDRESS)\s*\(.*\)\s*;?\s*$")

# Layout tags: a struct member's offset, a virtual function's slot.
OFFSET_TAG = _rx(r"^(?:\+\s?0x[0-9a-fA-F]+|\+\d+|slots? \d+(?:\s*(?:and|,|/)\s*\d+)*)"
                 r"(?:\s*(?:\.\.|-|to)\s*\+?\s?0x[0-9a-fA-F]+)?(?:\s*[,:;\-]\s*|\s+|$)")

# On a member's line a bare small hex number is its offset too.
TRAILING_OFFSET_TAG = _rx(r"^0x[0-9a-fA-F]{1,4}(?:\s*(?:\.\.|-)\s*0x[0-9a-fA-F]+)?"
                          r"(?=\s*(?:[,:;(\-]|$))(?:\s*[,:;\-]\s*|\s+|$)")

TAG_WORDS = 5          # a piece of at most this many words is a tag


# --------------------------------------------------------------------------
# Splitting text into pieces
# --------------------------------------------------------------------------

_ABBREVIATION = _rx(r"(?:\be\.g|\bi\.e|\betc|\bvs|\bcf|\bapprox|\bNo|\bSt|\bMr|\bDr|\b[A-Z])\.$")
_SENTENCE_END = _rx(r"(?<=[.!?])[\"')\]]*\s+(?=[A-Z0-9\"'`(\[*+])"
                    r"|(?<=[0-9a-fA-F]\.)\s+(?=[a-z_]\w*)"
                    r"|(?<=\.cpp:\d)\s+(?=[A-Z])|(?<=\.cpp:\d\d)\s+(?=[A-Z])"
                    r"|(?<=\.cpp:\d{3})\s+(?=[A-Z])|(?<=\.cpp:\d{4})\s+(?=[A-Z])"
                    r"|(?<=\.cpp:\d{5})\s+(?=[A-Z])|(?<=\.h:\d)\s+(?=[A-Z])"
                    r"|(?<=\.h:\d\d)\s+(?=[A-Z])|(?<=\.h:\d{3})\s+(?=[A-Z])"
                    r"|(?<=\.h:\d{4})\s+(?=[A-Z])")
_CLAUSE_SEP = _rx(r";\s+|\s+--?\s+|\s+—\s+")


def _protect(text: str) -> tuple[str, list[str]]:
    """Hide backtick code spans and quoted strings from the splitters."""
    saved: list[str] = []

    def keep(match: re.Match) -> str:
        saved.append(match.group())
        return f"\x00{len(saved) - 1}\x00"
    return re.sub(r"`[^`]*`|\"[^\"\n]*\"", keep, text), saved


def _restore(text: str, saved: list[str]) -> str:
    return re.sub(r"\x00(\d+)\x00", lambda m: saved[int(m.group(1))], text)


def _depth_split(text: str, pattern: re.Pattern) -> list[str]:
    """Split `text` at `pattern` outside parentheses and brackets, keeping
    each separator at the end of the part before it."""
    parts, depth, start, at = [], 0, 0, 0
    while at < len(text):
        ch = text[at]
        if ch in "([":
            depth += 1
        elif ch in ")]":
            depth = max(0, depth - 1)
        elif depth == 0:
            match = pattern.match(text, at)
            if match and match.end() > at:
                parts.append(text[start:match.end()])
                start = at = match.end()
                continue
        at += 1
    parts.append(text[start:])
    return [p for p in parts if p]


def sentences(text: str) -> list[str]:
    protected, saved = _protect(text)
    parts = _depth_split(protected, _SENTENCE_END)
    merged: list[str] = []
    for part in parts:
        if merged and _ABBREVIATION.search(merged[-1].rstrip()):
            merged[-1] += part
        else:
            merged.append(part)
    return [_restore(p, saved) for p in merged]


def clauses(sentence: str) -> list[str]:
    protected, saved = _protect(sentence)
    return [_restore(p, saved) for p in _depth_split(protected, _CLAUSE_SEP)]


# --------------------------------------------------------------------------
# Classifying a piece of text
# --------------------------------------------------------------------------

def evidence(text: str) -> str | None:
    """The name of the first evidence marker in `text`, or None."""
    for _name, pattern in NEUTRAL:
        text = pattern.sub(" ", text)
    for name, pattern in EVIDENCE:
        if pattern.search(text):
            return name
    return None


# An evidence word used as an adjective inside an explanation ("the retail
# artslots.txt table", "before the retained TeleportTo call"): the word is
# deleted from the kept text, unless the noun it qualifies is about code.
EVIDENCE_ADJECTIVE = _rx(
    r"(?<!Dead )\b((?:the|The|a|A|an|An|its|Its|their|this|This|that|by|in|of|for|from|on|with|to"
    r"|[Oo]ne|[Tt]wo|[Tt]hree|[Ff]our|[Ff]ive|[Ss]ix|[Ss]even|[Ee]ight|[Nn]ine|[Tt]en|\d+"
    r"|\w+'s|\w+s') )"
    r"(retail|retained|recovered|canonical|provisional|native|restored|reconstructed) "
    r"(?!(?:through|to|from|in|on|at|of|and|or|is|are|was|were|by|with|body|bodies|code|callers?|switch|image|bytes|build|object|function|compares?"
    r"|order|layout|symbols?|binary|executable|copy|arms?|path|expansions?|calls?|frame"
    r"|loop|sequence|form|shape|instructions?|registers?|evidence|names?|line|lines"
    r"|counterparts?|spelling|helper|helpers|version|port|corpus|roster|table entry)\b)")

ADDRESS_PHRASE = _rx(r"\s*\b(?:at|from|in)\s+(?:retail\s+|\.(?:rdata|data|bss)\s+)?"
                     r"0x[0-9a-fA-F]{5,}\b(?:\s*(?:\.\.|/|and)\s*0x[0-9a-fA-F]{5,}\b)*")

_TAIL_WORD = _rx(r"^(?:as|like|unlike|per|via|see|cf\.?|matching|which|where|from|at|in|on|by"
                 r"|with|through|after|before|for|according|named|called|following|just as"
                 r"|so|but|while|whereas|not|and)\b", re.I)
_HEAD_WORD = _rx(r"^(?:as|like|unlike|per|in|on|at|from|by|with|for|after|before|according to"
                 r"|following|since|because|when|where|while)\b", re.I)


# A pointer into the matching tree's docs/, which the clean tree does not
# carry: "(docs/vc6/regalloc.md, "x87 rounding temporaries")", "Diagrams:
# docs/reference/rmg-terrain-shapes.md".
DOCS_PHRASE = _rx(r"\s*\((?:see )?docs/[^()]*\)|\s*\b(?:[Ss]ee |[A-Z][a-z]+: )?docs/[\w./-]*\w"
                  r"(?:, \"[^\"]*\")?")


def _prune(clause: str) -> tuple[str, list[tuple[str, str]]]:
    """Remove evidence parentheticals and a leading or trailing evidence
    phrase from a clause. Returns the remainder and what was removed."""
    removed: list[tuple[str, str]] = []
    for match in DOCS_PHRASE.finditer(clause):
        removed.append((match.group().strip(), "docs path"))
    clause = DOCS_PHRASE.sub("", clause)
    # An address phrase: "the four feature masks at 0x699240".
    for match in ADDRESS_PHRASE.finditer(clause):
        removed.append((match.group().strip(), "address"))
    clause = ADDRESS_PHRASE.sub("", clause)
    for match in EVIDENCE_ADJECTIVE.finditer(clause):
        removed.append((match.group(2), "evidence adjective"))
    clause = EVIDENCE_ADJECTIVE.sub(r"\1", clause)
    trailing = re.search(r"(?:;\s+|\s+--?\s+|\s+\u2014\s+)$", clause)
    separator = trailing.group() if trailing else ""
    if separator:
        clause = clause[:trailing.start()]
    protected, saved = _protect(clause)

    def paren(match: re.Match) -> str:
        rule = evidence(_restore(match.group(), saved))
        if rule:
            removed.append((_restore(match.group().strip(), saved), rule))
            return ""
        return match.group()
    previous = None
    while previous != protected:
        previous = protected
        protected = re.sub(r"\s*\([^()]*\)|\s*\[[^\[\]]*\]", paren, protected)
    # A leading offset tag: "+0x60, the boat animation's current frame."
    lead = re.match(r"\s*[+@]\s?0x[0-9a-fA-F]+(?:\s*(?:\.\.|-)\s*\+?0x[0-9a-fA-F]+)?[,:]\s+",
                    protected)
    if lead and len(protected[lead.end():].split()) >= 2:
        removed.append((lead.group().strip().rstrip(",:"), "offset"))
        protected = _capitalize(protected[lead.end():])
    # A leading evidence label: "Inlined into every CreateWin: push the widget ..."
    colon = _depth_split(protected, _rx(r":\s+"))
    if len(colon) > 1:
        head, rest = _restore(colon[0], saved), _restore("".join(colon[1:]), saved)
        if (evidence(head) in LABEL_RULES and len(head.split()) <= 4
                and not evidence(rest) and len(rest.split()) >= 4
                and re.match(r"\s*[a-z]+\b(?![_(:])", rest)):
            removed.append((head.strip().rstrip(":"), evidence(head)))
            return _finish(_capitalize(rest.lstrip()) + separator, removed)
        # An explanation whose colon introduces the evidence for it: "The
        # eighteen combat hero animations, indexed [townType][sex]: DC's ..."
        if not evidence(head) and evidence(rest) and _words(head) >= 5 \
                and not KEEP_HEADING.search(head):
            removed.append((rest.strip(), evidence(rest)))
            end = re.search(r"[.!?]\s*$", rest)
            return _finish(head.rstrip().rstrip(":") + (end.group().strip() if end else "")
                           + separator, removed)
    segments = _depth_split(protected, _rx(r",\s+"))
    if len(segments) > 1:
        texts = [_restore(s, saved) for s in segments]
        # A trailing phrase: the head explains, the tail cites evidence.
        for i in range(1, len(texts)):
            head, tail = "".join(texts[:i]), "".join(texts[i:])
            if (not evidence(head) and evidence(tail) and _TAIL_WORD.match(texts[i])
                    and len(head.split()) >= 4):
                removed.append((tail.strip(), evidence(tail)))
                end = re.search(r"[.!?:]\s*$", tail)
                return _finish(head.rstrip().rstrip(",") + (end.group().strip() if end else "")
                               + separator, removed)
        # A leading phrase: "In DC, ..." / "Per Mac 0x..., ...".
        head, rest = texts[0], "".join(texts[1:])
        if evidence(head) and not evidence(rest) and _HEAD_WORD.match(head) \
                and len(rest.split()) >= 4:
            removed.append((head.strip().rstrip(","), evidence(head)))
            return _finish(_capitalize(rest.lstrip()) + separator, removed)
    return _finish(_restore(protected, saved) + separator, removed)


def _finish(text: str, removed: list[tuple[str, str]]) -> tuple[str, list[tuple[str, str]]]:
    text = re.sub(r"\s+([,;:!?]|\.(?!\.))(?=\s|$)", r"\1", text) if removed else text
    return text, removed


# --------------------------------------------------------------------------
# Decisions
# --------------------------------------------------------------------------

@dataclass
class Piece:
    text: str
    keep: bool
    rule: str


@dataclass
class Decision:
    action: str                    # "keep" (verbatim), "rewrite" or "drop"
    category: str                  # the deciding rule, for --comments
    paragraphs: list[list[str]] = field(default_factory=list)   # rewrite: text lines
    verbatim: list[bool] = field(default_factory=list)          # paragraph kept as written
    pieces: list[Piece] = field(default_factory=list)
    wrap: list[list[bool]] = field(default_factory=list)   # rewrite: line needs wrapping

    @property
    def text(self) -> str:
        return " ".join(" ".join(p) for p in self.paragraphs)


def _structured(lines: list[str]) -> bool:
    """A list, table or code paragraph: classified line by line, never rewrapped."""
    if any(re.match(r"\s*(?:[-*•]\s|\d+[.)]\s|[A-Za-z]\)\s)", line) for line in lines):
        return True
    return sum(1 for line in lines if re.search(r"\S {3,}\S", line.strip())) >= 2


def _sentence_results(text: str, pieces: list[Piece], state: dict,
                      force_bug: bool = False) -> list[tuple[str | None, bool, int, int]]:
    """Classify a prose text sentence by sentence: for each sentence, its
    kept text (None when dropped), whether it is kept unchanged and the
    range of its pieces. Appends a Piece per clause and per pruned phrase."""
    results: list[tuple[str | None, bool, int, int]] = []
    for sentence in sentences(text):
        kept_clauses: list[str] = []
        parts = clauses(sentence)
        sentence_start = len(pieces)
        first_dropped = False
        head_dropped = False
        for c_index, clause in enumerate(parts):
            pruned, removed = _prune(clause)
            for piece_text, rule in removed:
                pieces.append(Piece(piece_text, False, rule))
            body = pruned.strip()
            if not body:
                continue
            # A parenthesized match score qualifies the whole observation.
            # Keeping its claim after pruning the score loses that context.
            rule = ("score" if any(reason == "score" for _, reason in removed)
                    else evidence(body))
            if force_bug and KEEP_HEADING.search(body):
                rule = None
            if rule is None and INSTRUCTION.match(body):
                rule = "instruction"
            if rule is None and first_dropped:
                rule = "continues evidence"          # the rest of a sentence about evidence
            if rule is None and state.get("dropped") and (
                    CONNECTIVE.match(body)
                    or (PRONOUN.match(body) and (len(body.split()) <= PRONOUN_WORDS
                                                 or c_index > 0))):
                rule = "continues evidence"
            if rule is not None:
                pieces.append(Piece(body, False, rule))
                state["dropped"] = True
                # A sentence opening with evidence goes on about it, unless
                # the opening was a bare location (an address, a path).
                if c_index == 0:
                    head_dropped = True
                    if _words(body) >= 2 or rule not in LOCATION_RULES | {"offset"}:
                        first_dropped = True
                continue
            words = len(re.findall(r"\w+", body))
            pieces.append(Piece(body, True, "tag" if words <= TAG_WORDS else "explanation"))
            state["dropped"] = False
            kept_clauses.append(pruned if kept_clauses else pruned.lstrip())
        if not kept_clauses:
            results.append((None, False, sentence_start, len(pieces)))
            continue
        joined = "".join(kept_clauses).strip()
        unchanged = all(p.keep for p in pieces[sentence_start:])
        if unchanged:
            results.append((sentence.strip(), True, sentence_start, len(pieces)))
            continue
        if _words(joined) < 3:
            # A stub: a file name or a label whose sentence was all evidence.
            for piece in pieces[sentence_start:]:
                if piece.keep:
                    piece.keep, piece.rule = False, "stub"
            results.append((None, False, sentence_start, len(pieces)))
            continue
        if head_dropped:
            joined = _capitalize(joined)
        joined = re.sub(r"[;,:\-\u2014\s]+$", "", joined)
        if re.search(r"[.!?][\"')`]*$", sentence.rstrip()) \
                and not re.search(r"[.!?][\"')`]*$", joined):
            joined += "."
        results.append((joined, False, sentence_start, len(pieces)))
    return results


def _words(text: str) -> int:
    """Prose words: letters, not hex numbers or paths."""
    return len(re.findall(r"(?<![\\/.:\w])(?!0x)[A-Za-z][a-z']+\b(?![\\/:.]\w)", text))


def _capitalize(text: str) -> str:
    """Capitalize a sentence that lost its head, unless it opens with an
    identifier."""
    first = re.match(r"\S+", text)
    if first and re.fullmatch(r"[a-z]+[,;:]?", first.group()):
        return text[:1].upper() + text[1:]
    return text


def _classify_prose(text: str, pieces: list[Piece]) -> str:
    """The kept part of a short prose text (a tag remainder)."""
    return " ".join(r[0] for r in _sentence_results(text, pieces, {}) if r[0])


# Drop rules that only locate a comment (a Dreamcast path, an original name
# with its line); a dense unit's lead may follow them.
LOCATION_RULES = frozenset(("dc-path", "source-line", "native-name", "address", "offset",
                            "offset tag"))
# Evidence a short label before a colon may carry ("Inlined into every
# CreateWin: push the widget ..."); the explanation after it is kept.
LABEL_RULES = frozenset(("inline", "address", "dreamcast", "mac", "loki", "retail", "native-name",
                         "offset", "source-line", "dc-path", "register"))


_BULLET = _rx(r"\s*(?:[-*\u2022]\s|\d+[.)]\s|[A-Za-z]\)\s)")


def _indent(line: str) -> int:
    return len(line) - len(line.lstrip())


def _items(paragraph: list[str]) -> list[tuple[str, list[str]]]:
    """A paragraph's items: ("prose", lines) at the paragraph's own indent,
    ("bullet", lines) for a list item and its deeper continuation lines,
    and ("row", lines) for an indented table or code line and its deeper
    continuations."""
    base = min(_indent(line) for line in paragraph)
    items: list[tuple[str, list[str]]] = []
    for line in paragraph:
        indent = _indent(line)
        if _BULLET.match(line):
            items.append(("bullet", [line]))
        elif items and items[-1][0] != "prose" and indent > _indent(items[-1][1][0]):
            items[-1][1].append(line)
        elif indent > base or _table_line(line):
            items.append(("row", [line]))
        elif items and items[-1][0] == "prose" and not HEADING_TEXT.match(line.strip()):
            items[-1][1].append(line)
        else:
            items.append(("prose", [line]))
    return items


def _table_line(line: str) -> bool:
    return bool(re.search(r"\S {3,}\S", line.strip()))


# Column labels in a memory or save-file diagram describe the data. A
# single layout tag, absolute address or source citation is still evidence.
_BYTE_COLUMN = _rx(r"(?<!\S)\+0x[0-9a-fA-F]{1,5}\b")
_BYTE_RANGE = _rx(r"^\s*\d+\.\.\d+(?=\s{2,})", re.M)


def _layout_diagram(lines: list[str]) -> bool:
    if len(lines) < 2:
        return False
    text = "\n".join(lines)
    if text.count("|") >= 2 and re.search(r"\+-{2,}\+", text):
        # Boxed ranges can be widget IDs, inventory slots or map coordinates.
        text = re.sub(r"\b\d+\.\.\d+\b", " ", text)
        text = re.sub(r"\+-{2,}\+", " ", text)
        return evidence(_BYTE_COLUMN.sub(" ", text)) is None
    text, columns = _BYTE_COLUMN.subn(" ", text)
    text, ranges = _BYTE_RANGE.subn(" ", text)
    if ranges < 2 and (columns < 2 or not any(_table_line(line) for line in lines)):
        return False
    return evidence(text) is None


def _paragraphs(lines: list[str]) -> list[list[str]]:
    paragraphs: list[list[str]] = [[]]
    for line in lines:
        if line.strip():
            paragraphs[-1].append(line)
        elif paragraphs[-1]:
            paragraphs.append([])
    return [p for p in paragraphs if p]


def classify(unit: Unit, keep_offsets: bool = False) -> Decision:
    """Decide what the clean tree keeps of one comment unit."""
    lines = normalize_headings(unit.lines)
    normalized = lines != unit.lines
    text = " ".join(line.strip() for line in lines if line.strip())
    if not text:
        if SOD_REPLACED.search(unit.text):
            return Decision("drop", "superseded version")
        return Decision("drop", "empty")
    if unit.kind == "trailing" and ANNOTATION_LINE.match(unit.before):
        return Decision("drop", "annotation trailer", pieces=[Piece(text, False, "annotation")])
    if unit.directive and unit.kind != "trailing":
        return Decision("drop", "inside a directive", pieces=[Piece(text, False, "directive")])
    if any(raw.startswith("//") and "\\\n" in raw for raw in unit.raws):
        return Decision("drop", "continued line comment",
                        pieces=[Piece(text, False, "line continuation")])
    if LICENCE.search(text):
        return Decision("keep", "licence", pieces=[Piece(text, True, "licence")])
    if NAMESPACE_CLOSER.match(text):
        return Decision("keep", "namespace closer", pieces=[Piece(text, True, "namespace")])
    if DIRECTIVE_CLOSER.match(unit.before) and GUARD_CLOSER.match(text):
        return Decision("keep", "directive closer", pieces=[Piece(text, True, "closer")])
    if SEPARATOR.match(text):
        return Decision("keep", "separator", pieces=[Piece(text, True, "separator")])

    pieces: list[Piece] = []
    fall = FALL_THROUGH.match(text)
    if fall:
        rest = _classify_prose(text[fall.end():], pieces) if text[fall.end():].strip() else ""
        line = "fall through" + (": " + rest[:1].lower() + rest[1:] if rest else "")
        pieces.insert(0, Piece(text[:fall.end()].strip(), True, "fall through"))
        if line == text:
            return Decision("keep", "fall through", pieces=pieces)
        return Decision("rewrite", "fall through", [[line]], [False], pieces)

    prefix = ""
    offset = OFFSET_TAG.match(text) if unit.kind == "trailing" or len(lines) == 1 else None
    if offset is None and unit.kind == "trailing":
        offset = TRAILING_OFFSET_TAG.match(text)
    if offset and not KEEP_HEADING.search(text):
        tag = offset.group().strip().rstrip(",:;").strip()
        pieces.append(Piece(tag, keep_offsets, "offset tag"))
        rest = text[offset.end():].strip()
        if not rest:
            return Decision("keep" if keep_offsets else "drop", "offset tag", pieces=pieces)
        kept = _classify_prose(rest, pieces)
        if keep_offsets:
            prefix = tag
        if not kept:
            if keep_offsets:
                return Decision("rewrite", "offset tag", [[tag]], [False], pieces)
            return Decision("drop", "offset tag", pieces=pieces)
        line = f"{prefix}{': ' if prefix else ''}{kept}" if prefix else kept
        if line == text:
            return Decision("keep", "offset tag", pieces=pieces)
        return Decision("rewrite", "mixed", [[line]], [False], pieces)

    retail_bug = bool(RETAIL_BUG.search(text))
    heading = bool(KEEP_HEADING.search(text))
    state: dict = {}
    # Per paragraph: (original lines, structured, [(kept text, unchanged, pieces range)])
    entries: list[tuple[int, str | None, bool, int, int]] = []
    paragraphs = _paragraphs(lines)
    # A lever note (`FLAGGED FOR CLEANUP ...`) records how a match was made:
    # its paragraph is dropped from the marker on (a heading line ends it).
    for index, paragraph in enumerate(paragraphs):
        for at, line in enumerate(paragraph):
            lever = LEVER.search(line)
            if lever is None:
                continue
            end = at + 1
            while end < len(paragraph) and not HEADING_TEXT.match(paragraph[end].strip()):
                end += 1
            cut = " ".join(l.strip() for l in [line[lever.start():]] + paragraph[at + 1:end])
            pieces_lever = Piece(cut, False, "lever")
            head = line[:lever.start()].rstrip()
            paragraphs[index] = paragraph[:at] + ([head] if head.strip() else []) \
                + paragraph[end:]
            normalized = True
            pieces.append(pieces_lever)
            break
    # A paragraph opened with `Evidence:` is the matcher's, whole.
    for index, paragraph in enumerate(paragraphs):
        if paragraph and EVIDENCE_PARAGRAPH.match(paragraph[0].strip()):
            pieces.append(Piece(" ".join(l.strip() for l in paragraph), False,
                                "evidence paragraph"))
            paragraphs[index] = []
            normalized = True
    paragraphs = [p for p in paragraphs if p]
    for index, paragraph in enumerate(paragraphs):
        if _layout_diagram(paragraph):
            start = len(pieces)
            diagram = "\n".join(paragraph)
            pieces.append(Piece(diagram, True, "layout diagram"))
            entries.append((index, diagram, True, start, len(pieces), "row", paragraph))
            continue
        for kind, item in _items(paragraph):
            joined = " ".join(line.strip() for line in item)
            if kind == "prose":
                for kept, unchanged, start, stop in _sentence_results(joined, pieces, state,
                                                                      heading):
                    entries.append((index, kept, unchanged, start, stop, kind, item))
                continue
            start = len(pieces)
            bullet = _BULLET.match(item[0])
            prefix = bullet.group() if bullet else re.match(r"\s*", item[0]).group()
            results = _sentence_results(joined[len(prefix.strip()):].strip(), pieces, state,
                                        heading)
            kept = " ".join(r[0] for r in results if r[0])
            unchanged = all(r[1] for r in results)
            if kind == "row" and (not unchanged or (_words(joined) == 0
                                                   and re.search(r"[0-9a-fA-F]{6}", joined))):
                kept = ""                    # a table row is kept whole or not at all; a
                if unchanged:                # row of bare hex is an address dump
                    for piece in pieces[start:]:
                        piece.keep, piece.rule = False, "address"
            entries.append((index, kept or None, unchanged, start, len(pieces), kind,
                            item if unchanged else [prefix + kept]))
    # A table is kept whole or not at all: a row whose siblings were
    # dropped would stand without its context.
    for index in range(len(paragraphs)):
        rows = [i for i, e in enumerate(entries) if e[0] == index and e[5] == "row"]
        if any(entries[i][1] is None for i in rows):
            for i in rows:
                entry = entries[i]
                if entry[1] is not None:
                    for piece in pieces[entry[3]:entry[4]]:
                        if piece.keep:
                            piece.keep, piece.rule = False, "table row"
                    entries[i] = (entry[0], None, False) + entry[3:]
    # A dense paragraph, mostly evidence: keep only its lead, the run of
    # kept sentences it opens with (after any location notes); later scraps
    # explain the evidence around them.
    for index in range(len(paragraphs)):
        group = [i for i, e in enumerate(entries) if e[0] == index]
        dropped_count = sum(1 for i in group if entries[i][1] is None)
        if retail_bug or dropped_count < 2 or dropped_count <= len(group) - dropped_count:
            continue
        at = 0
        while at < len(group) and entries[group[at]][1] is None and all(
                p.rule in LOCATION_RULES
                for p in pieces[entries[group[at]][3]:entries[group[at]][4]]):
            at += 1
        end = at
        while end < len(group) and entries[group[end]][1] is not None:
            end += 1
        for position, i in enumerate(group):
            entry = entries[i]
            if entry[1] is not None and entry[5] == "prose" and not at <= position < end \
                    and not KEEP_HEADING.search(entry[1]):
                for piece in pieces[entry[3]:entry[4]]:
                    if piece.keep:
                        piece.keep, piece.rule = False, "after evidence"
                entries[i] = (entry[0], None, False) + entry[3:]
    out: list[list[str]] = []
    verbatim: list[bool] = []
    wrap: list[list[bool]] = []
    for index, paragraph in enumerate(paragraphs):
        mine = [e for e in entries if e[0] == index]
        if all(e[1] is not None and e[2] for e in mine):
            out.append(paragraph)
            verbatim.append(True)
            wrap.append([False] * len(paragraph))
            continue
        lines_out: list[str] = []
        flags: list[bool] = []
        prose: list[str] = []
        previous_item = None
        for e in mine:
            if e[6] is not previous_item and prose:
                lines_out.append(" ".join(prose))
                flags.append(True)
                prose = []
            previous_item = e[6]
            if e[1] is None:
                continue
            if e[5] == "prose":
                prose.append(e[1])
            else:
                lines_out.extend(e[6])
                flags.extend([not e[2]] * len(e[6]))
        if prose:
            lines_out.append(" ".join(prose))
            flags.append(True)
        if lines_out:
            out.append(lines_out)
            verbatim.append(False)
            wrap.append(flags)
    dropped = [p for p in pieces if not p.keep]
    kept_pieces = [p for p in pieces if p.keep]
    if not out:
        rule = next((p.rule for p in dropped if p.rule != "evidence adjective"),
                    dropped[0].rule if dropped else "empty")
        return Decision("drop", "evidence: " + rule, pieces=pieces)
    if retail_bug:
        category = "retail bug"
    elif DEAD_IN_RETAIL.search(unit.text):
        category = "dead in retail"
    elif dropped:
        # An orphan: a scrap left over from a comment that was all evidence.
        kept_words = sum(len(re.findall(r"\w+", p.text)) for p in kept_pieces)
        if kept_words <= 3 and len(dropped) >= 2 and not any(
                p.text.rstrip().endswith((".", "!", "?")) for p in kept_pieces):
            for p in kept_pieces:
                p.keep, p.rule = False, "orphan"
            return Decision("drop", "evidence: orphan", pieces=pieces)
        category = "mixed"
    else:
        words = len(re.findall(r"\w+", text))
        category = "tag" if words <= TAG_WORDS else "explanation"
    if all(verbatim) and not dropped and not normalized:
        return Decision("keep", category, out, verbatim, pieces, wrap)
    return Decision("rewrite", category, out, verbatim, pieces, wrap)


# --------------------------------------------------------------------------
# Rendering a decision back into source text
# --------------------------------------------------------------------------

MIN_WIDTH = 72


def _wrap(content: str, first: str, rest: str, width: int) -> list[str]:
    import textwrap
    content = HEADING_TEXT.sub(lambda m: m.group().replace(" ", _NO_BREAK), content)
    return [line.replace(_NO_BREAK, " ") for line in textwrap.wrap(
        content, width=width, initial_indent=first, subsequent_indent=rest,
        break_long_words=False, break_on_hyphens=False)] or [first.rstrip()]


def render(text: str, unit: Unit, decision: Decision) -> str:
    """The replacement for text[unit.start:unit.end] of a kept or rewritten
    unit (a kept one is returned as written)."""
    original = text[unit.start:unit.end]
    if decision.action == "keep":
        return original
    line_start = text.rfind("\n", 0, unit.start) + 1
    lead = text[line_start:unit.start]
    indent = lead if unit.kind == "run" or unit.kind == "block" else " " * unit.column
    longest = max(len(line) for line in (lead + original).split("\n"))
    width = max(MIN_WIDTH, longest)
    if unit.kind == "inline-block":
        body = " ".join(line.strip() for p in decision.paragraphs for line in p)
        return "/* " + body.replace("*/", "* /") + " */"
    if unit.kind == "trailing" and len(unit.raws) == 1 and len(decision.paragraphs) == 1 \
            and len(decision.paragraphs[0]) == 1:
        return "// " + decision.paragraphs[0][0].strip()
    lines: list[str] = []
    for p_index, paragraph in enumerate(decision.paragraphs):
        if p_index:
            lines.append(indent + "//")
        flags = decision.wrap[p_index] if p_index < len(decision.wrap) else [True] * len(paragraph)
        for line, wrap in zip(paragraph, flags + [True] * (len(paragraph) - len(flags))):
            if not wrap:
                lines.append(indent + "//" + (line if not line or line[:1].isspace()
                                              else " " + line))
                continue
            bullet = _BULLET.match(line)
            if bullet and line[:1].isspace():
                prefix = bullet.group()
                lines.extend(_wrap(line[len(prefix):].strip(), indent + "//" + prefix,
                                   indent + "//" + " " * len(prefix), width))
            else:
                lines.extend(_wrap(line.strip(), indent + "// ", indent + "// ", width))
    return "\n".join(lines)[len(indent):]
