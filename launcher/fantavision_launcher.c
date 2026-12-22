/* Fantavision.exe: build Fantavision Recompiled from the player's own disc image, then play.
 *
 * One program at the top of the release folder:
 *   Fantavision.exe                       built: start the game; not built: the setup window
 *   Fantavision.exe --setup               the setup window (another disc, settings, build again);
 *                                         holding Shift while starting it does the same
 *   Fantavision.exe --prepare --disc=<iso> [--data=<dir>]
 *                                         headless build (RecompLauncher's prepare step): no
 *                                         window, never waits for input, prints UTF-8
 *                                         "progress <0..1> <text>" lines, "wrong-input game
 *                                         <reason>" for a wrong file, the reason last on
 *                                         failure; exit 0 = built, 3 = wrong file
 *   Fantavision.exe --check-disc=<iso>    only check a disc image (prints what was found)
 *   Fantavision.exe [--disc=<iso>] [game arguments]
 *                                         built: start the game
 * Options: --data=<dir> (or RECOMPLAUNCHER_DATA): one folder for everything this program and
 * the game write: the toolkit and its build in <dir>\toolkit, logs in <dir>\logs, the memory
 * card and keys.ini in <dir>\saves. Without it: toolkit\, logs\ and saves\ in this folder.
 * --jobs=N (compile jobs); --force (build even if built).
 *
 * The build is the ps2-native-recomp toolkit's own (toolkit\, with our patches): its
 * scripts\portable.ps1 fetches the pinned build tools (each one checked by SHA-256), then
 * scripts\setup.sh --native-only and scripts\port.sh fantavision <iso> with our switchable
 * widescreen patch. This program checks the disc first, shows the progress, keeps a build
 * stamp so a built game starts at once, holds the settings and starts the game.
 * Based on Dead Ball Zone Recompiled's launcher (same owner, MIT). C99 + Win32 only.
 * Part of FantavisionRecomp, GPL-3.0-or-later (see LICENSE).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <commdlg.h>
#include <ctype.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <math.h>

/* ---- the game ---- */
#define APP_TITLE      L"Fantavision Recompiled"
#define GAME_NAME      L"fantavision"            /* port.sh's name: games\fantavision, build\native-fantavision */
#define BOOT_FILE      L"SCUS_971.05"
#define ISO_SIZE       1924235264ULL
#define ISO_SHA256     "f2230e85dcc12c5f935b156d4796bc9f7e6aea1fa44df389fe9ac363d14d2012"
#define PNACH_FILE     L"fantavision-widescreen.pnach"
#define PNACH_SECTION  L"Widescreen 16:9 (switchable)"
#define SWITCH_FILE    L"fantavision-widescreen-switch.txt"
#define CARD_NAME      L"fantavision.ps2"
#define STAMP_NAME     L"fv-build-stamp.txt"
#define STATE_NAME     L"launcher-state.txt"
#define KEYS_MARK      L"# written by the app before the first start"   /* host/keymap.hpp kAppMark */

/* Bump when what this program makes a build do changes (forces a rebuild). */
#define LAUNCHER_RECIPE L"1"

typedef struct { const wchar_t *serial, *region; int supported; } Version;
static const Version VERSIONS[] = {
    {L"SCUS-97105", L"USA", 1},
    {L"SCES-50002", L"Europe", 0},
    {L"SCPS-11002", L"Japan", 0},
};

/* The toolkit's pinned build tools (scripts\portable.ps1): the file that shows each one is there, and its download size. */
typedef struct { const wchar_t *probe; unsigned long long size; } Tool;
static const Tool TOOLS[] = {
    {L"llvm-mingw\\bin\\clang++.exe", 190677197ULL}, {L"cmake\\bin\\cmake.exe", 54400562ULL},
    {L"ninja\\ninja.exe", 291570ULL},                 {L"python\\python.exe", 11439094ULL},
    {L"mingit\\usr\\bin\\sh.exe", 39806486ULL},       {L"busybox\\busybox.exe", 675840ULL},
};
/* What scripts\setup.sh --native-only leaves (the toolkit's app checks the same files). */
static const wchar_t *const SETUP_FILES[] = {
    L"build\\tools\\eerecomp.exe", L"build\\tools\\vurecomp.exe",
    L"third_party\\wgpu-native\\lib\\libwgpu_native.a", L"third_party\\sdl2\\lib\\libSDL2.dll.a",
};

enum { WM_APP_PROGRESS = WM_APP + 1, WM_APP_LINE, WM_APP_DONE, WM_APP_CHECKED };
enum { IDC_DISC = 100, IDC_BROWSE, IDC_FOUND, IDC_STATUS, IDC_BAR, IDC_LOG, IDC_BUILD, IDC_PLAY,
       IDC_WIDE, IDC_FULL, IDC_RUMBLE, IDC_SCALE, IDC_KBD };

/* ---- state ---- */
static wchar_t g_root[MAX_PATH];        /* folder of this program */
static wchar_t g_data[MAX_PATH];        /* --data / RECOMPLAUNCHER_DATA, or empty */
static wchar_t g_disc[MAX_PATH];        /* the picked disc image */
static int g_jobs, g_force, g_headless;
static HANDLE g_out = INVALID_HANDLE_VALUE;
static int g_out_console;
static HWND g_wnd, g_edit, g_found, g_status, g_bar, g_log, g_btn_build, g_btn_play, g_btn_browse;
static HWND g_chk_wide, g_chk_full, g_chk_rumble, g_cmb_scale, g_cmb_kbd;
static HANDLE g_job;                    /* the build's processes; closing it ends them */
static volatile LONG g_busy, g_cancel;
static wchar_t g_last_line[1024];       /* last line of the build's output (the failure reason) */
static HANDLE g_logf = INVALID_HANDLE_VALUE;

/* ---- small helpers ---- */
static wchar_t *wdup_utf8(const char *s, int n) {
    int len = MultiByteToWideChar(CP_UTF8, 0, s, n, NULL, 0);
    wchar_t *w = (wchar_t *)calloc((size_t)len + 1, sizeof(wchar_t));
    if (w) MultiByteToWideChar(CP_UTF8, 0, s, n, w, len);
    return w;
}

static char *utf8_dup(const wchar_t *w) {
    int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = (char *)malloc((size_t)len + 1);
    if (s) WideCharToMultiByte(CP_UTF8, 0, w, -1, s, len, NULL, NULL);
    return s;
}

static void path_join(wchar_t *out, size_t cap, const wchar_t *a, const wchar_t *b) {
    size_t n = wcslen(a);
    swprintf(out, cap, (n && (a[n - 1] == L'\\' || a[n - 1] == L'/')) ? L"%ls%ls" : L"%ls\\%ls", a, b);
}

static int file_exists(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int dir_exists(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static void make_dirs(const wchar_t *p) { SHCreateDirectoryExW(NULL, p, NULL); }

static int file_stat(const wchar_t *p, unsigned long long *size, unsigned long long *mtime_ns) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(p, GetFileExInfoStandard, &d)) return 0;
    *size = ((unsigned long long)d.nFileSizeHigh << 32) | d.nFileSizeLow;
    unsigned long long ft = ((unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32) |
                            d.ftLastWriteTime.dwLowDateTime;
    *mtime_ns = (ft - 116444736000000000ULL) * 100ULL;
    return 1;
}

static void full_path(const wchar_t *in, wchar_t *out) {
    if (!GetFullPathNameW(in, MAX_PATH, out, NULL)) wcsncpy(out, in, MAX_PATH - 1);
}

static const wchar_t *file_name_of(const wchar_t *p) {
    const wchar_t *a = wcsrchr(p, L'\\'), *b = wcsrchr(p, L'/');
    if (b > a) a = b;
    return a ? a + 1 : p;
}

/* Read a small UTF-8 text file into a wide string (caller frees). */
static wchar_t *read_text(const wchar_t *path) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD size = GetFileSize(h, NULL), got = 0;
    if (size == INVALID_FILE_SIZE || size > (1u << 20)) { CloseHandle(h); return NULL; }
    char *buf = (char *)malloc(size + 1);
    if (!buf || !ReadFile(h, buf, size, &got, NULL)) { CloseHandle(h); free(buf); return NULL; }
    CloseHandle(h);
    buf[got] = 0;
    wchar_t *w = wdup_utf8(buf, (int)got);
    free(buf);
    return w;
}

/* Write a wide string as UTF-8 (no BOM), through a temporary file. */
static int write_text(const wchar_t *path, const wchar_t *text) {
    wchar_t tmp[MAX_PATH + 8];
    swprintf(tmp, MAX_PATH + 8, L"%ls.new", path);
    char *s = utf8_dup(text);
    if (!s) return 0;
    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w = 0;
    int ok = h != INVALID_HANDLE_VALUE && WriteFile(h, s, (DWORD)strlen(s), &w, NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    free(s);
    ok = ok && MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING);
    if (!ok) DeleteFileW(tmp);
    return ok;
}

/* Value of "key=" in key=value lines (out empty if missing). */
static void kv_get(const wchar_t *text, const wchar_t *key, wchar_t *out, size_t cap) {
    size_t kl = wcslen(key);
    out[0] = 0;
    for (const wchar_t *p = text; p && *p;) {
        const wchar_t *e = wcschr(p, L'\n');
        size_t n = e ? (size_t)(e - p) : wcslen(p);
        if (n > kl && !wcsncmp(p, key, kl) && p[kl] == L'=') {
            size_t v = n - kl - 1;
            if (v && p[kl + v] == L'\r') v--;
            if (v >= cap) v = cap - 1;
            wcsncpy(out, p + kl + 1, v);
            out[v] = 0;
            return;
        }
        p = e ? e + 1 : NULL;
    }
}

static void trim(wchar_t *s) {
    size_t n = wcslen(s);
    while (n && (s[n - 1] == L'\r' || s[n - 1] == L'\n' || s[n - 1] == L' ' || s[n - 1] == L'\t'))
        s[--n] = 0;
    size_t i = 0;
    while (s[i] == L' ' || s[i] == L'\t' || s[i] == 0xFEFF) i++;
    if (i) memmove(s, s + i, (wcslen(s + i) + 1) * sizeof(wchar_t));
}

/* Append one argument to a command line, quoted the way CommandLineToArgvW (and the MSYS
 * runtime of bash.exe) reads it. */
static void arg_append(wchar_t *cmd, size_t cap, const wchar_t *arg) {
    size_t n = wcslen(cmd);
    if (n && n + 1 < cap) cmd[n++] = L' ';
    if (*arg && !wcspbrk(arg, L" \t\n\v\"")) {
        swprintf(cmd + n, cap - n, L"%ls", arg);
        return;
    }
    if (n + 1 < cap) cmd[n++] = L'"';
    for (const wchar_t *p = arg;; p++) {
        unsigned bs = 0;
        while (*p == L'\\') { p++; bs++; }
        unsigned reps = !*p ? bs * 2 : (*p == L'"' ? bs * 2 + 1 : bs);
        for (unsigned i = 0; i < reps && n + 1 < cap; i++) cmd[n++] = L'\\';
        if (!*p) break;
        if (n + 1 < cap) cmd[n++] = *p;
    }
    if (n + 1 < cap) cmd[n++] = L'"';
    cmd[n < cap ? n : cap - 1] = 0;
}

/* C:\dir\file -> C:/dir/file (what bash.exe takes). */
static void posix_path(const wchar_t *in, wchar_t *out) {
    wcsncpy(out, in, MAX_PATH - 1);
    out[MAX_PATH - 1] = 0;
    for (wchar_t *p = out; *p; p++) if (*p == L'\\') *p = L'/';
}

/* ---- output: stdout lines (headless) or the window ---- */
static void out_raw(const wchar_t *line) {
    if (g_out == INVALID_HANDLE_VALUE || !g_out) return;
    DWORD w;
    if (g_out_console) {
        WriteConsoleW(g_out, line, (DWORD)wcslen(line), &w, NULL);
        WriteConsoleW(g_out, L"\r\n", 2, &w, NULL);
    } else {
        char *s = utf8_dup(line);
        if (s) {
            WriteFile(g_out, s, (DWORD)strlen(s), &w, NULL);
            WriteFile(g_out, "\n", 1, &w, NULL);
            free(s);
        }
    }
}

static void post_text(UINT msg, WPARAM wp, const wchar_t *text) {
    wchar_t *copy = _wcsdup(text ? text : L"");
    if (!copy || !PostMessageW(g_wnd, msg, wp, (LPARAM)copy)) free(copy);
}

static double g_last_f = -1;
static wchar_t g_last_text[256];

static void report_progress(double f, const wchar_t *text) {
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    /* only changes worth showing: the text, or a step of the bar */
    if (fabs(f - g_last_f) < 0.002 && !wcsncmp(text, g_last_text, 255)) return;
    g_last_f = f;
    wcsncpy(g_last_text, text, 255);
    if (g_headless) {
        wchar_t line[400];
        if (f >= 1) swprintf(line, 400, L"progress 1 %ls", text);
        else swprintf(line, 400, L"progress %.3f %ls", f, text);
        out_raw(line);
    } else {
        post_text(WM_APP_PROGRESS, (WPARAM)(f * 1000.0 + 0.5), text);
    }
}

static void log_file_line(const wchar_t *text) {
    if (g_logf == INVALID_HANDLE_VALUE) return;
    char *s = utf8_dup(text);
    DWORD w;
    if (s) { WriteFile(g_logf, s, (DWORD)strlen(s), &w, NULL); WriteFile(g_logf, "\r\n", 2, &w, NULL); free(s); }
}

/* A line of the build's output: the log file, and stdout (headless) or the window's detail box. */
static void report_line(const wchar_t *text) {
    if (!*text) return;
    wcsncpy(g_last_line, text, 1023);
    log_file_line(text);
    if (g_headless) out_raw(text);
    else post_text(WM_APP_LINE, 0, text);
}

static void report_linef(const wchar_t *fmt, ...) {
    wchar_t buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vswprintf(buf, 2048, fmt, ap);
    va_end(ap);
    report_line(buf);
}

static int fail_msg(wchar_t *err, size_t cap, const wchar_t *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vswprintf(err, cap, fmt, ap);
    va_end(ap);
    return 0;
}

/* ---- folders ---- */
static void base_dir(wchar_t *out) { wcscpy(out, g_data[0] ? g_data : g_root); }

/* The toolkit the build runs in: toolkit\ here, or <data>\toolkit (a copy of it). */
static void toolkit_dir(wchar_t *out) {
    wchar_t b[MAX_PATH];
    base_dir(b);
    path_join(out, MAX_PATH, b, L"toolkit");
}

static void source_toolkit_dir(wchar_t *out) { path_join(out, MAX_PATH, g_root, L"toolkit"); }

static void saves_dir(wchar_t *out) {
    wchar_t b[MAX_PATH];
    base_dir(b);
    path_join(out, MAX_PATH, b, L"saves");
}

static void logs_dir(wchar_t *out) {
    wchar_t b[MAX_PATH];
    base_dir(b);
    path_join(out, MAX_PATH, b, L"logs");
}

static void ours_file(wchar_t *out, const wchar_t *name) {
    wchar_t d[MAX_PATH];
    path_join(d, MAX_PATH, g_root, L"fantavision");
    path_join(out, MAX_PATH, d, name);
}

static void game_dir(wchar_t *out) {
    wchar_t tk[MAX_PATH];
    toolkit_dir(tk);
    path_join(out, MAX_PATH, tk, L"games\\" GAME_NAME);
}

static void game_exe(wchar_t *out) {
    wchar_t tk[MAX_PATH];
    toolkit_dir(tk);
    path_join(out, MAX_PATH, tk, L"build\\native-" GAME_NAME L"\\ps2run.exe");
}

static void keys_path(wchar_t *out) {
    wchar_t s[MAX_PATH];
    saves_dir(s);
    path_join(out, MAX_PATH, s, L"keys.ini");
}

/* ---- the build version and the stamp ---- */
static void read_first_line(const wchar_t *dir, const wchar_t *name, wchar_t *out, size_t cap) {
    wchar_t p[MAX_PATH];
    path_join(p, MAX_PATH, dir, name);
    wchar_t *v = read_text(p);
    wcsncpy(out, L"unknown", cap);
    if (v) {
        wchar_t *e = wcschr(v, L'\n');
        if (e) *e = 0;
        trim(v);
        if (*v) wcsncpy(out, v, cap - 1);
        out[cap - 1] = 0;
        free(v);
    }
}

static void build_id(wchar_t *out, size_t cap) {
    wchar_t version[64], pin[160], src[MAX_PATH];
    read_first_line(g_root, L"VERSION", version, 64);
    source_toolkit_dir(src);
    read_first_line(src, L"FANTAVISION_PIN.txt", pin, 160);
    swprintf(out, cap, L"fantavision %ls | toolkit %ls | launcher %ls", version, pin, LAUNCHER_RECIPE);
}

static void stamp_path(wchar_t *out) {
    wchar_t g[MAX_PATH];
    game_dir(g);
    path_join(out, MAX_PATH, g, STAMP_NAME);
}

static void state_path(wchar_t *out) {
    wchar_t b[MAX_PATH];
    base_dir(b);
    path_join(out, MAX_PATH, b, STATE_NAME);
}

/* Does a stamp-like text record this file (same path, size and time)? */
static int text_matches_file(const wchar_t *text, const wchar_t *path) {
    wchar_t sp[MAX_PATH], a[MAX_PATH], b[MAX_PATH], v[64];
    unsigned long long size, mt;
    kv_get(text, L"disc", sp, MAX_PATH);
    if (!sp[0]) return 0;
    full_path(sp, a);
    full_path(path, b);
    if (_wcsicmp(a, b) || !file_stat(b, &size, &mt)) return 0;
    kv_get(text, L"disc_size", v, 64);
    if (_wcstoui64(v, NULL, 10) != size) return 0;
    kv_get(text, L"disc_mtime_ns", v, 64);
    return _wcstoui64(v, NULL, 10) == mt;
}

static void disc_record(const wchar_t *disc, const wchar_t *head, wchar_t *out, size_t cap) {
    unsigned long long size = 0, mt = 0;
    wchar_t full[MAX_PATH];
    full_path(disc, full);
    file_stat(full, &size, &mt);
    swprintf(out, cap, L"%lsdisc=%ls\ndisc_size=%llu\ndisc_mtime_ns=%llu\n", head, full, size, mt);
}

/* Built with this build version (and, with disc, from this unchanged disc image)? */
static int is_built(const wchar_t *disc) {
    wchar_t sp[MAX_PATH], exe[MAX_PATH], id[512], have[512];
    stamp_path(sp);
    game_exe(exe);
    if (!file_exists(exe)) return 0;
    wchar_t *st = read_text(sp);
    if (!st) return 0;
    build_id(id, 512);
    kv_get(st, L"build", have, 512);
    int ok = !wcscmp(id, have);
    if (ok && disc && disc[0]) ok = text_matches_file(st, disc);
    free(st);
    return ok;
}

/* The disc image the game reads while it runs: games\fantavision\disc.iso (port.sh links it
 * there when it can), else the image the build was made from. Empty when neither is there. */
static void play_disc(wchar_t *out) {
    wchar_t g[MAX_PATH], sp[MAX_PATH];
    game_dir(g);
    path_join(out, MAX_PATH, g, L"disc.iso");
    if (file_exists(out)) return;
    out[0] = 0;
    stamp_path(sp);
    wchar_t *st = read_text(sp);
    if (st) {
        kv_get(st, L"disc", out, MAX_PATH);
        free(st);
    }
    if (out[0] && !file_exists(out)) out[0] = 0;
}

/* The last disc image that passed the check (path, size and time), and whether `disc` is it. */
static int disc_known_good(const wchar_t *disc) {
    wchar_t sp[MAX_PATH];
    state_path(sp);
    wchar_t *st = read_text(sp);
    if (!st) return 0;
    int ok = text_matches_file(st, disc);
    free(st);
    return ok;
}

static void remember_good_disc(const wchar_t *disc) {
    wchar_t sp[MAX_PATH], text[MAX_PATH + 200], b[MAX_PATH];
    base_dir(b);
    make_dirs(b);
    state_path(sp);
    disc_record(disc, L"", text, MAX_PATH + 200);
    write_text(sp, text);
}

static void initial_disc(wchar_t *out) {
    wchar_t sp[MAX_PATH];
    out[0] = 0;
    state_path(sp);
    wchar_t *st = read_text(sp);
    if (st) { kv_get(st, L"disc", out, MAX_PATH); free(st); }
}

/* ---- the disc check ---- */
typedef struct {
    int ok;                 /* 1: the right disc */
    int wrong;              /* 1: a wrong file (RecompLauncher's wrong-input); 0 with !ok: could not read it */
    wchar_t serial[32];
    wchar_t found[200];     /* what was found, for the window ("Fantavision (USA), SCUS-97105") */
    wchar_t msg[1200];      /* the reason when !ok */
} DiscCheck;

static int read_at(HANDLE f, unsigned long long off, void *buf, DWORD n) {
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)off;
    DWORD got = 0;
    return SetFilePointerEx(f, li, NULL, FILE_BEGIN) && ReadFile(f, buf, n, &got, NULL) && got == n;
}

static unsigned le32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }

/* SHA-256 of a file as lowercase hex; the bar from lo to hi. */
static int sha256_file(const wchar_t *path, char hex[65], double lo, double hi, const wchar_t *what) {
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    unsigned char digest[32];
    int ok = 0;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER total;
    GetFileSizeEx(f, &total);
    unsigned char *buf = (unsigned char *)malloc(4 << 20);
    if (buf && BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) >= 0 &&
        BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) >= 0) {
        unsigned long long done = 0;
        DWORD got;
        ok = 1;
        while (ReadFile(f, buf, 4 << 20, &got, NULL) && got) {
            if (g_cancel || BCryptHashData(h, buf, got, 0) < 0) { ok = 0; break; }
            done += got;
            double pct = total.QuadPart ? (double)done / (double)total.QuadPart : 1.0;
            report_progress(lo + (hi - lo) * pct, what);
        }
        if (ok && BCryptFinishHash(h, digest, 32, 0) >= 0) {
            for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", digest[i]);
            hex[64] = 0;
        } else {
            ok = 0;
        }
    }
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    free(buf);
    CloseHandle(f);
    return ok;
}

#define ACCEPTED L"Only an .iso disc image is accepted: a copy of the Fantavision (USA) DVD made with a disc " \
                 L"copying program, with 2048 bytes per sector."

static int wrong(DiscCheck *d, const wchar_t *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vswprintf(d->msg, 1200, fmt, ap);
    va_end(ap);
    d->ok = 0;
    d->wrong = 1;
    return 0;
}

/* Is this the Fantavision (USA) disc image? With `hash`, the whole file is checked by SHA-256
 * (the bar from lo to hi), unless it already passed (same path, size and time). */
static int check_disc(const wchar_t *path, DiscCheck *d, int hash, double lo, double hi) {
    memset(d, 0, sizeof *d);
    const wchar_t *name = file_name_of(path);
    const wchar_t *ext = wcsrchr(name, L'.');
    if (!path[0]) return wrong(d, L"No disc image was given. " ACCEPTED);
    if (dir_exists(path)) return wrong(d, L"%ls is a folder, not a disc image. " ACCEPTED, name);
    if (!file_exists(path)) {
        d->wrong = 1;
        swprintf(d->msg, 1200, L"The file %ls was not found. Was it moved or renamed?", path);
        return 0;
    }
    static const wchar_t *const archives[] = {L".zip", L".7z", L".rar", L".gz", L".xz"};
    static const wchar_t *const others[] = {L".bin", L".cue", L".chd", L".img", L".mdf", L".mds", L".nrg",
                                            L".cso", L".zso", L".ecm", L".elf", L".exe"};
    for (size_t i = 0; ext && i < sizeof archives / sizeof *archives; i++)
        if (!_wcsicmp(ext, archives[i]))
            return wrong(d, L"%ls is a compressed archive. Extract the .iso file from it first, then pick "
                         L"that .iso.", name);
    for (size_t i = 0; ext && i < sizeof others / sizeof *others; i++)
        if (!_wcsicmp(ext, others[i]))
            return wrong(d, L"%ls is a %ls file, not an .iso. " ACCEPTED, name, ext);

    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        swprintf(d->msg, 1200, L"%ls could not be opened (error %lu). Is it open in another program?",
                 name, GetLastError());
        return 0;
    }
    LARGE_INTEGER sz;
    GetFileSizeEx(f, &sz);
    unsigned long long size = (unsigned long long)sz.QuadPart;
    unsigned char pvd[2048];
    if (size < 18 * 2048ULL || !read_at(f, 16 * 2048ULL, pvd, 2048)) {
        CloseHandle(f);
        return wrong(d, L"%ls is too small to be a disc image. " ACCEPTED, name);
    }
    if (pvd[0] != 1 || memcmp(pvd + 1, "CD001", 5)) {
        unsigned char raw[16 + 8];
        static const unsigned char sync[12] = {0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0};
        int is_raw = read_at(f, 0, raw, sizeof raw) && !memcmp(raw, sync, 12);
        CloseHandle(f);
        if (is_raw)
            return wrong(d, L"%ls is a raw CD image (2352 bytes per sector, like a .bin), not an .iso. " ACCEPTED,
                         name);
        return wrong(d, L"%ls is not a disc image: it has no ISO 9660 file system. " ACCEPTED, name);
    }
    /* the root folder: its place and size are in the primary volume descriptor's root record */
    unsigned root_lba = le32(pvd + 156 + 2), root_len = le32(pvd + 156 + 10);
    if (root_len > 65536) root_len = 65536;
    unsigned char *dir = (unsigned char *)calloc(1, root_len + 2048);
    unsigned cnf_lba = 0, cnf_len = 0;
    if (dir && read_at(f, (unsigned long long)root_lba * 2048ULL, dir, root_len)) {
        for (unsigned off = 0; off < root_len;) {
            unsigned len = dir[off];
            if (!len) { off = (off / 2048 + 1) * 2048; continue; }
            if (off + len > root_len) break;
            unsigned nl = dir[off + 32];
            const char *nm = (const char *)dir + off + 33;
            if ((nl == 12 && !_strnicmp(nm, "SYSTEM.CNF;1", 12)) || (nl == 10 && !_strnicmp(nm, "SYSTEM.CNF", 10))) {
                cnf_lba = le32(dir + off + 2);
                cnf_len = le32(dir + off + 10);
            }
            off += len;
        }
    }
    free(dir);
    char cnf[4097] = {0};
    if (cnf_len > 4096) cnf_len = 4096;
    if (!cnf_lba || !cnf_len || !read_at(f, (unsigned long long)cnf_lba * 2048ULL, cnf, cnf_len)) {
        CloseHandle(f);
        return wrong(d, L"%ls is a disc image, but not of a PlayStation 2 game (it has no SYSTEM.CNF). "
                     L"Pick the .iso of Fantavision (USA).", name);
    }
    CloseHandle(f);
    /* BOOT2 = cdrom0:\SCUS_971.05;1 */
    const char *boot = NULL;
    for (const char *p = cnf; *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : p + strlen(p)) {
        while (*p == ' ' || *p == '\t') p++;
        if (!_strnicmp(p, "BOOT2", 5)) { boot = p + 5; break; }
    }
    if (!boot) {
        if (strstr(cnf, "BOOT"))
            return wrong(d, L"%ls is a PlayStation 1 disc image. Fantavision is a PlayStation 2 game: pick "
                         L"the .iso of Fantavision (USA).", name);
        return wrong(d, L"%ls is a disc image, but not of a PlayStation 2 game (its SYSTEM.CNF names no "
                     L"program). Pick the .iso of Fantavision (USA).", name);
    }
    char file[64] = {0};
    const char *s = strchr(boot, '=');
    s = s ? s + 1 : boot;
    const char *slash = NULL;
    for (const char *q = s; *q && *q != '\r' && *q != '\n'; q++) if (*q == '\\' || *q == ':' || *q == '/') slash = q;
    s = slash ? slash + 1 : s;
    size_t n = 0;
    while (s[n] && s[n] != ';' && s[n] != '\r' && s[n] != '\n' && s[n] != ' ' && n < 63) { file[n] = s[n]; n++; }
    /* SCUS_971.05 -> SCUS-97105 */
    size_t k = 0;
    for (size_t i = 0; i < n && k < 31; i++) {
        char c = file[i];
        if (c == '.') continue;
        d->serial[k++] = (wchar_t)(c == '_' ? '-' : toupper((unsigned char)c));
    }
    d->serial[k] = 0;
    const Version *v = NULL;
    for (size_t i = 0; i < sizeof VERSIONS / sizeof *VERSIONS; i++)
        if (!wcscmp(VERSIONS[i].serial, d->serial)) v = &VERSIONS[i];
    if (!v)
        return wrong(d, L"%ls is a PlayStation 2 disc image, but not Fantavision: its serial is %ls. "
                     L"This builds Fantavision (USA), serial SCUS-97105.", name, d->serial[0] ? d->serial : L"unknown");
    swprintf(d->found, 200, L"Fantavision (%ls), %ls", v->region, v->serial);
    if (!v->supported)
        return wrong(d, L"%ls is Fantavision (%ls, %ls), but only the USA version (SCUS-97105) is supported so "
                     L"far: the game's code sits at different places in each version.", name, v->region, v->serial);
    if (size != ISO_SIZE)
        return wrong(d, L"%ls is Fantavision (USA), but the image is not the right size (%llu bytes; a good "
                     L"copy has 1924235264). It is a bad or modified copy: make a new .iso from your disc.",
                     name, size);
    if (hash && !disc_known_good(path)) {
        char hex[65];
        if (!sha256_file(path, hex, lo, hi, L"Checking your disc image")) {
            if (g_cancel) { swprintf(d->msg, 1200, L"Stopped."); return 0; }
            swprintf(d->msg, 1200, L"%ls could not be read to the end. Is the drive or the file damaged?", name);
            return 0;
        }
        if (strcmp(hex, ISO_SHA256)) {
            wchar_t *w = wdup_utf8(hex, -1);
            wrong(d, L"%ls is Fantavision (USA, SCUS-97105) of the right size, but its contents differ from a good "
                  L"copy (SHA-256 %ls). It is a bad or modified copy: make a new .iso from your disc.",
                  name, w ? w : L"?");
            free(w);
            return 0;
        }
        remember_good_disc(path);
    }
    d->ok = 1;
    return 1;
}

/* ---- processes ---- */
static HANDLE nul_handle(DWORD access) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    return CreateFileW(L"NUL", access, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
}

static HANDLE new_kill_job(void) {
    HANDLE job = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    return job;
}

/* Start cmd with no window and stdin = NUL; stdout+stderr to *read_end (a pipe). */
static HANDLE spawn(wchar_t *cmd, const wchar_t *cwd, HANDLE *read_end, HANDLE job, const wchar_t *env_block) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE rd = NULL, wr = NULL, in = nul_handle(GENERIC_READ);
    if (!CreatePipe(&rd, &wr, &sa, 0)) return NULL;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {sizeof si};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi;
    BOOL ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE,
                             CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT,
                             (LPVOID)env_block, cwd, &si, &pi);
    CloseHandle(wr);
    CloseHandle(in);
    if (!ok) { CloseHandle(rd); return NULL; }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    *read_end = rd;
    return pi.hProcess;
}

/* The environment the toolkit's scripts run in: only the toolkit's portable tools on the PATH
 * and the basic Windows variables (as tools\portable\env.ps1 sets it). Caller frees. */
static const wchar_t *const ENV_KEEP[] = {
    L"SystemRoot", L"SystemDrive", L"windir", L"ComSpec", L"PATHEXT", L"TEMP", L"TMP", L"USERNAME", L"USERPROFILE",
    L"APPDATA", L"LOCALAPPDATA", L"ProgramData", L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432",
    L"CommonProgramFiles", L"CommonProgramFiles(x86)", L"CommonProgramW6432", L"ALLUSERSPROFILE", L"PUBLIC",
    L"HOMEDRIVE", L"HOMEPATH", L"OS", L"NUMBER_OF_PROCESSORS", L"PROCESSOR_ARCHITECTURE", L"PROCESSOR_IDENTIFIER",
    L"PROCESSOR_LEVEL", L"PROCESSOR_REVISION", L"COMPUTERNAME", L"DriverData", L"PSModulePath",
};

static int env_cmp(const void *a, const void *b) {
    const wchar_t *x = *(const wchar_t *const *)a, *y = *(const wchar_t *const *)b;
    for (;; x++, y++) {
        wchar_t cx = *x == L'=' ? 0 : towupper(*x), cy = *y == L'=' ? 0 : towupper(*y);
        if (cx != cy || !cx) return (int)cx - (int)cy;
    }
}

static wchar_t *build_env(const wchar_t *tk) {
    wchar_t *entries[96];
    int count = 0;
    wchar_t *all = GetEnvironmentStringsW();
    for (wchar_t *e = all; e && *e && count < 80; e += wcslen(e) + 1) {
        const wchar_t *eq = wcschr(e + 1, L'=');
        if (!eq || e[0] == L'=') continue;
        size_t nl = (size_t)(eq - e);
        for (size_t i = 0; i < sizeof ENV_KEEP / sizeof *ENV_KEEP; i++)
            if (wcslen(ENV_KEEP[i]) == nl && !_wcsnicmp(e, ENV_KEEP[i], nl)) { entries[count++] = _wcsdup(e); break; }
    }
    if (all) FreeEnvironmentStringsW(all);
    wchar_t sys[MAX_PATH], path[8 * MAX_PATH + 64], p[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    static const wchar_t *const dirs[] = {L"llvm-mingw\\bin", L"cmake\\bin", L"ninja", L"python", L"mingit\\cmd",
                                          L"mingit\\usr\\bin", L"busybox"};
    wcscpy(path, L"Path=");
    for (size_t i = 0; i < sizeof dirs / sizeof *dirs; i++) {
        swprintf(p, MAX_PATH, L"%ls\\tools\\portable\\%ls", tk, dirs[i]);
        wcscat(path, p);
        wcscat(path, L";");
    }
    wcscat(path, sys);
    entries[count++] = _wcsdup(path);
    entries[count++] = _wcsdup(L"PYTHONUTF8=1");
    entries[count++] = _wcsdup(L"PYTHONIOENCODING=utf-8");
    if (g_jobs > 0) {
        swprintf(p, MAX_PATH, L"PS2_JOBS=%d", g_jobs);
        entries[count++] = _wcsdup(p);
    }
    qsort(entries, (size_t)count, sizeof *entries, env_cmp);
    size_t total = 1;
    for (int i = 0; i < count; i++) total += wcslen(entries[i]) + 1;
    wchar_t *block = (wchar_t *)calloc(total + 1, sizeof(wchar_t)), *w = block;
    for (int i = 0; i < count; i++) {
        if (block) { wcscpy(w, entries[i]); w += wcslen(entries[i]) + 1; }
        free(entries[i]);
    }
    return block;
}

/* Run a child to its end. Each line of its output goes to on_line; on_tick runs about every
 * 0.25 s (the bar creeps while a step is silent). Returns the exit code, or -1 if it could not start. */
static int run_child(wchar_t *cmd, const wchar_t *cwd, const wchar_t *env, void (*on_line)(const wchar_t *),
                     void (*on_tick)(void)) {
    HANDLE rd = NULL, proc = spawn(cmd, cwd, &rd, g_job, env);
    if (!proc) return -1;
    char buf[8192], line[8192];
    size_t ll = 0;
    for (;;) {
        DWORD avail = 0, got = 0;
        if (!PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL)) break;      /* every writer is gone */
        if (!avail) {
            if (g_cancel) TerminateJobObject(g_job, 1);
            if (on_tick) on_tick();
            Sleep(100);
            continue;
        }
        if (!ReadFile(rd, buf, avail < sizeof buf ? avail : (DWORD)sizeof buf, &got, NULL) || !got) break;
        for (DWORD i = 0; i < got; i++) {
            if (buf[i] == '\n' || buf[i] == '\r' || ll == sizeof line - 1) {
                if (ll) {
                    line[ll] = 0;
                    wchar_t *w = wdup_utf8(line, -1);
                    if (w) { on_line(w); free(w); }
                }
                ll = 0;
            } else {
                line[ll++] = buf[i];
            }
        }
    }
    if (ll) {
        line[ll] = 0;
        wchar_t *w = wdup_utf8(line, -1);
        if (w) { on_line(w); free(w); }
    }
    CloseHandle(rd);
    WaitForSingleObject(proc, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(proc, &code);
    CloseHandle(proc);
    return (int)code;
}

/* ---- the progress bar of the build ---- */
/* Where each port.sh step sits within the port stage, and how many seconds it creeps toward its end
 * (as the toolkit's app has it). */
static const double STEP_RANGE[7][3] = {{0, 0, 1}, {0, 2, 5}, {2, 4, 5}, {4, 18, 60}, {18, 76, 240}, {76, 78, 5}, {78, 100, 90}};
static const wchar_t *const STEP_TEXT[7] = {
    L"Starting the build", L"Reading the disc image", L"Finding the game's program",
    L"Translating the game's code", L"Test-running the game to find code the first pass missed (a few minutes)",
    L"Preparing the game's vector unit programs", L"Compiling the game (the longest step)",
};

static double g_lo, g_hi;           /* the current stage's part of the bar */
static int g_step;                  /* port.sh's step, 0 before the first */
static ULONGLONG g_step_t0;
static double g_step_frac = -1;     /* from ninja's [a/b] lines, or -1 */
static wchar_t g_text[256];
static int g_stage;                 /* 1 tools, 2 setup, 3 port */
static unsigned long long g_tools_total, g_tools_done, g_tools_cur, g_tools_cur_size;
static wchar_t g_tools_error[512];

static void show(double f_in_stage) { report_progress(g_lo + (g_hi - g_lo) * f_in_stage, g_text); }

static double creep(double seconds, double t) { return 1.0 - exp(-t / (seconds > 0 ? seconds : 1)); }

static void stage_tick(void) {
    double t = (double)(GetTickCount64() - g_step_t0) / 1000.0;
    if (g_stage == 1) {
        double f = g_tools_total ? (double)(g_tools_done + g_tools_cur) / (double)g_tools_total : 0;
        show(f > 1 ? 1 : f);
    } else if (g_stage == 2) {
        show(g_step_frac >= 0 ? g_step_frac : 0.9 * creep(150, t));
    } else if (g_stage == 3) {
        const double *r = STEP_RANGE[g_step];
        double inner = g_step_frac >= 0 ? g_step_frac : 0.95 * creep(r[2], t);
        show((r[0] + (r[1] - r[0]) * inner) / 100.0);
    }
}

/* ninja's "[a/b] ..." line: a/b into *frac */
static int ninja_progress(const wchar_t *line, double *frac) {
    unsigned a, b;
    wchar_t close;
    if (line[0] != L'[' || swscanf(line, L"[%u/%u%lc", &a, &b, &close) != 3 || close != L']' || !b) return 0;
    *frac = (double)a / (double)b;
    return 1;
}

static void tools_line(const wchar_t *line) {
    report_line(line);
    unsigned long long done, total;
    if (swscanf(line, L"@app download %llu %llu", &done, &total) == 2) { g_tools_cur = done; return; }
    unsigned i, n;
    if (line[0] == L'[' && swscanf(line, L"[%u/%u]", &i, &n) == 2 && wcsstr(line, L" : ") && !wcsstr(line, L"already there")) {
        const wchar_t *title = wcschr(line, L']') + 2, *colon = wcsstr(line, L" : ");
        double mb = wcstod(colon + 3, NULL);
        g_tools_cur = 0;
        g_tools_cur_size = (unsigned long long)(mb * 1048576.0);
        size_t tl = (size_t)(colon - title);
        if (tl > 120) tl = 120;
        swprintf(g_text, 256, L"Downloading the build tools (first time only): %.*ls", (int)tl, title);
    } else if (!wcsncmp(line, L"  done in ", 10)) {
        g_tools_done += g_tools_cur_size;
        g_tools_cur = 0;
        g_tools_cur_size = 0;
    } else if (!wcsncmp(line, L"Checking that every tool starts", 31)) {
        wcscpy(g_text, L"Checking the build tools");
    } else if (!wcsncmp(line, L"ERROR: ", 7)) {
        wcsncpy(g_tools_error, line + 7, 511);
    }
    stage_tick();
}

static void setup_line(const wchar_t *line) {
    double f;
    if (ninja_progress(line, &f)) g_step_frac = f;
    report_line(line);
    stage_tick();
}

static void port_line(const wchar_t *line) {
    unsigned step;
    double f;
    if (!wcsncmp(line, L"== [", 4) && swscanf(line + 4, L"%u/", &step) == 1 && step >= 1 && step <= 6) {
        g_step = (int)step;
        g_step_t0 = GetTickCount64();
        g_step_frac = -1;
        wcscpy(g_text, STEP_TEXT[g_step]);
    } else if (g_step >= 3 && ninja_progress(line, &f)) {
        g_step_frac = f;
    } else if (g_step == 4 && wcsstr(line, L"testing round")) {
        unsigned r = 0, m = 0;
        const wchar_t *p = wcsstr(line, L"testing round");
        if (swscanf(p, L"testing round %u of at most %u", &r, &m) == 2)
            swprintf(g_text, 256, L"Test-running the game to find code the first pass missed (round %u)", r);
    }
    report_line(line);
    stage_tick();
}

/* ---- the build ---- */
static int tools_missing(const wchar_t *tk, unsigned long long *bytes) {
    wchar_t p[MAX_PATH], q[MAX_PATH];
    int n = 0;
    *bytes = 0;
    for (size_t i = 0; i < sizeof TOOLS / sizeof *TOOLS; i++) {
        swprintf(p, MAX_PATH, L"%ls\\tools\\portable\\%ls", tk, TOOLS[i].probe);
        if (!file_exists(p)) { n++; *bytes += TOOLS[i].size; }
    }
    path_join(q, MAX_PATH, tk, L"tools\\portable\\env.ps1");
    if (!file_exists(q) && !n) n = 1;
    return n;
}

static int setup_needed(const wchar_t *tk) {
    wchar_t p[MAX_PATH];
    for (size_t i = 0; i < sizeof SETUP_FILES / sizeof *SETUP_FILES; i++) {
        path_join(p, MAX_PATH, tk, SETUP_FILES[i]);
        if (!file_exists(p)) return 1;
    }
    return 0;
}

/* --data: the toolkit is copied into <data>\toolkit (the files FILES.txt lists, which the release
 * zip has) when that copy is from another version. */
static int sync_toolkit(wchar_t *err, size_t cap) {
    if (!g_data[0]) return 1;
    wchar_t src[MAX_PATH], dst[MAX_PATH], list[MAX_PATH], mark[MAX_PATH], id[512], have[512];
    source_toolkit_dir(src);
    toolkit_dir(dst);
    path_join(mark, MAX_PATH, dst, L".fantavision-source.txt");
    build_id(id, 512);
    wchar_t *m = read_text(mark);
    have[0] = 0;
    if (m) { kv_get(m, L"build", have, 512); free(m); }
    if (!wcscmp(id, have)) return 1;
    path_join(list, MAX_PATH, src, L"FILES.txt");
    wchar_t *files = read_text(list);
    if (!files) return fail_msg(err, cap, L"%ls is missing: unpack the whole release again.", list);
    report_progress(0, L"Copying the toolkit into the data folder");
    int copied = 0;
    for (wchar_t *p = files; p && *p;) {
        wchar_t *e = wcschr(p, L'\n');
        if (e) *e = 0;
        trim(p);
        if (*p) {
            wchar_t rel[MAX_PATH], s[MAX_PATH], d[MAX_PATH];
            wcsncpy(rel, p, MAX_PATH - 1);
            rel[MAX_PATH - 1] = 0;
            for (wchar_t *c = rel; *c; c++) if (*c == L'/') *c = L'\\';
            path_join(s, MAX_PATH, src, rel);
            path_join(d, MAX_PATH, dst, rel);
            wchar_t dir[MAX_PATH];
            wcscpy(dir, d);
            wchar_t *slash = wcsrchr(dir, L'\\');
            if (slash) { *slash = 0; make_dirs(dir); }
            if (!CopyFileW(s, d, FALSE)) {
                DWORD e2 = GetLastError();
                free(files);
                return fail_msg(err, cap, L"Could not copy %ls into the data folder (error %lu).", s, e2);
            }
            copied++;
        }
        p = e ? e + 1 : NULL;
    }
    free(files);
    wchar_t text[600];
    swprintf(text, 600, L"build=%ls\n", id);
    write_text(mark, text);
    report_linef(L"Copied the toolkit (%d files) into %ls", copied, dst);
    return 1;
}

/* A drive with this much free space at least (the build tools, the translated game and its build). */
#define NEED_FREE (3ULL << 30)

/* Returns 0 built, 3 wrong disc, other: failed; err holds the reason. */
static int run_build(wchar_t *err, size_t cap) {
    wchar_t tk[MAX_PATH], logdir[MAX_PATH], logpath[MAX_PATH], cmd[8192], p[MAX_PATH], q[MAX_PATH];
    err[0] = 0;
    g_last_f = -1;
    g_last_text[0] = 0;
    toolkit_dir(tk);
    logs_dir(logdir);
    make_dirs(logdir);
    SYSTEMTIME t;
    GetLocalTime(&t);
    swprintf(p, MAX_PATH, L"build-%04d%02d%02d-%02d%02d%02d.log", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    path_join(logpath, MAX_PATH, logdir, p);
    g_logf = CreateFileW(logpath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    report_linef(L"Log: %ls", logpath);

    source_toolkit_dir(p);
    path_join(q, MAX_PATH, p, L"scripts\\port.sh");
    if (!file_exists(q)) {
        fail_msg(err, cap, L"%ls is missing: unpack the whole release again.", q);
        goto done_fail;
    }
    if (wcspbrk(tk, L";%[]")) {
        fail_msg(err, cap, L"The folder %ls has a ; %% [ or ] in its path, which the build tools cannot handle. "
                 L"Move the Fantavision folder to a simpler place, for example C:\\Games\\Fantavision.", tk);
        goto done_fail;
    }
    ULARGE_INTEGER free_bytes;
    wchar_t b[MAX_PATH];
    base_dir(b);
    if (GetDiskFreeSpaceExW(b, &free_bytes, NULL, NULL) && free_bytes.QuadPart < NEED_FREE && !is_built(NULL)) {
        fail_msg(err, cap, L"There is not enough free space on the drive of %ls (%.1f GB free, about 3 GB needed). "
                 L"Free some space, or move the Fantavision folder to another drive.", b,
                 (double)free_bytes.QuadPart / 1073741824.0);
        goto done_fail;
    }

    /* the plan: which stages, and their parts of the bar */
    unsigned long long tool_bytes;
    int need_tools = tools_missing(tk, &tool_bytes) > 0 || (g_data[0] && !dir_exists(tk));
    int need_hash = !disc_known_good(g_disc);
    double w_check = need_hash ? 4 : 0.5, w_tools = need_tools ? 30 : 0, w_setup = need_tools || setup_needed(tk) ? 12 : 0, w_port = 58;
    double sum = w_check + w_tools + w_setup + w_port, at = 0;

    /* 1. the disc */
    DiscCheck dc;
    wcscpy(g_text, L"Checking your disc image");
    report_progress(0, g_text);
    if (!check_disc(g_disc, &dc, 1, 0, w_check / sum)) {
        wcscpy(err, dc.msg);
        if (g_logf != INVALID_HANDLE_VALUE) log_file_line(dc.msg);
        if (g_logf != INVALID_HANDLE_VALUE) { CloseHandle(g_logf); g_logf = INVALID_HANDLE_VALUE; }
        return dc.wrong ? 3 : 1;
    }
    report_linef(L"Disc: %ls, checked (%ls)", dc.found, g_disc);
    at += w_check;
    if (!sync_toolkit(err, cap)) goto done_fail;
    wchar_t *env = build_env(tk);

    /* 2. the build tools */
    if (need_tools) {
        g_stage = 1;
        g_lo = at / sum; g_hi = (at + w_tools) / sum;
        unsigned long long bytes;
        tools_missing(tk, &bytes);
        g_tools_total = bytes ? bytes : 1;
        g_tools_done = g_tools_cur = g_tools_cur_size = 0;
        g_tools_error[0] = 0;
        g_step_t0 = GetTickCount64();
        swprintf(g_text, 256, L"Downloading the build tools (about %llu MB, first time only)", (bytes >> 20) + 1);
        show(0);
        report_line(L"--- Downloading the build tools (scripts\\portable.ps1) ---");
        wchar_t ps[MAX_PATH], script[MAX_PATH];
        GetSystemDirectoryW(p, MAX_PATH);
        path_join(ps, MAX_PATH, p, L"WindowsPowerShell\\v1.0\\powershell.exe");
        path_join(script, MAX_PATH, tk, L"scripts\\portable.ps1");
        cmd[0] = 0;
        const wchar_t *args[] = {ps, L"-NoProfile", L"-NonInteractive", L"-ExecutionPolicy", L"Bypass", L"-File", script, L"-ForApp"};
        for (size_t i = 0; i < sizeof args / sizeof *args; i++) arg_append(cmd, 8192, args[i]);
        int code = run_child(cmd, tk, NULL, tools_line, stage_tick);
        if (g_cancel) { fail_msg(err, cap, L"Stopped."); free(env); goto done_fail; }
        if (code || tools_missing(tk, &bytes)) {
            fail_msg(err, cap, L"Downloading the build tools failed%ls%ls. Check the internet connection and try again. "
                     L"The log: %ls", g_tools_error[0] ? L": " : L"", g_tools_error, logpath);
            free(env);
            goto done_fail;
        }
        at += w_tools;
    }

    wchar_t bash[MAX_PATH], script[MAX_PATH], px[MAX_PATH];
    path_join(bash, MAX_PATH, tk, L"tools\\portable\\mingit\\usr\\bin\\bash.exe");

    /* 3. the toolkit's setup (graphics and window libraries, the translator tools) */
    if (w_setup > 0) {
        g_stage = 2;
        g_lo = at / sum; g_hi = (at + w_setup) / sum;
        g_step_t0 = GetTickCount64();
        g_step_frac = -1;
        wcscpy(g_text, L"Preparing the translator tools (first time only)");
        show(0);
        report_line(L"--- Preparing the translator tools (scripts/setup.sh --native-only) ---");
        path_join(script, MAX_PATH, tk, L"scripts\\setup.sh");
        posix_path(script, px);
        cmd[0] = 0;
        arg_append(cmd, 8192, bash);
        arg_append(cmd, 8192, px);
        arg_append(cmd, 8192, L"--native-only");
        int code = run_child(cmd, tk, env, setup_line, stage_tick);
        if (g_cancel) { fail_msg(err, cap, L"Stopped."); free(env); goto done_fail; }
        if (code || setup_needed(tk)) {
            fail_msg(err, cap, L"Preparing the translator tools failed: %ls. The log: %ls", g_last_line, logpath);
            free(env);
            goto done_fail;
        }
        at += w_setup;
    }

    /* 4. port.sh: the disc image into build\native-fantavision\ps2run.exe, with our switchable widescreen patch */
    {
        g_stage = 3;
        g_lo = at / sum; g_hi = 1.0;
        g_step = 0;
        g_step_t0 = GetTickCount64();
        g_step_frac = -1;
        wcscpy(g_text, STEP_TEXT[0]);
        show(0);
        report_line(L"--- Building the game (scripts/port.sh) ---");
        wchar_t pnach[MAX_PATH], disc[MAX_PATH], ppx[MAX_PATH];
        path_join(script, MAX_PATH, tk, L"scripts\\port.sh");
        posix_path(script, px);
        ours_file(pnach, PNACH_FILE);
        if (!file_exists(pnach)) {
            fail_msg(err, cap, L"%ls is missing: unpack the whole release again.", pnach);
            free(env);
            goto done_fail;
        }
        posix_path(pnach, ppx);
        full_path(g_disc, p);
        posix_path(p, disc);
        cmd[0] = 0;
        const wchar_t *args[] = {bash, px, GAME_NAME, disc, L"--native-only", L"--pnach", ppx, L"--pnach-section", PNACH_SECTION};
        for (size_t i = 0; i < sizeof args / sizeof *args; i++) arg_append(cmd, 8192, args[i]);
        report_linef(L"command: %ls", cmd);
        int code = run_child(cmd, tk, env, port_line, stage_tick);
        free(env);
        if (g_cancel) { fail_msg(err, cap, L"Stopped."); goto done_fail; }
        game_exe(p);
        if (code || !file_exists(p)) {
            fail_msg(err, cap, L"The build failed (port.sh exit %d): %ls. The log: %ls", code, g_last_line, logpath);
            goto done_fail;
        }
    }

    /* the stamp: this build version, from this disc */
    {
        wchar_t id[512], head[600], text[MAX_PATH + 800];
        build_id(id, 512);
        swprintf(head, 600, L"build=%ls\n", id);
        disc_record(g_disc, head, text, MAX_PATH + 800);
        stamp_path(p);
        write_text(p, text);
    }
    report_progress(1, L"Built");
    if (g_logf != INVALID_HANDLE_VALUE) { CloseHandle(g_logf); g_logf = INVALID_HANDLE_VALUE; }
    return 0;

done_fail:
    log_file_line(err);
    if (g_logf != INVALID_HANDLE_VALUE) { CloseHandle(g_logf); g_logf = INVALID_HANDLE_VALUE; }
    return 1;
}

/* ---- keys.ini: the settings the game reads at its start (the Esc menu writes the same lines) ---- */
static void squash(const wchar_t *s, size_t n, wchar_t *out, size_t cap) {
    size_t k = 0;
    for (size_t i = 0; i < n && s[i] && k + 1 < cap; i++)
        if (iswalnum(s[i]) && s[i] < 128) out[k++] = (wchar_t)towlower(s[i]);
    out[k] = 0;
}

/* The value of the setting `name` (squashed, e.g. keyboardplayer), squashed, or empty. */
static void keys_get(const wchar_t *name, wchar_t *out, size_t cap) {
    wchar_t kp[MAX_PATH];
    keys_path(kp);
    out[0] = 0;
    wchar_t *text = read_text(kp);
    if (!text) return;
    for (wchar_t *p = text; p && *p;) {
        wchar_t *e = wcschr(p, L'\n');
        if (e) *e = 0;
        wchar_t row[512];
        wcsncpy(row, p, 511);
        row[511] = 0;
        trim(row);
        wchar_t *eq = wcschr(row, L'=');
        if (row[0] && row[0] != L'#' && row[0] != L';' && eq) {
            wchar_t key[64];
            squash(row, (size_t)(eq - row), key, 64);
            if (!wcscmp(key, name)) squash(eq + 1, wcslen(eq + 1), out, cap);
        }
        p = e ? e + 1 : NULL;
    }
    free(text);
}

/* Put `line` in keys.ini in place of the setting `name`, or at the end. A new file starts with the
 * mark that makes the game fill in the rest of it at its first start (host/window.cpp load_keys). */
static void keys_set(const wchar_t *name, const wchar_t *line) {
    wchar_t kp[MAX_PATH], sd[MAX_PATH];
    saves_dir(sd);
    make_dirs(sd);
    keys_path(kp);
    wchar_t *text = read_text(kp);
    if (!text) text = _wcsdup(KEYS_MARK L"\r\n");
    if (!text) return;
    size_t cap = wcslen(text) + wcslen(line) + 16;
    wchar_t *out = (wchar_t *)calloc(cap, sizeof(wchar_t));
    if (!out) { free(text); return; }
    /* the last line with that name is the one the game reads */
    wchar_t *found = NULL;
    for (wchar_t *p = text; p && *p;) {
        wchar_t *e = wcschr(p, L'\n');
        size_t n = e ? (size_t)(e - p) : wcslen(p);
        wchar_t row[512];
        size_t m = n < 511 ? n : 511;
        wcsncpy(row, p, m);
        row[m] = 0;
        trim(row);
        wchar_t *eq = wcschr(row, L'=');
        if (row[0] && row[0] != L'#' && row[0] != L';' && eq) {
            wchar_t key[64];
            squash(row, (size_t)(eq - row), key, 64);
            if (!wcscmp(key, name)) found = p;
        }
        p = e ? e + 1 : NULL;
    }
    if (found) {
        wchar_t *e = wcschr(found, L'\n');
        int cr = e && e > found && e[-1] == L'\r';
        wcsncpy(out, text, (size_t)(found - text));
        wcscat(out, line);
        if (e) { wcscat(out, cr ? L"\r\n" : L"\n"); wcscat(out, e + 1); }
    } else {
        wcscpy(out, text);
        size_t n = wcslen(out);
        if (n && out[n - 1] != L'\n') wcscat(out, L"\r\n");
        wcscat(out, line);
        wcscat(out, L"\r\n");
    }
    write_text(kp, out);
    free(out);
    free(text);
}

static int keys_on(const wchar_t *name, int dflt) {
    wchar_t v[32];
    keys_get(name, v, 32);
    if (!wcscmp(v, L"on") || !wcscmp(v, L"1") || !wcscmp(v, L"yes") || !wcscmp(v, L"169")) return 1;
    if (!wcscmp(v, L"off") || !wcscmp(v, L"0") || !wcscmp(v, L"no") || !wcscmp(v, L"43")) return 0;
    return dflt;
}

static int keys_int(const wchar_t *name, int dflt) {
    wchar_t v[32];
    keys_get(name, v, 32);
    return v[0] ? _wtoi(v) : dflt;
}

/* ---- play ---- */
static int play(int argc, wchar_t **argv, int first_game_arg, int wait) {
    wchar_t exe[MAX_PATH], tk[MAX_PATH], g[MAX_PATH], elf[MAX_PATH], disc[MAX_PATH], sw[MAX_PATH];
    wchar_t sd[MAX_PATH], card[MAX_PATH], cmd[32768];
    game_exe(exe);
    toolkit_dir(tk);
    game_dir(g);
    path_join(elf, MAX_PATH, g, L"patched\\" BOOT_FILE);
    if (g_disc[0] && file_exists(g_disc)) full_path(g_disc, disc);
    else play_disc(disc);
    if (!disc[0]) {
        MessageBoxW(NULL, L"The disc image the game was built from was not found (moved, renamed or deleted). "
                    L"The game reads it while it runs. Pick it again in the setup window.", APP_TITLE, MB_ICONWARNING);
        return 1;
    }
    ours_file(sw, SWITCH_FILE);
    saves_dir(sd);
    make_dirs(sd);
    path_join(card, MAX_PATH, sd, CARD_NAME);
    cmd[0] = 0;
    /* full screen and 16:9 unless keys.ini says otherwise (its 'fullscreen' and 'widescreen' lines win) */
    const wchar_t *args[] = {exe, elf, L"--disc", disc, L"--fullscreen", L"--widescreen", L"--widescreen-patches", sw,
                             L"--game-dir", g, L"--memcard", card};
    for (size_t i = 0; i < sizeof args / sizeof *args; i++) arg_append(cmd, 32768, args[i]);
    for (int i = first_game_arg; i < argc; i++) arg_append(cmd, 32768, argv[i]);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    HANDLE job = new_kill_job();        /* if this program is ended, the game ends too */
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, tk, &si, &pi)) {
        wchar_t m[1200];
        swprintf(m, 1200, L"Could not start %ls (error %lu).", exe, GetLastError());
        MessageBoxW(NULL, m, APP_TITLE, MB_ICONERROR);
        return 1;
    }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    DWORD code = 0;
    if (wait) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
    }
    CloseHandle(pi.hProcess);
    if (job && !wait) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    }
    if (job) CloseHandle(job);
    return (int)code;
}

/* ---- OneDrive ----
 * Desktop and Documents are inside OneDrive on many PCs: a game folder there gets its build files uploaded. */
static int path_under(const wchar_t *dir, const wchar_t *base) {
    wchar_t d[MAX_PATH], b[MAX_PATH];
    if (!base[0]) return 0;
    full_path(dir, d);
    full_path(base, b);
    size_t n = wcslen(b);
    while (n > 3 && (b[n - 1] == L'\\' || b[n - 1] == L'/')) b[--n] = 0;
    return !_wcsnicmp(d, b, n) && (d[n] == 0 || d[n] == L'\\' || d[n] == L'/');
}

static int onedrive_folder(const wchar_t *dir, wchar_t *out) {
    static const wchar_t *const vars[] = {L"OneDrive", L"OneDriveConsumer", L"OneDriveCommercial"};
    for (size_t i = 0; i < sizeof vars / sizeof *vars; i++)
        if (GetEnvironmentVariableW(vars[i], out, MAX_PATH) && path_under(dir, out)) return 1;
    out[0] = 0;
    return 0;
}

#define ONEDRIVE_TEXT L"This folder is inside OneDrive (%ls). OneDrive would upload the build's files (several GB). " \
    L"Move the Fantavision folder to a place OneDrive doesn't sync, for example C:\\Games\\Fantavision, and start " \
    L"Fantavision.exe there."

/* ---- the window ---- */
static int g_dpi = 96;
static int S(int v) { return MulDiv(v, g_dpi, 96); }
static HFONT g_font;

static void log_append(const wchar_t *text) {
    int n = GetWindowTextLengthW(g_log);
    if (n > 60000) {
        SendMessageW(g_log, EM_SETSEL, 0, 20000);
        SendMessageW(g_log, EM_REPLACESEL, 0, (LPARAM)L"");
        n = GetWindowTextLengthW(g_log);
    }
    SendMessageW(g_log, EM_SETSEL, n, n);
    SendMessageW(g_log, EM_REPLACESEL, 0, (LPARAM)text);
    SendMessageW(g_log, EM_REPLACESEL, 0, (LPARAM)L"\r\n");
}

static void set_busy(int on) {
    InterlockedExchange(&g_busy, on);
    EnableWindow(g_btn_build, !on);
    EnableWindow(g_btn_browse, !on);
    EnableWindow(g_edit, !on);
    if (on) EnableWindow(g_btn_play, FALSE);
    else EnableWindow(g_btn_play, is_built(NULL));
}

static DWORD WINAPI build_thread(LPVOID unused) {
    (void)unused;
    wchar_t err[2048];
    int code = run_build(err, 2048);
    wchar_t msg[2100];
    if (code == 0) wcscpy(msg, L"Built. Press Play. (Next time Fantavision.exe starts the game at once; hold Shift "
                              L"while starting it to see this window again.)");
    else swprintf(msg, 2100, L"%ls", err[0] ? err : L"The build failed.");
    post_text(WM_APP_DONE, (WPARAM)code, msg);
    return 0;
}

/* The check of a picked or dropped file (the whole file is read: a few seconds). */
static DWORD WINAPI check_thread(LPVOID arg) {
    wchar_t *path = (wchar_t *)arg;
    DiscCheck *d = (DiscCheck *)calloc(1, sizeof *d);
    if (d) check_disc(path, d, 1, 0, 1);
    free(path);
    PostMessageW(g_wnd, WM_APP_CHECKED, 0, (LPARAM)d);
    return 0;
}

static void start_check(const wchar_t *path) {
    if (g_busy) return;
    wchar_t full[MAX_PATH];
    full_path(path, full);
    SetWindowTextW(g_edit, full);
    SetWindowTextW(g_found, L"Checking...");
    SendMessageW(g_bar, PBM_SETPOS, 0, 0);
    g_cancel = 0;
    g_last_f = -1;
    set_busy(1);
    HANDLE th = CreateThread(NULL, 0, check_thread, _wcsdup(full), 0, NULL);
    if (th) CloseHandle(th);
    else set_busy(0);
}

static void start_build(HWND hwnd) {
    wchar_t od[MAX_PATH];
    if (onedrive_folder(g_data[0] ? g_data : g_root, od)) {
        wchar_t q[MAX_PATH + 600];
        swprintf(q, MAX_PATH + 600, ONEDRIVE_TEXT L"\n\nBuild here anyway?", od);
        if (MessageBoxW(hwnd, q, APP_TITLE, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    }
    GetWindowTextW(g_edit, g_disc, MAX_PATH);
    trim(g_disc);
    if (!g_disc[0]) {
        MessageBoxW(hwnd, L"First drag your Fantavision (USA) .iso onto this window, or pick it with Browse...",
                    APP_TITLE, MB_ICONINFORMATION);
        return;
    }
    full_path(g_disc, od);
    wcscpy(g_disc, od);
    SetWindowTextW(g_log, L"");
    SendMessageW(g_bar, PBM_SETPOS, 0, 0);
    SetWindowTextW(g_status, L"Starting...");
    g_cancel = 0;
    set_busy(1);
    HANDLE th = CreateThread(NULL, 0, build_thread, NULL, 0, NULL);
    if (th) CloseHandle(th);
    else set_busy(0);
}

static void browse(HWND hwnd) {
    wchar_t file[MAX_PATH] = {0};
    GetWindowTextW(g_edit, file, MAX_PATH);
    OPENFILENAMEW ofn = {sizeof ofn};
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"Disc image (.iso)\0*.iso\0All files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Your Fantavision (USA) disc image: the .iso file";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) start_check(file);
}

static HWND child(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y,
                  int w, int h, int id, HFONT font) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h),
                             parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    return c;
}

static const wchar_t *const SCALE_TEXT[4] = {L"1x (480p)", L"2x (900p)", L"3x (1440p)", L"4x (4K)"};

static void load_settings(void) {
    SendMessageW(g_chk_wide, BM_SETCHECK, keys_on(L"widescreen", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_chk_full, BM_SETCHECK, keys_on(L"fullscreen", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_chk_rumble, BM_SETCHECK, keys_on(L"rumble", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    int scale = keys_int(L"scale", 3);
    if (scale < 1) scale = 1;
    if (scale > 4) scale = 4;
    SendMessageW(g_cmb_scale, CB_SETCURSEL, (WPARAM)(scale - 1), 0);
    SendMessageW(g_cmb_kbd, CB_SETCURSEL, keys_int(L"keyboardplayer", 1) == 2 ? 1 : 0, 0);
}

static void setting_changed(int id) {
    int on;
    wchar_t line[64];
    switch (id) {
    case IDC_WIDE:
        on = SendMessageW(g_chk_wide, BM_GETCHECK, 0, 0) == BST_CHECKED;
        keys_set(L"widescreen", on ? L"widescreen = on" : L"widescreen = off");
        break;
    case IDC_FULL:
        on = SendMessageW(g_chk_full, BM_GETCHECK, 0, 0) == BST_CHECKED;
        keys_set(L"fullscreen", on ? L"fullscreen = on" : L"fullscreen = off");
        break;
    case IDC_RUMBLE:
        on = SendMessageW(g_chk_rumble, BM_GETCHECK, 0, 0) == BST_CHECKED;
        keys_set(L"rumble", on ? L"rumble = on" : L"rumble = off");
        break;
    case IDC_SCALE:
        swprintf(line, 64, L"scale = %d", (int)SendMessageW(g_cmb_scale, CB_GETCURSEL, 0, 0) + 1);
        keys_set(L"scale", line);
        break;
    case IDC_KBD:
        swprintf(line, 64, L"keyboard_player = %d", SendMessageW(g_cmb_kbd, CB_GETCURSEL, 0, 0) == 1 ? 2 : 1);
        keys_set(L"keyboardplayer", line);
        break;
    }
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_wnd = hwnd;
        NONCLIENTMETRICSW ncm = {sizeof ncm};
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
        HFONT font = g_font = CreateFontIndirectW(&ncm.lfMessageFont);
        ncm.lfMessageFont.lfWeight = FW_BOLD;
        ncm.lfMessageFont.lfHeight = MulDiv(ncm.lfMessageFont.lfHeight, 4, 3);
        HFONT big = CreateFontIndirectW(&ncm.lfMessageFont);
        child(hwnd, L"STATIC", APP_TITLE, 0, 12, 10, 536, 26, 0, big);
        child(hwnd, L"STATIC", L"Your disc: an .iso copy of Fantavision (USA, SCUS-97105). Drag it onto this window, "
              L"or pick it with Browse. It is only read, never changed.", 0, 12, 40, 536, 34, 0, font);
        g_edit = child(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 12, 78, 430, 24, IDC_DISC, font);
        g_btn_browse = child(hwnd, L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, 450, 77, 98, 26, IDC_BROWSE, font);
        g_found = child(hwnd, L"STATIC", L"", SS_LEFTNOWORDWRAP, 12, 108, 536, 20, IDC_FOUND, font);
        g_status = child(hwnd, L"STATIC", L"", SS_LEFTNOWORDWRAP, 12, 132, 536, 20, IDC_STATUS, font);
        g_bar = child(hwnd, PROGRESS_CLASSW, L"", 0, 12, 154, 536, 18, IDC_BAR, font);
        SendMessageW(g_bar, PBM_SETRANGE32, 0, 1000);
        g_log = child(hwnd, L"EDIT", L"", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                      12, 180, 536, 110, IDC_LOG, font);

        child(hwnd, L"BUTTON", L"Settings (the same as in the game's Esc menu; saved at once)", BS_GROUPBOX,
              12, 298, 536, 108, 0, font);
        g_chk_wide = child(hwnd, L"BUTTON", L"Widescreen (16:9)", BS_AUTOCHECKBOX | WS_TABSTOP, 24, 320, 160, 22, IDC_WIDE, font);
        g_chk_full = child(hwnd, L"BUTTON", L"Full screen", BS_AUTOCHECKBOX | WS_TABSTOP, 200, 320, 140, 22, IDC_FULL, font);
        g_chk_rumble = child(hwnd, L"BUTTON", L"Rumble", BS_AUTOCHECKBOX | WS_TABSTOP, 360, 320, 140, 22, IDC_RUMBLE, font);
        child(hwnd, L"STATIC", L"Resolution:", 0, 24, 352, 80, 20, 0, font);
        g_cmb_scale = child(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 106, 348, 120, 200, IDC_SCALE, font);
        for (int i = 0; i < 4; i++) SendMessageW(g_cmb_scale, CB_ADDSTRING, 0, (LPARAM)SCALE_TEXT[i]);
        child(hwnd, L"STATIC", L"Keyboard and mouse:", 0, 250, 352, 130, 20, 0, font);
        g_cmb_kbd = child(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 384, 348, 150, 200, IDC_KBD, font);
        SendMessageW(g_cmb_kbd, CB_ADDSTRING, 0, (LPARAM)L"Player 1");
        SendMessageW(g_cmb_kbd, CB_ADDSTRING, 0, (LPARAM)L"Player 2");
        child(hwnd, L"STATIC", L"Widescreen switches at once, also while playing. Controllers are players in the order "
              L"they are plugged in.", 0, 24, 378, 516, 20, 0, font);
        load_settings();

        g_btn_build = child(hwnd, L"BUTTON", L"Build the game", BS_DEFPUSHBUTTON | WS_TABSTOP, 300, 416, 140, 30, IDC_BUILD, font);
        g_btn_play = child(hwnd, L"BUTTON", L"Play", BS_PUSHBUTTON | WS_TABSTOP, 448, 416, 100, 30, IDC_PLAY, font);
        DragAcceptFiles(hwnd, TRUE);

        wchar_t disc[MAX_PATH];
        initial_disc(disc);
        if (g_disc[0]) wcscpy(disc, g_disc);
        SetWindowTextW(g_edit, disc);
        if (disc[0] && disc_known_good(disc)) SetWindowTextW(g_found, L"Found: Fantavision (USA), SCUS-97105. Checked: a good copy.");
        int built = is_built(NULL);
        wchar_t pd[MAX_PATH];
        play_disc(pd);
        EnableWindow(g_btn_play, built);
        if (built) SetWindowTextW(g_btn_build, L"Build again");
        SetWindowTextW(g_status, built ? (pd[0] || disc[0] ? L"Built and ready. Change the settings, or Play."
                                                           : L"Built, but the disc image is gone: pick it again.")
                                       : L"Add your disc, then Build the game (10 to 30 minutes the first time).");
        wchar_t od[MAX_PATH];
        if (!built && onedrive_folder(g_data[0] ? g_data : g_root, od)) {
            wchar_t t[MAX_PATH + 600];
            swprintf(t, MAX_PATH + 600, ONEDRIVE_TEXT, od);
            log_append(t);
            SetWindowTextW(g_status, L"This folder is inside OneDrive: see below before you build.");
        }
        return 0;
    }
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wp;
        wchar_t file[MAX_PATH];
        UINT count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
        if (count && DragQueryFileW(drop, 0, file, MAX_PATH)) {
            if (count > 1) log_append(L"More than one file was dropped: only the first is used.");
            if (!g_busy) start_check(file);
        }
        DragFinish(drop);
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BROWSE: browse(hwnd); return 0;
        case IDC_BUILD: start_build(hwnd); return 0;
        case IDC_PLAY:
            ShowWindow(hwnd, SW_HIDE);
            GetWindowTextW(g_edit, g_disc, MAX_PATH);
            trim(g_disc);
            if (g_disc[0] && !disc_known_good(g_disc)) g_disc[0] = 0;   /* play from the built game's disc */
            play(0, NULL, 0, 0);
            DestroyWindow(hwnd);
            return 0;
        case IDC_WIDE: case IDC_FULL: case IDC_RUMBLE:
            if (HIWORD(wp) == BN_CLICKED) setting_changed(LOWORD(wp));
            return 0;
        case IDC_SCALE: case IDC_KBD:
            if (HIWORD(wp) == CBN_SELCHANGE) setting_changed(LOWORD(wp));
            return 0;
        }
        break;
    case WM_APP_PROGRESS: {
        wchar_t *t = (wchar_t *)lp;
        SendMessageW(g_bar, PBM_SETPOS, wp, 0);
        SetWindowTextW(g_status, t);
        free(t);
        return 0;
    }
    case WM_APP_LINE: {
        wchar_t *t = (wchar_t *)lp;
        log_append(t);
        free(t);
        return 0;
    }
    case WM_APP_CHECKED: {
        DiscCheck *d = (DiscCheck *)lp;
        set_busy(0);
        SendMessageW(g_bar, PBM_SETPOS, 0, 0);
        if (!d) return 0;
        if (d->ok) {
            SetWindowTextW(g_found, L"Found: Fantavision (USA), SCUS-97105. Checked: a good copy.");
            SetWindowTextW(g_status, is_built(NULL) ? L"Ready. Build again with this disc, or Play."
                                                    : L"Ready to build: press Build the game.");
            SetFocus(g_btn_build);
        } else {
            wchar_t f[260];
            swprintf(f, 260, L"Not usable: %ls", d->found[0] ? d->found : (d->serial[0] ? d->serial : L"see the message"));
            SetWindowTextW(g_found, f);
            SetWindowTextW(g_status, L"Pick another file.");
            log_append(d->msg);
            MessageBoxW(hwnd, d->msg, APP_TITLE, MB_ICONWARNING);
        }
        free(d);
        return 0;
    }
    case WM_APP_DONE: {
        wchar_t *t = (wchar_t *)lp;
        set_busy(0);
        SetWindowTextW(g_status, wp == 0 ? L"Built. Press Play." : (wp == 3 ? L"Wrong disc image: see below." : L"The build stopped: see below."));
        log_append(t);
        if (wp == 0) {
            SendMessageW(g_bar, PBM_SETPOS, 1000, 0);
            SetWindowTextW(g_found, L"Found: Fantavision (USA), SCUS-97105. Checked: a good copy.");
            SetWindowTextW(g_btn_build, L"Build again");
            EnableWindow(g_btn_play, TRUE);
            SetFocus(g_btn_play);
            SendMessageW(hwnd, DM_SETDEFID, IDC_PLAY, 0);
        } else {
            MessageBoxW(hwnd, t, APP_TITLE, wp == 3 ? MB_ICONWARNING : MB_ICONERROR);
        }
        free(t);
        return 0;
    }
    case WM_CLOSE:
        if (g_busy) {
            if (MessageBoxW(hwnd, L"The build (or the disc check) is still running. Stop it?", APP_TITLE,
                            MB_YESNO | MB_ICONQUESTION) != IDYES)
                return 0;
            InterlockedExchange(&g_cancel, 1);
            if (g_job) TerminateJobObject(g_job, 1);
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static int run_window(void) {
    INITCOMMONCONTROLSEX icc = {sizeof icc, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    HDC dc = GetDC(NULL);
    g_dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    WNDCLASSEXW wc = {sizeof wc};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"FantavisionSetup";
    RegisterClassExW(&wc);
    RECT r = {0, 0, S(560), S(458)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, APP_TITLE L" - setup", style, CW_USEDEFAULT,
                             CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, wc.hInstance, NULL);
    if (!w) return 1;
    ShowWindow(w, SW_SHOWNORMAL);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(w, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    return 0;
}

/* ---- headless ---- */
static void open_stdout(void) {
    g_out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!g_out || g_out == INVALID_HANDLE_VALUE) {
        if (AttachConsole(ATTACH_PARENT_PROCESS))
            g_out = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    }
    DWORD mode;
    g_out_console = g_out != INVALID_HANDLE_VALUE && GetConsoleMode(g_out, &mode);
}

static int run_headless(void) {
    wchar_t err[2048], line[2100];
    if (!g_disc[0]) {
        out_raw(L"wrong-input game --prepare needs --disc=<the .iso of your Fantavision (USA) disc>.");
        return 3;
    }
    if (!g_force && is_built(g_disc)) {
        report_progress(1, L"Already built");
        return 0;
    }
    int code = run_build(err, 2048);
    if (code == 3) {
        swprintf(line, 2100, L"wrong-input game %ls", err);
        out_raw(line);
    } else if (code) {
        out_raw(err[0] ? err : L"The build failed.");   /* the reason, last */
    }
    return code;
}

static int run_check_disc(const wchar_t *path) {
    DiscCheck d;
    wchar_t full[MAX_PATH], line[1400];
    full_path(path, full);
    g_headless = 1;
    check_disc(full, &d, 1, 0, 1);
    if (d.ok) {
        swprintf(line, 1400, L"ok %ls", d.found);
        out_raw(line);
        return 0;
    }
    swprintf(line, 1400, L"%ls%ls", d.wrong ? L"wrong-input game " : L"", d.msg);
    out_raw(line);
    return d.wrong ? 3 : 1;
}

static void usage(void) {
    const wchar_t *lines[] = {
        APP_TITLE L": builds the game from your own disc image, then starts it.",
        L"",
        L"  Fantavision.exe                          start the game (the setup window if not built yet)",
        L"  Fantavision.exe --setup                  the setup window: disc, settings, build again",
        L"                                           (or hold Shift while starting it)",
        L"  Fantavision.exe --prepare --disc=<iso>   build without a window (progress lines)",
        L"  Fantavision.exe --check-disc=<iso>       only check a disc image",
        L"  Fantavision.exe [game arguments]         start the game with these arguments",
        L"",
        L"Options: --data=<dir> (everything this program writes goes there; default from",
        L"RECOMPLAUNCHER_DATA), --jobs=N, --force.",
    };
    for (size_t i = 0; i < sizeof lines / sizeof *lines; i++) out_raw(lines[i]);
}

/* "--name=value" or "--name value": returns the value and advances *i, or NULL. */
static const wchar_t *opt_value(int argc, wchar_t **argv, int *i, const wchar_t *name) {
    size_t n = wcslen(name);
    if (wcsncmp(argv[*i], name, n)) return NULL;
    if (argv[*i][n] == L'=') return argv[*i] + n + 1;
    if (argv[*i][n] == 0 && *i + 1 < argc) return argv[++*i];
    return NULL;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmdline, int show) {
    (void)inst; (void)prev; (void)cmdline; (void)show;
    int argc = 0, setup = 0, prepare = 0, help = 0;
    const wchar_t *check = NULL;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    wcscpy(g_root, self);
    wchar_t *slash = wcsrchr(g_root, L'\\');
    if (slash) *slash = 0;
    GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", g_data, MAX_PATH);

    /* Our own options come first; the first other argument starts the game's. */
    int i = 1;
    for (; i < argc; i++) {
        const wchar_t *v;
        if (!wcscmp(argv[i], L"--prepare")) prepare = 1;
        else if (!wcscmp(argv[i], L"--setup")) setup = 1;
        else if (!wcscmp(argv[i], L"--force")) g_force = 1;
        else if (!wcscmp(argv[i], L"--help") || !wcscmp(argv[i], L"-h") || !wcscmp(argv[i], L"/?")) help = 1;
        else if ((v = opt_value(argc, argv, &i, L"--check-disc"))) check = v;
        else if ((v = opt_value(argc, argv, &i, L"--disc"))) full_path(v, g_disc);
        else if ((v = opt_value(argc, argv, &i, L"--data"))) full_path(v, g_data);
        else if ((v = opt_value(argc, argv, &i, L"--jobs"))) g_jobs = _wtoi(v);
        else break;
    }
    int first_game_arg = i;
    g_job = new_kill_job();

    if (help) { open_stdout(); usage(); return 0; }
    if (check) { open_stdout(); return run_check_disc(check); }
    if (prepare) {
        g_headless = 1;
        open_stdout();
        return run_headless();
    }
    /* Shift held at start (Shift + double-click) = --setup */
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) setup = 1;
    wchar_t pd[MAX_PATH];
    play_disc(pd);
    if (!setup && is_built(NULL) && (pd[0] || (g_disc[0] && file_exists(g_disc))))
        return play(argc, argv, first_game_arg, 1);
    return run_window();
}
