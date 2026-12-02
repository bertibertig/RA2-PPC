/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_WIN32_H
#define RA2_WIN32_H

/* RA2 PPC: the subset of the Win32 API that game.exe imports (KERNEL32,
 * USER32, GDI32, ADVAPI32, ole32, WINMM; docs/findings.md "Import surface
 * of game.exe"), implemented for Mac OS 9 and, without macintosh defined,
 * for the 32-bit Linux host build. Taken over from Siedler 4 PPC (itself
 * from JA2 PPC's sgp_win32.h); Phase 1 covers what Siedler 4 had plus the
 * registry. The game code includes <windows.h> (Platform/win32-include),
 * which leads here, and calls the same functions as the original.
 *
 * Paths keep their Windows form in game code ("ra2.mix", "C:\\Westwood\\
 * RA2\\ra2.ini"). win32_file.c maps them below a virtual root: on the Mac
 * the folder the application runs in (HFS paths ":Data:..."), on the host
 * the directory named by RA2_ROOT. Every drive letter names that root, so
 * the game's CD search finds the install folder. HFS compares names
 * case-insensitively, as Windows does; the host build matches names
 * case-insensitively itself. */

#include <stddef.h>
#include <stdarg.h>
#include <stdlib.h>

typedef void *HANDLE;
typedef void *HWND;
typedef void *HINSTANCE;
typedef void *HMODULE;
typedef void *HICON;
typedef void *HCURSOR;
typedef void *HBRUSH;
typedef void *HGDIOBJ;
typedef void *HMENU;
typedef void *HDC;
typedef void *HKEY;
typedef void *HHOOK;
/* Win32's DWORD/LONG are 32 bits on both targets (ILP32). */
typedef unsigned int DWORD;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef int LONG;
typedef unsigned int ULONG;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef void *LPVOID;
typedef unsigned int UINT;
typedef DWORD *LPDWORD;
typedef LONG *PLONG, *LPLONG;
typedef int INT;
typedef char CHAR;
typedef unsigned char UCHAR;
typedef short SHORT;
typedef unsigned char *LPBYTE;
typedef BYTE *PBYTE;
typedef int HRESULT;
typedef unsigned int UINT_PTR;
typedef unsigned int DWORD_PTR;
typedef int INT_PTR;
typedef unsigned int WPARAM;
typedef long LPARAM;
typedef long LRESULT;
typedef DWORD COLORREF;
typedef WORD ATOM;

typedef struct {
    LONG x;
    LONG y;
} POINT, *LPPOINT;

typedef struct {
    LONG cx;
    LONG cy;
} SIZE, *LPSIZE;

typedef struct {
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT, *LPRECT;
typedef const RECT *LPCRECT;

typedef struct {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

typedef struct {
    unsigned int Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} GUID, IID, CLSID;
typedef const GUID *REFGUID;
typedef const IID *REFIID;
typedef const CLSID *REFCLSID;

#define CALLBACK
#define PASCAL
#define WINAPI
#define APIENTRY
#define FAR
#define NEAR
#define _cdecl
#define __cdecl
#ifndef __stdcall
#define __stdcall
#endif
#ifndef __fastcall
#define __fastcall
#endif

#define LOWORD(l) ((WORD)((DWORD)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((DWORD)(l) >> 16) & 0xffff))
#define MAKELONG(a, b) ((LONG)(((WORD)(a)) | ((DWORD)((WORD)(b))) << 16))
#define MAKEINTRESOURCE(i) ((LPSTR)(DWORD)(WORD)(i))
#define MAKEINTRESOURCEA(i) MAKEINTRESOURCE(i)
#define IDC_ARROW MAKEINTRESOURCE(32512)
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))

#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)
#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define REGDB_E_CLASSNOTREG ((HRESULT)0x80040154L)

#define MAX_PATH 260
#define _MAX_PATH MAX_PATH

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

typedef struct {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    CHAR cFileName[MAX_PATH];
    CHAR cAlternateFileName[14];
} WIN32_FIND_DATAA, WIN32_FIND_DATA, *LPWIN32_FIND_DATAA;

typedef struct {
    DWORD dwOSVersionInfoSize;
    DWORD dwMajorVersion;
    DWORD dwMinorVersion;
    DWORD dwBuildNumber;
    DWORD dwPlatformId;
    CHAR szCSDVersion[128];
} OSVERSIONINFOA, *LPOSVERSIONINFOA;
#define VER_PLATFORM_WIN32_WINDOWS 1
#define VER_PLATFORM_WIN32_NT 2

typedef struct {
    DWORD dwLength;
    DWORD dwMemoryLoad;
    DWORD dwTotalPhys;
    DWORD dwAvailPhys;
    DWORD dwTotalPageFile;
    DWORD dwAvailPageFile;
    DWORD dwTotalVirtual;
    DWORD dwAvailVirtual;
} MEMORYSTATUS;

typedef struct {
    DWORD nLength;
    LPVOID lpSecurityDescriptor;
    BOOL bInheritHandle;
} SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;

typedef struct {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD dwVolumeSerialNumber;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD nNumberOfLinks;
    DWORD nFileIndexHigh;
    DWORD nFileIndexLow;
} BY_HANDLE_FILE_INFORMATION, *LPBY_HANDLE_FILE_INFORMATION;
/* WWLib/Win32ext.h: the platform declares the file-information calls. */
#define RA2_WIN32_HAS_FILE_INFORMATION 1

#define INVALID_HANDLE_VALUE ((HANDLE)(long)-1)
#define INVALID_FILE_SIZE ((DWORD)0xffffffffUL)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define HFILE_ERROR (-1)

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL

#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5

#define FILE_ATTRIBUTE_READONLY 0x00000001UL
#define FILE_ATTRIBUTE_HIDDEN 0x00000002UL
#define FILE_ATTRIBUTE_SYSTEM 0x00000004UL
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010UL
#define FILE_ATTRIBUTE_ARCHIVE 0x00000020UL
#define FILE_ATTRIBUTE_NORMAL 0x00000080UL
#define FILE_ATTRIBUTE_TEMPORARY 0x00000100UL
#define FILE_FLAG_RANDOM_ACCESS 0x10000000UL
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000UL

#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2

#define DRIVE_UNKNOWN 0
#define DRIVE_NO_ROOT_DIR 1
#define DRIVE_REMOVABLE 2
#define DRIVE_FIXED 3
#define DRIVE_REMOTE 4
#define DRIVE_CDROM 5

#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_NO_MORE_FILES 18
#define ERROR_FILE_EXISTS 80
#define ERROR_ALREADY_EXISTS 183

/* ------------------------------------------------------------------ */
/* Windows, messages, input                                            */

typedef int (*FARPROC)();

typedef LRESULT (CALLBACK *WNDPROC)(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

typedef struct {
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCSTR lpszMenuName;
    LPCSTR lpszClassName;
} WNDCLASSA, WNDCLASS;

typedef struct {
    UINT cbSize;
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCSTR lpszMenuName;
    LPCSTR lpszClassName;
    HICON hIconSm;
} WNDCLASSEXA;

typedef struct {
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
    POINT pt;
} MSG, *LPMSG;

typedef struct {
    HDC hdc;
    BOOL fErase;
    RECT rcPaint;
    BOOL fRestore;
    BOOL fIncUpdate;
    BYTE rgbReserved[32];
} PAINTSTRUCT;

#define WM_NULL 0x0000
#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_MOVE 0x0003
#define WM_SIZE 0x0005
#define WM_ACTIVATE 0x0006
#define WM_SETFOCUS 0x0007
#define WM_KILLFOCUS 0x0008
#define WM_PAINT 0x000F
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_ERASEBKGND 0x0014
#define WM_SHOWWINDOW 0x0018
#define WM_ACTIVATEAPP 0x001C
#define WM_NCMOUSEMOVE 0x00A0
#define WM_KEYFIRST 0x0100
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_CHAR 0x0102
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSKEYUP 0x0105
#define WM_SYSCHAR 0x0106
#define WM_KEYLAST 0x0108
#define WM_COMMAND 0x0111
#define WM_SYSCOMMAND 0x0112
#define SC_CLOSE 0xF060
#define SC_SCREENSAVE 0xF140
#define WM_TIMER 0x0113
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_LBUTTONDBLCLK 0x0203
#define WM_RBUTTONDOWN 0x0204
#define WM_RBUTTONUP 0x0205
#define WM_MOUSEWHEEL 0x020A
#define WM_DEVICECHANGE 0x0219
#define WM_USER 0x0400
#define MM_MCINOTIFY 0x03B9

#define WA_INACTIVE 0

#define PM_NOREMOVE 0x0000
#define PM_REMOVE 0x0001

#define CS_VREDRAW 0x0001
#define CS_HREDRAW 0x0002
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_SYSMENU 0x00080000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define WS_EX_TOPMOST 0x00000008UL
#define CW_USEDEFAULT ((int)0x80000000)

#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define SW_SHOW 5
#define SW_MINIMIZE 6
#define SW_RESTORE 9

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1

#define BLACK_BRUSH 4
#define NULL_BRUSH 5
#define BITSPIXEL 12
#define PLANES 14
#define HORZRES 8
#define VERTRES 10

#define MB_OK 0x00000000L
#define MB_OKCANCEL 0x00000001L
#define MB_ABORTRETRYIGNORE 0x00000002L
#define MB_YESNOCANCEL 0x00000003L
#define MB_YESNO 0x00000004L
#define MB_RETRYCANCEL 0x00000005L
#define MB_TYPEMASK 0x0000000FL
#define MB_ICONHAND 0x00000010L
#define MB_ICONERROR MB_ICONHAND
#define MB_ICONQUESTION 0x00000020L
#define MB_ICONEXCLAMATION 0x00000030L
#define MB_ICONWARNING MB_ICONEXCLAMATION
#define MB_DEFBUTTON2 0x00000100L
#define MB_SYSTEMMODAL 0x00001000L
#define MB_TASKMODAL 0x00002000L
#define MB_SETFOREGROUND 0x00010000L
#define MB_TOPMOST 0x00040000L
#define IDOK 1
#define IDCANCEL 2
#define IDABORT 3
#define IDRETRY 4
#define IDIGNORE 5
#define IDYES 6
#define IDNO 7

#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_SNAPSHOT 0x2C
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_NUMPAD0 0x60
#define VK_MULTIPLY 0x6A
#define VK_ADD 0x6B
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL 0x6E
#define VK_DIVIDE 0x6F
#define VK_F1 0x70
#define VK_F12 0x7B

/* Multimedia timers (WINMM): a Time Manager task on the Mac, serviced
   from the message pump on the host. */
typedef UINT MMRESULT;
typedef void (CALLBACK *LPTIMECALLBACK)(UINT id, UINT message, DWORD user, DWORD reserved1,
                                        DWORD reserved2);
typedef struct {
    UINT wPeriodMin;
    UINT wPeriodMax;
} TIMECAPS, *LPTIMECAPS;
#define TIMERR_NOERROR 0
#define TIME_ONESHOT 0x0000
#define TIME_PERIODIC 0x0001

/* The port is single-threaded so far, so critical sections are no-ops.
   game.exe starts threads of its own (audio, file streaming); threads,
   events and real critical sections come with the code that needs them
   (docs/todo.md). */
typedef struct {
    int iUnused;
} CRITICAL_SECTION;
#define InitializeCriticalSection(p) ((void)(p))
#define DeleteCriticalSection(p) ((void)(p))
#define EnterCriticalSection(p) ((void)(p))
#define LeaveCriticalSection(p) ((void)(p))

#ifdef __cplusplus
extern "C" {
#endif

/* ShowWindow, ShowCursor, SetCursor, GetCursor and OffsetRect also exist
   in the Mac Toolbox with other types; the Win32 ones get their own link
   names. */
#define ShowWindow RA2ShowWindow
#define ShowCursor RA2ShowCursor
#define SetCursor RA2SetCursor
#define GetCursor RA2GetCursor
#define OffsetRect RA2OffsetRect
#define SetRect RA2SetRect
#define UnionRect RA2UnionRect
#define PtInRect RA2PtInRect
#define EqualRect RA2EqualRect
#define InsetRect RA2InsetRect
#define MoveWindow RA2MoveWindow
#undef IsWindowVisible
#define IsWindowVisible RA2IsWindowVisible
#define LoadResource RA2LoadResource

/* The game's entry point (game.exe 0x0068E280), called by the shell. */
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show);

/* Files (win32_file.c) */
HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD share, void *security,
                   DWORD creation, DWORD flags, HANDLE templateFile);
BOOL ReadFile(HANDLE file, void *buffer, DWORD count, LPDWORD bytesRead, void *overlapped);
BOOL WriteFile(HANDLE file, const void *buffer, DWORD count, LPDWORD bytesWritten,
               void *overlapped);
DWORD SetFilePointer(HANDLE file, LONG distance, PLONG distanceHigh, DWORD method);
DWORD GetFileSize(HANDLE file, LPDWORD sizeHigh);
BOOL GetFileTime(HANDLE file, FILETIME *creation, FILETIME *access, FILETIME *write);
BOOL GetFileInformationByHandle(HANDLE file, LPBY_HANDLE_FILE_INFORMATION info);
BOOL FileTimeToDosDateTime(const FILETIME *time, WORD *dosDate, WORD *dosTime);
BOOL DosDateTimeToFileTime(WORD dosDate, WORD dosTime, FILETIME *time);
BOOL SetFileTime(HANDLE file, const FILETIME *creation, const FILETIME *access,
                 const FILETIME *write);
BOOL CloseHandle(HANDLE handle);
BOOL DeleteFileA(LPCSTR name);
BOOL CopyFileA(LPCSTR source, LPCSTR destination, BOOL failIfExists);
BOOL MoveFileA(LPCSTR source, LPCSTR destination);
DWORD GetFileAttributesA(LPCSTR name);
BOOL SetFileAttributesA(LPCSTR name, DWORD attributes);
BOOL CreateDirectoryA(LPCSTR name, void *security);
BOOL RemoveDirectoryA(LPCSTR name);
BOOL SetCurrentDirectoryA(LPCSTR name);
DWORD GetCurrentDirectoryA(DWORD length, LPSTR buffer);
DWORD GetModuleFileNameA(HINSTANCE module, LPSTR buffer, DWORD length);
HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *data);
BOOL FindNextFileA(HANDLE find, WIN32_FIND_DATAA *data);
BOOL FindClose(HANDLE find);
BOOL FileTimeToLocalFileTime(const FILETIME *fileTime, FILETIME *localTime);
LONG CompareFileTime(const FILETIME *first, const FILETIME *second);

typedef struct {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME, *LPSYSTEMTIME;

#define DATE_SHORTDATE 0x00000001
#define LOCALE_USER_DEFAULT 0x0400
void GetSystemTime(SYSTEMTIME *time);
BOOL FileTimeToSystemTime(const FILETIME *fileTime, SYSTEMTIME *systemTime);
BOOL SystemTimeToFileTime(const SYSTEMTIME *systemTime, FILETIME *fileTime);
/* The German short date "dd.MM.yyyy" and time "HH:mm:ss" (the reference's
   locale); `format` must be NULL. */
int GetDateFormatA(DWORD locale, DWORD flags, const SYSTEMTIME *time, LPCSTR format, LPSTR buffer, int size);
int GetTimeFormatA(DWORD locale, DWORD flags, const SYSTEMTIME *time, LPCSTR format, LPSTR buffer, int size);

/* Structured storage, port only (win32_storage.c): the stream `name`
   (UTF-16 in the file, compared as ASCII here) of the compound file
   `path` read whole into malloc'd memory; the stand-in for StgOpenStorage
   + IStorage::OpenStream + ISequentialStream::Read. FALSE when the file is
   not a compound file or has no such stream. */
BOOL RA2StgReadStream(LPCSTR path, const char *name, unsigned char **data, DWORD *size);
/* RA2 PPC (Phase 7): writes a compound file with `count` streams in the
   root storage (win32_storage.c); the stand-in for StgCreateDocfile +
   CreateStream + Write + Commit. */
BOOL RA2StgWriteFile(LPCSTR path, int count, const char *const *names, const unsigned char *const *datas,
                     const DWORD *sizes);
BOOL GetDiskFreeSpaceA(LPCSTR root, LPDWORD sectorsPerCluster, LPDWORD bytesPerSector,
                       LPDWORD freeClusters, LPDWORD totalClusters);
UINT GetDriveTypeA(LPCSTR root);

/* System (win32_file.c) */
DWORD GetLastError(void);
void OutputDebugStringA(LPCSTR text);
int MessageBoxA(HWND window, LPCSTR text, LPCSTR caption, UINT type);
DWORD GetTickCount(void);
void Sleep(DWORD milliseconds);
void GlobalMemoryStatus(MEMORYSTATUS *status);
BOOL GetVersionExA(OSVERSIONINFOA *info);
LPSTR GetCommandLineA(void);
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
/* MSVC runtime directory functions on the virtual current directory
   (Set/GetCurrentDirectoryA). */
char *_getcwd(char *buffer, int size);
int _chdir(const char *path);
/* Shell (win32_file.c): "open" a document with its application. */
HINSTANCE ShellExecuteA(HWND window, LPCSTR operation, LPCSTR file, LPCSTR parameters,
                        LPCSTR directory, INT show);
struct _finddata_t {
    unsigned attrib;
    long time_create, time_access, time_write;
    unsigned long size;
    char name[260];
};
long _findfirst(const char *pattern, struct _finddata_t *info);
int _findnext(long handle, struct _finddata_t *info);
int _findclose(long handle);
/* File mappings (win32_mapping.c): read-only views read into memory. */
#define PAGE_READONLY 0x02
#define FILE_MAP_WRITE 0x0002
#define FILE_MAP_READ 0x0004
HANDLE CreateFileMappingA(HANDLE file, void *security, DWORD protect, DWORD sizeHigh, DWORD sizeLow, LPCSTR name);
void *MapViewOfFile(HANDLE mapping, DWORD access, DWORD offsetHigh, DWORD offsetLow, DWORD bytes);
/* game.exe imports the Ex form; the wanted base address is ignored (a
   view lies wherever the memory is, which Windows also allows to fail). */
void *MapViewOfFileEx(HANDLE mapping, DWORD access, DWORD offsetHigh, DWORD offsetLow, DWORD bytes,
                      void *base);
BOOL UnmapViewOfFile(const void *address);
HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES attributes, BOOL initialOwner, LPCSTR name);
typedef unsigned short WCHAR;
typedef WCHAR *LPWSTR;
typedef const WCHAR *LPCWSTR;
/* Windows-1252 text to UTF-16 (the game converts paths for COM). */
int MultiByteToWideChar(UINT codePage, DWORD flags, LPCSTR text, int length, LPWSTR wide, int wideLength);
/* No DLLs on the Mac: every module and procedure is missing, as on a
   system without them (the game then takes its fallback paths). */
HMODULE GetModuleHandleA(LPCSTR name);
HMODULE LoadLibraryA(LPCSTR name);
FARPROC GetProcAddress(HMODULE module, LPCSTR name);
BOOL FreeLibrary(HMODULE module);
BOOL OffsetRect(LPRECT rect, int dx, int dy);
DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buffer, DWORD size);

/* Windows and messages (win32_msg.c) */
ATOM RegisterClassA(const WNDCLASSA *windowClass);
ATOM RegisterClassExA(const WNDCLASSEXA *windowClass);
BOOL EnableWindow(HWND window, BOOL enable);

/* Registry (win32_registry.c): the nine ADVAPI32 functions game.exe
   imports, on an in-memory table seeded with the keys Westwood's
   installer writes (as tools/ra2ref.sh does for the reference). */
#define HKEY_CLASSES_ROOT ((HKEY)(unsigned long)0x80000000)
#define HKEY_CURRENT_USER ((HKEY)(unsigned long)0x80000001)
#define HKEY_LOCAL_MACHINE ((HKEY)(unsigned long)0x80000002)
#define HKEY_USERS ((HKEY)(unsigned long)0x80000003)
#define KEY_QUERY_VALUE 0x0001
#define KEY_SET_VALUE 0x0002
#define KEY_READ 0x20019
#define KEY_WRITE 0x20006
#define KEY_ALL_ACCESS 0xF003F
#define REG_NONE 0
#define REG_SZ 1
#define REG_EXPAND_SZ 2
#define REG_BINARY 3
#define REG_DWORD 4
#define REG_OPTION_NON_VOLATILE 0
#define REG_CREATED_NEW_KEY 1
#define REG_OPENED_EXISTING_KEY 2
#define ERROR_MORE_DATA 234
#define ERROR_NO_MORE_ITEMS 259
#define ERROR_INVALID_PARAMETER 87
#define ERROR_OUTOFMEMORY 14
#define MUTEX_ALL_ACCESS 0x1F0001
typedef LONG LSTATUS;
LSTATUS RegOpenKeyExA(HKEY key, LPCSTR subKey, DWORD options, DWORD access, HKEY *result);
LSTATUS RegCreateKeyExA(HKEY key, LPCSTR subKey, DWORD reserved, LPSTR className, DWORD options,
                        DWORD access, void *security, HKEY *result, LPDWORD disposition);
LSTATUS RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, BYTE *data,
                         LPDWORD size);
LSTATUS RegSetValueExA(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size);
LSTATUS RegDeleteValueA(HKEY key, LPCSTR name);
LSTATUS RegDeleteKeyA(HKEY key, LPCSTR subKey);
LSTATUS RegEnumKeyExA(HKEY key, DWORD index, LPSTR name, LPDWORD nameLength, LPDWORD reserved,
                      LPSTR className, LPDWORD classLength, FILETIME *lastWrite);
LSTATUS RegQueryInfoKeyA(HKEY key, LPSTR className, LPDWORD classLength, LPDWORD reserved,
                         LPDWORD subKeys, LPDWORD maxSubKeyLength, LPDWORD maxClassLength,
                         LPDWORD values, LPDWORD maxValueNameLength, LPDWORD maxValueLength,
                         LPDWORD securityDescriptor, FILETIME *lastWrite);
LSTATUS RegCloseKey(HKEY key);

/* Miscellaneous (win32_misc.c): FPU control, computer name, formatted
   strings, threads. */
HANDLE OpenMutexA(DWORD access, BOOL inherit, LPCSTR name);
unsigned int _controlfp(unsigned int newValue, unsigned int mask);
BOOL GetComputerNameA(LPSTR buffer, LPDWORD size);
BOOL GetUserNameA(LPSTR buffer, LPDWORD size);
int wsprintfA(LPSTR buffer, LPCSTR format, ...);
int _snprintf(char *buffer, size_t count, const char *format, ...);
DWORD GetCurrentThreadId(void);
HWND CreateWindowExA(DWORD exStyle, LPCSTR className, LPCSTR windowName, DWORD style,
                     int x, int y, int width, int height, HWND parent, HMENU menu,
                     HINSTANCE instance, LPVOID param);
BOOL DestroyWindow(HWND window);
BOOL UpdateWindow(HWND window);
BOOL ShowWindow(HWND window, int command);
BOOL AdjustWindowRect(LPRECT rect, DWORD style, BOOL menu);
int GetSystemMetrics(int index);
HICON LoadIconA(HINSTANCE instance, LPCSTR name);
HCURSOR LoadCursorA(HINSTANCE instance, LPCSTR name);
HCURSOR SetCursor(HCURSOR cursor);
HCURSOR GetCursor(void);
#define GCL_HCURSOR (-12)
DWORD SetClassLongA(HWND window, int index, LONG value);
HGDIOBJ GetStockObject(int object);
HDC GetDC(HWND window);
int ReleaseDC(HWND window, HDC dc);
int GetDeviceCaps(HDC dc, int index);
HDC BeginPaint(HWND window, PAINTSTRUCT *paint);

/* GDI text (gdi_text.c): Arial from the pre-rasterised RA2Fonts.dat
   (tools/make_fonts.py) into DirectDraw surfaces (IDirectDrawSurface::
   GetDC) and memory DCs. The screen DC, GetDC(NULL), measures only. */
typedef void *HFONT;
typedef void *HBITMAP;
#define ANTIALIASED_QUALITY 4
#define MK_LBUTTON 0x0001
#define MK_RBUTTON 0x0002
#define MK_SHIFT 0x0004
#define MK_CONTROL 0x0008
#define TRANSPARENT 1
#define OPAQUE 2
#define LOGPIXELSY 90
#define CLR_INVALID 0xFFFFFFFFUL
#define TA_LEFT 0
#define TA_RIGHT 2
#define TA_CENTER 6
#define TA_TOP 0
#define TA_BOTTOM 8
#define TA_BASELINE 24
#define DT_TOP 0x0000
#define DT_LEFT 0x0000
#define DT_CENTER 0x0001
#define DT_RIGHT 0x0002
#define DT_VCENTER 0x0004
#define DT_BOTTOM 0x0008
#define DT_WORDBREAK 0x0010
#define DT_SINGLELINE 0x0020
#define DT_EXPANDTABS 0x0040
#define DT_NOCLIP 0x0100
#define DT_CALCRECT 0x0400
#define DT_NOPREFIX 0x0800
#define ETO_OPAQUE 0x0002
#define ETO_CLIPPED 0x0004
#define FW_SEMIBOLD 600
typedef struct {
    LONG tmHeight, tmAscent, tmDescent, tmInternalLeading, tmExternalLeading;
    LONG tmAveCharWidth, tmMaxCharWidth, tmWeight, tmOverhang;
    LONG tmDigitizedAspectX, tmDigitizedAspectY;
    BYTE tmFirstChar, tmLastChar, tmDefaultChar, tmBreakChar;
    BYTE tmItalic, tmUnderlined, tmStruckOut, tmPitchAndFamily, tmCharSet;
} TEXTMETRICA;
HFONT CreateFontA(int height, int width, int escapement, int orientation, int weight, DWORD italic,
                  DWORD underline, DWORD strikeOut, DWORD charSet, DWORD outPrecision, DWORD clipPrecision,
                  DWORD quality, DWORD pitchAndFamily, LPCSTR faceName);
#define LF_FACESIZE 32
typedef struct {
    LONG lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight;
    BYTE lfItalic, lfUnderline, lfStrikeOut, lfCharSet;
    BYTE lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily;
    CHAR lfFaceName[LF_FACESIZE];
} LOGFONTA, *LPLOGFONTA;
HFONT CreateFontIndirectA(const LOGFONTA *logFont);
HGDIOBJ SelectObject(HDC dc, HGDIOBJ object);
BOOL DeleteObject(HGDIOBJ object);
HDC CreateCompatibleDC(HDC dc);
/* Bitmap files (LoadImageA with LR_LOADFROMFILE) are not supported (taken
   over from Siedler 4 PPC; game.exe does not import LoadImageA). A
   missing file gives NULL as on Windows; an existing one is logged. */
#define IMAGE_BITMAP 0
#define LR_LOADFROMFILE 0x0010
#define SRCCOPY 0x00CC0020
HANDLE LoadImageA(HINSTANCE instance, LPCSTR name, UINT type, int width, int height, UINT flags);
BOOL BitBlt(HDC dc, int x, int y, int width, int height, HDC source, int sourceX, int sourceY, DWORD rop);
BOOL DeleteDC(HDC dc);
COLORREF SetTextColor(HDC dc, COLORREF color);
COLORREF SetBkColor(HDC dc, COLORREF color);
int SetBkMode(HDC dc, int mode);
UINT SetTextAlign(HDC dc, UINT align);
BOOL GetTextExtentPoint32A(HDC dc, LPCSTR text, int count, LPSIZE size);
BOOL GetTextMetricsA(HDC dc, TEXTMETRICA *metrics);
BOOL TextOutA(HDC dc, int x, int y, LPCSTR text, int count);
BOOL ExtTextOutA(HDC dc, int x, int y, UINT options, const RECT *rect, LPCSTR text, UINT count, const int *dx);
int DrawTextA(HDC dc, LPCSTR text, int count, LPRECT rect, UINT format);
/* Port side: a DC over 16-bit pixels (a DirectDraw surface's GetDC). */
HDC RA2GdiCreateSurfaceDC(void *pixels, LONG pitch, LONG width, LONG height);
void RA2GdiDeleteSurfaceDC(HDC dc);
BOOL EndPaint(HWND window, const PAINTSTRUCT *paint);
BOOL ClientToScreen(HWND window, LPPOINT point);
BOOL ScreenToClient(HWND window, LPPOINT point);
BOOL GetClientRect(HWND window, LPRECT rect);
int ShowCursor(BOOL show);
HWND FindWindowA(LPCSTR className, LPCSTR windowName);
HWND SetFocus(HWND window);
HWND GetFocus(void);
HWND GetActiveWindow(void);
BOOL ValidateRect(HWND window, const RECT *rect);
BOOL SetForegroundWindow(HWND window);
UINT MapVirtualKeyA(UINT code, UINT mapType);
SHORT GetAsyncKeyState(int virtualKey);
SHORT GetKeyState(int virtualKey);
BOOL GetCursorPos(LPPOINT point);
BOOL SetCursorPos(int x, int y);
HWND SetCapture(HWND window);
BOOL ReleaseCapture(void);

BOOL PeekMessageA(MSG *message, HWND window, UINT first, UINT last, UINT remove);
BOOL GetMessageA(MSG *message, HWND window, UINT first, UINT last);
BOOL TranslateMessage(const MSG *message);
LRESULT DispatchMessageA(const MSG *message);
LRESULT SendMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
BOOL PostMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
void PostQuitMessage(int exitCode);
LRESULT DefWindowProcA(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
UINT RegisterWindowMessageA(LPCSTR name);

/* Child windows, dialogs and controls (win32_window.c): the subset of
   USER32 the front end's modeless dialogs use (docs/findings.md
   "Front-end dialogs"). Every window is a child of the main window or of
   another window; no window frames (window rect = client rect). The
   BUTTON and STATIC classes behave as on Windows; the game paints them
   itself (owner draw and subclassing). */
typedef BOOL (CALLBACK *DLGPROC)(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
typedef void (CALLBACK *TIMERPROC)(HWND window, UINT message, UINT id, DWORD time);
typedef BOOL (CALLBACK *WNDENUMPROC)(HWND window, LPARAM lParam);
typedef void *HRSRC;
typedef void *HGLOBAL;

typedef struct {
    LPVOID lpCreateParams;
    HINSTANCE hInstance;
    HMENU hMenu;
    HWND hwndParent;
    int cy, cx, y, x;
    LONG style;
    LPCSTR lpszName;
    LPCSTR lpszClass;
    DWORD dwExStyle;
} CREATESTRUCTA, *LPCREATESTRUCTA;

typedef struct {
    UINT CtlType;
    UINT CtlID;
    UINT itemID;
    UINT itemAction;
    UINT itemState;
    HWND hwndItem;
    HDC hDC;
    RECT rcItem;
    DWORD itemData;
} DRAWITEMSTRUCT, *LPDRAWITEMSTRUCT;

#define MAKEWPARAM(l, h) ((WPARAM)(DWORD)MAKELONG(l, h))
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)MAKELONG(l, h))
#define RT_DIALOG MAKEINTRESOURCE(5)

#define WM_ENABLE 0x000A
#define WM_SETTEXT 0x000C
#define WM_GETTEXT 0x000D
#define WM_GETTEXTLENGTH 0x000E
#define WM_SETCURSOR 0x0020
#define WM_MOUSEACTIVATE 0x0021
#define WM_DRAWITEM 0x002B
#define WM_SETFONT 0x0030
#define WM_WINDOWPOSCHANGING 0x0046
#define WM_NCCREATE 0x0081
#define WM_NCDESTROY 0x0082
#define WM_WINDOWPOSCHANGED 0x0047
#define WM_NCHITTEST 0x0084
#define WM_INITDIALOG 0x0110
#define WM_CTLCOLORMSGBOX 0x0132
#define WM_CTLCOLOREDIT 0x0133
#define WM_CTLCOLORSTATIC 0x0138
#define WM_MOUSEFIRST 0x0200
#define WM_MOUSELAST 0x020A
#define WM_PARENTNOTIFY 0x0210

#define WS_CHILD 0x40000000UL
#define WS_DISABLED 0x08000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_TABSTOP 0x00010000UL
#define WS_GROUP 0x00020000UL
#define WS_EX_TRANSPARENT 0x00000020UL
#define DS_SETFONT 0x40L

#define GWL_WNDPROC (-4)
#define GWL_HINSTANCE (-6)
#define GWL_HWNDPARENT (-8)
#define GWL_ID (-12)
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GWL_USERDATA (-21)
#define DWL_MSGRESULT 0
#define DWL_DLGPROC 4
#define DWL_USER 8

#define GW_HWNDFIRST 0
#define GW_HWNDLAST 1
#define GW_HWNDNEXT 2
#define GW_HWNDPREV 3
#define GW_OWNER 4
#define GW_CHILD 5

#define SWP_NOSIZE 0x0001
#define SWP_NOMOVE 0x0002
#define SWP_NOZORDER 0x0004
#define SWP_NOREDRAW 0x0008
#define SWP_NOACTIVATE 0x0010
#define SWP_SHOWWINDOW 0x0040
#define SWP_HIDEWINDOW 0x0080
#define HWND_TOP ((HWND)0)
#define HWND_BOTTOM ((HWND)1)

#define CWP_ALL 0x0000
#define CWP_SKIPINVISIBLE 0x0001
#define CWP_SKIPDISABLED 0x0002
#define CWP_SKIPTRANSPARENT 0x0004

#define HTERROR (-2)
#define HTTRANSPARENT (-1)
#define HTNOWHERE 0
#define HTCLIENT 1

#define BS_PUSHBUTTON 0x0L
#define BS_DEFPUSHBUTTON 0x1L
#define BS_CHECKBOX 0x2L
#define BS_AUTOCHECKBOX 0x3L
#define BS_RADIOBUTTON 0x4L
#define BS_3STATE 0x5L
#define BS_AUTO3STATE 0x6L
#define BS_GROUPBOX 0x7L
#define BS_AUTORADIOBUTTON 0x9L
#define BS_OWNERDRAW 0xBL
#define BS_TYPEMASK 0xFL
#define BN_CLICKED 0
#define BM_GETCHECK 0x00F0
#define BM_SETCHECK 0x00F1
#define BM_GETSTATE 0x00F2
#define BM_SETSTATE 0x00F3
#define BM_SETSTYLE 0x00F4
#define BM_CLICK 0x00F5
#define BST_UNCHECKED 0x0000
#define BST_CHECKED 0x0001
#define BST_INDETERMINATE 0x0002
#define BST_PUSHED 0x0004
#define BST_FOCUS 0x0008
#define SS_LEFT 0x0L
#define SS_CENTER 0x1L
#define SS_RIGHT 0x2L
#define SS_BLACKFRAME 0x7L
#define SS_TYPEMASK 0x1FL
#define SS_NOTIFY 0x100L
#define ODT_BUTTON 4
#define ODA_DRAWENTIRE 0x0001
#define ODA_SELECT 0x0002
#define ODA_FOCUS 0x0004
#define ODS_SELECTED 0x0001
#define ODS_DISABLED 0x0004
#define ODS_FOCUS 0x0010

HWND CreateDialogIndirectParamA(HINSTANCE instance, const void *dialogTemplate, HWND parent,
                                DLGPROC proc, LPARAM initParam);
HWND CreateDialogParamA(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM initParam);
int DialogBoxIndirectParamA(HINSTANCE instance, const void *dialogTemplate, HWND parent, DLGPROC proc,
                            LPARAM initParam);
int DialogBoxParamA(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM initParam);
BOOL EndDialog(HWND dialog, int result);
LRESULT DefDlgProcA(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam);
BOOL IsDialogMessageA(HWND dialog, LPMSG message);
HWND GetDlgItem(HWND dialog, int id);
int GetDlgCtrlID(HWND window);
LRESULT SendDlgItemMessageA(HWND dialog, int id, UINT message, WPARAM wParam, LPARAM lParam);
BOOL SetDlgItemTextA(HWND dialog, int id, LPCSTR text);
UINT GetDlgItemTextA(HWND dialog, int id, LPSTR text, int size);
BOOL CheckDlgButton(HWND dialog, int id, UINT check);
UINT IsDlgButtonChecked(HWND dialog, int id);
HWND GetNextDlgTabItem(HWND dialog, HWND control, BOOL previous);
LONG GetWindowLongA(HWND window, int index);
LONG SetWindowLongA(HWND window, int index, LONG value);
LRESULT CallWindowProcA(WNDPROC proc, HWND window, UINT message, WPARAM wParam, LPARAM lParam);
int GetClassNameA(HWND window, LPSTR name, int size);
int GetWindowTextA(HWND window, LPSTR text, int size);
int GetWindowTextLengthA(HWND window);
BOOL SetWindowTextA(HWND window, LPCSTR text);
BOOL EnumChildWindows(HWND parent, WNDENUMPROC proc, LPARAM lParam);
HWND GetParent(HWND window);
HWND GetWindow(HWND window, UINT command);
BOOL IsWindow(HWND window);
BOOL IsChild(HWND parent, HWND window);
BOOL IsWindowVisible(HWND window);
BOOL IsWindowEnabled(HWND window);
HWND WindowFromPoint(POINT point);
HWND ChildWindowFromPointEx(HWND parent, POINT point, UINT flags);
HWND GetCapture(void);
BOOL GetWindowRect(HWND window, LPRECT rect);
BOOL MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint);
BOOL SetWindowPos(HWND window, HWND after, int x, int y, int width, int height, UINT flags);
BOOL InvalidateRect(HWND window, const RECT *rect, BOOL erase);
BOOL GetUpdateRect(HWND window, LPRECT rect, BOOL erase);
UINT SetTimer(HWND window, UINT id, UINT elapse, TIMERPROC proc);
BOOL KillTimer(HWND window, UINT id);
BOOL SetRect(LPRECT rect, int left, int top, int right, int bottom);
BOOL SetRectEmpty(LPRECT rect);
BOOL CopyRect(LPRECT to, const RECT *from);
BOOL IsRectEmpty(const RECT *rect);
BOOL IntersectRect(LPRECT result, const RECT *a, const RECT *b);
BOOL UnionRect(LPRECT result, const RECT *a, const RECT *b);
BOOL PtInRect(const RECT *rect, POINT point);
BOOL EqualRect(const RECT *a, const RECT *b);
BOOL InsetRect(LPRECT rect, int dx, int dy);
HRSRC FindResourceA(HMODULE module, LPCSTR name, LPCSTR type);
HGLOBAL LoadResource(HMODULE module, HRSRC resource);
LPVOID LockResource(HGLOBAL data);
DWORD SizeofResource(HMODULE module, HRSRC resource);
BOOL FreeResource(HGLOBAL data);

/* Port side: WM_PAINT and WM_TIMER as GetMessage/PeekMessage make them
   when the queue holds nothing else (win32_window.c). */
BOOL RA2SynthesizeMessage(MSG *message, HWND window, UINT first, UINT last, BOOL remove);
/* The window that gets a mouse message at `point` (main-window client
   coordinates): the capture or the hit-tested window. */
HWND RA2MouseTarget(POINT point);

/* Multimedia timers (win32_msg.c) */
MMRESULT timeGetDevCaps(TIMECAPS *caps, UINT size);
MMRESULT timeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK proc, DWORD user, UINT flags);
MMRESULT timeKillEvent(UINT id);
MMRESULT timeBeginPeriod(UINT period);
MMRESULT timeEndPeriod(UINT period);
DWORD timeGetTime(void);

/* INI files (win32_ini.c) */
DWORD GetPrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR defaultValue, LPSTR buffer,
                               DWORD size, LPCSTR fileName);
UINT GetPrivateProfileIntA(LPCSTR section, LPCSTR key, int defaultValue, LPCSTR fileName);
DWORD GetPrivateProfileSectionA(LPCSTR section, LPSTR buffer, DWORD size, LPCSTR fileName);
BOOL WritePrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR fileName);

/* COM (win32_msg.c): no class is registered yet; the static class
   factories for the locomotors (CoRegisterClassObject) and structured
   storage for save games come later (docs/todo.md). */
HRESULT CoInitialize(LPVOID reserved);
void CoUninitialize(void);
HRESULT CoCreateInstance(REFCLSID clsid, void *outer, DWORD context, REFIID iid, LPVOID *object);

/* MSVC runtime functions the reconstructed code relies on. */
int _stricmp(const char *left, const char *right);
int _strnicmp(const char *left, const char *right, size_t count);
char *_strupr(char *text);
char *_strlwr(char *text);
void _splitpath(const char *path, char *drive, char *directory, char *name, char *extension);
#define stricmp _stricmp
#define strnicmp _strnicmp
#define strcmpi _stricmp
#define _strcmpi _stricmp

/* Port side, called by the platform layer (sdl.c / host.c). */
typedef void (*RA2PumpProc)(BOOL wait);
extern RA2PumpProc gpRA2PumpEvents;
/* Mouse position in game coordinates; the shell installs the source. */
typedef void (*RA2CursorPosProc)(LONG *x, LONG *y);
extern RA2CursorPosProc gpRA2GetCursorPos;
/* SetCursorPos moves the shell's pointer (game coordinates). */
typedef void (*RA2SetCursorPosProc)(int x, int y);
extern RA2SetCursorPosProc gpRA2SetCursorPos;
/* Periodic tasks: the port's stand-in for the game's threads, as Mac OS 9
   gives the port no preemptive threads (the mouse thread, RA2/Wwmous.cpp;
   the audio mixer and stream threads, RA2/Audiodrv.cpp, RA2/Audiostr.cpp).
   The message pump (GetMessage/PeekMessage) and Sleep run every task whose
   `interval` (ms) has passed since its last run; a task is never re-entered
   and never runs at interrupt time. Adding a task again changes its
   interval. At most RA2_BACKGROUND_TASKS. */
typedef void (*RA2BackgroundProc)(void);
#define RA2_BACKGROUND_TASKS 8
BOOL RA2AddBackgroundTask(RA2BackgroundProc proc, DWORD interval);
void RA2RemoveBackgroundTask(RA2BackgroundProc proc);
void RA2RunBackgroundTasks(void);
/* Port only: one pass of the message pump without taking a message (the
   picture presented, input taken into the queue, the background tasks
   run). For long stretches without a message loop that Windows would
   still show and serve, such as the scenario load (RA2/LdPrgMgr.cpp). */
void RA2PumpWithoutDispatch(void);
/* Current key state for GetAsyncKeyState/GetKeyState (bit 0x8000 down). */
void RA2SetKeyState(int virtualKey, int down);
/* Main window and its procedure (NULL before CreateWindowExA). */
HWND RA2MainWindow(void);
/* Delivers an input message as Windows would: WM_KEYDOWN/UP and mouse
   messages are posted to the main window's queue. */
void RA2PostInput(UINT message, WPARAM wParam, LPARAM lParam);
/* Message box shown by the shell: returns the button id (IDOK, ...). The
   default writes the text to the log and answers with the default
   button; RA2Autotest can override answers. */
typedef int (*RA2MessageBoxProc)(LPCSTR text, LPCSTR caption, UINT type);
extern RA2MessageBoxProc gpRA2MessageBox;

/* ------------------------------------------------------------------ */
/* Standard controls (win32_window.c): LISTBOX, COMBOBOX, trackbar,    */
/* SCROLLBAR and EDIT messages, styles and notifications (Windows      */
/* values).                                                            */

#define WM_GETFONT 0x0031
#define WM_NCPAINT 0x0085
#define WM_GETDLGCODE 0x0087
#define DLGC_WANTARROWS 0x0001
#define DLGC_WANTCHARS 0x0080
#define WM_HSCROLL 0x0114
#define WM_VSCROLL 0x0115

#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define WS_BORDER 0x00800000UL

#define ES_LEFT 0x0000L
#define ES_MULTILINE 0x0004L
#define ES_UPPERCASE 0x0008L
#define ES_LOWERCASE 0x0010L
#define ES_PASSWORD 0x0020L
#define ES_AUTOHSCROLL 0x0080L
#define ES_NUMBER 0x2000L
#define EM_GETSEL 0x00B0
#define EM_SETSEL 0x00B1
#define EM_LIMITTEXT 0x00C5
#define EN_SETFOCUS 0x0100
#define EN_KILLFOCUS 0x0200
#define EN_CHANGE 0x0300
#define EN_UPDATE 0x0400

#define LBS_NOTIFY 0x0001L
#define LBS_SORT 0x0002L
#define LBS_NOREDRAW 0x0004L
#define LBS_MULTIPLESEL 0x0008L
#define LBS_OWNERDRAWFIXED 0x0010L
#define LBS_OWNERDRAWVARIABLE 0x0020L
#define LBS_HASSTRINGS 0x0040L
#define LBS_USETABSTOPS 0x0080L
#define LBS_NOINTEGRALHEIGHT 0x0100L
#define LBS_MULTICOLUMN 0x0200L
#define LBS_WANTKEYBOARDINPUT 0x0400L
#define LBS_EXTENDEDSEL 0x0800L
#define LBS_DISABLENOSCROLL 0x1000L
#define LBS_NOSEL 0x4000L
#define LB_ADDSTRING 0x0180
#define LB_INSERTSTRING 0x0181
#define LB_DELETESTRING 0x0182
#define LB_RESETCONTENT 0x0184
#define LB_SETSEL 0x0185
#define LB_SETCURSEL 0x0186
#define LB_GETSEL 0x0187
#define LB_GETCURSEL 0x0188
#define LB_GETTEXT 0x0189
#define LB_GETTEXTLEN 0x018A
#define LB_GETCOUNT 0x018B
#define LB_SELECTSTRING 0x018C
#define LB_GETTOPINDEX 0x018E
#define LB_FINDSTRING 0x018F
#define LB_GETSELCOUNT 0x0190
#define LB_GETSELITEMS 0x0191
#define LB_SETTOPINDEX 0x0197
#define LB_GETITEMRECT 0x0198
#define LB_GETITEMDATA 0x0199
#define LB_SETITEMDATA 0x019A
#define LB_SETCARETINDEX 0x019E
#define LB_GETCARETINDEX 0x019F
#define LB_SETITEMHEIGHT 0x01A0
#define LB_GETITEMHEIGHT 0x01A1
#define LB_FINDSTRINGEXACT 0x01A2
#define LB_ITEMFROMPOINT 0x01A9
#define LB_OKAY 0
#define LB_ERR (-1)
#define LB_ERRSPACE (-2)
#define LBN_ERRSPACE (-2)
#define LBN_SELCHANGE 1
#define LBN_DBLCLK 2
#define LBN_SELCANCEL 3
#define LBN_SETFOCUS 4
#define LBN_KILLFOCUS 5

#define CBS_SIMPLE 0x0001L
#define CBS_DROPDOWN 0x0002L
#define CBS_DROPDOWNLIST 0x0003L
#define CBS_OWNERDRAWFIXED 0x0010L
#define CBS_OWNERDRAWVARIABLE 0x0020L
#define CBS_AUTOHSCROLL 0x0040L
#define CBS_SORT 0x0100L
#define CBS_HASSTRINGS 0x0200L
#define CBS_NOINTEGRALHEIGHT 0x0400L
#define CB_GETEDITSEL 0x0140
#define CB_LIMITTEXT 0x0141
#define CB_SETEDITSEL 0x0142
#define CB_ADDSTRING 0x0143
#define CB_DELETESTRING 0x0144
#define CB_GETCOUNT 0x0146
#define CB_GETCURSEL 0x0147
#define CB_GETLBTEXT 0x0148
#define CB_GETLBTEXTLEN 0x0149
#define CB_INSERTSTRING 0x014A
#define CB_RESETCONTENT 0x014B
#define CB_FINDSTRING 0x014C
#define CB_SELECTSTRING 0x014D
#define CB_SETCURSEL 0x014E
#define CB_SHOWDROPDOWN 0x014F
#define CB_GETITEMDATA 0x0150
#define CB_SETITEMDATA 0x0151
#define CB_GETDROPPEDCONTROLRECT 0x0152
#define CB_SETITEMHEIGHT 0x0153
#define CB_GETITEMHEIGHT 0x0154
#define CB_SETEXTENDEDUI 0x0155
#define CB_GETEXTENDEDUI 0x0156
#define CB_GETDROPPEDSTATE 0x0157
#define CB_FINDSTRINGEXACT 0x0158
#define CB_GETTOPINDEX 0x015B
#define CB_SETTOPINDEX 0x015C
#define CB_OKAY 0
#define CB_ERR (-1)
#define CB_ERRSPACE (-2)
#define CBN_ERRSPACE (-1)
#define CBN_SELCHANGE 1
#define CBN_DBLCLK 2
#define CBN_SETFOCUS 3
#define CBN_KILLFOCUS 4
#define CBN_EDITCHANGE 5
#define CBN_EDITUPDATE 6
#define CBN_DROPDOWN 7
#define CBN_CLOSEUP 8
#define CBN_SELENDOK 9
#define CBN_SELENDCANCEL 10

#define TBS_AUTOTICKS 0x0001
#define TBS_VERT 0x0002
#define TBS_HORZ 0x0000
#define TBS_NOTICKS 0x0010
#define TBM_GETPOS 0x0400
#define TBM_GETRANGEMIN 0x0401
#define TBM_GETRANGEMAX 0x0402
#define TBM_GETTIC 0x0403
#define TBM_SETTIC 0x0404
#define TBM_SETPOS 0x0405
#define TBM_SETRANGE 0x0406
#define TBM_SETRANGEMIN 0x0407
#define TBM_SETRANGEMAX 0x0408
#define TB_LINEUP 0
#define TB_LINEDOWN 1
#define TB_PAGEUP 2
#define TB_PAGEDOWN 3
#define TB_THUMBPOSITION 4
#define TB_THUMBTRACK 5
#define TB_TOP 6
#define TB_BOTTOM 7
#define TB_ENDTRACK 8

#define SBS_HORZ 0x0000L
#define SBS_VERT 0x0001L
#define SB_HORZ 0
#define SB_VERT 1
#define SB_CTL 2
#define SB_LINEUP 0
#define SB_LINEDOWN 1
#define SB_PAGEUP 2
#define SB_PAGEDOWN 3
#define SB_THUMBPOSITION 4
#define SB_THUMBTRACK 5
#define SB_TOP 6
#define SB_BOTTOM 7
#define SB_ENDSCROLL 8
#define SBM_SETPOS 0x00E0
#define SBM_GETPOS 0x00E1
#define SBM_SETRANGE 0x00E2
#define SBM_GETRANGE 0x00E3
#define SBM_SETRANGEREDRAW 0x00E6
#define SBM_SETSCROLLINFO 0x00E9
#define SBM_GETSCROLLINFO 0x00EA
#define SIF_RANGE 0x0001
#define SIF_PAGE 0x0002
#define SIF_POS 0x0004
#define SIF_DISABLENOSCROLL 0x0008
#define SIF_TRACKPOS 0x0010
#define SIF_ALL (SIF_RANGE | SIF_PAGE | SIF_POS | SIF_TRACKPOS)

typedef struct tagSCROLLINFO {
    UINT cbSize;
    UINT fMask;
    int nMin;
    int nMax;
    UINT nPage;
    int nPos;
    int nTrackPos;
} SCROLLINFO, *LPSCROLLINFO;

/* Brushes: solid colours only, for the game's bookkeeping (no GDI
   painting uses them; DeleteObject frees them). */
HBRUSH CreateSolidBrush(COLORREF color);
BOOL BringWindowToTop(HWND window);
BOOL LockWindowUpdate(HWND window);

/* Translates a Windows-style game path into a host path (HFS on the Mac).
   Returns 0 when the path cannot be represented. */
int RA2TranslatePath(LPCSTR windowsPath, char *output, size_t outputSize);

#ifdef __cplusplus
}
#endif

#endif
