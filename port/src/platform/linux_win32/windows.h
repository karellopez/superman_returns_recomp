// Linux build of the native renderer: the few Win32 names its shared code
// uses, on top of Microsoft's DirectX-Headers WSL adapter (basic types, COM
// IUnknown, GUIDs). Events, sleeps, thread names and file helpers work; the
// rest (resources, module handles, memory queries, waitable timers) report
// "not available" so the callers take their portable fallbacks.
// Only on the include path of Linux builds (port/CMakeLists.txt).
#pragma once

#ifndef _WIN32

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cwchar>

#include <wsl/winadapter.h>

#ifndef WINAPI
#define WINAPI
#endif
#ifndef CALLBACK
#define CALLBACK
#endif

typedef void* HMODULE;
typedef void* HINSTANCE;
typedef void* HRSRC;
typedef void* HGLOBAL;
typedef void* HKEY;
typedef void* HMONITOR;
typedef intptr_t (*FARPROC)();
typedef DWORD* LPDWORD;
typedef BOOL* LPBOOL;
typedef void* LPSECURITY_ATTRIBUTES;
typedef void* LPOVERLAPPED;
typedef unsigned short ATOM;
typedef long NTSTATUS;
typedef uint64_t DWORD64;

typedef struct _MEMORY_BASIC_INFORMATION {
  PVOID BaseAddress;
  PVOID AllocationBase;
  DWORD AllocationProtect;
  SIZE_T RegionSize;
  DWORD State;
  DWORD Protect;
  DWORD Type;
} MEMORY_BASIC_INFORMATION, *PMEMORY_BASIC_INFORMATION;

typedef struct _FILETIME {
  DWORD dwLowDateTime;
  DWORD dwHighDateTime;
} FILETIME;

#ifndef INFINITE
#define INFINITE 0xFFFFFFFFu
#endif
#define WAIT_OBJECT_0 0x00000000u
#define WAIT_TIMEOUT 0x00000102u
#define WAIT_FAILED 0xFFFFFFFFu
#define INVALID_HANDLE_VALUE (reinterpret_cast<HANDLE>(static_cast<intptr_t>(-1)))
#define MEM_COMMIT 0x00001000u
#define MEM_RESERVE 0x00002000u
#define PAGE_NOACCESS 0x01u
#define PAGE_READONLY 0x02u
#define PAGE_READWRITE 0x04u
#define PAGE_GUARD 0x100u
#define THREAD_PRIORITY_LOWEST (-2)
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002u
#define TIMER_MODIFY_STATE 0x0002u
#define SYNCHRONIZE 0x00100000u
#define MOVEFILE_REPLACE_EXISTING 0x00000001u
#define MOVEFILE_WRITE_THROUGH 0x00000008u
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 0x00000001u
#define FILE_SHARE_WRITE 0x00000002u
#define FILE_SHARE_DELETE 0x00000004u
#define OPEN_EXISTING 3u
#define OPEN_ALWAYS 4u
#define CREATE_ALWAYS 2u
#define FILE_ATTRIBUTE_NORMAL 0x00000080u
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000u
#define CP_UTF8 65001u
#define RT_RCDATA (reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(10)))
#define MAKEINTRESOURCEW(i) (reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(static_cast<WORD>(i))))
#define MAKEINTRESOURCE MAKEINTRESOURCEW
#define ERROR_SUCCESS 0L
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_ALREADY_EXISTS 183L
#ifndef S_OK
#define S_OK ((HRESULT)0L)
#endif

// Events (CreateEvent/SetEvent/ResetEvent/WaitForSingleObject/CloseHandle)
// are real; other handles from these functions are never valid.
HANDLE CreateEventW(LPSECURITY_ATTRIBUTES, BOOL manual_reset, BOOL initial_state, LPCWSTR name);
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manual_reset, BOOL initial_state, LPCSTR name);
#define CreateEvent CreateEventW
BOOL SetEvent(HANDLE event);
BOOL ResetEvent(HANDLE event);
DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds);
DWORD WaitForSingleObjectEx(HANDLE handle, DWORD milliseconds, BOOL alertable);
BOOL CloseHandle(HANDLE handle);

void Sleep(DWORD milliseconds);
DWORD SleepEx(DWORD milliseconds, BOOL alertable);
HANDLE GetCurrentThread();
HANDLE GetCurrentProcess();
DWORD GetCurrentThreadId();
DWORD GetCurrentProcessId();
BOOL SetThreadPriority(HANDLE thread, int priority);
HRESULT SetThreadDescription(HANDLE thread, PCWSTR description);
BOOL QueryPerformanceCounter(LARGE_INTEGER* count);
BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency);
DWORD GetLastError();
void OutputDebugStringA(LPCSTR text);
void OutputDebugStringW(LPCWSTR text);

HMODULE GetModuleHandleW(LPCWSTR name);
HMODULE GetModuleHandleA(LPCSTR name);
HMODULE LoadLibraryW(LPCWSTR name);
HMODULE LoadLibraryA(LPCSTR name);
BOOL FreeLibrary(HMODULE module);
FARPROC GetProcAddress(HMODULE module, LPCSTR name);
DWORD GetModuleFileNameW(HMODULE module, LPWSTR buffer, DWORD size);
HRSRC FindResourceW(HMODULE module, LPCWSTR name, LPCWSTR type);
HGLOBAL LoadResource(HMODULE module, HRSRC resource);
LPVOID LockResource(HGLOBAL data);
DWORD SizeofResource(HMODULE module, HRSRC resource);

SIZE_T VirtualQuery(LPCVOID address, PMEMORY_BASIC_INFORMATION info, SIZE_T length);

HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES, LPCWSTR name, DWORD flags, DWORD access);
BOOL SetWaitableTimerEx(HANDLE timer, const LARGE_INTEGER* due, LONG period, void* routine,
                        LPVOID argument, void* wake_context, ULONG tolerable_delay);

DWORD GetEnvironmentVariableW(LPCWSTR name, LPWSTR buffer, DWORD size);
DWORD SearchPathW(LPCWSTR path, LPCWSTR file, LPCWSTR extension, DWORD size, LPWSTR buffer,
                  LPWSTR* file_part);
int WideCharToMultiByte(UINT code_page, DWORD flags, LPCWSTR wide, int wide_count, LPSTR out,
                        int out_size, LPCSTR default_char, LPBOOL used_default);
int MultiByteToWideChar(UINT code_page, DWORD flags, LPCSTR text, int text_count, LPWSTR out,
                        int out_size);
FILE* _wfopen(const wchar_t* path, const wchar_t* mode);
BOOL MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags);
HANDLE CreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES, DWORD creation,
                   DWORD flags, HANDLE template_file);
BOOL ReadFile(HANDLE file, LPVOID buffer, DWORD to_read, LPDWORD read, LPOVERLAPPED overlapped);
BOOL WriteFile(HANDLE file, LPCVOID buffer, DWORD to_write, LPDWORD written, LPOVERLAPPED overlapped);
BOOL GetFileSizeEx(HANDLE file, LARGE_INTEGER* size);

// Reads/writes of the own process (the only use): process_vm_readv/writev,
// which fail with EFAULT on unmapped or protected pages instead of faulting.
BOOL ReadProcessMemory(HANDLE process, LPCVOID address, LPVOID buffer, SIZE_T size, SIZE_T* read);
BOOL WriteProcessMemory(HANDLE process, LPVOID address, LPCVOID buffer, SIZE_T size,
                        SIZE_T* written);

#define PF_AVX2_INSTRUCTIONS_AVAILABLE 40
inline BOOL IsProcessorFeaturePresent(DWORD feature) {
  if (feature == PF_AVX2_INSTRUCTIONS_AVAILABLE) return __builtin_cpu_supports("avx2") ? TRUE : FALSE;
  return FALSE;
}

inline uint16_t _byteswap_ushort(uint16_t value) { return __builtin_bswap16(value); }
inline unsigned long _byteswap_ulong(unsigned long value) { return __builtin_bswap32(uint32_t(value)); }
inline uint64_t _byteswap_uint64(uint64_t value) { return __builtin_bswap64(value); }
inline int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
inline int _strnicmp(const char* a, const char* b, size_t n) { return strncasecmp(a, b, n); }
inline int _dupenv_s(char** out, size_t* length, const char* name) {
  const char* value = std::getenv(name);
  *out = value ? strdup(value) : nullptr;
  if (length) *length = value ? std::strlen(value) + 1 : 0;
  return 0;
}

// std::filesystem::path::c_str() is char-based on Linux.
FILE* _wfopen(const char* path, const wchar_t* mode);
BOOL MoveFileExW(const char* from, const char* to, DWORD flags);
HANDLE CreateFileW(const char* path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES, DWORD creation,
                   DWORD flags, HANDLE template_file);

#endif  // !_WIN32
