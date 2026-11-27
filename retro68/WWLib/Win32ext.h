// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Win32 file functions that RawFileClass imports from KERNEL32 but that
// Platform/win32.h does not declare yet (Get_Date_Time 0x006392A0,
// Set_Date_Time 0x006392F0). Declared here with the Windows signatures
// until the platform layer provides them; once it does, it defines
// RA2_WIN32_HAS_FILE_INFORMATION and this block drops out.

#ifndef WWLIB_WIN32EXT_H
#define WWLIB_WIN32EXT_H

#include <windows.h>

#ifndef RA2_WIN32_HAS_FILE_INFORMATION
#ifdef __cplusplus
extern "C" {
#endif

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

BOOL GetFileInformationByHandle(HANDLE file, LPBY_HANDLE_FILE_INFORMATION info);
BOOL FileTimeToDosDateTime(const FILETIME *time, WORD *dosDate, WORD *dosTime);
BOOL DosDateTimeToFileTime(WORD dosDate, WORD dosTime, FILETIME *time);
BOOL SetFileTime(HANDLE file, const FILETIME *creation, const FILETIME *access,
                 const FILETIME *write);

#ifdef __cplusplus
}
#endif
#endif

#endif
