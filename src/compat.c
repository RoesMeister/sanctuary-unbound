#include "compat.h"

#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <wchar.h>
#include <windows.h>
#include <psapi.h>

int compat_ac_online(void)
{
    SYSTEM_POWER_STATUS status;
    if (!GetSystemPowerStatus(&status) || status.ACLineStatus > 1)
        return -1;
    return status.ACLineStatus;
}

int compat_mkdir(const char *path)
{
    return _mkdir(path) == 0 || errno == EEXIST ? 0 : -1;
}

/* (el rename de Windows no pisa un archivo que ya está) */
int compat_replace(const char *from, const char *to)
{
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1;
}

int compat_sync_file(FILE *file)
{
    return _commit(_fileno(file));
}

int compat_sync_directory(const char *path)
{
    (void)path;
    return 0; /* compat_replace uses MOVEFILE_WRITE_THROUGH */
}

/* (el tmpfile de Windows lo crea en la raíz del disco, donde a veces no se puede escribir) */
FILE *compat_tmpfile(void)
{
    char dir[MAX_PATH], name[MAX_PATH];
    if (!GetTempPathA(sizeof dir, dir) || !GetTempFileNameA(dir, "d2p", 0, name))
        return NULL;
    return fopen(name, "w+bTD"); /* T: de corta vida, D: se borra al cerrarlo */
}

static int snapshot_tree(const wchar_t *src, const wchar_t *dst, int *count)
{
    wchar_t from[MAX_PATH], to[MAX_PATH];
    WIN32_FIND_DATAW f;
    if (wcslen(src) + 3 >= MAX_PATH || !CreateDirectoryW(dst, NULL)) return 0;
    swprintf(from, MAX_PATH, L"%ls\\*", src);
    HANDLE h = FindFirstFileW(from, &f);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    int ok = 1;
    do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
            wcslen(src) + wcslen(f.cFileName) + 2 > MAX_PATH ||
            wcslen(dst) + wcslen(f.cFileName) + 2 > MAX_PATH) { ok = 0; break; }
        swprintf(from, MAX_PATH, L"%ls\\%ls", src, f.cFileName);
        swprintf(to, MAX_PATH, L"%ls\\%ls", dst, f.cFileName);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            ok = snapshot_tree(from, to, count);
        else if (CopyFileW(from, to, TRUE)) ++*count;
        else ok = 0;
        if (!ok) break;
    } while (FindNextFileW(h, &f));
    if (GetLastError() != ERROR_NO_MORE_FILES) ok = 0;
    FindClose(h);
    return ok;
}

/* The previous updater keeps save/ in place. Publish a snapshot only once. */
void snapshot_0600(void)
{
    const wchar_t *backup = L"save-backup-v0.600";
    DWORD attrs = GetFileAttributesW(L"save");
    if (GetEnvironmentVariableW(L"D2_SAVE_DIR", NULL, 0) ||
        attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY) ||
        (attrs & FILE_ATTRIBUTE_REPARSE_POINT) ||
        GetFileAttributesW(backup) != INVALID_FILE_ATTRIBUTES) return;
    wchar_t tmp[96];
    swprintf(tmp, 96, L"save-backup-v0.600-%lu-%llu.tmp",
             (unsigned long)GetCurrentProcessId(), (unsigned long long)GetTickCount64());
    int count = 0;
    if (!snapshot_tree(L"save", tmp, &count) || !MoveFileW(tmp, backup))
        fprintf(stderr, "Automatic v0.600 backup incomplete. Original saves remain in save/.\n");
    else fprintf(stderr, "v0.600 backup: %d files copied.\n", count);
}

void compat_start(void)
{
    char exe[MAX_PATH];
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
    char *slash = n > 0 && n < sizeof exe ? strrchr(exe, '\\') : NULL;
    if (slash) {
        *slash = '\0';
        SetCurrentDirectoryA(exe);
    }
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (out == NULL || out == INVALID_HANDLE_VALUE || GetFileType(out) == FILE_TYPE_UNKNOWN) {
        if (freopen("d2port.log", "w", stdout)) {
            setvbuf(stdout, NULL, _IONBF, 0);
            _dup2(_fileno(stdout), 2);
            setvbuf(stderr, NULL, _IONBF, 0);
        }
    }
}

void compat_update(const char *version, int settings)
{
    const wchar_t suffix[] = L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    wchar_t powershell[MAX_PATH], exe[MAX_PATH], command[3 * MAX_PATH];
    UINT system_len = GetSystemDirectoryW(powershell, MAX_PATH);
    DWORD exe_len = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!system_len || system_len + sizeof suffix / sizeof *suffix > MAX_PATH ||
        !exe_len || exe_len >= MAX_PATH || GetFileAttributesW(L"Update.ps1") == INVALID_FILE_ATTRIBUTES ||
        strlen(version) > 40 || version[strspn(version, "abcdefghijklmnopqrstuvwxyz0123456789.-")] != '\0')
        return;
    wcscat(powershell, suffix);
    const wchar_t *name = wcsrchr(exe, L'\\');
    if (!name || swprintf(command, sizeof command / sizeof *command,
        L"\"%ls\" -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -WindowStyle Hidden -File \".\\Update.ps1\" "
        L"-CurrentVersion \"%hs\" -GameExe \"%ls\" -GamePid %lu %ls",
        powershell, version, name + 1, (unsigned long)GetCurrentProcessId(),
        settings ? L"-Settings" : L"") < 0)
        return;
    STARTUPINFOW startup = { sizeof startup };
    PROCESS_INFORMATION process;
    if (CreateProcessW(powershell, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                       NULL, NULL, &startup, &process)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}

#else
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

int compat_mkdir(const char *path)
{
    return mkdir(path, 0755) == 0 || errno == EEXIST ? 0 : -1;
}

int compat_replace(const char *from, const char *to)
{
    return rename(from, to);
}

int compat_sync_file(FILE *file)
{
#ifdef __EMSCRIPTEN__
    (void)file;
    return 0;
#else
    return fsync(fileno(file));
#endif
}

int compat_sync_directory(const char *path)
{
#ifdef __EMSCRIPTEN__
    (void)path;
    return 0;
#else
    int fd = open(path, O_RDONLY | O_DIRECTORY);
    if (fd < 0)
        return -1;
    int result = fsync(fd);
    close(fd);
    return result;
#endif
}

FILE *compat_tmpfile(void)
{
    return tmpfile();
}

void compat_start(void)
{
}
#endif

/* -1 means unavailable (e.g. restricted /proc on some devices). */
void compat_memory_kib(long *rss, long *peak, long *available)
{
    *rss = *peak = *available = -1;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pm;
    MEMORYSTATUSEX sys = { .dwLength = sizeof sys };
    typedef BOOL (WINAPI *MemoryInfo)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
    MemoryInfo info = (MemoryInfo)GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetProcessMemoryInfo");
    if (info && info(GetCurrentProcess(), &pm, sizeof pm)) {
        *rss = (long)(pm.WorkingSetSize / 1024);
        *peak = (long)(pm.PeakWorkingSetSize / 1024);
    }
    if (GlobalMemoryStatusEx(&sys))
        *available = (long)(sys.ullAvailPhys / 1024);
#elif defined(__linux__)
    char line[160];
    FILE *f = fopen("/proc/self/status", "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            if (!strncmp(line, "VmRSS:", 6)) *rss = atol(line + 6);
            if (!strncmp(line, "VmHWM:", 6)) *peak = atol(line + 6);
        }
        fclose(f);
    }
    f = fopen("/proc/meminfo", "r");
    if (f) {
        while (fgets(line, sizeof line, f))
            if (!strncmp(line, "MemAvailable:", 13)) {
                *available = atol(line + 13);
                break;
            }
        fclose(f);
    }
#endif
}
