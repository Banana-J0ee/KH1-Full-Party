/* KH1 Debug: a testing helper for KH1 Full Party (a separate DLL, not part of
 * the mod or its releases). See README.md next to this folder.
 *
 * - O key (game window focused): every party member (Sora, the friends and
 *   the Full Party 4th member) drops to 1 HP and 0 MP.
 * - Sora one-shots: every hit Sora lands does at least the target's current
 *   HP. Targets the game marks as unable to die right now (scripted fights)
 *   are still capped at HP - 1, exactly as the game caps them. Friends' hits
 *   are unchanged. Off with kh1debug_noonehit.txt.
 * - HP tracer (on with kh1debug_trace.txt): hardware write-watch on the HP
 *   field of each party slot; every rise (or, with "all" in the file, every
 *   change) is logged with the game code that wrote it.
 *
 * Switch files go next to the DLL or next to the game exe (the Mod Manager
 * clears the DLL folder on every build, so the game folder is the lasting
 * place). Works on the Steam and the Epic Games Store build; on anything
 * else it logs and does nothing. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <tlhelp32.h>

typedef unsigned char u8;
typedef unsigned int u32;
typedef int s32;

typedef struct {
    const char *name;
    u32 stamp;          /* PE TimeDateStamp */
    u32 party;          /* party body array (4 pointers with Full Party) */
    u32 handles;        /* handle -> pointer table */
    u32 party_ref;      /* an instruction 'mov rdx,[rip+party]' (rel32 at +3) */
    u32 handles_ref;    /* 'lea rdx,[rip+handles]' in the handle lookup (rel32 at +3) */
    u32 damage_fn;      /* damage of one hit: (attack, target entity, hit flags) -> damage */
} Build;

static const Build builds[] = {
    { "Steam", 0x669e37ce, 0x2d37280, 0x2ee3980, 0x17c7ff, 0x38af51, 0x2bfa80 },
    { "Epic",  0x669e4448, 0x2d37c80, 0x2ee4730, 0x17a71f, 0x38b241, 0x2bd8d0 },
};

#define ENT_STATS_H 0x6c   /* entity: stats handle */
#define ST_HP       0x3c   /* stats: current HP (max at +0x40) */
#define ST_MP       0x44   /* stats: current MP (max at +0x48) */

#define ENT_DESC_H  0x130  /* entity: actor descriptor handle (character id u16 at +0x4c) */
#define ENT_LOCK_H  0x148  /* entity: handle whose +0x184 bit 0x10 = cannot die now */
#define ATK_OWNER_H 0x34   /* attack: attacker entity handle */

/* first 15 bytes of the damage function: mov [rsp+8],rbx; mov [rsp+10h],rbp;
 * mov [rsp+18h],rsi (no rip-relative operands, safe to move) */
static const u8 damage_prologue[15] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18 };

typedef int (*DamageFn)(u8 *attack, u8 *target, u32 *flags);
static DamageFn o_damage;

static u8 *g_base;
static const Build *g_build;
static char g_logpath[MAX_PATH], g_dlldir[MAX_PATH], g_gamedir[MAX_PATH];

static void logf_(const char *fmt, ...)
{
    FILE *f = fopen(g_logpath, "a");
    va_list ap;
    if (!f)
        return;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static int writable(void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT)
        return 0;
    if (!(mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY)) || (mi.Protect & PAGE_GUARD))
        return 0;
    return (u8 *)p + n <= (u8 *)mi.BaseAddress + mi.RegionSize;
}

static u8 *riprel(u32 rva)   /* target of the rel32 at rva (7-byte instruction, rel32 at +3) */
{
    return g_base + rva + 7 + *(s32 *)(g_base + rva + 3);
}

static u8 *handle_get(u32 h)  /* same arithmetic as the game's handle lookup */
{
    u8 *const *tab = (u8 *const *)(g_base + g_build->handles);
    u8 *seg;
    if (!h)
        return NULL;
    h &= 0x7fffffff;
    seg = tab[h >> 25];
    if (!seg)
        return NULL;
    return (u8 *)((UINT_PTR)seg | (h & 0x1ffffff));
}

static int sora_attack(u8 *attack)
{
    u8 *who, *desc;
    if (!attack || !writable(attack, 0x40))
        return 0;
    who = handle_get(*(u32 *)(attack + ATK_OWNER_H));
    if (!who || !writable(who, 0x200))
        return 0;
    desc = handle_get(*(u32 *)(who + ENT_DESC_H));
    return desc && writable(desc, 0x50) && *(unsigned short *)(desc + 0x4c) == 0;
}

static int damage_hook(u8 *attack, u8 *target, u32 *flags)
{
    int dmg = o_damage(attack, target, flags), hp;
    u8 *st, *lock;
    if (dmg <= 0 || !target || !sora_attack(attack))
        return dmg;
    st = handle_get(*(u32 *)(target + ENT_STATS_H));
    if (!st || !writable(st, 0x50))
        return dmg;
    hp = *(s32 *)(st + ST_HP);
    if (hp > dmg)
        dmg = hp;
    lock = handle_get(*(u32 *)(target + ENT_LOCK_H));     /* same test as the game */
    if (lock && writable(lock, 0x188) && (lock[0x184] & 0x10) && dmg >= hp)
        dmg = hp - 1 > 0 ? hp - 1 : 1;
    return dmg;
}

/* Jump from the damage function to damage_hook; the 15 moved bytes plus a
 * jump back make the call-through to the original. */
static int install_damage_hook(void)
{
    u8 *fn = g_base + g_build->damage_fn, *tr;
    DWORD old;
    if (memcmp(fn, damage_prologue, sizeof damage_prologue)) {
        logf_("damage function bytes do not match: Sora one-shot not installed");
        return 0;
    }
    tr = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr)
        return 0;
    memcpy(tr, fn, 15);
    tr[15] = 0xff; tr[16] = 0x25; *(u32 *)(tr + 17) = 0;      /* jmp [rip+0] */
    *(u8 **)(tr + 21) = fn + 15;
    o_damage = (DamageFn)tr;
    if (!VirtualProtect(fn, 15, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    fn[0] = 0xff; fn[1] = 0x25; *(u32 *)(fn + 2) = 0;          /* jmp [rip+0] */
    *(void **)(fn + 6) = (void *)damage_hook;
    fn[14] = 0x90;
    VirtualProtect(fn, 15, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, 15);
    logf_("Sora one-shot installed");
    return 1;
}

static void drain_party(void)
{
    u8 **party = (u8 **)(g_base + g_build->party);
    int n = 0;
    for (int i = 0; i < 4; i++) {
        u8 *e = party[i], *st;
        if (!e || !writable(e, 0x100))
            continue;
        st = handle_get(*(u32 *)(e + ENT_STATS_H));
        if (!st || !writable(st, 0x50))
            continue;
        logf_("slot %d: HP %d/%d -> 1, MP %d/%d -> 0", i, *(s32 *)(st + ST_HP), *(s32 *)(st + 0x40),
              *(s32 *)(st + ST_MP), *(s32 *)(st + 0x48));
        *(s32 *)(st + ST_HP) = 1;
        *(s32 *)(st + ST_MP) = 0;
        n++;
    }
    logf_("O pressed: %d party member(s) set to 1 HP / 0 MP", n);
}

static int game_focused(void)
{
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    if (!w)
        return 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

/* ------------------------------------------------------------ switch files */

/* Does `name` exist next to the DLL or next to the game exe? Copies its
 * first line into first (if given). */
static int flag_file(const char *name, char *first, size_t n)
{
    const char *dirs[2] = { g_dlldir, g_gamedir };
    for (int i = 0; i < 2; i++) {
        char p[MAX_PATH * 2];
        FILE *f;
        snprintf(p, sizeof p, "%s%s", dirs[i], name);
        if (!(f = fopen(p, "r")))
            continue;
        if (first && n) {
            first[0] = 0;
            if (fgets(first, (int)n, f))
                first[strcspn(first, "\r\n")] = 0;
        }
        fclose(f);
        return 1;
    }
    return 0;
}

/* --------------------------------------------------------------- HP tracer
 * DR0-DR3 watch writes to the HP field of party slots 0-3, in every game
 * thread. A vectored handler logs each rise (or every change in "all" mode)
 * with the game address that wrote it and the game return addresses on the
 * stack. Addresses are RVAs; look them up in the disassembly. */
static int g_trace, g_trace_all;
static volatile s32 *g_hp[4];
static s32 g_last[4];
static volatile LONG g_trace_lines;

static void trace_log(int slot, s32 from, s32 to, CONTEXT *c)
{
    char buf[700];
    int n = snprintf(buf, sizeof buf, "%s slot %d HP %d -> %d  at %llx  stack:", to > from ? "HEAL" : "HIT ",
                     slot, from, to, (unsigned long long)(c->Rip - (UINT_PTR)g_base));
    UINT_PTR *sp = (UINT_PTR *)c->Rsp, lo = (UINT_PTR)g_base, hi = (UINT_PTR)g_base + 0x2000000;
    int found = 0;
    for (int i = 0; i < 160 && found < 10 && n < (int)sizeof buf - 20; i++) {
        if (!writable(sp + i, 8))
            break;
        if (sp[i] > lo && sp[i] < hi) {
            n += snprintf(buf + n, sizeof buf - n, " %llx", (unsigned long long)(sp[i] - lo));
            found++;
        }
    }
    logf_("%s", buf);
}

static LONG CALLBACK trace_veh(EXCEPTION_POINTERS *ep)
{
    CONTEXT *c = ep->ContextRecord;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !(c->Dr6 & 0xf))
        return EXCEPTION_CONTINUE_SEARCH;
    for (int i = 0; i < 4; i++) {
        if (!(c->Dr6 & (1u << i)) || !g_hp[i])
            continue;
        s32 v = *g_hp[i];
        if ((v > g_last[i] || (g_trace_all && v != g_last[i])) && InterlockedIncrement(&g_trace_lines) < 500)
            trace_log(i, g_last[i], v, c);
        g_last[i] = v;
    }
    c->Dr6 = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

/* Point DR0-DR3 at the current party HP fields in every thread. Re-run every
 * half second; threads are re-armed when a slot changes and every few
 * seconds (for new threads). */
static void trace_arm(void)
{
    static int rounds;
    u8 **party = (u8 **)(g_base + g_build->party);
    int changed = 0;
    for (int i = 0; i < 4; i++) {
        u8 *e = party[i], *st;
        volatile s32 *want = NULL;
        if (e && writable(e, 0x100) && (st = handle_get(*(u32 *)(e + ENT_STATS_H))) && writable(st, 0x50))
            want = (s32 *)(st + ST_HP);
        if (want != g_hp[i]) {
            changed = 1;
            g_hp[i] = want;
            g_last[i] = want ? *want : 0;
            if (want) {
                u8 *d = handle_get(*(u32 *)(e + ENT_DESC_H));
                logf_("watch slot %d: id %05x char %d HP %d/%d", i, *(u32 *)(e + 4),
                      d && writable(d, 0x50) ? *(unsigned short *)(d + 0x4c) : -1, *want, *((s32 *)want + 1));
            }
        }
    }
    if (!changed && ++rounds % 7)
        return;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te;
    DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId();
    if (snap == INVALID_HANDLE_VALUE)
        return;
    memset(&te, 0, sizeof te);
    te.dwSize = sizeof te;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == me)
            continue;
        HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, te.th32ThreadID);
        if (!t)
            continue;
        if (SuspendThread(t) != (DWORD)-1) {
            CONTEXT c;
            memset(&c, 0, sizeof c);
            c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (GetThreadContext(t, &c)) {
                c.Dr0 = (DWORD64)g_hp[0]; c.Dr1 = (DWORD64)g_hp[1];
                c.Dr2 = (DWORD64)g_hp[2]; c.Dr3 = (DWORD64)g_hp[3];
                c.Dr7 = 0;
                for (int i = 0; i < 4; i++)
                    if (g_hp[i])     /* local enable, break on write, 4 bytes */
                        c.Dr7 |= (1ull << (i * 2)) | (1ull << (16 + i * 4)) | (3ull << (18 + i * 4));
                c.Dr6 = 0;
                SetThreadContext(t, &c);
            }
            ResumeThread(t);
        }
        CloseHandle(t);
    }
    CloseHandle(snap);
}

static DWORD WINAPI worker(LPVOID arg)
{
    int was_down = 0, tick = 0;
    (void)arg;
    for (;;) {
        int down = (GetAsyncKeyState('O') & 0x8000) != 0;
        if (down && !was_down && game_focused())
            drain_party();
        was_down = down;
        if (g_trace && ++tick % 30 == 0)
            trace_arm();
        Sleep(15);
    }
    return 0;
}

static int detect(void)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)g_base;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(g_base + dos->e_lfanew);
    for (size_t i = 0; i < sizeof builds / sizeof builds[0]; i++) {
        const Build *b = &builds[i];
        if (nt->FileHeader.TimeDateStamp != b->stamp)
            continue;
        g_build = b;
        if (riprel(b->party_ref) != g_base + b->party || riprel(b->handles_ref) != g_base + b->handles) {
            logf_("%s build recognised by its stamp, but the code does not match: doing nothing", b->name);
            return 0;
        }
        logf_("kh1debug loaded (%s build). O = party to 1 HP / 0 MP.", b->name);
        return 1;
    }
    logf_("kh1debug: unknown game build (stamp %08x): doing nothing", (unsigned)nt->FileHeader.TimeDateStamp);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char *slash;
        DisableThreadLibraryCalls(inst);
        GetModuleFileNameA(inst, g_dlldir, MAX_PATH);
        slash = strrchr(g_dlldir, '\\');
        if (slash) slash[1] = 0;
        GetModuleFileNameA(NULL, g_gamedir, MAX_PATH);
        slash = strrchr(g_gamedir, '\\');
        if (slash) slash[1] = 0;
        snprintf(g_logpath, sizeof g_logpath, "%skh1debug_log.txt", g_dlldir);
        { FILE *f = fopen(g_logpath, "w"); if (f) fclose(f); }
        g_base = (u8 *)GetModuleHandleA(NULL);
        if (detect()) {
            char mode[16] = "";
            if (flag_file("kh1debug_noonehit.txt", NULL, 0))
                logf_("Sora one-shot off (kh1debug_noonehit.txt)");
            else
                install_damage_hook();
            if (flag_file("kh1debug_trace.txt", mode, sizeof mode)) {
                g_trace = 1;
                g_trace_all = !strncmp(mode, "all", 3);
                AddVectoredExceptionHandler(1, trace_veh);
                logf_("HP tracer on (%s)", g_trace_all ? "every change" : "rises only");
            }
            HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
            if (t)
                CloseHandle(t);
        }
    }
    return TRUE;
}
