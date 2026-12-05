// Typoo for Windows: select text typed in the wrong keyboard layout, press Ctrl+Alt+Win+T, and get it
// re-typed in your other enabled layout (e.g. "l;ylfu" <-> "สวัสดี" with US + Thai Kedmanee).
// Same idea as Typoo.swift; see README "Windows". Build: make windows
// Off Windows, `cc typoo.c -o typoo-core && ./typoo-core` runs a self-check of the conversion core.
#define _WIN32_WINNT 0x0A00
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
typedef WCHAR ch;
#else
typedef unsigned short ch; // UTF-16 code unit, like WCHAR
#endif

// One enabled keyboard layout, as key positions -> characters.
// A "key" is scancode * 2 + shift: the physical key, whatever it types.
#define NKEYS 256
#define MAXLAYOUTS 16
typedef struct { ch charFor[NKEYS]; } Layout;

// Unshifted keys win, so they are searched first.
static int keyFor(const Layout *l, ch c) {
    for (int shift = 0; c && shift < 2; shift++)
        for (int k = shift; k < NKEYS; k += 2)
            if (l->charFor[k] == c) return k;
    return -1;
}

// Owner = the only layout that can type c; -1 when none or several can.
static int owner(ch c, const Layout *L, int n) {
    int found = -1;
    for (int i = 0; i < n; i++)
        if (keyFor(&L[i], c) >= 0) {
            if (found >= 0) return -1;
            found = i;
        }
    return found;
}

// Re-types s in place as if the same keys were pressed on the other layout.
// Mixed text is handled per chunk: "ณ ฟท [k'0kd" -> "I am บางจาก".
static void convert(ch *s, int len, const Layout *L, int n) {
    if (n < 2) return;
    // Shared characters (space, common punctuation) join the chunk before them; leading ones join the first chunk.
    int chunk = -1;
    for (int i = 0; i < len && chunk < 0; i++) chunk = owner(s[i], L, n);
    if (chunk < 0) return;
    for (int i = 0; i < len; i++) {
        int o = owner(s[i], L, n);
        if (o >= 0) chunk = o;
        // shortcut: with 3+ layouts the target is just the first other one; add a picker if anyone needs that.
        int k = keyFor(&L[chunk], s[i]);
        ch out = k >= 0 ? L[chunk == 0 ? 1 : 0].charFor[k] : 0;
        if (out) s[i] = out;
    }
}

#ifdef _WIN32
// Hotkey: Ctrl+Alt+Win+T, the Windows twin of ⌃⌥⌘T.
#define HOTKEY_MODS (MOD_CONTROL | MOD_ALT | MOD_WIN)
#define HOTKEY_VK 'T'
#define HOTKEY_NAME L"Ctrl+Alt+Win+T"

static const WCHAR CLS[] = L"Typoo";
static const WCHAR RUN_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR UNINSTALL_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Typoo";

// Reads the keyboard layouts enabled in Settings -> Time & language -> Language & region.
static int enabledLayouts(Layout *L) {
    HKL hkls[MAXLAYOUTS];
    int n = GetKeyboardLayoutList(MAXLAYOUTS, hkls);
    BYTE state[256] = {0};
    for (int i = 0; i < n; i++) {
        memset(&L[i], 0, sizeof L[i]);
        for (int shift = 0; shift < 2; shift++) {
            state[VK_SHIFT] = shift ? 0x80 : 0;
            for (UINT sc = 1; sc < NKEYS / 2; sc++) {
                if ((sc > 0x39 && sc != 0x56) || sc == 0x37) continue; // main key block (+ ISO key); keypad would duplicate digits
                UINT vk = MapVirtualKeyExW(sc, MAPVK_VSC_TO_VK, hkls[i]);
                WCHAR buf[4];
                // Flag 4 leaves the system's dead-key state alone (Windows 10 1607+).
                if (vk && ToUnicodeEx(vk, sc, state, buf, 4, 4, hkls[i]) == 1 && buf[0] >= 0x20)
                    L[i].charFor[sc * 2 + shift] = buf[0];
            }
        }
    }
    return n;
}

static void key(WORD vk, BOOL up) {
    INPUT in = {0};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    in.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    SendInput(1, &in, sizeof in);
}

static void pressCtrl(WORD vk) { key(VK_CONTROL, 0); key(vk, 0); key(vk, 1); key(VK_CONTROL, 1); }

static BOOL down(int vk) { return GetAsyncKeyState(vk) < 0; }

static BOOL openClipboard(HWND w) {
    for (int i = 0; i < 25; i++) { // another app may hold it for a moment
        if (OpenClipboard(w)) return TRUE;
        Sleep(10);
    }
    return FALSE;
}

// Keeps our own clipboard writes out of Win+V history, cloud clipboard and clipboard managers.
static void markPrivate(void) {
    const WCHAR *names[] = {L"ExcludeClipboardContentFromMonitorProcessing", L"CanIncludeInClipboardHistory",
                            L"CanUploadToCloudClipboard"};
    for (int i = 0; i < 3; i++) {
        HGLOBAL z = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD)); // DWORD 0 = "no"
        if (z && !SetClipboardData(RegisterClipboardFormatW(names[i]), z)) GlobalFree(z);
    }
}

typedef struct { UINT fmt; HGLOBAL data; } SavedFormat;
static SavedFormat saved[64];
static int nsaved;

static void freeSaved(void) {
    while (nsaved) GlobalFree(saved[--nsaved].data);
}

// Formats held in plain global memory. GDI handles and private data can't be copied; Windows
// re-derives CF_BITMAP from the saved CF_DIB.
static BOOL copyable(UINT f) {
    return f != CF_BITMAP && f != CF_METAFILEPICT && f != CF_PALETTE && f != CF_ENHMETAFILE && f != CF_OWNERDISPLAY &&
           f != CF_DSPBITMAP && f != CF_DSPMETAFILEPICT && f != CF_DSPENHMETAFILE &&
           !(f >= CF_PRIVATEFIRST && f <= CF_GDIOBJLAST);
}

static HGLOBAL dup(HANDLE h) {
    SIZE_T n = GlobalSize(h);
    void *src = n ? GlobalLock(h) : NULL;
    if (!src) return NULL;
    HGLOBAL d = GlobalAlloc(GMEM_MOVEABLE, n);
    if (d) { memcpy(GlobalLock(d), src, n); GlobalUnlock(d); }
    GlobalUnlock(h);
    return d;
}

// shortcut: keeps text, rich text, HTML, images (DIB) and copied files; metafiles are lost. Fine for everyday use.
static BOOL save(HWND w) {
    freeSaved();
    if (!openClipboard(w)) return FALSE;
    for (UINT f = 0; nsaved < 64 && (f = EnumClipboardFormats(f));) {
        HANDLE h = copyable(f) ? GetClipboardData(f) : NULL;
        HGLOBAL d = h ? dup(h) : NULL;
        if (d) saved[nsaved++] = (SavedFormat){f, d};
    }
    CloseClipboard();
    return TRUE;
}

static void restore(HWND w) {
    if (!openClipboard(w)) { freeSaved(); return; }
    EmptyClipboard();
    for (int i = 0; i < nsaved; i++)
        if (!SetClipboardData(saved[i].fmt, saved[i].data)) GlobalFree(saved[i].data);
    nsaved = 0; // the clipboard owns the rest now
    markPrivate();
    CloseClipboard();
}

static WCHAR *readText(HWND w) {
    WCHAR *text = NULL;
    if (!openClipboard(w)) return NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    WCHAR *p = h ? GlobalLock(h) : NULL;
    if (p) { text = _wcsdup(p); GlobalUnlock(h); }
    CloseClipboard();
    return text;
}

static BOOL writeText(HWND w, const WCHAR *s) {
    SIZE_T n = (lstrlenW(s) + 1) * sizeof(WCHAR);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n);
    if (!g) return FALSE;
    memcpy(GlobalLock(g), s, n);
    GlobalUnlock(g);
    if (!openClipboard(w)) { GlobalFree(g); return FALSE; }
    EmptyClipboard();
    BOOL ok = SetClipboardData(CF_UNICODETEXT, g) != NULL;
    if (ok) markPrivate(); else GlobalFree(g);
    CloseClipboard();
    return ok;
}

// In terminals Ctrl+C with nothing selected kills the running program, and their text isn't editable anyway.
static BOOL isTerminal(HWND fg) {
    WCHAR c[64] = L"";
    GetClassNameW(fg, c, 64);
    return !wcscmp(c, L"ConsoleWindowClass") || !wcscmp(c, L"CASCADIA_HOSTING_WINDOW_CLASS") ||
           !wcscmp(c, L"mintty") || !wcscmp(c, L"VirtualConsoleClass");
}

static DWORD ours;    // clipboard sequence number of our converted text
static BOOL pending;  // waiting to put the user's clipboard back

// Hotkey path: copy -> convert -> paste, then restore the clipboard, like the macOS fallback.
static void fixSelection(HWND w) {
    // Tap an unassigned key so releasing Win/Alt doesn't open Start or the app's menu bar.
    key(0xE8, 0); key(0xE8, 1);
    if (pending) return; // the last fix is still pasting
    if (isTerminal(GetForegroundWindow())) return;
    if (!save(w)) return; // couldn't read the clipboard, so we couldn't put it back either
    // Let the user release the hotkey first, so apps don't read our Ctrl+C as Ctrl+Alt+Win+C.
    for (int t = 0; t < 50 && (down(VK_CONTROL) || down(VK_MENU) || down(VK_LWIN) || down(VK_RWIN) || down(VK_SHIFT)); t++)
        Sleep(20);
    DWORD before = GetClipboardSequenceNumber();
    pressCtrl('C');
    for (int t = 0; t < 25 && GetClipboardSequenceNumber() == before; t++) Sleep(20);
    if (GetClipboardSequenceNumber() == before) { freeSaved(); return; } // nothing selected
    WCHAR *text = readText(w);
    if (!text) { restore(w); return; } // copied something that isn't text
    Layout L[MAXLAYOUTS];
    int n = enabledLayouts(L);
    convert(text, lstrlenW(text), L, n);
    BOOL ok = writeText(w, text);
    free(text);
    if (!ok) { restore(w); return; }
    ours = GetClipboardSequenceNumber();
    pressCtrl('V');
    pending = TRUE;
    SetTimer(w, 1, 500, NULL);
}

static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TIMER) {
        KillTimer(w, 1);
        pending = FALSE;
        if (GetClipboardSequenceNumber() == ours) restore(w); // skip if the user copied something else meanwhile
        else freeSaved();
        return 0;
    }
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, msg, wp, lp);
}

static void message(const WCHAR *text, UINT icon) { MessageBoxW(NULL, text, L"Typoo", MB_OK | MB_SETFOREGROUND | icon); }

static int run(HINSTANCE inst) {
    if (FindWindowExW(HWND_MESSAGE, NULL, CLS, NULL)) {
        message(L"Typoo is already running.\n\nSelect text typed in the wrong layout and press " HOTKEY_NAME L".",
                MB_ICONINFORMATION);
        return 0;
    }
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.lpszClassName = CLS;
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(0, CLS, CLS, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, inst, NULL);
    // Thread hotkey (no window): WM_HOTKEY arrives in the loop below.
    if (!RegisterHotKey(NULL, 1, HOTKEY_MODS | MOD_NOREPEAT, HOTKEY_VK)) {
        message(HOTKEY_NAME L" is already used by another app, so Typoo can't start.\n\n"
                L"Change HOTKEY_MODS / HOTKEY_VK at the top of typoo.c and rebuild.", MB_ICONWARNING);
        return 1;
    }
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_HOTKEY) fixSelection(w);
        else DispatchMessageW(&m);
    }
    return 0;
}

// Closes the running copy (if any) and waits for it to exit, so its exe can be replaced or deleted.
static void stopRunning(void) {
    HWND w = FindWindowExW(HWND_MESSAGE, NULL, CLS, NULL);
    if (!w) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid);
    PostMessageW(w, WM_CLOSE, 0, 0);
    if (p) { WaitForSingleObject(p, 3000); CloseHandle(p); }
}

static void setString(const WCHAR *subkey, const WCHAR *name, const WCHAR *value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, subkey, name, REG_SZ, value, (lstrlenW(value) + 1) * sizeof(WCHAR));
}

// Double-clicking the downloaded exe installs it for this user (no admin), starts it at login, and runs it.
static int install(const WCHAR *self, const WCHAR *dir, const WCHAR *exe) {
    stopRunning(); // an upgrade: the old exe is locked while it runs
    SHCreateDirectoryExW(NULL, dir, NULL);
    if (!CopyFileW(self, exe, FALSE)) {
        message(L"Typoo couldn't copy itself to %LOCALAPPDATA%\\Programs\\Typoo.", MB_ICONERROR);
        return 1;
    }
    // The copy keeps the download's "from the internet" mark; drop it so SmartScreen asks only once, not at every sign-in.
    WCHAR mark[MAX_PATH + 24];
    wsprintfW(mark, L"%s:Zone.Identifier", exe);
    DeleteFileW(mark);
    WCHAR quoted[MAX_PATH + 2], uninstall[MAX_PATH + 16];
    wsprintfW(quoted, L"\"%s\"", exe);
    wsprintfW(uninstall, L"\"%s\" --uninstall", exe);
    setString(RUN_KEY, L"Typoo", quoted);
    // Listed in Settings -> Apps, so it can be removed like any other app.
    setString(UNINSTALL_KEY, L"DisplayName", L"Typoo");
    setString(UNINSTALL_KEY, L"Publisher", L"Typoo");
    setString(UNINSTALL_KEY, L"DisplayIcon", exe);
    setString(UNINSTALL_KEY, L"InstallLocation", dir);
    setString(UNINSTALL_KEY, L"UninstallString", uninstall);
    DWORD one = 1;
    RegSetKeyValueW(HKEY_CURRENT_USER, UNINSTALL_KEY, L"NoModify", REG_DWORD, &one, sizeof one);
    RegSetKeyValueW(HKEY_CURRENT_USER, UNINSTALL_KEY, L"NoRepair", REG_DWORD, &one, sizeof one);
    if ((INT_PTR)ShellExecuteW(NULL, NULL, exe, NULL, NULL, SW_SHOWNORMAL) <= 32) {
        message(L"Typoo was installed but couldn't start. Sign out and back in to start it.", MB_ICONWARNING);
        return 1;
    }
    message(L"Typoo is installed and running. It starts by itself when you sign in.\n\n"
            L"Select text typed in the wrong layout and press " HOTKEY_NAME L".", MB_ICONINFORMATION);
    return 0;
}

static int uninstall(const WCHAR *exe) {
    stopRunning();
    RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN_KEY, L"Typoo");
    RegDeleteKeyW(HKEY_CURRENT_USER, UNINSTALL_KEY);
    message(L"Typoo has been removed.", MB_ICONINFORMATION);
    // A running exe can't delete itself: a hidden cmd removes it (and the folder, if empty) after we exit.
    WCHAR cmd[2 * MAX_PATH + 96], dir[MAX_PATH];
    lstrcpyW(dir, exe);
    *wcsrchr(dir, L'\\') = 0;
    wsprintfW(cmd, L"cmd.exe /c ping -n 3 127.0.0.1 >nul & del \"%s\" & rmdir \"%s\"", exe, dir);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    return 0; // exit now, before the cmd's delete runs
}

// CLI for tests: typoo.exe --convert TEXT
static int printConverted(const WCHAR *arg) {
    Layout L[MAXLAYOUTS];
    int n = enabledLayouts(L), len = lstrlenW(arg);
    WCHAR *s = _wcsdup(arg);
    convert(s, len, L, n);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!h || h == INVALID_HANDLE_VALUE) { // run from a console without redirection: a GUI exe has no stdout
        AttachConsole(ATTACH_PARENT_PROCESS);
        h = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    }
    DWORD mode, done;
    if (GetConsoleMode(h, &mode)) {
        WriteConsoleW(h, s, len, &done, NULL);
        WriteConsoleW(h, L"\n", 1, &done, NULL);
    } else { // pipe or file (e.g. test.sh): UTF-8
        int bytes = WideCharToMultiByte(CP_UTF8, 0, s, len, NULL, 0, NULL, NULL);
        char *u = malloc(bytes + 1);
        WideCharToMultiByte(CP_UTF8, 0, s, len, u, bytes, NULL, NULL);
        u[bytes] = '\n';
        WriteFile(h, u, bytes + 1, &done, NULL);
        free(u);
    }
    free(s);
    return 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmdline, int show) {
    (void)prev; (void)cmdline; (void)show;
    int argc;
    WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc >= 3 && !wcscmp(argv[1], L"--convert")) return printConverted(argv[2]);
    WCHAR dir[MAX_PATH], exe[MAX_PATH], self[MAX_PATH];
    ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\Programs\\Typoo", dir, MAX_PATH);
    wsprintfW(exe, L"%s\\typoo.exe", dir);
    if (argc >= 2 && !wcscmp(argv[1], L"--uninstall")) return uninstall(exe);
    GetModuleFileNameW(NULL, self, MAX_PATH);
    // Long names on both sides, so an 8.3 short path doesn't make the installed copy reinstall itself.
    GetLongPathNameW(self, self, MAX_PATH);
    GetLongPathNameW(exe, exe, MAX_PATH);
    if (lstrcmpiW(self, exe)) return install(self, dir, exe);
    return run(inst);
}
#endif

#ifndef _WIN32
#include <assert.h>
#include <stdio.h>
static int same(const ch *a, const ch *b, int n) { return !memcmp(a, b, n * sizeof(ch)); }
int main(void) {
    // Two fake layouts. Key 2/3 = a/A vs ก/ข, key 4 = space in both, key 6 = '.' only in the first.
    static Layout L[2];
    L[0].charFor[2] = 'a'; L[0].charFor[3] = 'A'; L[0].charFor[4] = ' '; L[0].charFor[6] = '.';
    L[1].charFor[2] = 0x0E01; L[1].charFor[3] = 0x0E02; L[1].charFor[4] = ' '; L[1].charFor[6] = 0x0E03;
    ch s1[] = {'a', ' ', 'A'}, w1[] = {0x0E01, ' ', 0x0E02};
    convert(s1, 3, L, 2); assert(same(s1, w1, 3));                // one way, shift kept, space kept
    convert(s1, 3, L, 2); assert(same(s1, (ch[]){'a', ' ', 'A'}, 3)); // and back
    ch s2[] = {' ', 'a', ' ', 0x0E01, '!'}, w2[] = {' ', 0x0E01, ' ', 'a', '!'};
    convert(s2, 5, L, 2); assert(same(s2, w2, 5));                // mixed chunks; unknown '!' unchanged
    ch s3[] = {' ', ' '};
    convert(s3, 2, L, 2); assert(same(s3, (ch[]){' ', ' '}, 2));  // nothing to decide: unchanged
    ch s4[] = {'a'};
    convert(s4, 1, L, 1); assert(s4[0] == 'a');                   // one layout: unchanged
    puts("typoo core: ok");
    return 0;
}
#endif
