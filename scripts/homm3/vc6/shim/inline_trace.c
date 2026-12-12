/* Passive candidate-state and budget observations for pinned VC6 C2.DLL 12.00.8447.
 * Included only in the temporary SHIM_INLINE_TRACE overlay. Normal builds
 * never select this DLL; the trace command restores the hook-free shim.
 *
 * 0x1995c: ESI -> function body, body[0] -> symbol, symbol+0x18 -> name.
 * 0x19f8c: EDI -> callee symbol; ESP+0x48 budget, +0x34 depth,
 * +0x30 sites remaining, +0x1c owner body. symbol+0x6d is signed cb.
 * 0x1a412: EDI -> callee symbol before the caller-state eligibility gate.
 * The second hook observes the budget comparison, before possible later
 * rejection. It does NOT claim the final inline decision; inspect output.
 *
 * Recovered compiler roles cb / budget are documented in inliner.md.
 * Each hook replays whole original instructions with registers and flags
 * restored, using the loaded DLL base. Hash and instruction guards plus
 * exact object equality are required before interpreting the observations.
 */
static void *g_mainReturn;
static void *g_siteReturn;
static void *g_candidateReturn;
static unsigned char **g_currentBodySlot;
static unsigned long g_root;
static unsigned long g_seen[8192];
static unsigned g_seenCount;

#include "trace_common.h"

static int g_selected;
static void rearmCover(void);

/* Decision forcing (docs/vc6/decision-forcing.md). Active only when
 * HOMM3_VC6_INLINE_FORCE names a rule file; otherwise every site takes the
 * original path and this variant equals the passive trace. A rule is one
 * line "owner<TAB>callee<TAB>occurrence<TAB>E|K": substrings of the owner
 * body's and callee's compiler names ("*" = any), and the 1-based count of
 * matching budget tests within the selected root (0 = every one). E jumps
 * to the admitted path at 0x19faf, K to the rejection path at 0x19a94.
 * Only sites that reach the budget comparison can be forced: arity, depth
 * and forceinline sites never enter this hook. */
#define FORCE_RULES 256
static struct {
    char owner[96];
    char callee[160];
    unsigned long occurrence;
    unsigned long seen;
    char action;
} g_rules[FORCE_RULES];
static unsigned g_ruleCount;
static unsigned long g_decision;
static void *g_expandTarget;
static void *g_keepTarget;

static unsigned copyField(char *dst, unsigned size, const char *src, unsigned n)
{
    unsigned i;
    for (i = 0; i < n && src[i] != '\t' && src[i] != '\n' && src[i] != '\r'; ++i)
        if (i + 1 < size) dst[i] = src[i];
    dst[i < size ? i : size - 1] = 0;
    return i;
}

static void loadForceRules(void)
{
    static char path[520];
    static char text[65536];
    HANDLE h;
    DWORD n = 0;
    unsigned at = 0;
    if (!GetEnvironmentVariableA("HOMM3_VC6_INLINE_FORCE", path, sizeof path)) return;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    ReadFile(h, text, sizeof text - 1, &n, 0);
    CloseHandle(h);
    text[n] = 0;
    while (at < n && g_ruleCount < FORCE_RULES) {
        unsigned start = at, k;
        unsigned long occurrence = 0;
        char action;
        if (text[at] == '#' || text[at] == '\n' || text[at] == '\r') {
            while (at < n && text[at] != '\n') ++at;
            ++at; continue;
        }
        at += copyField(g_rules[g_ruleCount].owner, sizeof g_rules[0].owner, text+at, n-at);
        if (text[at] != '\t') break;
        ++at;
        at += copyField(g_rules[g_ruleCount].callee, sizeof g_rules[0].callee, text+at, n-at);
        if (text[at] != '\t') break;
        ++at;
        for (k = at; k < n && text[k] >= '0' && text[k] <= '9'; ++k)
            occurrence = occurrence * 10 + (unsigned long)(text[k] - '0');
        at = k;
        if (text[at] != '\t') break;
        action = text[at+1];
        if (action != 'E' && action != 'K') break;
        g_rules[g_ruleCount].occurrence = occurrence;
        g_rules[g_ruleCount].action = action;
        if (g_rules[g_ruleCount].owner[0] == '*' && !g_rules[g_ruleCount].owner[1])
            g_rules[g_ruleCount].owner[0] = 0;
        if (g_rules[g_ruleCount].callee[0] == '*' && !g_rules[g_ruleCount].callee[1])
            g_rules[g_ruleCount].callee[0] = 0;
        ++g_ruleCount;
        while (at < n && text[at] != '\n') ++at;
        ++at;
        (void)start;
    }
}

static char forceDecision(const char *owner, const char *callee)
{
    unsigned i;
    char result = 0;
    for (i = 0; i < g_ruleCount; ++i) {
        if (!contains(owner, g_rules[i].owner) || !contains(callee, g_rules[i].callee))
            continue;
        ++g_rules[i].seen;
        if (!result && (g_rules[i].occurrence == 0
                        || g_rules[i].seen == g_rules[i].occurrence))
            result = g_rules[i].action;
    }
    return result;
}

static void traceSymbol(HANDLE h, unsigned char *sym)
{
    unsigned i;
    for (i = 0; i < g_seenCount; ++i)
        if (g_seen[i] == (unsigned long)sym) return;
    if (g_seenCount < 8192) g_seen[g_seenCount++] = (unsigned long)sym;
    writeString(h, "sym "); writeHex(h, (unsigned long)sym); writeString(h, " ");
    writeString(h, *(const char **)(sym+0x18)); writeString(h, "\n");
}

/* Register-assignment forcing at C2's global coloring choice (regalloc.md
 * section 3b). 0x245c3 picks the lowest-cost eligible register for each
 * live-range group in priority order; at 0x24748 EDI holds that choice and
 * EBX the group (candidate set at group+0x20). HOMM3_VC6_REG_FORCE lists
 * "k:reg" pairs (1-based decision index within the selected function, C2
 * register number 1=EAX..8=EDI). A forced register must be a member of the
 * group's candidate set; otherwise C2's choice stands. Every decision of the
 * selected function is logged as "color k= chosen= eligible= forced=". */
typedef int (__fastcall *setHasFunction)(void *set, unsigned long member);
static setHasFunction g_setHas;
static void *g_colorReturn;
static unsigned long g_colorIndex;
static unsigned long g_mergeIndex;
static struct { unsigned long a, b; } g_vetoPairs[1024];
static unsigned g_vetoPairCount;
static unsigned char g_regForce[1024];
static int g_regForceActive;

static void loadRegisterForce(void)
{
    static char text[8192];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_REG_FORCE", text, sizeof text);
    unsigned long k = 0, reg = 0, i;
    int seenColon = 0;
    if (!n || n >= sizeof text) return;
    for (i = 0; i <= n; ++i) {
        char c = i < n ? text[i] : ',';
        if (c >= '0' && c <= '9') {
            if (seenColon) reg = reg * 10 + (unsigned long)(c - '0');
            else k = k * 10 + (unsigned long)(c - '0');
        } else if (c == ':') {
            seenColon = 1;
        } else if (c == ',' || c == ' ') {
            if (seenColon && k && k < sizeof g_regForce && reg && reg < 9 && reg != 5) {
                g_regForce[k] = (unsigned char)reg;
                g_regForceActive = 1;
            }
            k = reg = 0; seenColon = 0;
        }
    }
}

static void __cdecl colorDecision(unsigned long *regs)
{
    /* pushad layout: EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX */
    unsigned char *group = (unsigned char *)regs[4];
    void *set;
    unsigned long chosen = regs[0], eligible = 0, r, forced = 0;
    HANDLE h;
    DWORD lastError;
    if (!g_selected) return;
    lastError = GetLastError();
    ++g_colorIndex;
    set = *(void **)(group + 0x20);
    for (r = 1; r <= 8; ++r)
        if (r != 5 && set && g_setHas(set, r)) eligible |= 1ul << r;
    if (chosen && g_regForceActive && g_colorIndex < sizeof g_regForce
            && g_regForce[g_colorIndex]
            && (eligible & (1ul << g_regForce[g_colorIndex]))) {
        forced = g_regForce[g_colorIndex];
        regs[0] = forced;
    }
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "color root="); writeHex(h, g_root);
        writeString(h, " k="); writeDecimal(h, g_colorIndex);
        writeString(h, " chosen="); writeDecimal(h, chosen);
        writeString(h, " eligible="); writeHex(h, eligible);
        writeString(h, " priority="); writeSignedDecimal(h, *(long *)(group + 0x0c));
        if (forced) { writeString(h, " forced="); writeDecimal(h, forced); }
        /* 0x9d868 still holds this group's signed per-register costs (nine
         * dwords indexed by C2 register number); C2 chose the eligible
         * register of lowest cost, ties in preference-table order
         * (regalloc.md section 3b). Read-only. */
        {
            const long *cost = (const long *)((char *)g_real + 0x9d868);
            writeString(h, " cost=");
            for (r = 1; r <= 8; ++r) {
                if (r > 1) writeString(h, ",");
                writeSignedDecimal(h, cost[r]);
            }
        }
        writeString(h, " group="); writeHex(h, (unsigned long)group);
        /* +0x40 breaks priority ties (0x2371a); +0x1c is the symbol handle. */
        writeString(h, " tie="); writeHex(h, *(unsigned long *)(group + 0x40));
        writeString(h, " handle="); writeHex(h, *(unsigned long *)(group + 0x1c));
        {
            /* HOMM3_VC6_COLOR_DUMP: the group's first 0x48 bytes and those
             * of the record at +0 (diagnostic; layout not yet read). */
            char flag[4];
            if (GetEnvironmentVariableA("HOMM3_VC6_COLOR_DUMP", flag, sizeof flag)) {
                const unsigned char *g0 = *(const unsigned char *const *)group;
                writeString(h, " raw=");
                for (r = 0; r < 0x48; r += 4) {
                    if (r) writeString(h, ",");
                    writeHex(h, *(unsigned long *)(group + r));
                }
                if (g0 && !IsBadReadPtr(g0, 0x30)) {
                    writeString(h, " g0=");
                    for (r = 0; r < 0x30; r += 4) {
                        if (r) writeString(h, ",");
                        writeHex(h, *(const unsigned long *)(g0 + r));
                    }
                }
            }
        }
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) colorHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push eax
        call colorDecision
        add esp, 4
        popad
        popfd
        lea eax, [edi*8]
        sub eax, edi
        jmp dword ptr [g_colorReturn]
    }
}

/* Block depth (diagnostic). The allocation driver's per-class loop calls
 * the priority pass 0x22463 right after 0x2e339 (0x2d4ba, EBX the function).
 * HOMM3_VC6_BLOCK_DUMP logs every block of the selected root in list order
 * (function +8 -> first, +0 next): its loop depth byte +0x6e and the line
 * offsets (+0x10, function line base +0x24) of its first and last tuples
 * (+0x20 first, +0x0c next). HOMM3_VC6_DEPTH_SET="lo:hi:d,..." sets the
 * depth of every block whose first line lies in [lo,hi] to d before the
 * priority pass reads it. Forcing only; not a source state. */
static void *g_blockReturn;
static const unsigned char *g_regionFunc;
static unsigned long g_blockSlot;
static int g_blockDumped;
static unsigned long g_blockDumpRoot;
static struct { long lo, hi; unsigned char d; } g_depthSet[32];
static unsigned g_depthSetCount, g_depthSetLoaded;
static struct { long lo, hi, delta; } g_depthAdd[32];
static unsigned g_depthAddCount;
static const unsigned char *g_depthAddFunc;
static unsigned long g_depthAddRoot;

static void loadDepthSet(void)
{
    static char text[512];
    DWORD n;
    char *p;
    if (g_depthSetLoaded) return;
    g_depthSetLoaded = 1;
    {
        /* HOMM3_VC6_DEPTH_ADD="lo:hi:delta,..." adds delta (may be negative)
         * to the depth of blocks whose list index n lies in [lo,hi]. */
        static char at[512];
        DWORD an = GetEnvironmentVariableA("HOMM3_VC6_DEPTH_ADD", at, sizeof at);
        char *q = at;
        if (an && an < sizeof at) {
            while (*q && g_depthAddCount < 32) {
                long v[3] = {0, 0, 0};
                int i, neg;
                for (i = 0; i < 3; ++i) {
                    neg = 0;
                    if (*q == '-') { neg = 1; ++q; }
                    while (*q >= '0' && *q <= '9') v[i] = v[i] * 10 + (*q++ - '0');
                    if (neg) v[i] = -v[i];
                    if (*q == ':') ++q;
                }
                g_depthAdd[g_depthAddCount].lo = v[0];
                g_depthAdd[g_depthAddCount].hi = v[1];
                g_depthAdd[g_depthAddCount].delta = v[2];
                ++g_depthAddCount;
                while (*q && *q != ',') ++q;
                if (*q == ',') ++q;
            }
        }
    }
    n = GetEnvironmentVariableA("HOMM3_VC6_DEPTH_SET", text, sizeof text);
    if (!n || n >= sizeof text) return;
    p = text;
    while (*p && g_depthSetCount < 32) {
        long v[3] = {0, 0, 0};
        int i;
        for (i = 0; i < 3; ++i) {
            while (*p >= '0' && *p <= '9') v[i] = v[i] * 10 + (*p++ - '0');
            if (*p == ':') ++p;
        }
        g_depthSet[g_depthSetCount].lo = v[0];
        g_depthSet[g_depthSetCount].hi = v[1];
        g_depthSet[g_depthSetCount].d = (unsigned char)v[2];
        ++g_depthSetCount;
        while (*p && *p != ',') ++p;
        if (*p == ',') ++p;
    }
}

static void __cdecl blockWalk(const unsigned char *func)
{
    const unsigned char *b;
    unsigned n = 0;
    long base;
    HANDLE h = INVALID_HANDLE_VALUE;
    DWORD lastError;
    char flag[4];
    int dump;
    if (!g_selected || !func || IsBadReadPtr(func, 0x28)) return;
    g_regionFunc = func;
    lastError = GetLastError();
    loadDepthSet();
    dump = GetEnvironmentVariableA("HOMM3_VC6_BLOCK_DUMP", flag, sizeof flag) != 0
        && !(g_blockDumped && g_blockDumpRoot == g_root);
    base = *(const long *)(func + 0x24);
    if (dump) { g_blockDumped = 1; g_blockDumpRoot = g_root; h = logOpen(); }
    {
        int applyAdd = g_depthAddCount && !(g_depthAddFunc == func && g_depthAddRoot == g_root);
        if (applyAdd) { g_depthAddFunc = func; g_depthAddRoot = g_root; }
        else g_depthAddCount = g_depthAddCount ? g_depthAddCount | 0x80000000u : 0;
    }
    b = *(const unsigned char *const *)(func + 8);
    b = b && !IsBadReadPtr(b, 4) ? *(const unsigned char *const *)b : 0;
    while (b && n < 100000 && !IsBadReadPtr(b, 0x70)) {
        const unsigned char *t = *(const unsigned char *const *)(b + 0x20);
        const unsigned char *end = *(const unsigned char *const *)(b + 0x1c);
        long first = -1, last = -1;
        unsigned guard = 0, count = 0;
        unsigned i;
        while (t && guard++ < 100000 && !IsBadReadPtr(t, 0x14)) {
            unsigned short line = *(const unsigned short *)(t + 0x10);
            ++count;
            if (line) { if (first < 0) first = base + line; last = base + line; }
            if (t == end) break;
            t = *(const unsigned char *const *)(t + 0xc);
        }
        for (i = 0; i < g_depthSetCount; ++i)
            if (first >= g_depthSet[i].lo && first <= g_depthSet[i].hi)
                *(unsigned char *)(b + 0x6e) = g_depthSet[i].d;
        for (i = 0; !(g_depthAddCount & 0x80000000u) && i < g_depthAddCount; ++i)
            if ((long)n >= g_depthAdd[i].lo && (long)n <= g_depthAdd[i].hi) {
                long nd = (long)*(unsigned char *)(b + 0x6e) + g_depthAdd[i].delta;
                *(unsigned char *)(b + 0x6e) = (unsigned char)(nd < 0 ? 0 : nd);
            }
        if (h != INVALID_HANDLE_VALUE) {
            writeString(h, "block n="); writeDecimal(h, n);
            writeString(h, " ptr="); writeHex(h, (unsigned long)b);
            writeString(h, " depth="); writeDecimal(h, b[0x6e]);
            writeString(h, " lines="); writeSignedDecimal(h, first);
            writeString(h, ".."); writeSignedDecimal(h, last);
            writeString(h, " tuples="); writeDecimal(h, count);
            if (GetEnvironmentVariableA("HOMM3_VC6_BLOCK_CFG", flag, sizeof flag)) {
                const unsigned char *lp = *(const unsigned char *const *)(b + 0x68);
                const unsigned char *e;
                unsigned g2;
                writeString(h, " num="); writeSignedDecimal(h, *(const short *)(b + 0x6c));
                writeString(h, " loop="); writeHex(h, (unsigned long)lp);
                if (lp && !IsBadReadPtr(lp, 0x28)) {
                    const unsigned char *hd = *(const unsigned char *const *)(lp + 0x14);
                    const unsigned char *lt = *(const unsigned char *const *)(lp + 0x18);
                    writeString(h, " lhdr=");
                    writeSignedDecimal(h, hd && !IsBadReadPtr(hd, 0x70) ? *(const short *)(hd + 0x6c) : -9);
                    writeString(h, " llatch=");
                    writeSignedDecimal(h, lt && !IsBadReadPtr(lt, 0x70) ? *(const short *)(lt + 0x6c) : -9);
                    writeString(h, " lflag="); writeHex(h, *(const unsigned long *)(lp + 0x24));
                    writeString(h, " lpar="); writeHex(h, *(const unsigned long *)(lp + 0x8));
                }
                writeString(h, " preds=");
                e = *(const unsigned char *const *)(b + 0x8);
                for (g2 = 0; e && g2 < 64 && !IsBadReadPtr(e, 0x10); ++g2) {
                    const unsigned char *pb = *(const unsigned char *const *)(e + 0x8);
                    writeSignedDecimal(h, pb && !IsBadReadPtr(pb, 0x70) ? *(const short *)(pb + 0x6c) : -9);
                    writeString(h, ",");
                    e = *(const unsigned char *const *)(e + 0x4);
                }
                writeString(h, " succs=");
                e = *(const unsigned char *const *)(b + 0xc);
                for (g2 = 0; e && g2 < 64 && !IsBadReadPtr(e, 0x10); ++g2) {
                    const unsigned char *sb = *(const unsigned char *const *)(e + 0xc);
                    writeSignedDecimal(h, sb && !IsBadReadPtr(sb, 0x70) ? *(const short *)(sb + 0x6c) : -9);
                    writeString(h, ",");
                    e = *(const unsigned char *const *)e;
                }
            }
            writeString(h, "\n");
        }
        ++n;
        b = *(const unsigned char *const *)b;
    }
    g_depthAddCount &= 0x7fffffffu;
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    SetLastError(lastError);
}

static void __declspec(naked) blockHook(void)
{
    __asm {
        pushfd
        pushad
        push ebx
        call blockWalk
        add esp, 4
        popad
        popfd
        mov edx, dword ptr [g_blockSlot]
        mov edx, dword ptr [edx + ebp]
        jmp dword ptr [g_blockReturn]
    }
}

/* HOMM3_VC6_COLOR_DUMP also logs every group the allocation driver pops
 * off its coloring list (0x2d681, ECX the group): pointer, the symbol at
 * +0, priority +0x0c, weight +0x3c and the flag dword +4. Diagnostic. */
static void *g_popReturn;
static int g_popLog;
static void __cdecl colorPop(const unsigned char *group)
{
    HANDLE h;
    DWORD lastError;
    if (!g_popLog || !g_selected || !group || IsBadReadPtr(group, 0x48)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "pop group="); writeHex(h, (unsigned long)group);
        writeString(h, " sym="); writeHex(h, *(const unsigned long *)group);
        writeString(h, " flags="); writeHex(h, *(const unsigned long *)(group + 4));
        writeString(h, " priority="); writeSignedDecimal(h, *(const long *)(group + 0x0c));
        writeString(h, " weight="); writeSignedDecimal(h, *(const long *)(group + 0x3c));
        writeString(h, " tie="); writeHex(h, *(const unsigned long *)(group + 0x40));
        writeString(h, " r24="); writeHex(h, *(const unsigned long *)(group + 0x24));
        writeString(h, " handle="); writeHex(h, *(const unsigned long *)(group + 0x1c));
        /* A constant piece is the block interval [+0x28, +0x30] in list
         * order (0x3ff0f walks it by block +0); match `block ptr=`. */
        writeString(h, " first="); writeHex(h, *(const unsigned long *)(group + 0x28));
        writeString(h, " last="); writeHex(h, *(const unsigned long *)(group + 0x30));
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

/* HOMM3_VC6_POP_FIRST="k:valuehex:first:last,..." (forcing, diagnostic):
 * once at least k coloring decisions were made, the first constant piece
 * on the coloring list whose constant is `value` and whose block interval
 * [+0x28, +0x30] has the block numbers (+0x6c, BLOCK_CFG `num=`) first and
 * last is moved to the head of the list, so the driver pops it next. Each
 * entry fires once; logged as "popfirst k= value= first= last= group=".
 * It only reorders the list C2 built; the piece must already exist. */
#define POP_FIRST_MAX 16
static struct { unsigned long k, value; long first, last; int done; } g_popFirst[POP_FIRST_MAX];
static unsigned g_popFirstCount, g_popFirstLoaded;
static unsigned long g_popFirstRoot;

static void loadPopFirst(void)
{
    static char text[1024];
    DWORD n;
    char *p;
    if (g_popFirstLoaded) return;
    g_popFirstLoaded = 1;
    n = GetEnvironmentVariableA("HOMM3_VC6_POP_FIRST", text, sizeof text);
    if (!n || n >= sizeof text) return;
    p = text;
    while (*p && g_popFirstCount < POP_FIRST_MAX) {
        unsigned long k = 0, value = 0;
        long v[2] = {0, 0};
        int i;
        while (*p >= '0' && *p <= '9') k = k * 10 + (unsigned long)(*p++ - '0');
        if (*p != ':') break;
        ++p;
        for (;;) {
            char c = *p;
            unsigned d = c >= '0' && c <= '9' ? (unsigned)(c - '0')
                : c >= 'a' && c <= 'f' ? (unsigned)(c - 'a' + 10) : 99u;
            if (d == 99u) break;
            value = value * 16 + d; ++p;
        }
        for (i = 0; i < 2; ++i) {
            int neg = 0;
            if (*p != ':') break;
            ++p;
            if (*p == '-') { neg = 1; ++p; }
            while (*p >= '0' && *p <= '9') v[i] = v[i] * 10 + (*p++ - '0');
            if (neg) v[i] = -v[i];
        }
        g_popFirst[g_popFirstCount].k = k;
        g_popFirst[g_popFirstCount].value = value;
        g_popFirst[g_popFirstCount].first = v[0];
        g_popFirst[g_popFirstCount].last = v[1];
        ++g_popFirstCount;
        if (*p == ',') ++p; else break;
    }
}

static long popBlockNum(const unsigned char *block)
{
    if (!block || IsBadReadPtr(block, 0x70)) return -9;
    return *(const short *)(block + 0x6c);
}

static unsigned char *__cdecl popFirst(unsigned char *head)
{
    unsigned i;
    if (!g_selected || !head) return head;
    loadPopFirst();
    if (!g_popFirstCount) return head;
    if (g_popFirstRoot != g_root) {
        g_popFirstRoot = g_root;
        for (i = 0; i < g_popFirstCount; ++i) g_popFirst[i].done = 0;
    }
    for (i = 0; i < g_popFirstCount; ++i) {
        unsigned char *g = head;
        unsigned guard = 0;
        if (g_popFirst[i].done || g_colorIndex < g_popFirst[i].k) continue;
        while (g && guard++ < 100000 && !IsBadReadPtr(g, 0x48)) {
            const unsigned char *sym = *(const unsigned char *const *)g;
            if (sym && !IsBadReadPtr(sym, 0x2c) && sym[4] == 0xd) {
                const unsigned char *op = *(const unsigned char *const *)(sym + 0x28);
                if (op && !IsBadReadPtr(op, 0x20) && op[8] == 7
                        && *(const unsigned long *)(op + 0x18) == g_popFirst[i].value
                        && popBlockNum(*(const unsigned char *const *)(g + 0x28)) == g_popFirst[i].first
                        && popBlockNum(*(const unsigned char *const *)(g + 0x30)) == g_popFirst[i].last) {
                    HANDLE h;
                    DWORD lastError = GetLastError();
                    g_popFirst[i].done = 1;
                    if (g != head) {
                        unsigned char *next = *(unsigned char **)(g + 0x14);
                        unsigned char *prev = *(unsigned char **)(g + 0x18);
                        if (prev) *(unsigned char **)(prev + 0x14) = next;
                        if (next) *(unsigned char **)(next + 0x18) = prev;
                        *(unsigned char **)(g + 0x14) = head;
                        *(unsigned char **)(g + 0x18) = 0;
                        *(unsigned char **)(head + 0x18) = g;
                        head = g;
                    }
                    h = logOpen();
                    if (h != INVALID_HANDLE_VALUE) {
                        writeString(h, "popfirst k="); writeDecimal(h, g_colorIndex);
                        writeString(h, " value="); writeHex(h, g_popFirst[i].value);
                        writeString(h, " first="); writeSignedDecimal(h, g_popFirst[i].first);
                        writeString(h, " last="); writeSignedDecimal(h, g_popFirst[i].last);
                        writeString(h, " group="); writeHex(h, (unsigned long)g);
                        writeString(h, "\n"); CloseHandle(h);
                    }
                    SetLastError(lastError);
                    break;
                }
            }
            g = *(unsigned char **)(g + 0x14);
        }
    }
    return head;
}

static void __declspec(naked) popHook(void)
{
    __asm {
        pushfd
        pushad
        push ecx
        call popFirst
        add esp, 4
        mov dword ptr [esp + 18h], eax  /* pushad's ECX slot: the new head */
        push eax
        call colorPop
        add esp, 4
        popad
        popfd
        mov eax, dword ptr [ecx + 14h]
        mov esi, ecx
        jmp dword ptr [g_popReturn]
    }
}

/* HOMM3_VC6_FACTOR_ADD="num:delta,..." (forcing, diagnostic): the priority
 * pass 0x22463 multiplies the number of values a block touches (ESI at
 * 0x225ab, EBP the block) by 1 << depth to get the block factor m_b. Each
 * entry adds a signed delta to that count for the block numbered `num`
 * (+0x6c, BLOCK_CFG `num=`) on every pass, as one more or one fewer value
 * touched in the block would. It moves priorities only; weights use the
 * depth multiplier alone. */
#define FACTOR_ADD_MAX 64
static struct { long num, delta; } g_factorAdd[FACTOR_ADD_MAX];
static unsigned g_factorAddCount;
static void *g_factorReturn;

static void loadFactorAdd(void)
{
    static char text[1024];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_FACTOR_ADD", text, sizeof text);
    char *p = text;
    if (!n || n >= sizeof text) return;
    while (*p && g_factorAddCount < FACTOR_ADD_MAX) {
        long v[2] = {0, 0};
        int i;
        for (i = 0; i < 2; ++i) {
            int neg = 0;
            if (*p == '-') { neg = 1; ++p; }
            while (*p >= '0' && *p <= '9') v[i] = v[i] * 10 + (*p++ - '0');
            if (neg) v[i] = -v[i];
            if (i == 0) { if (*p != ':') return; ++p; }
        }
        g_factorAdd[g_factorAddCount].num = v[0];
        g_factorAdd[g_factorAddCount].delta = v[1];
        ++g_factorAddCount;
        if (*p == ',') ++p; else break;
    }
}

static long __cdecl factorAdd(const unsigned char *block, long count)
{
    unsigned i;
    long num;
    if (!g_selected || !block || IsBadReadPtr(block, 0x70)) return count;
    num = *(const short *)(block + 0x6c);
    for (i = 0; i < g_factorAddCount; ++i)
        if (g_factorAdd[i].num == num) {
            count += g_factorAdd[i].delta;
            if (count < 0) count = 0;
        }
    return count;
}

static void __declspec(naked) factorHook(void)
{
    __asm {
        pushfd
        pushad
        push esi
        push ebp
        call factorAdd
        add esp, 8
        mov dword ptr [esp + 4], eax    /* pushad's ESI slot */
        popad
        popfd
        imul esi, dword ptr [esp + 24h]
        jmp dword ptr [g_factorReturn]
    }
}

/* HOMM3_VC6_KILL_FORCE="num[@lo-hi],..." (forcing, diagnostic): the mask scan
 * 0x3eb6e stores each block's masks for a piece split at 0x3ebc4..0x3ebdf
 * (EAX the block: +0x34 kill, +0x50 the marker set). For the blocks
 * numbered `num` (+0x6c) every record of the batch is marked killed, as an
 * opcode-0x1b def marker at the block's head naming them all would: no
 * constant piece is carried through such a block. It tells whether closing
 * a block (the menu switch, an arm's entry) gives retail's pieces; it is
 * not a state a source can ask for directly. */
#define KILL_FORCE_MAX 32
static struct { long num; unsigned long lo, hi; } g_killForce[KILL_FORCE_MAX];
static unsigned g_killForceCount;
static void *g_killReturn;

static void loadKillForce(void)
{
    static char text[512];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_KILL_FORCE", text, sizeof text);
    char *p = text;
    if (!n || n >= sizeof text) return;
    while (*p && g_killForceCount < KILL_FORCE_MAX) {
        long v = 0;
        unsigned long lo = 0, hi = 0xfffffffful;
        if (*p < '0' || *p > '9') break;
        while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
        if (*p == '@') {    /* num@lo-hi: only while lo <= decisions made <= hi */
            ++p; lo = 0;
            while (*p >= '0' && *p <= '9') lo = lo * 10 + (unsigned long)(*p++ - '0');
            if (*p == '-') {
                ++p; hi = 0;
                while (*p >= '0' && *p <= '9') hi = hi * 10 + (unsigned long)(*p++ - '0');
            }
        }
        g_killForce[g_killForceCount].num = v;
        g_killForce[g_killForceCount].lo = lo;
        g_killForce[g_killForceCount].hi = hi;
        ++g_killForceCount;
        if (*p == ',') ++p; else break;
    }
}

static void __cdecl killForce(unsigned char *block)
{
    unsigned i;
    long num;
    if (!g_selected || !block || IsBadReadPtr(block, 0x70)) return;
    num = *(const short *)(block + 0x6c);
    for (i = 0; i < g_killForceCount; ++i)
        if (g_killForce[i].num == num && g_colorIndex >= g_killForce[i].lo
                && g_colorIndex <= g_killForce[i].hi) {
            *(unsigned long *)(block + 0x2c) = 0;
            *(unsigned long *)(block + 0x34) = 0xfffffffful;
            *(unsigned long *)(block + 0x50) = 0xfffffffful;
        }
}

static void __declspec(naked) killHook(void)
{
    __asm {
        pushfd
        pushad
        push eax
        call killForce
        add esp, 4
        popad
        popfd
        mov dword ptr [eax + 38h], ebp
        mov eax, dword ptr [esp + 30h]
        jmp dword ptr [g_killReturn]
    }
}

/* HOMM3_VC6_REGION_TRACE (passive; needs HOMM3_VC6_BLOCK_DUMP for the
 * block list): when a coloring leaves three or more records without a
 * register in a function of 100 blocks or more, 0x3fa53 groups the blocks
 * they are live in into regions that still share a free register (block
 * +0x38 the region number, +0x4c the block's free registers) and puts
 * opcode-0x1b def markers on the region boundaries. Logged once the
 * regions are numbered (0x3fca2) as "region k= n= blocks=num:id:mask,..."
 * (mask: bit r set when register r, 1=EAX..8=EDI, is free in the block). */
static void *g_regionReturn;
static void __cdecl regionLog(void)
{
    const unsigned char *b;
    HANDLE h;
    DWORD lastError;
    unsigned guard = 0, count = 0;
    if (!g_selected || !g_regionFunc || IsBadReadPtr(g_regionFunc, 0x28)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "region k="); writeDecimal(h, g_colorIndex);
        writeString(h, " blocks=");
        b = *(const unsigned char *const *)(g_regionFunc + 8);
        b = b && !IsBadReadPtr(b, 4) ? *(const unsigned char *const *)b : 0;
        while (b && guard++ < 100000 && !IsBadReadPtr(b, 0x70)) {
            unsigned long id = *(const unsigned long *)(b + 0x38);
            if (id) {
                void *set = *(void **)(b + 0x4c);
                unsigned long mask = 0, r;
                for (r = 1; r <= 8; ++r)
                    if (r != 5 && set && g_setHas(set, r)) mask |= 1ul << r;
                writeSignedDecimal(h, *(const short *)(b + 0x6c));
                writeString(h, ":"); writeDecimal(h, id);
                writeString(h, ":"); writeHex(h, mask);
                writeString(h, ",");
                ++count;
            }
            b = *(const unsigned char *const *)b;
        }
        writeString(h, " n="); writeDecimal(h, count);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) regionHook(void)
{
    __asm {
        pushfd
        pushad
        call regionLog
        popad
        popfd
        mov eax, dword ptr [esp + 24h]
        jmp dword ptr [g_regionReturn]
    }
}

/* HOMM3_VC6_TUPLE_DUMP="num,..." (passive): when the allocation driver is
 * done with the selected function (0x2d553, EBX the function) the tuples
 * of the blocks numbered `num` (+0x6c) are listed in order (block +0x1c
 * first, tuple +0 next, block +0x20 last): "tuple block= t= op= kind=
 * flags= line= dst=[...] src=[...]"; an operand prints its kind byte (+8)
 * and, for a symbol operand (kind 1), the symbol, its kind (+4), its key
 * (+0x1c) and a constant pseudo's value, else the dword at +0x18.
 * HOMM3_VC6_LOAD_TRACE (passive) logs every constant/value load tuple as
 * it is made (0x212f9: ECX the symbol, EDX the record, one stack argument)
 * as "load k= sym= kind= value= rec= arg= ret=". */
static long g_tupleDump[32];
static unsigned g_tupleDumpCount;
static void *g_tupleReturn;
static void *g_loadReturn;

static void loadTupleDump(void)
{
    static char text[256];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_TUPLE_DUMP", text, sizeof text);
    char *p = text;
    if (!n || n >= sizeof text) return;
    while (*p && g_tupleDumpCount < 32) {
        long v = 0;
        if (*p < '0' || *p > '9') break;
        while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
        g_tupleDump[g_tupleDumpCount++] = v;
        if (*p == ',') ++p; else break;
    }
}

static void tupleOperands(HANDLE h, const unsigned char *op)
{
    unsigned guard = 0;
    writeString(h, "[");
    while (op && guard++ < 16 && !IsBadReadPtr(op, 0x20)) {
        writeDecimal(h, op[8]);
        if (op[8] == 1) {
            const unsigned char *sym = *(const unsigned char *const *)(op + 0x18);
            writeString(h, ":"); writeHex(h, (unsigned long)sym);
            if (sym && !IsBadReadPtr(sym, 0x2c)) {
                writeString(h, "/k"); writeDecimal(h, sym[4]);
                writeString(h, "/key"); writeHex(h, *(const unsigned long *)(sym + 0x1c));
                if (sym[4] == 0xd) {
                    const unsigned char *c = *(const unsigned char *const *)(sym + 0x28);
                    if (c && !IsBadReadPtr(c, 0x20)) {
                        writeString(h, "/c"); writeHex(h, *(const unsigned long *)(c + 0x18));
                    }
                }
            }
        } else if (op[8] == 6 && !IsBadReadPtr(op, 0x30)) {
            /* an address: +0x28 base, +0x2c index, +0x24 displacement */
            unsigned j;
            for (j = 0; j < 2; ++j) {
                const unsigned char *part = *(const unsigned char *const *)(op + 0x28 + 4 * j);
                writeString(h, j ? " index{" : ":base{");
                if (part && !IsBadReadPtr(part, 0x20)) {
                    const unsigned char *sym = *(const unsigned char *const *)(part + 0x18);
                    writeDecimal(h, part[8]);
                    writeString(h, ":"); writeHex(h, (unsigned long)sym);
                    if (part[8] == 1 && sym && !IsBadReadPtr(sym, 0x20)) {
                        writeString(h, "/k"); writeDecimal(h, sym[4]);
                        writeString(h, "/key"); writeHex(h, *(const unsigned long *)(sym + 0x1c));
                    }
                }
                writeString(h, "}");
            }
            writeString(h, " d="); writeHex(h, *(const unsigned long *)(op + 0x24));
        } else {
            writeString(h, ":"); writeHex(h, *(const unsigned long *)(op + 0x18));
        }
        writeString(h, "/t"); writeHex(h, *(const unsigned short *)(op + 0xa));
        writeString(h, " ");
        op = *(const unsigned char *const *)op;
    }
    writeString(h, "]");
}

static void __cdecl tupleDump(const unsigned char *func)
{
    const unsigned char *b;
    HANDLE h;
    DWORD lastError;
    unsigned guard = 0;
    if (!g_selected || !g_tupleDumpCount || !func || IsBadReadPtr(func, 0x28)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) { SetLastError(lastError); return; }
    b = *(const unsigned char *const *)(func + 8);
    b = b && !IsBadReadPtr(b, 4) ? *(const unsigned char *const *)b : 0;
    while (b && guard++ < 100000 && !IsBadReadPtr(b, 0x70)) {
        long num = *(const short *)(b + 0x6c);
        unsigned i, hit = 0;
        for (i = 0; i < g_tupleDumpCount; ++i) if (g_tupleDump[i] == num) hit = 1;
        if (hit) {
            const unsigned char *t = *(const unsigned char *const *)(b + 0x1c);
            const unsigned char *last = *(const unsigned char *const *)(b + 0x20);
            unsigned g2 = 0;
            while (t && g2++ < 5000 && !IsBadReadPtr(t, 0x24)) {
                writeString(h, "tuple block="); writeSignedDecimal(h, num);
                writeString(h, " t="); writeHex(h, (unsigned long)t);
                writeString(h, " op="); writeHex(h, *(const unsigned long *)(t + 4));
                writeString(h, " kind="); writeDecimal(h, t[8]);
                writeString(h, " flags="); writeHex(h, t[9]);
                writeString(h, " line="); writeDecimal(h, *(const unsigned short *)(t + 0x10));
                writeString(h, " dst="); tupleOperands(h, *(const unsigned char *const *)(t + 0x1c));
                writeString(h, " src="); tupleOperands(h, *(const unsigned char *const *)(t + 0x18));
                writeString(h, "\n");
                if (t == last) break;
                t = *(const unsigned char *const *)t;
            }
        }
        b = *(const unsigned char *const *)b;
    }
    CloseHandle(h);
    SetLastError(lastError);
}

static void __declspec(naked) tupleHook(void)
{
    __asm {
        pushfd
        pushad
        push ebx
        call tupleDump
        add esp, 4
        popad
        popfd
        mov ecx, 4
        jmp dword ptr [g_tupleReturn]
    }
}

static void __cdecl loadLog(unsigned long *regs)
{
    /* pushad layout: EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX; then EFLAGS,
     * the return address and the stack argument. */
    const unsigned char *sym = (const unsigned char *)regs[6];
    HANDLE h;
    DWORD lastError;
    if (!g_selected || !sym || IsBadReadPtr(sym, 0x2c)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "load k="); writeDecimal(h, g_colorIndex);
        writeString(h, " sym="); writeHex(h, (unsigned long)sym);
        writeString(h, " kind="); writeDecimal(h, sym[4]);
        writeString(h, " value=");
        if (sym[4] == 0xd) {
            const unsigned char *c = *(const unsigned char *const *)(sym + 0x28);
            writeHex(h, c && !IsBadReadPtr(c, 0x20) ? *(const unsigned long *)(c + 0x18) : 0);
        } else writeHex(h, *(const unsigned long *)(sym + 0x1c));
        writeString(h, " rec="); writeHex(h, regs[5]);
        writeString(h, " arg="); writeHex(h, regs[10]);
        writeString(h, " ret="); writeHex(h, regs[9] - (unsigned long)g_real);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) loadHook(void)
{
    __asm {
        pushfd
        pushad
        push esp
        call loadLog
        add esp, 4
        popad
        popfd
        push ebx
        push esi
        mov esi, ecx
        mov ebx, edx
        jmp dword ptr [g_loadReturn]
    }
}

/* HOMM3_VC6_A14D_TRACE (passive): besides the four address forms
 * HOMM3_VC6_ADDR_TRACE hooks, nine more places load the address opcode
 * 0x14d into a register before building a [base + index] operand. Each is
 * logged for the selected root as "a14d site= k= eax= ecx= edx= ebx= esi=
 * edi=" (k the coloring decisions made so far), to find which one forms a
 * given two-register address. */
static void *g_a14dReturn[9];
static void __cdecl a14dLog(unsigned long *regs, unsigned long site)
{
    HANDLE h;
    DWORD lastError;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "a14d site="); writeHex(h, site);
        writeString(h, " k="); writeDecimal(h, g_colorIndex);
        writeString(h, " eax="); writeHex(h, regs[7]);
        writeString(h, " ecx="); writeHex(h, regs[6]);
        writeString(h, " edx="); writeHex(h, regs[5]);
        writeString(h, " ebx="); writeHex(h, regs[4]);
        writeString(h, " esi="); writeHex(h, regs[1]);
        writeString(h, " edi="); writeHex(h, regs[0]);
        writeString(h, " ret="); writeHex(h, *(unsigned long *)(regs[3]) - (unsigned long)g_real);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}
static void __declspec(naked) a14dHook0(void)
{
    __asm {
        pushfd
        pushad
        push 029d63h
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov eax, 14dh
        jmp dword ptr [g_a14dReturn + 0]
    }
}
static void __declspec(naked) a14dHook1(void)
{
    __asm {
        pushfd
        pushad
        push 029eceh
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov ecx, 14dh
        jmp dword ptr [g_a14dReturn + 4]
    }
}
static void __declspec(naked) a14dHook2(void)
{
    __asm {
        pushfd
        pushad
        push 02a24dh
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov ecx, 14dh
        jmp dword ptr [g_a14dReturn + 8]
    }
}
static void __declspec(naked) a14dHook3(void)
{
    __asm {
        pushfd
        pushad
        push 035ec3h
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov ecx, 14dh
        jmp dword ptr [g_a14dReturn + 12]
    }
}
static void __declspec(naked) a14dHook4(void)
{
    __asm {
        pushfd
        pushad
        push 035ef2h
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov ecx, 14dh
        jmp dword ptr [g_a14dReturn + 16]
    }
}
static void __declspec(naked) a14dHook5(void)
{
    __asm {
        pushfd
        pushad
        push 053494h
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov edi, 14dh
        jmp dword ptr [g_a14dReturn + 20]
    }
}
static void __declspec(naked) a14dHook6(void)
{
    __asm {
        pushfd
        pushad
        push 073e4dh
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov ecx, 14dh
        jmp dword ptr [g_a14dReturn + 24]
    }
}
static void __declspec(naked) a14dHook7(void)
{
    __asm {
        pushfd
        pushad
        push 073eedh
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov ecx, 14dh
        jmp dword ptr [g_a14dReturn + 28]
    }
}
static void __declspec(naked) a14dHook8(void)
{
    __asm {
        pushfd
        pushad
        push 07d2ffh
        lea eax, [esp + 4]
        push eax
        call a14dLog
        add esp, 8
        popad
        popfd
        mov ecx, 14dh
        jmp dword ptr [g_a14dReturn + 32]
    }
}

/* Weight accumulation (regalloc.md, "Cached constants are split pieces"):
 * the priority pass 0x22463 scales each term by the block multiplier
 * [esp+0x24] with an `imul ...,[esp+0x24]` at four sites, ESI the group:
 * 0x226cc (EAX: a load's cost, subtracted), 0x2285b (EAX: an opcode-0x163
 * load's cost, subtracted), 0x229b5 (EDX: a use's saving, added) and
 * 0x22c1e (EAX: a use's saving, added). [esp+0x28] is the block.
 * HOMM3_VC6_WEIGHT_TRACE logs each as "wt site= group= sym= amount= mult=
 * block= ebp= ebx= edi="; read-only. */
static void *g_wtReturn[4];

static void __cdecl weightTerm(unsigned long *regs, unsigned long site)
{
    /* pushad layout: EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX; the frame of
     * 0x22463 starts 36 bytes above (pushad 32 + pushfd 4). */
    const unsigned long *frame = (const unsigned long *)((char *)regs + 36);
    const unsigned char *group = (const unsigned char *)regs[1];
    unsigned long amount = site == 2 ? regs[5] : regs[7];
    HANDLE h;
    DWORD lastError;
    if (!g_selected || !group || IsBadReadPtr(group, 0x34)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "wt site="); writeDecimal(h, site);
        writeString(h, " group="); writeHex(h, (unsigned long)group);
        writeString(h, " sym="); writeHex(h, *(const unsigned long *)group);
        writeString(h, " amount="); writeSignedDecimal(h, (long)amount);
        writeString(h, " mult="); writeSignedDecimal(h, (long)frame[0x24 / 4]);
        writeString(h, " block="); writeHex(h, frame[0x28 / 4]);
        writeString(h, " ebp="); writeHex(h, regs[2]);
        writeString(h, " ebx="); writeHex(h, regs[4]);
        writeString(h, " edi="); writeHex(h, regs[0]);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) wtLoadHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 0
        push eax
        call weightTerm
        add esp, 8
        popad
        popfd
        imul eax, dword ptr [esp + 0x24]
        jmp dword ptr [g_wtReturn + 0]
    }
}
static void __declspec(naked) wtLoad163Hook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 1
        push eax
        call weightTerm
        add esp, 8
        popad
        popfd
        imul eax, dword ptr [esp + 0x24]
        jmp dword ptr [g_wtReturn + 4]
    }
}
static void __declspec(naked) wtUseHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 2
        push eax
        call weightTerm
        add esp, 8
        popad
        popfd
        imul edx, dword ptr [esp + 0x24]
        jmp dword ptr [g_wtReturn + 8]
    }
}
static void __declspec(naked) wtUse2Hook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 3
        push eax
        call weightTerm
        add esp, 8
        popad
        popfd
        imul eax, dword ptr [esp + 0x24]
        jmp dword ptr [g_wtReturn + 12]
    }
}

/* Constant cutting at high register pressure (regalloc.md, "Cached
 * constants are split pieces"): the pre-coloring pass 0x2e339 walks each
 * block's tuples (EBX the tuple, [esp+0x18] the block) and, where the live
 * count exceeds the class's registers, calls 0x8e9de once per excess unit
 * (0x8e4f9; it returns the symbol it cut); at exactly the register count it
 * calls 0x3ffc4 (0x8e511). HOMM3_VC6_CUT_TRACE logs both as "cut kind=
 * over|equal block= tuple= op= line= ebp= esi= result="; read-only. */
static void *g_cutOverTarget, *g_cutOverReturn, *g_cutEqualTarget, *g_cutEqualReturn;
static unsigned long g_cutBlock, g_cutTuple, g_cutEbp, g_cutEsi;

static void __cdecl cutLog(unsigned long kind, unsigned long result)
{
    HANDLE h;
    DWORD lastError;
    const unsigned char *tuple = (const unsigned char *)g_cutTuple;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, kind ? "cut kind=equal" : "cut kind=over");
        writeString(h, " block="); writeHex(h, g_cutBlock);
        writeString(h, " tuple="); writeHex(h, g_cutTuple);
        if (tuple && !IsBadReadPtr(tuple, 0x14)) {
            writeString(h, " op="); writeHex(h, *(const unsigned long *)(tuple + 4));
            writeString(h, " line="); writeDecimal(h, *(const unsigned short *)(tuple + 0x10));
        }
        writeString(h, " ebp="); writeSignedDecimal(h, (long)g_cutEbp);
        writeString(h, " esi="); writeSignedDecimal(h, (long)g_cutEsi);
        writeString(h, " result="); writeHex(h, result);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) cutOverHook(void)
{
    __asm {
        mov g_cutTuple, ebx
        mov g_cutEbp, ebp
        mov g_cutEsi, esi
        push eax
        mov eax, [esp + 8 + 0x18]
        mov g_cutBlock, eax
        pop eax
        call dword ptr [g_cutOverTarget]
        pushfd
        pushad
        push eax
        push 0
        call cutLog
        add esp, 8
        popad
        popfd
        jmp dword ptr [g_cutOverReturn]
    }
}

static void __declspec(naked) cutEqualHook(void)
{
    __asm {
        mov g_cutTuple, ebx
        mov g_cutEbp, ebp
        mov g_cutEsi, esi
        push eax
        mov eax, [esp + 12 + 0x18]
        mov g_cutBlock, eax
        pop eax
        call dword ptr [g_cutEqualTarget]
        pushfd
        pushad
        push eax
        push 1
        call cutLog
        add esp, 8
        popad
        popfd
        jmp dword ptr [g_cutEqualReturn]
    }
}

/* Constant piece components (regalloc.md, "Cached constants are split
 * pieces"): 0x3efe8 (ECX a list of live-range records chained at +0x14,
 * each with its bit at +0x10 and its block interval +0x28..+0x30) cuts
 * each record into the connected components of the blocks whose bit is set
 * in +0x24 (live in) or +0x28 (live out); a block with the bit in +0x34
 * starts a new component for its live-out part. HOMM3_VC6_PIECE_TRACE logs
 * every record ("pcomp call= rec= sym= mask= first= last=") and every block
 * of its interval ("pblk rec= block= in= out= w2c= w30= kill=", the
 * record's bit of +0x24/+0x28/+0x2c/+0x30/+0x34); read-only. */
static void *g_pcompReturn;
static unsigned long g_pcompCalls;

static void __cdecl pcompLog(const unsigned char *rec)
{
    HANDLE h;
    DWORD lastError;
    if (!g_selected) return;
    ++g_pcompCalls;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        int guard = 0;
        for (; rec && !IsBadReadPtr(rec, 0x34) && guard < 4096; ++guard,
                rec = *(const unsigned char *const *)(rec + 0x14)) {
            unsigned long mask = *(const unsigned long *)(rec + 0x10);
            const unsigned char *blk = *(const unsigned char *const *)(rec + 0x28);
            const unsigned char *last = *(const unsigned char *const *)(rec + 0x30);
            int n = 0;
            writeString(h, "pcomp call="); writeDecimal(h, g_pcompCalls);
            writeString(h, " rec="); writeHex(h, (unsigned long)rec);
            writeString(h, " sym="); writeHex(h, *(const unsigned long *)rec);
            writeString(h, " mask="); writeHex(h, mask);
            writeString(h, " handle="); writeHex(h, *(const unsigned long *)(rec + 0x1c));
            writeString(h, " first="); writeHex(h, (unsigned long)blk);
            writeString(h, " last="); writeHex(h, (unsigned long)last);
            writeString(h, "\n");
            for (; blk && !IsBadReadPtr(blk, 0x58) && n < 2000; ++n,
                    blk = *(const unsigned char *const *)blk) {
                const unsigned long *w = (const unsigned long *)blk;
                writeString(h, "pblk rec="); writeHex(h, (unsigned long)rec);
                writeString(h, " block="); writeHex(h, (unsigned long)blk);
                writeString(h, " f18="); writeDecimal(h, blk[0x18] & 1);
                writeString(h, " in="); writeDecimal(h, (w[0x24 / 4] & mask) != 0);
                writeString(h, " out="); writeDecimal(h, (w[0x28 / 4] & mask) != 0);
                writeString(h, " w2c="); writeDecimal(h, (w[0x2c / 4] & mask) != 0);
                writeString(h, " w30="); writeDecimal(h, (w[0x30 / 4] & mask) != 0);
                writeString(h, " kill="); writeDecimal(h, (w[0x34 / 4] & mask) != 0);
                writeString(h, "\n");
                if (blk == last) break;
            }
        }
        CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) pcompHook(void)
{
    __asm {
        pushfd
        pushad
        push ecx
        call pcompLog
        add esp, 4
        popad
        popfd
        sub esp, 0x14
        push ebx
        push ebp
        jmp dword ptr [g_pcompReturn]
    }
}


/* Constant-piece def markers (regalloc.md, "Def markers cut a constant
 * piece", lane OM11): 0x3e86c builds an opcode-0x1b tuple whose +0x14 set
 * names the live-range records it defines; 0x3f9f7 (from the piece split
 * 0x3ff0f and 0x40472/0x4051e) and 0x3ffc4 (from the commit path at
 * 0x2414d and 0x3fcbf..0x3fe74) insert it. HOMM3_VC6_MK1B_TRACE logs each
 * creation ("mk1b ret= ret2= set=", the return address, a deeper stack
 * word and the first set words); read-only. */
static void *g_mk1bReturn;
static void __cdecl mk1bLog(unsigned long *regs)
{
    const unsigned long *esp0 = (const unsigned long *)((const char *)regs + 36);
    const unsigned long *set = (const unsigned long *)regs[6];
    HANDLE h; DWORD lastError; int i;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "mk1b ret="); writeHex(h, esp0[0] - (unsigned long)g_real);
        writeString(h, " ret2="); writeHex(h, esp0[4] - (unsigned long)g_real);
        writeString(h, " set=");
        for (i = 0; i < 8 && !IsBadReadPtr(set + i, 4); ++i) { writeHex(h, set[i]); writeString(h, ","); }
        writeString(h, "\n");
        CloseHandle(h);
    }
    SetLastError(lastError);
}
static void __declspec(naked) mk1bHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push eax
        call mk1bLog
        add esp, 4
        popad
        popfd
        push esi
        mov esi, ecx
        mov cl, 0x1b
        jmp dword ptr [g_mk1bReturn]
    }
}


/* Kill bits of the constant-piece dataflow (regalloc.md, "Def markers cut a
 * constant piece", lane OM11): 0x3eb6e scans each block's tuples and sets a
 * record's +0x34 bit at the first def of the record that precedes any use
 * (0x3ed13, an operand of the tuple's +0x1c list without a 0x0f flag) or at
 * an opcode-0x1b marker naming it (0x3ec98). HOMM3_VC6_DEF_TRACE logs both
 * ("pdef block= tuple= op= rec= sym= mask= oflags=", "pdef1b block= tuple=
 * op= set="); read-only. */
static void *g_pdefReturn;
static void *g_pdef1bReturn;
static void __cdecl pdefLog(unsigned long *regs, unsigned long kind)
{
    /* pushad layout: EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX; then pushfd */
    const unsigned char *tuple = (const unsigned char *)regs[0];
    const unsigned char *operand = (const unsigned char *)regs[5];
    const unsigned long *origEsp = (const unsigned long *)((const char *)regs + 36);
    HANDLE h; DWORD lastError;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, kind ? "pdef1b block=" : "pdef block=");
        writeHex(h, origEsp[0x2c / 4]);
        writeString(h, " tuple="); writeHex(h, (unsigned long)tuple);
        writeString(h, " op="); writeHex(h, tuple[8]);
        if (kind) {
            writeString(h, " set="); writeHex(h, regs[7]);
        } else {
            const unsigned char *rec = *(const unsigned char *const *)(operand + 0x18);
            writeString(h, " rec="); writeHex(h, (unsigned long)rec);
            writeString(h, " sym="); writeHex(h, *(const unsigned long *)rec);
            writeString(h, " mask="); writeHex(h, regs[6]);
            writeString(h, " oflags="); writeHex(h, operand[0x10]);
        }
        writeString(h, "\n");
        CloseHandle(h);
    }
    SetLastError(lastError);
}
static void __declspec(naked) pdefHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 0
        push eax
        call pdefLog
        add esp, 8
        popad
        popfd
        mov eax, dword ptr [esp + 0x1c]
        or eax, ecx
        jmp dword ptr [g_pdefReturn]
    }
}
static void __declspec(naked) pdef1bHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 1
        push eax
        call pdefLog
        add esp, 8
        popad
        popfd
        mov ecx, dword ptr [esp + 0x10]
        mov dword ptr [edi + 0x1c], eax
        jmp dword ptr [g_pdef1bReturn]
    }
}

/* Priority accumulation (regalloc.md section 3b): the per-class pass at
 * 0x22463 walks the basic blocks (EBP) and, for each symbol in its live
 * list (EAX, chained at +0x14), adds ESI x the block's reference count
 * (+0x18) to the priority (+0x0c) when the symbol is referenced in the block
 * (0x22d4c and 0x22d6b), else subtracts ESI (0x22d99). ESI is the block's
 * weight times its live-symbol count. Logged as
 * "prio root= sym= block= depth= mult= refs= kind=ref|live"; read-only. */
static void *g_prioRefReturn;
static void *g_prioRef2Return;
static void *g_prioLiveTarget;

static void __cdecl prioUpdate(unsigned long *regs, unsigned long kind)
{
    /* pushad layout: EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX */
    unsigned char *sym = (unsigned char *)regs[7];
    unsigned char *block = (unsigned char *)regs[2];
    HANDLE h;
    DWORD lastError;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "prio root="); writeHex(h, g_root);
        writeString(h, " sym="); writeHex(h, (unsigned long)sym);
        writeString(h, " block="); writeHex(h, (unsigned long)block);
        writeString(h, " depth="); writeDecimal(h, block ? block[0x6e] : 0);
        writeString(h, " mult="); writeSignedDecimal(h, (long)regs[1]);
        writeString(h, " refs="); writeSignedDecimal(h, *(long *)(sym + 0x18));
        writeString(h, " before="); writeSignedDecimal(h, *(long *)(sym + 0x0c));
        writeString(h, kind ? " kind=ref\n" : " kind=live\n");
        CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) prioRefHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 1
        push eax
        call prioUpdate
        add esp, 8
        popad
        popfd
        mov edi, esi
        mov ebx, [eax + 0x0c]
        jmp dword ptr [g_prioRefReturn]
    }
}

static void __declspec(naked) prioRef2Hook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 1
        push eax
        call prioUpdate
        add esp, 8
        popad
        popfd
        and cl, 0xef
        mov edx, [eax + 0x0c]
        jmp dword ptr [g_prioRef2Return]
    }
}

static void __declspec(naked) prioLiveHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 0
        push eax
        call prioUpdate
        add esp, 8
        popad
        popfd
        sub [eax + 0x0c], esi
        jmp dword ptr [g_prioLiveTarget]
    }
}

/* Priority override (state-oracle.md): the allocation driver calls the
 * per-class priority pass 0x22463 at 0x2d4c7 and builds the descending
 * coloring list from the symbol hash afterwards (0x2450d at 0x2d504, insert
 * 0x2371a). HOMM3_VC6_PRIO_ADD="handlehex:delta,..." adds a signed delta to
 * the priority (+0x0c) of the selected root's back-end symbol with that
 * handle (+0x1c) right after each pass that recomputed it, as a source with
 * that much more (or less) weight for the value would. C2 then orders and
 * colors every group itself. Logged as "prioadd root= handle= before= after=".
 * Diagnostic only. */
#define PRIO_ADD_MAX 32
static struct { unsigned long handle; long delta; long applied; int set; } g_prioAdd[PRIO_ADD_MAX];
static unsigned g_prioAddCount;
static unsigned long g_prioAddRoot;
static void *g_prioAddReturn;
static unsigned long g_prioAddSlot;

static void loadPrioAdd(void)
{
    static char text[1024];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_PRIO_ADD", text, sizeof text);
    unsigned long handle = 0, i;
    long value = 0, sign = 1;
    int seenColon = 0;
    if (!n || n >= sizeof text) return;
    for (i = 0; i <= n; ++i) {
        char c = i < n ? text[i] : ',';
        if (c == ':') { seenColon = 1; continue; }
        if (c == ',' || c == ' ') {
            if (seenColon && handle && g_prioAddCount < PRIO_ADD_MAX) {
                g_prioAdd[g_prioAddCount].handle = handle;
                g_prioAdd[g_prioAddCount].delta = sign * value;
                ++g_prioAddCount;
            }
            handle = 0; value = 0; sign = 1; seenColon = 0;
            continue;
        }
        if (!seenColon) {
            unsigned long d = (c >= '0' && c <= '9') ? (unsigned long)(c - '0')
                : (c >= 'a' && c <= 'f') ? (unsigned long)(c - 'a' + 10)
                : (c >= 'A' && c <= 'F') ? (unsigned long)(c - 'A' + 10) : 99;
            if (d != 99) handle = handle * 16 + d;
        } else if (c == '-') {
            sign = -1;
        } else if (c >= '0' && c <= '9') {
            value = value * 10 + (c - '0');
        }
    }
}

static void __cdecl prioAdjust(void)
{
    unsigned i;
    unsigned char **buckets;
    DWORD lastError;
    if (!g_selected || !g_prioAddCount) return;
    lastError = GetLastError();
    if (g_prioAddRoot != g_root) {
        g_prioAddRoot = g_root;
        for (i = 0; i < g_prioAddCount; ++i) g_prioAdd[i].set = 0;
    }
    buckets = (unsigned char **)((char *)g_real + 0x9d88c);
    for (i = 0; i < g_prioAddCount; ++i) {
        unsigned char *sym = buckets[g_prioAdd[i].handle & 0x3ff];
        unsigned depth = 0;
        while (sym && depth++ < 4096 && *(unsigned long *)(sym + 0x1c) != g_prioAdd[i].handle)
            sym = *(unsigned char **)(sym + 0x2c);
        if (!sym || depth >= 4096) continue;
        /* a pass that did not recompute this symbol leaves our value */
        if (g_prioAdd[i].set && *(long *)(sym + 0x0c) == g_prioAdd[i].applied) continue;
        {
            long before = *(long *)(sym + 0x0c);
            HANDLE h;
            *(long *)(sym + 0x0c) = before + g_prioAdd[i].delta;
            g_prioAdd[i].applied = before + g_prioAdd[i].delta;
            g_prioAdd[i].set = 1;
            h = logOpen();
            if (h != INVALID_HANDLE_VALUE) {
                writeString(h, "prioadd root="); writeHex(h, g_root);
                writeString(h, " handle="); writeHex(h, g_prioAdd[i].handle);
                writeString(h, " before="); writeSignedDecimal(h, before);
                writeString(h, " after="); writeSignedDecimal(h, g_prioAdd[i].applied);
                writeString(h, "\n"); CloseHandle(h);
            }
        }
    }
    SetLastError(lastError);
}

static void __declspec(naked) prioAddHook(void)
{
    __asm {
        pushfd
        pushad
        call prioAdjust
        popad
        popfd
        mov eax, dword ptr [g_prioAddSlot]
        mov eax, dword ptr [eax + ebp]
        jmp dword ptr [g_prioAddReturn]
    }
}

/* Stack bins (regalloc.md, "Stack-slot sharing has a separate interference
 * graph" and "Stack-bin priorities have unstable ties"). AssignStackBins
 * (0x49846) walks the back-end symbol list at 0x9f220 (+0x2c next): every
 * parameter (kind 5 at +4) opens a bin of its own, then every other stack
 * value, in list order, joins the first bin in array order whose size holds
 * it and whose interference set does not name it, or opens a new bin. A
 * frame over 0x80 bytes then sorts the movable bins (0x5ac90, key
 * 1000 * refs / size, unstable ties), and the walk from 0x49a68 gives homes
 * in array order. Bin records are five dwords under 0x9f228 (count 0x9f224):
 * +0 member set, +4 interference set, +8 size, +0xc counted references.
 * HOMM3_VC6_BIN_TRACE logs the symbol list at entry ("binvar") and every bin
 * at the home walk ("bin"). HOMM3_VC6_BIN_FIRST="handlehex,..." moves those
 * symbols to the head of the list, so they choose their bins first (the
 * membership a creation-order change would give). HOMM3_VC6_BIN_SWAP=
 * "i:j,..." exchanges bins i and j before the homes are given (the order a
 * priority or tie change would give). Diagnostic only (state-oracle.md). */
#define BIN_EDIT_MAX 32
static unsigned long g_binFirst[BIN_EDIT_MAX];
static unsigned g_binFirstCount;
static struct { unsigned long a, b; } g_binSwap[BIN_EDIT_MAX];
static unsigned g_binSwapCount;
static int g_binTrace;
static void *g_binEntryReturn;
static void *g_binJoinReturn;
static unsigned long g_binCountSlot;

static void loadBinKnobs(void)
{
    static char text[1024];
    DWORD n;
    unsigned long i, a = 0, b = 0;
    int second = 0, any = 0;
    char flag[4];
    g_binTrace = GetEnvironmentVariableA("HOMM3_VC6_BIN_TRACE", flag, sizeof flag) != 0;
    n = GetEnvironmentVariableA("HOMM3_VC6_BIN_FIRST", text, sizeof text);
    if (n && n < sizeof text) {
        for (i = 0; i <= n; ++i) {
            char c = i < n ? text[i] : ',';
            unsigned long d = (c >= '0' && c <= '9') ? (unsigned long)(c - '0')
                : (c >= 'a' && c <= 'f') ? (unsigned long)(c - 'a' + 10)
                : (c >= 'A' && c <= 'F') ? (unsigned long)(c - 'A' + 10) : 99;
            if (d != 99) { a = a * 16 + d; any = 1; continue; }
            if ((c == ',' || c == ' ') && any && g_binFirstCount < BIN_EDIT_MAX)
                g_binFirst[g_binFirstCount++] = a;
            a = 0; any = 0;
        }
    }
    n = GetEnvironmentVariableA("HOMM3_VC6_BIN_SWAP", text, sizeof text);
    if (n && n < sizeof text) {
        a = b = 0; second = 0; any = 0;
        for (i = 0; i <= n; ++i) {
            char c = i < n ? text[i] : ',';
            if (c >= '0' && c <= '9') {
                if (second) b = b * 10 + (unsigned long)(c - '0'); else a = a * 10 + (unsigned long)(c - '0');
                any = 1;
            } else if (c == ':') {
                second = 1;
            } else if (c == ',' || c == ' ') {
                if (any && second && g_binSwapCount < BIN_EDIT_MAX) {
                    g_binSwap[g_binSwapCount].a = a;
                    g_binSwap[g_binSwapCount].b = b;
                    ++g_binSwapCount;
                }
                a = b = 0; second = 0; any = 0;
            }
        }
    }
}

static void writeSymbolName(HANDLE h, const unsigned char *sym)
{
    const char *name;
    if (!sym || IsBadReadPtr(sym, 0x40)) { writeString(h, "?"); return; }
    writeHex(h, *(const unsigned long *)(sym + 0x1c));
    name = *(const char **)(sym + 0x18);
    if (name && !IsBadStringPtrA(name, 128)) { writeString(h, "/"); writeString(h, name); }
}

static void __cdecl binEntry(void)
{
    unsigned char **head = (unsigned char **)((char *)g_real + 0x9f220);
    unsigned i;
    DWORD lastError;
    if (!g_selected || (!g_binFirstCount && !g_binTrace)) return;
    lastError = GetLastError();
    for (i = g_binFirstCount; i-- > 0; ) {
        unsigned char *prev = 0, *sym = *head;
        unsigned depth = 0;
        while (sym && depth++ < 65536 && *(unsigned long *)(sym + 0x1c) != g_binFirst[i]) {
            prev = sym;
            sym = *(unsigned char **)(sym + 0x2c);
        }
        if (!sym || !prev) continue;
        *(unsigned char **)(prev + 0x2c) = *(unsigned char **)(sym + 0x2c);
        *(unsigned char **)(sym + 0x2c) = *head;
        *head = sym;
    }
    if (g_binTrace) {
        HANDLE h = logOpen();
        unsigned char *sym = *head;
        unsigned n = 0;
        if (h != INVALID_HANDLE_VALUE) {
            while (sym && n < 65536) {
                writeString(h, "binvar root="); writeHex(h, g_root);
                writeString(h, " n="); writeDecimal(h, n++);
                writeString(h, " kind="); writeDecimal(h, sym[4]);
                writeString(h, " sym="); writeHex(h, *(unsigned long *)(sym + 0x1c));
                /* 0x1fc89 keeps the list sorted by size (+0x20) and, within a
                 * size, by the accumulated reference weight (+0x34) */
                writeString(h, " size="); writeDecimal(h, *(unsigned long *)(sym + 0x20));
                writeString(h, " weight="); writeDecimal(h, *(unsigned long *)(sym + 0x34));
                {
                    /* the stack symbol's +0x38 indexes the variable table
                     * 0x9f218, whose record names the back-end symbol */
                    unsigned char **vars = *(unsigned char ***)((char *)g_real + 0x9f218);
                    unsigned long index = *(unsigned long *)(sym + 0x38);
                    writeString(h, " var="); writeDecimal(h, index);
                    if (vars && !IsBadReadPtr(vars + index, 4) && vars[index]
                        && !IsBadReadPtr(vars[index], 4)) {
                        writeString(h, " as=");
                        writeSymbolName(h, *(unsigned char **)vars[index]);
                    }
                }
                writeString(h, "\n");
                sym = *(unsigned char **)(sym + 0x2c);
            }
            CloseHandle(h);
        }
    }
    SetLastError(lastError);
}

static void writeBinMembers(HANDLE h, const unsigned long *set)
{
    const unsigned long *node;
    unsigned char **vars = *(unsigned char ***)((char *)g_real + 0x9f218);
    unsigned count = 0;
    if (!set || IsBadReadPtr(set, 4)) return;
    for (node = (const unsigned long *)set[0]; node && count < 4096; node = (const unsigned long *)node[1]) {
        unsigned long bit;
        if (IsBadReadPtr(node, 12)) return;
        for (bit = 0; bit < 32; ++bit) {
            unsigned char *var;
            if (!(node[2] & (1ul << bit))) continue;
            var = vars[node[0] + bit];
            writeString(h, count++ ? "," : " members=");
            writeDecimal(h, node[0] + bit);
            writeString(h, ":");
            if (var && !IsBadReadPtr(var, 4)) writeSymbolName(h, *(unsigned char **)var);
        }
    }
}

static void __cdecl binJoin(void)
{
    unsigned long *bins = *(unsigned long **)((char *)g_real + 0x9f228);
    unsigned long count = *(unsigned long *)((char *)g_real + 0x9f224);
    unsigned long fixed = *(unsigned long *)((char *)g_real + 0x9f21c);
    unsigned i, k;
    DWORD lastError;
    if (!g_selected || (!g_binSwapCount && !g_binTrace)) return;
    lastError = GetLastError();
    for (i = 0; i < g_binSwapCount; ++i) {
        unsigned long a = g_binSwap[i].a, b = g_binSwap[i].b, t;
        if (a >= count || b >= count || a == b) continue;
        for (k = 0; k < 5; ++k) {
            t = bins[a * 5 + k]; bins[a * 5 + k] = bins[b * 5 + k]; bins[b * 5 + k] = t;
        }
    }
    if (g_binTrace) {
        HANDLE h = logOpen();
        if (h != INVALID_HANDLE_VALUE) {
            for (i = 0; i < count; ++i) {
                unsigned long *bin = bins + i * 5;
                writeString(h, "bin root="); writeHex(h, g_root);
                writeString(h, " i="); writeDecimal(h, i);
                writeString(h, i < fixed ? " fixed" : " movable");
                writeString(h, " size="); writeDecimal(h, bin[2]);
                writeString(h, " refs="); writeDecimal(h, bin[3]);
                writeString(h, " key=");
                writeDecimal(h, bin[2] ? bin[3] * 1000 / bin[2] : 0);
                writeBinMembers(h, (const unsigned long *)bin[0]);
                writeString(h, "\n");
            }
            CloseHandle(h);
        }
    }
    SetLastError(lastError);
}

/* Every reference AssignStackBins' list counts (0x1fc89, called by the
 * tuple walk 0x32170 and its opcode-0x15 arms): "binref root= sym= kind=
 * weight= ret= tuple= op=", in the order the walk meets them, so the order
 * in which two symbols reach one weight can be read off (the list keeps
 * the first to reach it ahead). `weight` is the symbol's weight before
 * this reference; `ret` the caller's return address as a C2 offset. */
static void *g_binRefReturn;

static void __cdecl binRef(unsigned char *sym, unsigned long ret, unsigned char *tuple)
{
    HANDLE h;
    DWORD lastError;
    if (!g_selected || !g_binTrace) return;
    if (!sym || IsBadReadPtr(sym, 0x38)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "binref root="); writeHex(h, g_root);
        writeString(h, " sym="); writeHex(h, *(unsigned long *)(sym + 0x1c));
        writeString(h, " kind="); writeDecimal(h, sym[4]);
        writeString(h, " weight="); writeDecimal(h, *(unsigned long *)(sym + 0x34));
        writeString(h, " ret="); writeHex(h, ret - (unsigned long)g_real);
        writeString(h, " tuple="); writeHex(h, (unsigned long)tuple);
        if (tuple && !IsBadReadPtr(tuple, 0x14)) {
            writeString(h, " op="); writeHex(h, tuple[8]);
            writeString(h, " line="); writeHex(h, *(unsigned long *)(tuple + 0x10));
        }
        writeString(h, "\n");
        CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) binRefHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, dword ptr [esp + 0x24]
        push ebx
        push eax
        push ecx
        call binRef
        add esp, 0xc
        popad
        popfd
        push ebp
        push esi
        push edi
        mov edi, edx
        jmp dword ptr [g_binRefReturn]
    }
}

static void __declspec(naked) binEntryHook(void)
{
    __asm {
        pushfd
        pushad
        call binEntry
        popad
        popfd
        sub esp, 0x14
        mov eax, dword ptr [g_binCountSlot]
        mov eax, dword ptr [eax]
        jmp dword ptr [g_binEntryReturn]
    }
}

static void __declspec(naked) binJoinHook(void)
{
    __asm {
        pushfd
        pushad
        call binJoin
        popad
        popfd
        mov eax, dword ptr [esp + 0x1c]
        xor ebx, ebx
        jmp dword ptr [g_binJoinReturn]
    }
}

/* Two-register memory operands (regalloc.md 6a/6b, B18). An address tuple
 * of opcode 0x14d is [base + index*scale + disp]: +0x28 the base operand,
 * +0x2c the index operand (operand+0x18 -> symbol, handle at +0x1c), the
 * low nibble of +0x10 log2(scale), +0x24 the displacement (the /FA listing
 * printer 0x752ce reads them so). Four places turn an address into that
 * form with `mov dword [esi+4], 0x14d` after both operands are set:
 * 0x31929 (address substitution), 0x5332a, 0x7a7a4 and 0x7a98d. Each is
 * hooked; HOMM3_VC6_ADDR_TRACE logs every such tuple of the selected root
 * ("addr root= n= site= base= index= scale="), HOMM3_VC6_ADDR_SWAP="n,..."
 * exchanges base and index of the n-th scale-1 tuple as it is formed, as an
 * IL sum with its operands the other way round would. Diagnostic only. */
#define ADDR_SWAP_MAX 64
static unsigned long g_addrSwap[ADDR_SWAP_MAX];
static unsigned g_addrSwapCount;
static int g_addrTrace;
static unsigned long g_addrIndex;
static void *g_addrReturn[4];
static const unsigned long g_addrSite[4] = {0x31929, 0x5332a, 0x7a7a4, 0x7a98d};

static void loadAddrKnobs(void)
{
    static char text[1024];
    char flag[4];
    DWORD n;
    unsigned long i, v = 0;
    int any = 0;
    g_addrTrace = GetEnvironmentVariableA("HOMM3_VC6_ADDR_TRACE", flag, sizeof flag) != 0;
    n = GetEnvironmentVariableA("HOMM3_VC6_ADDR_SWAP", text, sizeof text);
    if (!n || n >= sizeof text) return;
    for (i = 0; i <= n; ++i) {
        char c = i < n ? text[i] : ',';
        if (c >= '0' && c <= '9') { v = v * 10 + (unsigned long)(c - '0'); any = 1; continue; }
        if (any && g_addrSwapCount < ADDR_SWAP_MAX) g_addrSwap[g_addrSwapCount++] = v;
        v = 0; any = 0;
    }
}

static unsigned long operandHandle(const unsigned char *operand)
{
    const unsigned char *sym;
    if (!operand || IsBadReadPtr(operand, 0x1c)) return 0;
    sym = *(const unsigned char **)(operand + 0x18);
    if (!sym || IsBadReadPtr(sym, 0x20)) return 0;
    return *(const unsigned long *)(sym + 0x1c);
}

static void __cdecl addrTuple(unsigned long site, unsigned char *tuple)
{
    unsigned i;
    int swapped = 0;
    DWORD lastError;
    if (!g_selected) return;
    lastError = GetLastError();
    ++g_addrIndex;
    if (!(tuple[0x10] & 0xf)) {
        for (i = 0; i < g_addrSwapCount; ++i) {
            if (g_addrSwap[i] == g_addrIndex) {
                unsigned long t = *(unsigned long *)(tuple + 0x28);
                *(unsigned long *)(tuple + 0x28) = *(unsigned long *)(tuple + 0x2c);
                *(unsigned long *)(tuple + 0x2c) = t;
                swapped = 1;
                break;
            }
        }
    }
    if (g_addrTrace) {
        HANDLE h = logOpen();
        if (h != INVALID_HANDLE_VALUE) {
            writeString(h, "addr root="); writeHex(h, g_root);
            writeString(h, " n="); writeDecimal(h, g_addrIndex);
            writeString(h, " site="); writeHex(h, g_addrSite[site]);
            writeString(h, " base="); writeHex(h, operandHandle(*(unsigned char **)(tuple + 0x28)));
            writeString(h, " index="); writeHex(h, operandHandle(*(unsigned char **)(tuple + 0x2c)));
            writeString(h, " scale="); writeDecimal(h, tuple[0x10] & 0xf);
            if (swapped) writeString(h, " swapped");
            writeString(h, "\n"); CloseHandle(h);
        }
    }
    SetLastError(lastError);
}

#define ADDR_HOOK(k) \
static void __declspec(naked) addrHook##k(void) \
{ \
    __asm { mov dword ptr [esi + 4], 0x14d } \
    __asm { pushfd } \
    __asm { pushad } \
    __asm { push esi } \
    __asm { push k } \
    __asm { call addrTuple } \
    __asm { add esp, 8 } \
    __asm { popad } \
    __asm { popfd } \
    __asm { jmp dword ptr [g_addrReturn + 4 * k] } \
}
ADDR_HOOK(0)
ADDR_HOOK(1)
ADDR_HOOK(2)
ADDR_HOOK(3)

/* Storage-kind trace (state-oracle.md, "Linkage"). The operand
 * substitution routine 0x70c7 asks at 0x7365 whether the replacement's
 * symbol (EAX) is of kind 7, and at 0x74d8 whether the original (EBP) is
 * too: a kind-7 replacement is refused unless both are. With
 * HOMM3_VC6_KIND_TRACE set, every such test of the selected root is logged
 * with both symbols' kind (+4) and name (+0x18); the test itself is replayed
 * unchanged. */
static int g_kindTrace;
static void *g_kindNext, *g_kindTaken;

static void writeSymbolBrief(HANDLE h, const char *label, const unsigned char *sym)
{
    writeString(h, label);
    if (!sym || IsBadReadPtr(sym, 0x20)) { writeString(h, "-"); return; }
    writeDecimal(h, sym[4]);
    writeString(h, ":"); writeHex(h, *(const unsigned long *)(sym + 0x1c));
    {
        const char *name = *(const char *const *)(sym + 0x18);
        if (name && !IsBadStringPtrA(name, 256)) { writeString(h, ":"); writeString(h, name); }
    }
}

static void __cdecl kindTest(const unsigned char *replacement, const unsigned char *original)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "kind root="); writeHex(h, g_root);
        writeSymbolBrief(h, " replacement=", replacement);
        writeSymbolBrief(h, " original=", original);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) kindHook(void)
{
    __asm {
        pushfd
        pushad
        push ebp
        push eax
        call kindTest
        add esp, 8
        popad
        popfd
        cmp byte ptr [eax + 4], 7
        je taken
        jmp dword ptr [g_kindNext]
    taken:
        jmp dword ptr [g_kindTaken]
    }
}

/* Constant-pseudo trace (handle-period.md, decision-forcing.md). Before
 * register allocation buildLiveRanges gives each distinct constant operand
 * a pseudo: findOrAddConstantPseudo (0x2c6ce, ECX the using tuple, EDX the
 * operand: kind +8, value +0x18) inserts a 0x149 load of it ahead of the
 * use, and releaseUnusedPseudos (0x2cdf4) drops every pseudo whose use
 * count (pseudo+0x30 -> +0x14) is below 1 at 0x2ce61. With
 * HOMM3_VC6_CONST_TRACE set, both are logged for the selected root
 * (`cpseudo use` / `cpseudo keep|drop`); nothing is changed. */
static int g_constTrace;
static void *g_constUseReturn, *g_constKeepReturn;

static void writeOperandBrief(HANDLE h, const unsigned char *op)
{
    if (!op || IsBadReadPtr(op, 0x20)) { writeString(h, "?"); return; }
    writeDecimal(h, op[8]);
    writeString(h, ":"); writeHex(h, *(const unsigned long *)(op + 0x18));
    if (op[8] != 7) {
        const unsigned char *sym = *(const unsigned char *const *)(op + 0x14);
        if (sym && !IsBadReadPtr(sym, 0x20)) {
            const char *name = *(const char *const *)(sym + 0x18);
            if (name && !IsBadStringPtrA(name, 256)) { writeString(h, ":"); writeString(h, name); }
        }
    }
}

static void __cdecl constUse(const unsigned char *tuple, const unsigned char *op)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "cpseudo use tuple="); writeHex(h, (unsigned long)tuple);
        if (tuple && !IsBadReadPtr(tuple, 8)) {
            writeString(h, " op="); writeHex(h, *(const unsigned long *)(tuple + 4));
        }
        writeString(h, " const="); writeOperandBrief(h, op);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __cdecl constKeep(const unsigned char *pseudo)
{
    DWORD lastError;
    HANDLE h;
    const unsigned char *use;
    if (!g_selected || !pseudo || IsBadReadPtr(pseudo, 0x34)) return;
    use = *(const unsigned char *const *)(pseudo + 0x30);
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        long count = use && !IsBadReadPtr(use, 0x18) ? *(const long *)(use + 0x14) : -999;
        writeString(h, count >= 1 ? "cpseudo keep" : "cpseudo drop");
        writeString(h, " pseudo="); writeHex(h, (unsigned long)pseudo);
        writeString(h, " handle="); writeHex(h, *(const unsigned long *)(pseudo + 0x1c));
        writeString(h, " count="); writeDecimal(h, (unsigned long)count);
        if (use && !IsBadReadPtr(use, 0x10)) {
            const unsigned char *range = *(const unsigned char *const *)(use + 0xc);
            if (range && !IsBadReadPtr(range, 0x20)) {
                writeString(h, " key="); writeHex(h, *(const unsigned long *)(range + 0x1c));
                writeString(h, " range="); writeHex(h, (unsigned long)range);
            }
        }
        writeString(h, " const=");
        writeOperandBrief(h, *(const unsigned char *const *)(pseudo + 0x28));
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) constUseHook(void)
{
    __asm {
        pushfd
        pushad
        push edx
        push ecx
        call constUse
        add esp, 8
        popad
        popfd
        push ebp
        mov ebp, esp
        sub esp, 20h
        jmp dword ptr [g_constUseReturn]
    }
}

static void __declspec(naked) constKeepHook(void)
{
    __asm {
        pushfd
        pushad
        push esi
        call constKeep
        add esp, 4
        popad
        popfd
        mov eax, dword ptr [esi + 30h]
        cmp dword ptr [eax + 14h], ebp
        jmp dword ptr [g_constKeepReturn]
    }
}

/* Operand-pair trace of the commutative combiner (behavior-catalog.md D29).
 * 0xe268 walks an n-ary operator node (opcode +4, kind byte +8, type word
 * +0xa, first operand +0x18, next operand +0) and at 0xe2ff asks 0xe407
 * whether two unwrapped operands are the same tree (0xf6f4) without side
 * effects (0x48661); a yes rewrites the node at 0x4bd84. With
 * HOMM3_VC6_TREE_TRACE set, every such question of the selected root is
 * logged with the node, both operands and the answer; the call itself is
 * replayed unchanged. */
static int g_treeTrace;
static void *g_treeCompare, *g_treeReturn;

static void writeTree(HANDLE h, const unsigned char *n, int depth)
{
    unsigned long kind;
    if (!n || IsBadReadPtr(n, 0x1c)) { writeString(h, "?"); return; }
    kind = n[8];
    writeString(h, "("); writeHex(h, *(const unsigned long *)(n + 4));
    writeString(h, "/"); writeDecimal(h, kind);
    writeString(h, "/"); writeHex(h, *(const unsigned short *)(n + 0xa));
    if (kind >= 1 && kind <= 11) {
        const unsigned char *sym = *(const unsigned char *const *)(n + 0x14);
        writeString(h, " "); writeHex(h, (unsigned long)sym);
        writeString(h, ":"); writeHex(h, *(const unsigned long *)(n + 0x18));
        if ((kind == 1 || kind == 2) && sym && !IsBadReadPtr(sym, 0x20)) {
            writeString(h, " h"); writeHex(h, *(const unsigned long *)(sym + 0x1c));
            writeString(h, "k"); writeDecimal(h, sym[4]);
        }
    } else if (depth < 12) {
        const unsigned char *c = *(const unsigned char *const *)(n + 0x18);
        int count = 0;
        while (c && !IsBadReadPtr(c, 0x1c) && count++ < 12) {
            writeString(h, " "); writeTree(h, c, depth + 1);
            c = *(const unsigned char *const *)c;
        }
    }
    writeString(h, ")");
}

static void __cdecl treePair(const unsigned char *a, const unsigned char *b,
                             const unsigned char *node, unsigned long op)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "tree root="); writeHex(h, g_root);
        writeString(h, " op="); writeHex(h, op);
        writeString(h, " node="); writeTree(h, node, 0);
        writeString(h, " a="); writeTree(h, a, 0);
        writeString(h, " b="); writeTree(h, b, 0);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __cdecl treeAnswer(unsigned long answer)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "tree-answer "); writeDecimal(h, answer);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) treeHook(void)
{
    __asm {
        pushfd
        pushad
        push esi
        push ebx
        push edx
        push ecx
        call treePair
        add esp, 16
        popad
        popfd
        call dword ptr [g_treeCompare]
        pushfd
        pushad
        push eax
        call treeAnswer
        add esp, 4
        popad
        popfd
        jmp dword ptr [g_treeReturn]
    }
}

/* Symbol-record life (behavior-catalog.md D29). Kind-4/5 symbols (locals,
 * temporaries, field symbols) are released by 0x3b10 onto the LIFO list
 * 0x9bc84 and keep their key (+0x1c); the allocator 0x1da6 takes that
 * list's head (0x1e47) before a fresh arena record (0x1e2b). A field
 * symbol's key feeds its operand-rank hash, so which released temporary a
 * new field symbol replaces decides operand orders. With
 * HOMM3_VC6_SYM_TRACE set, every release, reuse and fresh record of the
 * selected root is logged with key, kind, type and the caller. */
static int g_symTrace;
static void *g_symFreeReturn, *g_symReuseReturn, *g_symFreshReturn;
static unsigned long *g_symFreeHead, *g_symArenaContext;

static void __cdecl symEvent(const unsigned char *sym, unsigned long caller,
                             unsigned long what)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected || !sym || IsBadReadPtr(sym, 0x28)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, what == 0 ? "symlife free key=" : what == 1
                    ? "symlife reuse key=" : "symlife fresh key=");
        writeHex(h, *(const unsigned long *)(sym + 0x1c));
        writeString(h, " kind="); writeDecimal(h, sym[4]);
        writeString(h, " type="); writeHex(h, *(const unsigned short *)(sym + 0x10));
        writeString(h, " size="); writeHex(h, *(const unsigned long *)(sym + 0x20));
        writeString(h, " ret="); writeHex(h, caller - (unsigned long)g_real);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) symFreeHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, dword ptr [esp + 2ch]
        push 0
        push eax
        push esi
        call symEvent
        add esp, 12
        popad
        popfd
        mov eax, dword ptr [g_symFreeHead]
        mov eax, dword ptr [eax]
        jmp dword ptr [g_symFreeReturn]
    }
}

static void __declspec(naked) symReuseHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, dword ptr [esp + 2ch]
        push 1
        push eax
        push esi
        call symEvent
        add esp, 12
        popad
        popfd
        mov edx, dword ptr [esi + 28h]
        mov ecx, 15h
        jmp dword ptr [g_symReuseReturn]
    }
}

static void __declspec(naked) symFreshHook(void)
{
    __asm {
        mov esi, dword ptr [eax + 4]
        pushfd
        pushad
        mov eax, dword ptr [esp + 2ch]
        push 2
        push eax
        push esi
        call symEvent
        add esp, 12
        popad
        popfd
        mov ecx, dword ptr [g_symArenaContext]
        mov ecx, dword ptr [ecx]
        jmp dword ptr [g_symFreshReturn]
    }
}

/* Volatile-register rotation (regalloc.md section 3a). The scratch selector
 * 0x33273 takes its rotating path at 0x332d5, where it loads the cursor
 * 0x9d710: a pointer into the preference table 0xadff4 whose first three
 * entries are EAX, ECX, EDX. Each rotating request of the selected root is
 * logged "rotate root= n= cursor= key= busy=" (cursor = table index 0..2
 * before the request, key = pseudo+0x1c, busy = bit r set when binding[r]
 * of EAX/ECX/EDX is occupied). HOMM3_VC6_ROTATE="n:d,..." advances the
 * cursor by d steps (mod 3) just before request n reads it, as d more (or
 * 3 - d fewer) rotating requests ahead of it would. C2 then decides every
 * later request itself. Diagnostic only (state-oracle.md). */
static void *g_rotateReturn;
static unsigned long *g_cursorSlot;
static unsigned long g_rotateIndex;
static unsigned char g_rotateShift[2048];
static int g_rotateActive;

static void loadRotate(void)
{
    static char text[4096];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_ROTATE", text, sizeof text);
    unsigned long k = 0, d = 0, i;
    int seenColon = 0;
    if (!n || n >= sizeof text) return;
    for (i = 0; i <= n; ++i) {
        char c = i < n ? text[i] : ',';
        if (c >= '0' && c <= '9') {
            if (seenColon) d = d * 10 + (unsigned long)(c - '0');
            else k = k * 10 + (unsigned long)(c - '0');
        } else if (c == ':') {
            seenColon = 1;
        } else if (c == ',' || c == ' ') {
            if (seenColon && k && k < sizeof g_rotateShift && d % 3) {
                g_rotateShift[k] = (unsigned char)(d % 3);
                g_rotateActive = 1;
            }
            k = d = 0; seenColon = 0;
        }
    }
}

static void writeRecord(HANDLE h, const char *label, const unsigned char *at, unsigned words)
{
    unsigned i;
    writeString(h, label);
    if (!at || IsBadReadPtr(at, words * 4)) { writeString(h, "-"); return; }
    for (i = 0; i < words; ++i) {
        if (i) writeString(h, ",");
        writeHex(h, ((const unsigned long *)at)[i]);
    }
}

static unsigned char *g_rotateTuple;

static void __cdecl rotateRequest(unsigned char *pseudo)
{
    unsigned long table, index, shift = 0, busy = 0, r;
    unsigned char **bindings;
    HANDLE h;
    DWORD lastError;
    if (!g_selected) return;
    lastError = GetLastError();
    ++g_rotateIndex;
    table = (unsigned long)g_real + 0xadff4;
    index = (*g_cursorSlot - table) / 4;
    if (g_rotateActive && g_rotateIndex < sizeof g_rotateShift && index < 3) {
        shift = g_rotateShift[g_rotateIndex];
        if (shift) *g_cursorSlot = table + ((index + shift) % 3) * 4;
    }
    bindings = (unsigned char **)((char *)g_real + 0x9d6ec);
    for (r = 1; r <= 3; ++r) if (bindings[r]) busy |= 1ul << r;
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "rotate root="); writeHex(h, g_root);
        writeString(h, " n="); writeDecimal(h, g_rotateIndex);
        writeString(h, " cursor="); writeDecimal(h, index);
        if (shift) { writeString(h, " shift="); writeDecimal(h, shift); }
        writeString(h, " key="); writeHex(h, *(unsigned long *)(pseudo + 0x1c));
        writeString(h, " busy="); writeHex(h, busy);
        {
            /* A named back-end symbol (a local, a parameter, an inlined
             * callee's parameter) keeps its name pointer at +0x18, as the
             * function records traceSymbol prints do; a compiler temporary
             * has none. */
            const char *name = *(const char **)(pseudo + 0x18);
            if (name && !IsBadStringPtrA(name, 128)) {
                writeString(h, " name="); writeString(h, name);
            }
        }
        {
            /* HOMM3_VC6_ROTATE_DUMP: the raw pseudo record and the tuple the
             * local binding walk is binding (EBX at 0x332d5; its opcode word
             * at +4), for naming a temporary's defining expression. */
            char flag[4];
            if (GetEnvironmentVariableA("HOMM3_VC6_ROTATE_DUMP", flag, sizeof flag)) {
                writeRecord(h, " rec=", pseudo, 24);
                writeRecord(h, " tuple=", g_rotateTuple, 16);
            }
        }
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) rotateHook(void)
{
    __asm {
        pushfd
        pushad
        mov dword ptr [g_rotateTuple], ebx
        push edi
        call rotateRequest
        add esp, 4
        popad
        popfd
        mov esi, dword ptr [g_cursorSlot]
        mov esi, dword ptr [esi]
        jmp dword ptr [g_rotateReturn]
    }
}

/* Carried-over back-end state at the start of the selected function
 * (context-variants.md). HOMM3_VC6_SNAPSHOT names a file that receives, on
 * the first selected root only, raw copies of C2's writable image sections
 * (.bssbe, .data, .databe) and the root symbol record, each preceded by a
 * 12-byte header: tag, rva, size. Observation only: nothing is changed. */
static int g_snapshotDone;

static void writeBlock(HANDLE h, unsigned long tag, unsigned long rva,
    const void *data, unsigned long size)
{
    DWORD n;
    unsigned long header[3];
    header[0] = tag; header[1] = rva; header[2] = size;
    WriteFile(h, header, sizeof header, &n, 0);
    WriteFile(h, data, size, &n, 0);
}

static void snapshotState(unsigned char *sym)
{
    char path[MAX_PATH];
    HANDLE h;
    unsigned char *base = (unsigned char *)g_real;
    if (g_snapshotDone) return;
    if (!GetEnvironmentVariableA("HOMM3_VC6_SNAPSHOT", path, sizeof path)) return;
    g_snapshotDone = 1;
    h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    writeBlock(h, 1, 0x99000, base + 0x99000, 0x66d4);
    writeBlock(h, 2, 0xab000, base + 0xab000, 0xe0);
    writeBlock(h, 3, 0xac000, base + 0xac000, 0x2470);
    writeBlock(h, 4, (unsigned long)sym, sym, 0x80);
    CloseHandle(h);
}

/* Diagnostic state transplant (context-variants.md): HOMM3_VC6_STATE_PATCH
 * names a binary file of (rva, value) u32 pairs written into C2's image at
 * the start of the first selected root, after the snapshot. Used only to
 * attribute a CUR/MAX difference to carried state; never a variant source. */
static int g_patchDone;

static void patchState(void)
{
    static unsigned long pairs[4096];
    char path[MAX_PATH];
    HANDLE h;
    DWORD n = 0, i;
    unsigned char *base = (unsigned char *)g_real;
    if (g_patchDone) return;
    if (!GetEnvironmentVariableA("HOMM3_VC6_STATE_PATCH", path, sizeof path)) return;
    g_patchDone = 1;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    ReadFile(h, pairs, sizeof pairs, &n, 0);
    CloseHandle(h);
    for (i = 0; i + 1 < n / 4; i += 2) {
        unsigned long rva = pairs[i];
        if ((rva >= 0x99000 && rva + 4 <= 0x9f6d4) || (rva >= 0xab000 && rva + 4 <= 0xae470))
            *(unsigned long *)(base + rva) = pairs[i + 1];
    }
}

/* Cost-record channel (context-variants.md). HOMM3_VC6_CB_SET is a list
 * "name=cb;name=cb": each symbol whose compiler name contains `name` gets
 * that IL cost in its record (sym+0x6d) when the selected root first meets
 * it (the root itself in traceMain, a callee at its budget test). This
 * emulates a context whose source gives that symbol another cost; C2 then
 * makes every decision itself. "*root*" names the selected root. */
#define CB_SET_MAX 16
static struct { char name[160]; short cb; } g_cbSet[CB_SET_MAX];
static unsigned g_cbSetCount;
static int g_cbSetLoaded;

static void loadCbSet(void)
{
    static char text[4096];
    DWORD n, i;
    unsigned k = 0, j = 0;
    int value = 0, sign = 1, inValue = 0;
    g_cbSetLoaded = 1;
    n = GetEnvironmentVariableA("HOMM3_VC6_CB_SET", text, sizeof text);
    if (!n || n >= sizeof text) return;
    for (i = 0; i <= n && k < CB_SET_MAX; ++i) {
        char c = i < n ? text[i] : ';';
        if (c == ';') {
            if (inValue && j) { g_cbSet[k].name[j] = 0; g_cbSet[k].cb = (short)(sign * value); ++k; }
            j = 0; value = 0; sign = 1; inValue = 0;
        } else if (!inValue && c == '=') {
            inValue = 1;
        } else if (inValue) {
            if (c == '-') sign = -1; else if (c >= '0' && c <= '9') value = value * 10 + (c - '0');
        } else if (j + 1 < sizeof g_cbSet[0].name) {
            g_cbSet[k].name[j++] = c;
        }
    }
    g_cbSetCount = k;
}

static void applyCbSet(unsigned char *sym, int isRoot)
{
    unsigned i;
    const char *name;
    if (!g_cbSetLoaded) loadCbSet();
    if (!g_cbSetCount) return;
    name = *(const char **)(sym + 0x18);
    for (i = 0; i < g_cbSetCount; ++i) {
        if (isRoot ? lstrcmpA(g_cbSet[i].name, "*root*") == 0
                   : (lstrcmpA(g_cbSet[i].name, "*root*") != 0 && contains(name, g_cbSet[i].name)))
            *(short *)(sym + 0x6d) = g_cbSet[i].cb;
    }
}

/* HOMM3_VC6_HASH_DUMP: at the selected main, log every symbol filed in the
 * back-end hash (buckets .bssbe 0x9d88c, key sym+0x1c, chain +0x2c). */
static void dumpHash(void)
{
    char flag[8];
    HANDLE h;
    unsigned b;
    unsigned char **buckets = (unsigned char **)((char *)g_real + 0x9d88c);
    if (!GetEnvironmentVariableA("HOMM3_VC6_HASH_DUMP", flag, sizeof flag)) return;
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) return;
    for (b = 0; b < 1024; ++b) {
        unsigned char *sym = buckets[b];
        unsigned depth = 0;
        while (sym && depth < 4096) {
            writeString(h, "hash "); writeDecimal(h, b);
            writeString(h, " "); writeHex(h, *(unsigned long *)(sym + 0x1c));
            writeString(h, " "); writeHex(h, (unsigned long)sym);
            writeString(h, "\n");
            sym = *(unsigned char **)(sym + 0x2c);
            ++depth;
        }
    }
    CloseHandle(h);
}

static void __cdecl traceMain(unsigned long *body)
{
    HANDLE h;
    DWORD lastError;
    unsigned char *sym = (unsigned char *)body[0];
    g_root = (unsigned long)sym;
    g_selected = contains(*(const char **)(sym+0x18), g_filter);
    g_colorIndex = 0;
    g_rotateIndex = 0;
    g_addrIndex = 0;
    g_mergeIndex = 0;
    g_vetoPairCount = 0;
    if (!g_selected) return;
    lastError = GetLastError();
    snapshotState(sym);
    patchState();
    rearmCover();
    dumpHash();
    applyCbSet(sym, 1);
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) { SetLastError(lastError); return; }
    traceSymbol(h, sym);
    writeString(h, "main "); writeHex(h, g_root);
    writeString(h, " cb="); writeSignedDecimal(h, *(short *)(sym+0x6d));
    writeString(h, " phase="); writeDecimal(h, *(unsigned long *)((char *)g_real+0x9f120));
    writeString(h, " key="); writeHex(h, *(unsigned long *)(sym+0x1c));
    writeString(h, "\n"); CloseHandle(h);
    SetLastError(lastError);
}

/* Compiled-callee state (unstable-state.md): a callee record's +0x14 bit
 * 0x800 is set once C2 has compiled the callee's own body. An inlined body
 * expands differently before and after that (its EH states, for one).
 * HOMM3_VC6_COMPILED=0|1 forces the bit for every callee at every budget
 * test, the order in which every callee body came first or last. */
static long g_compiledValue = -2;

/* Per-root form: HOMM3_VC6_COMPILED_SPEC names a file of lines
 * "root\tcallee\tcallee..." (callees to treat as compiled while that root is
 * being compiled; every other callee of a listed root is treated as not
 * yet compiled). Roots without a line keep C2's own bits. */
#define SPEC_BUCKETS 4096
typedef struct SpecRoot { struct SpecRoot *next; char *root; char **callees; unsigned count; } SpecRoot;
static SpecRoot *g_spec[SPEC_BUCKETS];
static int g_specLoaded;
static SpecRoot *g_specCurrent;
static unsigned long g_specRoot;

static unsigned long nameHash(const char *s)
{
    unsigned long h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h % SPEC_BUCKETS;
}

static void loadCompiledSpec(void)
{
    char path[MAX_PATH];
    HANDLE f;
    DWORD size, n;
    char *text, *line, *end;
    g_specLoaded = 1;
    if (!GetEnvironmentVariableA("HOMM3_VC6_COMPILED_SPEC", path, sizeof path)) return;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    size = GetFileSize(f, 0);
    text = (char *)LocalAlloc(LMEM_FIXED, size + 1);
    ReadFile(f, text, size, &n, 0);
    CloseHandle(f);
    text[n] = 0;
    for (line = text; *line; line = end) {
        SpecRoot *r;
        unsigned count = 0, i;
        char *p;
        for (end = line; *end && *end != '\n'; ++end) if (*end == '\t') ++count;
        if (*end) *end++ = 0;
        if (!*line) continue;
        r = (SpecRoot *)LocalAlloc(LMEM_FIXED, sizeof *r);
        r->callees = (char **)LocalAlloc(LMEM_FIXED, sizeof(char *) * (count + 1));
        r->count = 0;
        r->root = line;
        for (p = line, i = 0; *p; ++p) {
            if (*p == '\t') { *p = 0; r->callees[r->count++] = p + 1; }
        }
        r->next = g_spec[nameHash(r->root)];
        g_spec[nameHash(r->root)] = r;
    }
}

static SpecRoot *specFor(unsigned long root)
{
    SpecRoot *r;
    const char *name;
    if (root == g_specRoot) return g_specCurrent;
    g_specRoot = root;
    g_specCurrent = 0;
    if (!root) return 0;
    name = *(const char **)((unsigned char *)root + 0x18);
    for (r = g_spec[nameHash(name)]; r; r = r->next)
        if (lstrcmpA(r->root, name) == 0) { g_specCurrent = r; break; }
    return g_specCurrent;
}

static void applyCompiled(unsigned char *sym)
{
    SpecRoot *r;
    if (!g_specLoaded) loadCompiledSpec();
    r = specFor(g_root);
    if (r) {
        unsigned i;
        const char *name = *(const char **)(sym + 0x18);
        int compiled = 0;
        for (i = 0; i < r->count; ++i) if (lstrcmpA(r->callees[i], name) == 0) { compiled = 1; break; }
        if (compiled) *(unsigned long *)(sym + 0x14) |= 0x800;
        else *(unsigned long *)(sym + 0x14) &= ~0x800ul;
        return;
    }
    if (g_compiledValue == -2) {
        char text[8];
        DWORD n = GetEnvironmentVariableA("HOMM3_VC6_COMPILED", text, sizeof text);
        g_compiledValue = (n && n < sizeof text) ? (text[0] == '1') : -1;
    }
    if (g_compiledValue == 1) *(unsigned long *)(sym + 0x14) |= 0x800;
    else if (g_compiledValue == 0) *(unsigned long *)(sym + 0x14) &= ~0x800ul;
}

static unsigned long __cdecl traceSite(unsigned long *regs)
{
    HANDLE h;
    DWORD lastError;
    unsigned char *sym = (unsigned char *)regs[0]; /* saved EDI */
    unsigned char *sp = (unsigned char *)(regs[3]+4); /* before pushfd */
    unsigned long *body = *(unsigned long **)(sp+0x1c);
    char action;
    applyCompiled(sym);
    if (!g_selected) return 0;
    lastError = GetLastError();
    applyCbSet(sym, 0);
    {
        /* Diagnostic: HOMM3_VC6_SITE_OR="name:offhex:maskhex" ORs a mask into
         * the callee record at its budget test. */
        char spec[200];
        DWORD n = GetEnvironmentVariableA("HOMM3_VC6_SITE_OR", spec, sizeof spec);
        if (n && n < sizeof spec) {
            char *a = spec, *b = 0, *c = 0;
            unsigned long off = 0, mask = 0;
            DWORD i;
            for (i = 0; i < n; ++i) if (spec[i] == ':') { spec[i] = 0; if (!b) b = spec + i + 1; else c = spec + i + 1; }
            if (b && c && contains(*(const char **)(sym+0x18), a)) {
                for (; *b; ++b) off = off * 16 + (*b <= '9' ? *b - '0' : (*b | 32) - 'a' + 10);
                for (; *c; ++c) mask = mask * 16 + (*c <= '9' ? *c - '0' : (*c | 32) - 'a' + 10);
                *(unsigned long *)(sym + off) |= mask;
            }
        }
    }
    action = g_ruleCount ? forceDecision(*(const char **)((unsigned char *)body[0]+0x18),
                                         *(const char **)(sym+0x18)) : 0;
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) { SetLastError(lastError); return action == 'E' ? 1 : action == 'K' ? 2 : 0; }
    traceSymbol(h, sym);
    writeString(h, "site root="); writeHex(h, g_root);
    writeString(h, " owner="); writeHex(h, body[0]);
    writeString(h, " callee="); writeHex(h, (unsigned long)sym);
    writeString(h, " cb="); writeSignedDecimal(h, *(short *)(sym+0x6d));
    writeString(h, " budget="); writeSignedDecimal(h, *(long *)(sp+0x48));
    writeString(h, " depth="); writeDecimal(h, *(unsigned long *)(sp+0x34));
    writeString(h, " remain="); writeDecimal(h, *(unsigned long *)(sp+0x30));
    writeString(h, " running="); writeSignedDecimal(h, *(long *)((char *)g_real+0x9f234));
    /* ECX is the argument-count gate (1 at 0x19f65; the cold mismatch path
     * 0x93d32 clears it): C2 tests it only after the budget and running
     * checks (0x19faf), so a mismatched site is budget-tested and then
     * refused uncharged. The call tuple's byte +0x12 selects the alternate
     * substitution path at 0x19ae0. */
    writeString(h, " args="); writeDecimal(h, regs[6]);
    writeString(h, " alt="); writeDecimal(h, *((unsigned char *)regs[2] + 0x12));
    {
        char want[160];
        if (GetEnvironmentVariableA("HOMM3_VC6_SITE_DUMP", want, sizeof want)
                && contains(*(const char **)(sym+0x18), want)) {
            unsigned i;
            writeString(h, " record=");
            for (i = 0; i < 0x80; i += 4) { writeHex(h, *(unsigned long *)(sym + i)); writeString(h, ","); }
        }
    }
    if (action) { writeString(h, " force="); writeString(h, action == 'E' ? "E" : "K"); }
    writeString(h, "\n"); CloseHandle(h);
    SetLastError(lastError);
    return action == 'E' ? 1 : action == 'K' ? 2 : 0;
}

/* Collector gate at 0x1a418..0x1a427 precedes size/budget checks.
 * Observe its inputs; passing this one gate does not imply admission. */
static void __cdecl traceCandidate(unsigned char *sym)
{
    HANDLE h;
    DWORD lastError;
    unsigned char *body;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) { SetLastError(lastError); return; }
    body = *g_currentBodySlot;
    traceSymbol(h, sym);
    writeString(h, "candidate root="); writeHex(h, g_root);
    writeString(h, " callee="); writeHex(h, (unsigned long)sym);
    writeString(h, " body_flags="); writeHex(h, *(unsigned long *)(body+0x34));
    writeString(h, " callee_flags="); writeHex(h, *(unsigned long *)(sym+0x73));
    writeString(h, "\n"); CloseHandle(h);
    SetLastError(lastError);
}

static void __declspec(naked) candidateHook(void)
{
    __asm {
        pushfd
        pushad
        push edi
        call traceCandidate
        add esp, 4
        popad
        popfd
        mov ecx, dword ptr [g_currentBodySlot]
        mov ecx, [ecx]
        jmp dword ptr [g_candidateReturn]
    }
}

static void __declspec(naked) mainHook(void)
{
    __asm {
        pushfd
        pushad
        push esi
        call traceMain
        add esp, 4
        popad
        popfd
        mov eax, [esi]
        movsx eax, word ptr [eax+06dh]
        jmp dword ptr [g_mainReturn]
    }
}

static void __declspec(naked) siteHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push eax
        call traceSite
        add esp, 4
        mov dword ptr [g_decision], eax
        popad
        popfd
        mov ax, word ptr [edi+06dh]
        mov esi, [esp+048h]
        cmp dword ptr [g_decision], 1
        je forceExpand
        cmp dword ptr [g_decision], 2
        je forceKeep
        jmp dword ptr [g_siteReturn]
    forceExpand:
        jmp dword ptr [g_expandTarget]
    forceKeep:
        jmp dword ptr [g_keepTarget]
    }
}

/* Context rejection. A site whose call tuple has byte +0x12 set takes the
 * alternate substitution path 0x19ae0 after its budget, running-size and
 * argument tests; that path walks the call's statement and refuses the
 * expansion, uncharged, at 0x93d62 when it meets a class-0x12 tuple with
 * opcode 0xde/0xdf/0x184 or an 0x1aa tuple. The hook observes that refusal
 * and replays the original TEST (flags feed the JZ at 0x93d69). */
static void *g_contextRejectReturn;

static void __cdecl traceContextReject(unsigned long *regs)
{
    HANDLE h;
    DWORD lastError;
    unsigned char *sym = (unsigned char *)regs[0]; /* saved EDI */
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) { SetLastError(lastError); return; }
    traceSymbol(h, sym);
    writeString(h, "reject root="); writeHex(h, g_root);
    writeString(h, " callee="); writeHex(h, (unsigned long)sym);
    writeString(h, " why=context\n"); CloseHandle(h);
    SetLastError(lastError);
}

static void __declspec(naked) contextRejectHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push eax
        call traceContextReject
        add esp, 4
        popad
        popfd
        test dword ptr [edi+073h], 02080h
        jmp dword ptr [g_contextRejectReturn]
    }
}

/* Post-substitution size veto (inliner.md section 6). checkInlineSizeVeto
 * 0x94964 runs after a callee's body was substituted; its two exits are
 * hooked. The frame then holds the saved caller registers (EDI = the callee
 * symbol at the call 0x93f05), +0x10 the weighted tuple count, +0x14 the
 * limit, +0x1c the unconsumed EH allowance. The pass exit saw every tuple;
 * the veto exit stops at the first count above the limit. */
static void *g_vetoPassReturn;
static void *g_vetoFailReturn;

static void __cdecl traceVeto(unsigned long *regs, unsigned long vetoed)
{
    HANDLE h;
    DWORD lastError;
    unsigned char *sp = (unsigned char *)(regs[3]+4); /* before pushfd */
    unsigned char *sym = *(unsigned char **)sp;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) { SetLastError(lastError); return; }
    traceSymbol(h, sym);
    writeString(h, "veto root="); writeHex(h, g_root);
    writeString(h, " callee="); writeHex(h, (unsigned long)sym);
    writeString(h, " count="); writeSignedDecimal(h, *(long *)(sp+0x10));
    writeString(h, " limit="); writeSignedDecimal(h, *(long *)(sp+0x14));
    writeString(h, " allowance="); writeDecimal(h, *(unsigned long *)(sp+0x1c));
    /* The grant itself (0x949b9..0x949c6): the current root body carries
     * EH state (flags34 & 0x18000) and DAT_107ac06c is set. */
    writeString(h, " granted=");
    writeDecimal(h, (*(unsigned long *)(*g_currentBodySlot+0x34) & 0x18000)
                    && *(unsigned long *)((char *)g_real+0xac06c) ? 1 : 0);
    writeString(h, " vetoed="); writeDecimal(h, vetoed);
    if (vetoed) {
        /* The veto stops at the first count above the limit. Finish the
         * walk over the remaining tuples with the same weights (the
         * class-0x0c early-accept pattern is not replayed) so a source
         * change can be measured against the whole body. */
        long total = *(long *)(sp+0x10);
        unsigned char **tuple = *(unsigned char ***)(sp+0x18);
        for (tuple = tuple ? (unsigned char **)*tuple : 0; tuple; tuple = (unsigned char **)*tuple) {
            unsigned char kind = ((unsigned char *)tuple)[8];
            total += kind == 0x0c ? 1 : (kind == 0x0e || kind == 0x12) ? 2 : 0;
        }
        writeString(h, " total="); writeSignedDecimal(h, total);
    }
    writeString(h, "\n"); CloseHandle(h);
    SetLastError(lastError);
}

static void __declspec(naked) vetoPassHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 0
        push eax
        call traceVeto
        add esp, 8
        popad
        popfd
        pop edi
        pop esi
        pop ebp
        xor eax, eax
        pop ebx
        jmp dword ptr [g_vetoPassReturn]
    }
}

static void __declspec(naked) vetoFailHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push 1
        push eax
        call traceVeto
        add esp, 8
        popad
        popfd
        pop edi
        pop esi
        pop ebp
        mov eax, 1
        jmp dword ptr [g_vetoFailReturn]
    }
}

/* Tail merging (decision-forcing.md, stage D). Both C2 tail mergers count
 * matching trailing instructions of two blocks and merge when the count is
 * nonzero: 0x36aa0 tests [esp+0x10] at 0x36afa, 0x3e30b tests [esp+0x18]
 * at 0x3e3e0. Each nonzero test in the selected root is decision k and is
 * logged; HOMM3_VC6_MERGE_VETO="k,..." turns those into C2's own no-merge
 * path (count 0). A veto never creates a merge C2 did not find. */
static void *g_mergeReturnA;
static void *g_mergeReturnB;

static unsigned char g_mergeVeto[1024];

static void loadMergeVeto(void)
{
    static char text[8192];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_MERGE_VETO", text, sizeof text);
    unsigned long k = 0, i;
    if (!n || n >= sizeof text) return;
    for (i = 0; i <= n; ++i) {
        char c = i < n ? text[i] : ',';
        if (c >= '0' && c <= '9') k = k * 10 + (unsigned long)(c - '0');
        else { if (k && k < sizeof g_mergeVeto) g_mergeVeto[k] = 1; k = 0; }
    }
}

/* regs: pushad layout (EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX). In both
 * mergers EBP and EBX hold the two blocks under comparison at the test. */
static unsigned long __cdecl mergeDecision(unsigned long kind, unsigned long *regs)
{
    HANDLE h;
    DWORD lastError;
    unsigned long count = regs[7], a = regs[2], b = regs[4];
    unsigned i;
    int veto;
    if (!count || !g_selected) return count;
    /* C2 retries a declined pair; a vetoed pair stays declined, so the
     * numbering counts each pair's first decision only. */
    for (i = 0; i < g_vetoPairCount; ++i)
        if (g_vetoPairs[i].a == a && g_vetoPairs[i].b == b) return 0;
    lastError = GetLastError();
    ++g_mergeIndex;
    veto = g_mergeIndex < sizeof g_mergeVeto && g_mergeVeto[g_mergeIndex];
    if (veto && g_vetoPairCount < 1024) {
        g_vetoPairs[g_vetoPairCount].a = a;
        g_vetoPairs[g_vetoPairCount].b = b;
        ++g_vetoPairCount;
    }
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "merge root="); writeHex(h, g_root);
        writeString(h, " k="); writeDecimal(h, g_mergeIndex);
        writeString(h, " kind="); writeDecimal(h, kind);
        writeString(h, " count="); writeDecimal(h, count);
        if (veto) writeString(h, " veto=1");
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
    return veto ? 0 : count;
}

static void __declspec(naked) mergeHookA(void)
{
    __asm {
        mov eax, [esp+10h]
        pushad
        mov ecx, esp
        push ecx
        push 1
        call mergeDecision
        add esp, 8
        mov [esp+1Ch], eax
        popad
        test eax, eax
        jmp dword ptr [g_mergeReturnA]
    }
}

static void __declspec(naked) mergeHookB(void)
{
    __asm {
        mov eax, [esp+18h]
        pushad
        mov ecx, esp
        push ecx
        push 2
        call mergeDecision
        add esp, 8
        mov [esp+1Ch], eax
        popad
        test eax, eax
        jmp dword ptr [g_mergeReturnB]
    }
}

/* Symbol-hash placement channel (context-variants.md). C2 files back-end
 * symbols in 1024 buckets by key (sym+0x1c) & 0x3ff: insert 0x21267,
 * lookup 0x232ee, unlink 0x213dc; bucket-ordered walks (0x2450d, 0x2df43)
 * enumerate them. k declarations placed before a definition raise every
 * later key by k. HOMM3_VC6_HASH_SHIFT="h0:k" files every key >= h0 as
 * key + k (all three sites agree), which is that placement; the keys
 * themselves and their order are unchanged. HOMM3_VC6_KEY_LOG logs the
 * keys inserted while the selected root is current. */
static unsigned long g_shiftH0, g_shiftK;
static int g_keyLog;
static void *g_lookupReturn, *g_insertReturn, *g_unlinkReturn;

static void loadHashShift(void)
{
    char text[64];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_HASH_SHIFT", text, sizeof text);
    unsigned long a = 0, b = 0, i;
    int second = 0;
    for (i = 0; i < n && i < sizeof text; ++i) {
        char c = text[i];
        unsigned long d = (c >= '0' && c <= '9') ? (unsigned long)(c - '0')
            : (c >= 'a' && c <= 'f') ? (unsigned long)(c - 'a' + 10) : 99;
        if (c == ':') { second = 1; continue; }
        if (d == 99) continue;
        if (second) b = b * 10 + d; else a = a * 16 + d;  /* h0 hex, k decimal */
    }
    if (n && second) { g_shiftH0 = a; g_shiftK = b; }
    g_keyLog = GetEnvironmentVariableA("HOMM3_VC6_KEY_LOG", text, sizeof text) != 0;
}

static unsigned long __cdecl shiftKey(unsigned long key, unsigned long site, unsigned char *sym)
{
    if (g_keyLog && site == 1 && g_selected) {
        DWORD lastError = GetLastError();
        HANDLE h = logOpen();
        if (h != INVALID_HANDLE_VALUE) {
            unsigned i;
            writeString(h, "key "); writeHex(h, key);
            for (i = 0; i < 0x40; i += 4) { writeString(h, " "); writeHex(h, *(unsigned long *)(sym + i)); }
            writeString(h, "\n"); CloseHandle(h);
        }
        SetLastError(lastError);
    }
    if (g_shiftK && key >= g_shiftH0) key += g_shiftK;
    return key & 0x3ff;
}

static void __declspec(naked) lookupHook(void)
{
    __asm {
        push ecx
        push edx
        push 0
        push 0
        push eax
        call shiftKey
        add esp, 12
        pop edx
        pop ecx
        jmp dword ptr [g_lookupReturn]
    }
}

static void __declspec(naked) insertHook(void)
{
    __asm {
        push ecx
        push edx
        push ecx
        push 1
        push eax
        call shiftKey
        add esp, 12
        pop edx
        pop ecx
        jmp dword ptr [g_insertReturn]
    }
}

static void __declspec(naked) unlinkHook(void)
{
    __asm {
        push eax
        push ecx
        push edx
        push 0
        push 2
        push edi
        call shiftKey
        add esp, 12
        mov edi, eax
        pop edx
        pop ecx
        pop eax
        jmp dword ptr [g_unlinkReturn]
    }
}

/* Declaration-offset state (unstable-state.md). The IL reader 0x1c92e
 * decodes every symbol handle (u16, or a 31-bit value when bit 15 is set).
 * HOMM3_VC6_HANDLE_SHIFT="h0:k" returns handle + k for every decoded handle
 * >= h0 (hex h0, decimal k): the numbering k extra declarations before
 * handle h0 would have produced. */
static unsigned long g_handleH0, g_handleK;
static void *g_decodeContinue;
static unsigned long *g_decodeFlag;

#define DECODE_SITES 64
static unsigned long g_decodeSite[DECODE_SITES], g_decodeCount[DECODE_SITES],
    g_decodeMin[DECODE_SITES], g_decodeMax[DECODE_SITES];
static int g_decodeLog;

/* Decoder call sites whose values are not symbol handles: measured by
 * comparing real captures with and without leading declarations. */
static int isHandleSite(unsigned long ret)
{
    unsigned long site = ret - (unsigned long)g_real;
    return site != 0x1cedf && site != 0x1d193 && site != 0x1d253;
}

static unsigned long __cdecl adjustHandle(unsigned long value, unsigned long ret)
{
    if (g_decodeLog == 2) {
        static HANDLE seq = INVALID_HANDLE_VALUE;
        unsigned long pair[2];
        DWORD n;
        if (seq == INVALID_HANDLE_VALUE) {
            char path[MAX_PATH];
            if (GetEnvironmentVariableA("HOMM3_VC6_DECODE_SEQ", path, sizeof path))
                seq = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
        }
        pair[0] = ret - (unsigned long)g_real; pair[1] = value;
        if (seq != INVALID_HANDLE_VALUE) WriteFile(seq, pair, 8, &n, 0);
    }
    if (g_decodeLog) {
        unsigned i;
        unsigned long site = ret - (unsigned long)g_real;
        for (i = 0; i < DECODE_SITES && g_decodeSite[i] && g_decodeSite[i] != site; ++i) {}
        if (i < DECODE_SITES) {
            if (!g_decodeSite[i]) { g_decodeSite[i] = site; g_decodeMin[i] = value; }
            ++g_decodeCount[i];
            if (value < g_decodeMin[i]) g_decodeMin[i] = value;
            if (value > g_decodeMax[i]) g_decodeMax[i] = value;
        }
    }
    if (g_handleK && value && value >= g_handleH0 && isHandleSite(ret)) value += g_handleK;
    return value;
}

static void writeDecodeLog(void)
{
    HANDLE h;
    unsigned i;
    if (!g_decodeLog) return;
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) return;
    for (i = 0; i < DECODE_SITES && g_decodeSite[i]; ++i) {
        writeString(h, "decode "); writeHex(h, g_decodeSite[i]);
        writeString(h, " n="); writeDecimal(h, g_decodeCount[i]);
        writeString(h, " min="); writeHex(h, g_decodeMin[i]);
        writeString(h, " max="); writeHex(h, g_decodeMax[i]);
        writeString(h, "\n");
    }
    CloseHandle(h);
}

static void __declspec(naked) decodeTrampoline(void)
{
    __asm {
        sub esp, 8
        mov ecx, dword ptr [g_decodeFlag]
        mov ecx, dword ptr [ecx]
        jmp dword ptr [g_decodeContinue]
    }
}

static void __declspec(naked) decodeHook(void)
{
    __asm {
        call decodeTrampoline
        push ecx
        push edx
        push dword ptr [esp+8]
        push eax
        call adjustHandle
        add esp, 8
        pop edx
        pop ecx
        ret
    }
}

static int loadHandleShift(void)
{
    char text[64];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_HANDLE_SHIFT", text, sizeof text);
    unsigned long a = 0, b = 0, i;
    int second = 0;
    static const unsigned char entryBytes[] = {0x83,0xec,0x08,0x8b,0x0d};
    g_decodeLog = GetEnvironmentVariableA("HOMM3_VC6_DECODE_LOG", text + 32, 8) != 0;
    if (GetEnvironmentVariableA("HOMM3_VC6_DECODE_SEQ", text + 40, 8)) g_decodeLog = 2;
    if (!g_decodeLog && (!n || n >= sizeof text)) return 1;
    if (n >= 32) n = 0;
    for (i = 0; i < n; ++i) {
        char c = text[i];
        if (c == ':') { second = 1; continue; }
        if (second) { if (c >= '0' && c <= '9') b = b * 10 + (c - '0'); }
        else if (c >= '0' && c <= '9') a = a * 16 + (c - '0');
        else if (c >= 'a' && c <= 'f') a = a * 16 + (c - 'a' + 10);
    }
    g_handleH0 = a; g_handleK = b;
    g_decodeFlag = *(unsigned long **)((char *)g_real + 0x1c933);
    g_decodeContinue = (char *)g_real + 0x1c937;
    return patchHook(0x1c92e, decodeHook, entryBytes, 5);
}

/* Phase-flag state (unstable-state.md). 0x5b11 in 0x5739 reads the flag
 * 0x9f120 that the previous function's driver (0x13615) left behind.
 * HOMM3_VC6_PHASE=0|1 makes every read see that value. HOMM3_VC6_STATE_LOG
 * logs each read with the current inliner root. */
static long g_phaseValue = -1;
static int g_stateLog;
static void *g_phaseReturn;

static unsigned long __cdecl phaseRead(unsigned long value)
{
    if (g_stateLog) {
        DWORD lastError = GetLastError();
        HANDLE h = logOpen();
        if (h != INVALID_HANDLE_VALUE) {
            writeString(h, "phase-read root="); writeHex(h, g_root);
            writeString(h, " value="); writeDecimal(h, value);
            writeString(h, "\n"); CloseHandle(h);
        }
        SetLastError(lastError);
    }
    return value;
}

static void __declspec(naked) phaseHook(void)
{
    __asm {
        push ecx
        push edx
        mov eax, dword ptr [g_real]
        mov eax, dword ptr [eax + 0x9f120]
        push eax
        call phaseRead
        add esp, 4
        pop edx
        pop ecx
        jmp dword ptr [g_phaseReturn]
    }
}

/* The driver 0x13615 has one caller; its return lands at 0x683cc. Setting
 * the flag there is the leftover value a different previous function would
 * have left for the next one (and install sets it for the first one). */
static void *g_driverReturn;

static void __cdecl driverDone(unsigned long *regs)
{
    /* pushad layout: EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX */
    if (g_stateLog) {
        DWORD lastError = GetLastError();
        HANDLE h = logOpen();
        unsigned long *body = (unsigned long *)regs[1];
        if (h != INVALID_HANDLE_VALUE) {
            unsigned i;
            unsigned char *sym = (unsigned char *)body[0];
            (void)i;
            writeString(h, "driver left="); writeDecimal(h, *(unsigned long *)((char *)g_real + 0x9f120));
            writeString(h, " base="); writeHex(h, *(unsigned long *)(sym + 0x28));
            writeString(h, " name="); writeString(h, *(const char **)(sym + 0x18));
            writeString(h, "\n"); CloseHandle(h);
        }
        SetLastError(lastError);
    }
    if (g_phaseValue >= 0)
        *(unsigned long *)((char *)g_real + 0x9f120) = (unsigned long)g_phaseValue;
}

static void __declspec(naked) driverHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, esp
        push eax
        call driverDone
        add esp, 4
        popad
        popfd
        mov ecx, esi
        push eax
        mov eax, dword ptr [g_real]
        mov word ptr [eax + 0xac360], di
        pop eax
        jmp dword ptr [g_driverReturn]
    }
}

static int loadPhaseState(void)
{
    char text[16];
    unsigned char readBytes[5];
    DWORD n = GetEnvironmentVariableA("HOMM3_VC6_PHASE", text, sizeof text);
    if (n && n < sizeof text) g_phaseValue = text[0] == '1' ? 1 : 0;
    g_stateLog = GetEnvironmentVariableA("HOMM3_VC6_STATE_LOG", text, sizeof text) != 0;
    if (g_phaseValue < 0 && !g_stateLog) return 1;
    {
        unsigned char doneBytes[9];
        doneBytes[0] = 0x8b; doneBytes[1] = 0xce; doneBytes[2] = 0x66; doneBytes[3] = 0x89; doneBytes[4] = 0x3d;
        *(unsigned long *)(doneBytes + 5) = (unsigned long)g_real + 0xac360;
        g_driverReturn = (char *)g_real + 0x683d5;
        if (g_phaseValue >= 0)
            *(unsigned long *)((char *)g_real + 0x9f120) = (unsigned long)g_phaseValue;
        if (!patchHook(0x683cc, driverHook, doneBytes, 9)) return 0;
    }
    if (!g_stateLog) return 1;
    g_phaseReturn = (char *)g_real + 0x5b16;
    readBytes[0] = 0xa1;
    *(unsigned long *)(readBytes + 1) = (unsigned long)g_real + 0x9f120;
    return patchHook(0x5b11, phaseHook, readBytes, 5);
}

/* Function-entry coverage, used to locate passes (decision-forcing.md,
 * stage D). HOMM3_VC6_COVER names a file of ascending hexadecimal C2 RVAs,
 * one per line. Each gets an INT3; a vectored handler counts the hit,
 * restores the byte, single-steps it and re-arms it, until COVER_CAP hits
 * (then the original byte stays, bounding the cost). After the pass every
 * hit entry is logged as "cover <rva> <count>". Inactive without the file. */
#define COVER_MAX 4096
#define COVER_CAP 4000
static unsigned long g_coverRva[COVER_MAX];
static unsigned long g_coverHits[COVER_MAX];
static unsigned char g_coverByte[COVER_MAX];
static unsigned g_coverCount;
static unsigned char *g_coverRearm;
/* HOMM3_VC6_COVER_SEQ: also record the ordered entry sequence while the
 * selected root is current (from its main to the next main), uncapped. */
#define COVER_SEQ_MAX (4u << 20)
static unsigned long g_coverSeq[COVER_SEQ_MAX];
static unsigned long g_coverSeqCount;
static int g_coverSeqOn;

static int coverFind(unsigned long rva)
{
    int lo = 0, hi = (int)g_coverCount - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (g_coverRva[mid] == rva) return mid;
        if (g_coverRva[mid] < rva) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

static LONG __stdcall coverHandler(EXCEPTION_POINTERS *info)
{
    EXCEPTION_RECORD *record = info->ExceptionRecord;
    CONTEXT *context = info->ContextRecord;
    if (record->ExceptionCode == EXCEPTION_BREAKPOINT) {
        unsigned char *at = (unsigned char *)record->ExceptionAddress;
        int k = coverFind((unsigned long)(at - (unsigned char *)g_real));
        if (k < 0) {
            --at;
            k = coverFind((unsigned long)(at - (unsigned char *)g_real));
            if (k < 0) return EXCEPTION_CONTINUE_SEARCH;
        }
        at[0] = g_coverByte[k];
        ++g_coverHits[k];
        context->Eip = (DWORD)at;
        if (g_coverSeqOn && g_selected && g_coverSeqCount + 2 <= COVER_SEQ_MAX) {
            g_coverSeq[g_coverSeqCount++] = g_coverRva[k];
            g_coverSeq[g_coverSeqCount++] = *(unsigned long *)context->Esp - (unsigned long)g_real;
        }
        if (g_coverHits[k] < COVER_CAP || (g_coverSeqOn && g_selected)) {
            g_coverRearm = at;
            context->EFlags |= 0x100;
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (record->ExceptionCode == EXCEPTION_SINGLE_STEP && g_coverRearm) {
        g_coverRearm[0] = 0xcc;
        g_coverRearm = 0;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

typedef PVOID (__stdcall *addHandlerFunction)(ULONG, PVOID);

static void loadCover(void)
{
    static char text[65536];
    char path[MAX_PATH];
    HANDLE h;
    DWORD n = 0, old;
    unsigned i, low = 0xffffffff, high = 0;
    unsigned long value = 0;
    int digits = 0;
    addHandlerFunction add;
    unsigned char *code = (unsigned char *)g_real;
    if (!GetEnvironmentVariableA("HOMM3_VC6_COVER", path, sizeof path)) return;
    {
        char flag[8];
        g_coverSeqOn = GetEnvironmentVariableA("HOMM3_VC6_COVER_SEQ", flag, sizeof flag) != 0;
    }
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    ReadFile(h, text, sizeof text - 1, &n, 0);
    CloseHandle(h);
    for (i = 0; i <= n; ++i) {
        char c = i < n ? text[i] : '\n';
        if (c >= '0' && c <= '9') { value = value*16 + (c-'0'); ++digits; }
        else if (c >= 'a' && c <= 'f') { value = value*16 + (c-'a'+10); ++digits; }
        else if (c == 'x' || c == 'X') { value = 0; digits = 0; }
        else {
            if (digits && g_coverCount < COVER_MAX
                && (!g_coverCount || value > g_coverRva[g_coverCount-1]))
                g_coverRva[g_coverCount++] = value;
            value = 0; digits = 0;
        }
    }
    if (!g_coverCount) return;
    add = (addHandlerFunction)GetProcAddress(GetModuleHandleA("kernel32.dll"),
        "AddVectoredExceptionHandler");
    if (!add || !add(1, (PVOID)coverHandler)) { g_coverCount = 0; return; }
    low = g_coverRva[0];
    high = g_coverRva[g_coverCount-1] + 1;
    VirtualProtect(code+low, high-low, PAGE_EXECUTE_READWRITE, &old);
    for (i = 0; i < g_coverCount; ++i) {
        g_coverByte[i] = code[g_coverRva[i]];
        code[g_coverRva[i]] = 0xcc;
    }
    FlushInstructionCache(GetCurrentProcess(), code+low, high-low);
}

static void rearmCover(void)
{
    unsigned i;
    unsigned char *code = (unsigned char *)g_real;
    if (!g_coverSeqOn) return;
    for (i = 0; i < g_coverCount; ++i)
        if (code[g_coverRva[i]] != 0xcc && (unsigned char *)(code + g_coverRva[i]) != g_coverRearm)
            code[g_coverRva[i]] = 0xcc;
}

static void writeCover(void)
{
    HANDLE h;
    unsigned i;
    if (!g_coverCount) return;
    if (g_coverSeqOn) {
        char path[MAX_PATH];
        if (GetEnvironmentVariableA("HOMM3_VC6_COVER_SEQ", path, sizeof path)) {
            DWORD n;
            HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
            if (f != INVALID_HANDLE_VALUE) {
                WriteFile(f, g_coverSeq, g_coverSeqCount * 4, &n, 0);
                CloseHandle(f);
            }
        }
    }
    h = logOpen();
    if (h == INVALID_HANDLE_VALUE) return;
    for (i = 0; i < g_coverCount; ++i) {
        if (!g_coverHits[i]) continue;
        writeString(h, "cover "); writeHex(h, g_coverRva[i]);
        writeString(h, " "); writeDecimal(h, g_coverHits[i]);
        writeString(h, "\n");
    }
    CloseHandle(h);
}

/* Operand-rank trace (regalloc.md 6n). rankAndSortOperands (0xcee1, and its
 * recursive twin 0xd010) sorts a commutative tuple's source list by the
 * packed rank at operand +0xc (demand byte, cost byte, 16-bit hash), larger
 * first, at 0xcffb / 0xd189. With HOMM3_VC6_RANK_TRACE set, every such sort
 * of the selected root is logged before it runs: the tuple's opcode and each
 * source operand's kind, opcode, rank, symbol category:key, displacement and
 * (for a defined temporary) its defining tuple's opcode. Passive. */
static int g_rankTrace;
static void *g_rankReturnA, *g_rankReturnB, *g_rankCompare;
static unsigned long g_rankSeq;

static void writeRankOperand(HANDLE h, const unsigned char *op, int depth)
{
    unsigned kind;
    if (!op || IsBadReadPtr(op, 0x30)) { writeString(h, "-"); return; }
    kind = op[8];
    writeString(h, "k="); writeDecimal(h, kind);
    writeString(h, " op="); writeHex(h, *(const unsigned short *)(op + 4));
    writeString(h, " r="); writeHex(h, *(const unsigned long *)(op + 0xc));
    if (kind >= 1 && kind <= 4) {
        const unsigned char *sym = *(const unsigned char *const *)(op + 0x14);
        if (sym && !IsBadReadPtr(sym, 0x30)) {
            const unsigned char *def = *(const unsigned char *const *)(sym + 0x14);
            const char *name = *(const char *const *)(sym + 0x18);
            writeString(h, " s="); writeDecimal(h, sym[4]);
            writeString(h, ":"); writeHex(h, *(const unsigned long *)(sym + 0x1c));
            writeString(h, ":"); writeHex(h, *(const unsigned long *)(sym + 0x28));
            if (name && !IsBadStringPtrA(name, 256)) { writeString(h, ":"); writeString(h, name); }
            if (kind <= 2 && def && !IsBadReadPtr(def, 0x30)) {
                writeString(h, " def="); writeHex(h, (unsigned long)def);
                writeString(h, "/"); writeHex(h, *(const unsigned short *)(def + 4));
                writeString(h, "/"); writeHex(h, *(const unsigned long *)(def + 0xc));
            }
        }
    } else if (kind == 5 || kind == 6) {
        writeString(h, " d="); writeHex(h, *(const unsigned long *)(op + 0x24));
        if (depth < 2) {
            writeString(h, " base{"); writeRankOperand(h, *(const unsigned char *const *)(op + 0x28), depth + 1);
            writeString(h, "} index{"); writeRankOperand(h, *(const unsigned char *const *)(op + 0x2c), depth + 1);
            writeString(h, "}");
        }
    } else if (kind == 7) {
        writeString(h, " c="); writeHex(h, *(const unsigned long *)(op + 0x18));
    } else if (depth < 2 && (kind == 0 || kind >= 12)) {
        const unsigned char *src = *(const unsigned char *const *)(op + 0x18);
        unsigned n = 0;
        writeString(h, " src[");
        while (src && !IsBadReadPtr(src, 0x30) && n < 6) {
            writeString(h, "("); writeRankOperand(h, src, depth + 1); writeString(h, ")");
            src = *(const unsigned char *const *)src; ++n;
        }
        writeString(h, "]");
    }
}

static void __cdecl rankTuple(const unsigned char *tuple, unsigned long site)
{
    DWORD lastError;
    HANDLE h;
    const unsigned char *op;
    unsigned n = 0;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "rank n="); writeDecimal(h, g_rankSeq++);
        writeString(h, " site="); writeDecimal(h, site);
        writeString(h, " tuple="); writeHex(h, (unsigned long)tuple);
        writeString(h, " op="); writeHex(h, *(const unsigned short *)(tuple + 4));
        writeString(h, " kind="); writeDecimal(h, tuple[8]);
        op = *(const unsigned char *const *)(tuple + 0x18);
        while (op && !IsBadReadPtr(op, 0x30) && n < 16) {
            writeString(h, " | "); writeRankOperand(h, op, 0);
            op = *(const unsigned char *const *)op; ++n;
        }
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) rankHookA(void)
{
    __asm {
        pushfd
        pushad
        push 0
        push ebp
        call rankTuple
        add esp, 8
        popad
        popfd
        mov ecx, dword ptr [ebp + 18h]
        mov edx, dword ptr [g_rankCompare]
        jmp dword ptr [g_rankReturnA]
    }
}

static void __declspec(naked) rankHookB(void)
{
    __asm {
        pushfd
        pushad
        push 1
        push ebx
        call rankTuple
        add esp, 8
        popad
        popfd
        mov ecx, dword ptr [ebx + 18h]
        mov edx, dword ptr [g_rankCompare]
        jmp dword ptr [g_rankReturnB]
    }
}

/* Field-symbol and phase trace, with HOMM3_VC6_RANK_TRACE. findOrCreateField
 * Symbol (0x37fc) returns through 0x3867 (ESI = the field symbol, found or
 * new) and allocates a new record at 0x3890 (EAX at 0x3895); phaseCheckpoint
 * (0x9ab4) runs between the passes of optimizeFunction. Passive. */
static void *g_fieldReturn, *g_fieldNewReturn, *g_checkpointReturn;
static unsigned long g_phaseSeq;

static void __cdecl fieldSymbol(const unsigned char *sym, const unsigned long *frame, unsigned long fresh)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected || !sym || IsBadReadPtr(sym, 0x30)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        const unsigned char *root = *(const unsigned char *const *)(sym + 8);
        writeString(h, fresh ? "fieldnew key=" : "field key=");
        writeHex(h, *(const unsigned long *)(sym + 0x1c));
        writeString(h, " kind="); writeDecimal(h, sym[4]);
        writeString(h, " type="); writeHex(h, *(const unsigned short *)(sym + 0x10));
        writeString(h, " off="); writeHex(h, *(const unsigned long *)(sym + 0x24));
        writeString(h, " size="); writeHex(h, *(const unsigned long *)(sym + 0x20));
        writeString(h, " want="); writeHex(h, frame[4]);
        writeString(h, " ret="); writeHex(h, frame[5] - (unsigned long)g_real);
        if (!fresh && root && !IsBadReadPtr(root, 0x30)) {
            const char *name = *(const char *const *)(root + 0x18);
            writeString(h, " root="); writeHex(h, *(const unsigned long *)(root + 0x1c));
            if (name && !IsBadStringPtrA(name, 256)) { writeString(h, ":"); writeString(h, name); }
        }
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) fieldHook(void)
{
    __asm {
        pushfd
        pushad
        lea eax, [esp + 24h]
        push 0
        push eax
        push esi
        call fieldSymbol
        add esp, 0Ch
        popad
        popfd
        mov eax, esi
        pop edi
        pop esi
        pop ebp
        jmp dword ptr [g_fieldReturn]
    }
}

static void __declspec(naked) fieldNewHook(void)
{
    __asm {
        pushfd
        pushad
        lea ecx, [esp + 24h]
        push 1
        push ecx
        push eax
        call fieldSymbol
        add esp, 0Ch
        popad
        popfd
        mov cx, word ptr [esp + 10h]
        jmp dword ptr [g_fieldNewReturn]
    }
}

static void __cdecl phaseMark(unsigned long ret)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, "phase n="); writeDecimal(h, g_phaseSeq++);
        writeString(h, " ret="); writeHex(h, ret - (unsigned long)g_real);
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) checkpointHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, [esp + 24h]
        push eax
        call phaseMark
        add esp, 4
        popad
        popfd
        mov eax, dword ptr ds:[107ac2e8h]
        jmp dword ptr [g_checkpointReturn]
    }
}

/* Expression-symbol trace, with HOMM3_VC6_RANK_TRACE: makeExpressionSymbol
 * (0x64bb) has its new record in EAX at 0x64c5; its key (+0x1c) is the
 * arena slot the operand-rank hash reads. Logs key, type, caller and the
 * pending expression's opcode (0x99620). Passive. */
static void *g_exprReturn;
static unsigned long g_valueFresh;

static void __cdecl exprSymbol(const unsigned char *sym, unsigned long type, unsigned long ret)
{
    DWORD lastError;
    HANDLE h;
    g_valueFresh = 1;
    if (!g_selected || !sym || IsBadReadPtr(sym, 0x30)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        const unsigned char *pending = *(const unsigned char *const *)((char *)g_real + 0x99620);
        writeString(h, "expr key="); writeHex(h, *(const unsigned long *)(sym + 0x1c));
        writeString(h, " type="); writeHex(h, type & 0xffff);
        writeString(h, " ret="); writeHex(h, ret - (unsigned long)g_real);
        if (pending && !IsBadReadPtr(pending, 0x30)) {
            writeString(h, " op="); writeHex(h, *(const unsigned short *)(pending + 4));
            writeString(h, " {"); writeRankOperand(h, pending, 1); writeString(h, "}");
            {
                const unsigned char *next = *(const unsigned char *const *)pending;
                if (next && !IsBadReadPtr(next, 0x30)) { writeString(h, " {"); writeRankOperand(h, next, 1); writeString(h, "}"); }
            }
        }
        writeString(h, "\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) exprHook(void)
{
    __asm {
        pushfd
        pushad
        mov ecx, [esp + 28h]
        push ecx
        push esi
        push eax
        call exprSymbol
        add esp, 0Ch
        popad
        popfd
        mov word ptr [eax + 10h], si
        and esi, 0FFFh
        jmp dword ptr [g_exprReturn]
    }
}

/* Expression value trace, with HOMM3_VC6_RANK_TRACE: makeExpressionValue
 * Operand (0x6ab4; ECX opcode, EDX type, two stacked operands) has its
 * value symbol in EAX at 0x6ac8. Logs the request and whether the symbol
 * was created for it. Passive. */
static void *g_valueEntryReturn, *g_valueReadyReturn;
static unsigned long g_valueOpcode, g_valueType;
static const unsigned char *g_valueA, *g_valueB;

static void __cdecl valueEntry(unsigned long opcode, unsigned long type,
                               const unsigned char *a, const unsigned char *b)
{
    g_valueOpcode = opcode; g_valueType = type; g_valueA = a; g_valueB = b;
    g_valueFresh = 0;
}

static void __cdecl valueReady(const unsigned char *sym)
{
    DWORD lastError;
    HANDLE h;
    if (!g_selected || !sym || IsBadReadPtr(sym, 0x30)) return;
    lastError = GetLastError();
    h = logOpen();
    if (h != INVALID_HANDLE_VALUE) {
        writeString(h, g_valueFresh ? "valuenew key=" : "value key=");
        writeHex(h, *(const unsigned long *)(sym + 0x1c));
        writeString(h, " op="); writeHex(h, g_valueOpcode);
        writeString(h, " type="); writeHex(h, g_valueType & 0xffff);
        writeString(h, " a{"); writeRankOperand(h, g_valueA, 1);
        writeString(h, "} b{"); writeRankOperand(h, g_valueB, 1);
        writeString(h, "}\n"); CloseHandle(h);
    }
    SetLastError(lastError);
}

static void __declspec(naked) valueEntryHook(void)
{
    __asm {
        pushfd
        pushad
        mov eax, [esp + 2Ch]
        mov ebx, [esp + 28h]
        push eax
        push ebx
        push edx
        push ecx
        call valueEntry
        add esp, 10h
        popad
        popfd
        mov eax, dword ptr [esp + 8]
        push esi
        jmp dword ptr [g_valueEntryReturn]
    }
}

static void __declspec(naked) valueReadyHook(void)
{
    __asm {
        pushfd
        pushad
        push eax
        call valueReady
        add esp, 4
        popad
        popfd
        mov edx, esi
        mov ecx, 14Ah
        jmp dword ptr [g_valueReadyReturn]
    }
}

static int installInlineTrace(void)
{
    static int installed;
    static const unsigned char mainBytes[] = {0x8b,0x06,0x0f,0xbf,0x40,0x6d};
    static const unsigned char siteBytes[] = {0x66,0x8b,0x47,0x6d,0x8b,0x74,0x24,0x48};
    unsigned char candidateBytes[] = {0x8b,0x0d,0,0,0,0};
    static const unsigned char colorBytes[] = {0x8d,0x04,0xfd,0,0,0,0,0x2b,0xc7};
    static const unsigned char mergeBytesA[] = {0x8b,0x44,0x24,0x10,0x85,0xc0,0x77,0x47};
    static const unsigned char mergeBytesB[] = {0x8b,0x44,0x24,0x18,0x85,0xc0,0xc7,0x02};
    if (installed) return 1;
    if (GetEnvironmentVariableA("HOMM3_VC6_INLINE_TRACE", g_filter,
        sizeof g_filter) >= sizeof g_filter) return 0;
    g_currentBodySlot = (unsigned char **)((char *)g_real+0xac380);
    *(unsigned long *)(candidateBytes+2) = (unsigned long)g_currentBodySlot;
    g_candidateReturn = (char *)g_real+0x1a418;
    g_mainReturn = (char *)g_real+0x19962;
    g_siteReturn = (char *)g_real+0x19f94;
    g_expandTarget = (char *)g_real+0x19faf;
    g_keepTarget = (char *)g_real+0x19a94;
    loadForceRules();
    loadRegisterForce();
    g_setHas = (setHasFunction)((char *)g_real+0x19b5);
    g_colorReturn = (char *)g_real+0x24751;
    if (!patchHook(0x1995c, mainHook, mainBytes, sizeof mainBytes)) return 0;
    if (!patchHook(0x19f8c, siteHook, siteBytes, sizeof siteBytes)) return 0;
    if (!patchHook(0x1a412, candidateHook, candidateBytes, sizeof candidateBytes)) return 0;
    if (!patchHook(0x24748, colorHook, colorBytes, sizeof colorBytes)) return 0;
    {
        static const unsigned char popBytes[] = {0x8b,0x41,0x14,0x8b,0xf1};
        char flag[4];
        g_popLog = GetEnvironmentVariableA("HOMM3_VC6_COLOR_DUMP", flag, sizeof flag) != 0;
        if (g_popLog || GetEnvironmentVariableA("HOMM3_VC6_POP_FIRST", flag, sizeof flag)) {
            g_popReturn = (char *)g_real + 0x2d686;
            if (!patchHook(0x2d681, popHook, popBytes, sizeof popBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_BLOCK_DUMP", flag, sizeof flag)
            || GetEnvironmentVariableA("HOMM3_VC6_DEPTH_SET", flag, sizeof flag)
            || GetEnvironmentVariableA("HOMM3_VC6_DEPTH_ADD", flag, sizeof flag)) {
            static const unsigned char blockBytes[] = {0x8b,0x95,0x58,0xd8,0x79,0x10};
            g_blockSlot = (unsigned long)g_real + 0x9d858;
            g_blockReturn = (char *)g_real + 0x2d4c0;
            if (!patchHook(0x2d4ba, blockHook, blockBytes, sizeof blockBytes)) return 0;
        }
    }
    {
        static const unsigned char refBytes[] = {0x8b,0xfe,0x8b,0x58,0x0c};
        static const unsigned char ref2Bytes[] = {0x80,0xe1,0xef,0x8b,0x50,0x0c};
        static const unsigned char liveBytes[] = {0x29,0x70,0x0c,0xeb,0xe8};
        char flag[4];
        if (GetEnvironmentVariableA("HOMM3_VC6_DEF_TRACE", flag, sizeof flag)) {
            static const unsigned char defBytes[] = {0x8b,0x44,0x24,0x1c,0x0b,0xc1};
            static const unsigned char def1bBytes[] = {0x8b,0x4c,0x24,0x10,0x89,0x47,0x1c};
            g_pdefReturn = (char *)g_real + 0x3ed19;
            g_pdef1bReturn = (char *)g_real + 0x3ec9f;
            if (!patchHook(0x3ed13, pdefHook, defBytes, sizeof defBytes)) return 0;
            if (!patchHook(0x3ec98, pdef1bHook, def1bBytes, sizeof def1bBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_MK1B_TRACE", flag, sizeof flag)) {
            static const unsigned char mkBytes[] = {0x56,0x8b,0xf1,0xb1,0x1b};
            g_mk1bReturn = (char *)g_real + 0x3e871;
            if (!patchHook(0x3e86c, mk1bHook, mkBytes, sizeof mkBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_PIECE_TRACE", flag, sizeof flag)) {
            static const unsigned char pcompBytes[] = {0x83,0xec,0x14,0x53,0x55};
            g_pcompReturn = (char *)g_real + 0x3efed;
            if (!patchHook(0x3efe8, pcompHook, pcompBytes, sizeof pcompBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_CUT_TRACE", flag, sizeof flag)) {
            static const unsigned char overBytes[] = {0xe8,0xe0,0x04,0x00,0x00};
            static const unsigned char equalBytes[] = {0xe8,0xae,0x1a,0xfb,0xff};
            g_cutOverTarget = (char *)g_real + 0x8e9de;
            g_cutOverReturn = (char *)g_real + 0x8e4fe;
            g_cutEqualTarget = (char *)g_real + 0x3ffc4;
            g_cutEqualReturn = (char *)g_real + 0x8e516;
            if (!patchHook(0x8e4f9, cutOverHook, overBytes, sizeof overBytes)) return 0;
            if (!patchHook(0x8e511, cutEqualHook, equalBytes, sizeof equalBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_A14D_TRACE", flag, sizeof flag)) {
            {
                static const unsigned char b0[] = {0xb8,0x4d,0x01,0x00,0x00};
                g_a14dReturn[0] = (char *)g_real + 0x29d68;
                if (!patchHook(0x29d63, a14dHook0, b0, sizeof b0)) return 0;
            }
            {
                static const unsigned char b1[] = {0xb9,0x4d,0x01,0x00,0x00};
                g_a14dReturn[1] = (char *)g_real + 0x29ed3;
                if (!patchHook(0x29ece, a14dHook1, b1, sizeof b1)) return 0;
            }
            {
                static const unsigned char b2[] = {0xb9,0x4d,0x01,0x00,0x00};
                g_a14dReturn[2] = (char *)g_real + 0x2a252;
                if (!patchHook(0x2a24d, a14dHook2, b2, sizeof b2)) return 0;
            }
            {
                static const unsigned char b3[] = {0xb9,0x4d,0x01,0x00,0x00};
                g_a14dReturn[3] = (char *)g_real + 0x35ec8;
                if (!patchHook(0x35ec3, a14dHook3, b3, sizeof b3)) return 0;
            }
            {
                static const unsigned char b4[] = {0xb9,0x4d,0x01,0x00,0x00};
                g_a14dReturn[4] = (char *)g_real + 0x35ef7;
                if (!patchHook(0x35ef2, a14dHook4, b4, sizeof b4)) return 0;
            }
            {
                static const unsigned char b5[] = {0xbf,0x4d,0x01,0x00,0x00};
                g_a14dReturn[5] = (char *)g_real + 0x53499;
                if (!patchHook(0x53494, a14dHook5, b5, sizeof b5)) return 0;
            }
            {
                static const unsigned char b6[] = {0xb9,0x4d,0x01,0x00,0x00};
                g_a14dReturn[6] = (char *)g_real + 0x73e52;
                if (!patchHook(0x73e4d, a14dHook6, b6, sizeof b6)) return 0;
            }
            {
                static const unsigned char b7[] = {0xb9,0x4d,0x01,0x00,0x00};
                g_a14dReturn[7] = (char *)g_real + 0x73ef2;
                if (!patchHook(0x73eed, a14dHook7, b7, sizeof b7)) return 0;
            }
            {
                static const unsigned char b8[] = {0xb9,0x4d,0x01,0x00,0x00};
                g_a14dReturn[8] = (char *)g_real + 0x7d304;
                if (!patchHook(0x7d2ff, a14dHook8, b8, sizeof b8)) return 0;
            }
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_TUPLE_DUMP", flag, sizeof flag)) {
            static const unsigned char tupleBytes[] = {0xb9,0x04,0x00,0x00,0x00};
            loadTupleDump();
            g_tupleReturn = (char *)g_real + 0x2d558;
            if (!patchHook(0x2d553, tupleHook, tupleBytes, sizeof tupleBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_LOAD_TRACE", flag, sizeof flag)) {
            static const unsigned char loadBytes[] = {0x53,0x56,0x8b,0xf1,0x8b,0xda};
            g_loadReturn = (char *)g_real + 0x212ff;
            if (!patchHook(0x212f9, loadHook, loadBytes, sizeof loadBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_REGION_TRACE", flag, sizeof flag)) {
            static const unsigned char regionBytes[] = {0x8b,0x44,0x24,0x24,0xe9};
            g_regionReturn = (char *)g_real + 0x3fae7;
            if (!patchHook(0x3fca2, regionHook, regionBytes, sizeof regionBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_KILL_FORCE", flag, sizeof flag)) {
            static const unsigned char killBytes[] = {0x89,0x68,0x38,0x8b,0x44};
            loadKillForce();
            g_killReturn = (char *)g_real + 0x3ebe6;
            if (!patchHook(0x3ebdf, killHook, killBytes, sizeof killBytes)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_FACTOR_ADD", flag, sizeof flag)) {
            static const unsigned char imulEsi[] = {0x0f,0xaf,0x74,0x24,0x24};
            loadFactorAdd();
            g_factorReturn = (char *)g_real + 0x225b0;
            if (!patchHook(0x225ab, factorHook, imulEsi, sizeof imulEsi)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_WEIGHT_TRACE", flag, sizeof flag)) {
            static const unsigned char imulEax[] = {0x0f,0xaf,0x44,0x24,0x24};
            static const unsigned char imulEdx[] = {0x0f,0xaf,0x54,0x24,0x24};
            g_wtReturn[0] = (char *)g_real + 0x226d1;
            g_wtReturn[1] = (char *)g_real + 0x22860;
            g_wtReturn[2] = (char *)g_real + 0x229ba;
            g_wtReturn[3] = (char *)g_real + 0x22c23;
            if (!patchHook(0x226cc, wtLoadHook, imulEax, sizeof imulEax)) return 0;
            if (!patchHook(0x2285b, wtLoad163Hook, imulEax, sizeof imulEax)) return 0;
            if (!patchHook(0x229b5, wtUseHook, imulEdx, sizeof imulEdx)) return 0;
            if (!patchHook(0x22c1e, wtUse2Hook, imulEax, sizeof imulEax)) return 0;
        }
        if (GetEnvironmentVariableA("HOMM3_VC6_PRIO_TRACE", flag, sizeof flag)) {
            g_prioRefReturn = (char *)g_real + 0x22d51;
            g_prioRef2Return = (char *)g_real + 0x22d71;
            g_prioLiveTarget = (char *)g_real + 0x22d86;
            if (!patchHook(0x22d4c, prioRefHook, refBytes, sizeof refBytes)) return 0;
            if (!patchHook(0x22d6b, prioRef2Hook, ref2Bytes, sizeof ref2Bytes)) return 0;
            if (!patchHook(0x22d99, prioLiveHook, liveBytes, sizeof liveBytes)) return 0;
        }
    }
    loadMergeVeto();
    loadRotate();
    loadPrioAdd();
    if (g_prioAddCount) {
        static const unsigned char prioAddBytes[] = {0x8b,0x85,0x58,0xd8,0x79,0x10};
        g_prioAddSlot = (unsigned long)g_real + 0x9d858;
        g_prioAddReturn = (char *)g_real + 0x2d4d2;
        if (!patchHook(0x2d4cc, prioAddHook, prioAddBytes, sizeof prioAddBytes)) return 0;
    }
    {
        static const unsigned char rotateBytes[] = {0x8b,0x35,0x10,0xd7,0x79,0x10};
        g_cursorSlot = (unsigned long *)((char *)g_real + 0x9d710);
        g_rotateReturn = (char *)g_real + 0x332db;
        if (!patchHook(0x332d5, rotateHook, rotateBytes, sizeof rotateBytes)) return 0;
    }
    {
        char flag[8];
        g_kindTrace = GetEnvironmentVariableA("HOMM3_VC6_KIND_TRACE", flag, sizeof flag) != 0;
    }
    if (g_kindTrace) {
        static const unsigned char kindBytes[] = {0x80,0x78,0x04,0x07,0x0f,0x84,0x69,0x01,0x00,0x00};
        g_kindNext = (char *)g_real + 0x736f;
        g_kindTaken = (char *)g_real + 0x74d8;
        if (!patchHook(0x7365, kindHook, kindBytes, sizeof kindBytes)) return 0;
    }
    {
        char flag[8];
        g_constTrace = GetEnvironmentVariableA("HOMM3_VC6_CONST_TRACE", flag, sizeof flag) != 0;
    }
    if (g_constTrace) {
        static const unsigned char useBytes[] = {0x55,0x8b,0xec,0x83,0xec,0x20};
        static const unsigned char keepBytes[] = {0x8b,0x46,0x30,0x39,0x68,0x14};
        g_constUseReturn = (char *)g_real + 0x2c6d4;
        g_constKeepReturn = (char *)g_real + 0x2ce67;
        if (!patchHook(0x2c6ce, constUseHook, useBytes, sizeof useBytes)) return 0;
        if (!patchHook(0x2ce61, constKeepHook, keepBytes, sizeof keepBytes)) return 0;
    }
    {
        char flag[8];
        g_symTrace = GetEnvironmentVariableA("HOMM3_VC6_SYM_TRACE", flag, sizeof flag) != 0;
    }
    if (g_symTrace) {
        static const unsigned char freeBytes[] = {0xa1,0x84,0xbc,0x79,0x10};
        static const unsigned char reuseBytes[] = {0x8b,0x56,0x28,0xb9,0x15,0x00,0x00,0x00};
        static const unsigned char freshBytes[] = {0x8b,0x70,0x04,0x8b,0x0d,0x80,0xbc,0x79,0x10};
        g_symFreeHead = (unsigned long *)((char *)g_real + 0x9bc84);
        g_symArenaContext = (unsigned long *)((char *)g_real + 0x9bc80);
        g_symFreeReturn = (char *)g_real + 0x3b58;
        g_symReuseReturn = (char *)g_real + 0x1e4f;
        g_symFreshReturn = (char *)g_real + 0x1e34;
        if (!patchHook(0x3b53, symFreeHook, freeBytes, sizeof freeBytes)) return 0;
        if (!patchHook(0x1e47, symReuseHook, reuseBytes, sizeof reuseBytes)) return 0;
        if (!patchHook(0x1e2b, symFreshHook, freshBytes, sizeof freshBytes)) return 0;
    }
    {
        char flag[8];
        g_treeTrace = GetEnvironmentVariableA("HOMM3_VC6_TREE_TRACE", flag, sizeof flag) != 0;
    }
    if (g_treeTrace) {
        static const unsigned char treeBytes[] = {0xe8,0x03,0x01,0x00,0x00};
        g_treeCompare = (char *)g_real + 0xe407;
        g_treeReturn = (char *)g_real + 0xe304;
        if (!patchHook(0xe2ff, treeHook, treeBytes, sizeof treeBytes)) return 0;
    }
    {
        char flag[8];
        g_rankTrace = GetEnvironmentVariableA("HOMM3_VC6_RANK_TRACE", flag, sizeof flag) != 0;
    }
    if (g_rankTrace) {
        static const unsigned char rankBytesA[] = {0x8b,0x4d,0x18,0xba,0x2f,0xe1,0x70,0x10};
        static const unsigned char rankBytesB[] = {0x8b,0x4b,0x18,0xba,0x2f,0xe1,0x70,0x10};
        g_rankCompare = (char *)g_real + 0xe12f;
        g_rankReturnA = (char *)g_real + 0xd003;
        g_rankReturnB = (char *)g_real + 0xd191;
        if (!patchHook(0xcffb, rankHookA, rankBytesA, sizeof rankBytesA)) return 0;
        if (!patchHook(0xd189, rankHookB, rankBytesB, sizeof rankBytesB)) return 0;
        {
            static const unsigned char fieldBytes[] = {0x8b,0xc6,0x5f,0x5e,0x5d};
            static const unsigned char fieldNewBytes[] = {0x66,0x8b,0x4c,0x24,0x10};
            static const unsigned char phaseBytes[] = {0xa1,0xe8,0xc2,0x7a,0x10};
            g_fieldReturn = (char *)g_real + 0x386c;
            g_fieldNewReturn = (char *)g_real + 0x389a;
            g_checkpointReturn = (char *)g_real + 0x9ab9;
            if (!patchHook(0x3867, fieldHook, fieldBytes, sizeof fieldBytes)) return 0;
            if (!patchHook(0x3895, fieldNewHook, fieldNewBytes, sizeof fieldNewBytes)) return 0;
            if (!patchHook(0x9ab4, checkpointHook, phaseBytes, sizeof phaseBytes)) return 0;
            {
                static const unsigned char exprBytes[] = {0x66,0x89,0x70,0x10,0x81,0xe6,0xff,0x0f,0x00,0x00};
                g_exprReturn = (char *)g_real + 0x64cf;
                if (!patchHook(0x64c5, exprHook, exprBytes, sizeof exprBytes)) return 0;
                {
                    static const unsigned char entryBytes[] = {0x8b,0x44,0x24,0x08,0x56};
                    static const unsigned char readyBytes[] = {0x8b,0xd6,0xb9,0x4a,0x01,0x00,0x00};
                    g_valueEntryReturn = (char *)g_real + 0x6ab9;
                    g_valueReadyReturn = (char *)g_real + 0x6acf;
                    if (!patchHook(0x6ab4, valueEntryHook, entryBytes, sizeof entryBytes)) return 0;
                    if (!patchHook(0x6ac8, valueReadyHook, readyBytes, sizeof readyBytes)) return 0;
                }
            }
        }
    }
    loadAddrKnobs();
    if (g_addrTrace || g_addrSwapCount) {
        static const unsigned char storeBytes[] = {0xc7,0x46,0x04,0x4d,0x01,0x00,0x00};
        static void (*const hooks[4])(void) = {addrHook0, addrHook1, addrHook2, addrHook3};
        unsigned k;
        for (k = 0; k < 4; ++k) {
            g_addrReturn[k] = (char *)g_real + g_addrSite[k] + 7;
            if (!patchHook(g_addrSite[k], (void *)hooks[k], storeBytes, sizeof storeBytes)) return 0;
        }
    }
    loadBinKnobs();
    if (g_binTrace || g_binFirstCount || g_binSwapCount) {
        unsigned char entryBytes[] = {0x83,0xec,0x14,0xa1,0,0,0,0};
        static const unsigned char joinBytes[] = {0x8b,0x44,0x24,0x1c,0x33,0xdb};
        g_binCountSlot = (unsigned long)g_real + 0x9f20c;
        *(unsigned long *)(entryBytes + 4) = g_binCountSlot;
        g_binEntryReturn = (char *)g_real + 0x4984e;
        g_binJoinReturn = (char *)g_real + 0x49a6e;
        if (!patchHook(0x49846, binEntryHook, entryBytes, sizeof entryBytes)) return 0;
        if (!patchHook(0x49a68, binJoinHook, joinBytes, sizeof joinBytes)) return 0;
        if (g_binTrace) {
            static const unsigned char refBytes[] = {0x55,0x56,0x57,0x8b,0xfa};
            g_binRefReturn = (char *)g_real + 0x1fc8e;
            if (!patchHook(0x1fc89, binRefHook, refBytes, sizeof refBytes)) return 0;
        }
    }
    loadHashShift();
    if (!loadHandleShift()) return 0;
    if (!loadPhaseState()) return 0;
    {
        /* Diagnostic heap displacement: HOMM3_VC6_HEAP_PAD="malloc,local"
         * byte counts allocated once before C2 runs. */
        char text[64];
        DWORD n = GetEnvironmentVariableA("HOMM3_VC6_HEAP_PAD", text, sizeof text);
        if (n && n < sizeof text) {
            unsigned long a = 0, b = 0, i;
            int second = 0;
            typedef void *(__cdecl *mallocFunction)(unsigned);
            mallocFunction m = (mallocFunction)GetProcAddress(GetModuleHandleA("msvcrt.dll"), "malloc");
            for (i = 0; i < n; ++i) {
                if (text[i] == ',') { second = 1; continue; }
                if (text[i] >= '0' && text[i] <= '9') {
                    if (second) b = b * 10 + (text[i] - '0'); else a = a * 10 + (text[i] - '0');
                }
            }
            if (a && m) m(a);
            if (b) LocalAlloc(LMEM_FIXED, b);
        }
    }
    if (g_shiftK || g_keyLog) {
        static const unsigned char lookupBytes[] = {0x25,0xff,0x03,0x00,0x00};
        static const unsigned char insertBytes[] = {0x25,0xff,0x03,0x00,0x00};
        static const unsigned char unlinkBytes[] = {0x81,0xe7,0xff,0x03,0x00,0x00};
        g_lookupReturn = (char *)g_real+0x232f3;
        g_insertReturn = (char *)g_real+0x2126c;
        g_unlinkReturn = (char *)g_real+0x213e2;
        if (!patchHook(0x232ee, lookupHook, lookupBytes, 5)) return 0;
        if (!patchHook(0x21267, insertHook, insertBytes, 5)) return 0;
        if (!patchHook(0x213dc, unlinkHook, unlinkBytes, 6)) return 0;
    }
    {
        static const unsigned char vetoPassBytes[] = {0x5f,0x5e,0x5d,0x33,0xc0,0x5b};
        static const unsigned char vetoFailBytes[] = {0x5f,0x5e,0x5d,0xb8,0x01,0x00,0x00,0x00};
        static const unsigned char contextBytes[] = {0xf7,0x47,0x73,0x80,0x20,0x00,0x00};
        g_contextRejectReturn = (char *)g_real+0x93d69;
        if (!patchHook(0x93d62, contextRejectHook, contextBytes, sizeof contextBytes)) return 0;
        g_vetoPassReturn = (char *)g_real+0x94a25;
        g_vetoFailReturn = (char *)g_real+0x94b98;
        if (!patchHook(0x94a1f, vetoPassHook, vetoPassBytes, sizeof vetoPassBytes)) return 0;
        if (!patchHook(0x94b90, vetoFailHook, vetoFailBytes, sizeof vetoFailBytes)) return 0;
    }
    g_mergeReturnA = (char *)g_real+0x36b00;
    g_mergeReturnB = (char *)g_real+0x3e3e6;
    if (!patchHook(0x36afa, mergeHookA, mergeBytesA, 6)) return 0;
    if (!patchHook(0x3e3e0, mergeHookB, mergeBytesB, 6)) return 0;
    loadCover();
    installed = 1;
    return 1;
}
