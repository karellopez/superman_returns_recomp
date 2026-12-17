// Linux implementations of the Win32 names declared in windows.h (this folder).
#include <windows.h>

#ifndef _WIN32

#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

namespace {

enum class Kind : uint32_t { kEvent = 0x45564E54, kFile = 0x46494C45 };

struct HandleBase {
  Kind kind;
};

struct Event : HandleBase {
  std::mutex mutex;
  std::condition_variable cv;
  bool manual_reset = false;
  bool signaled = false;
};

struct File : HandleBase {
  int fd = -1;
};

std::string Narrow(const wchar_t* text, int count = -1) {
  std::string out;
  if (!text) return out;
  for (int i = 0; count < 0 ? text[i] != 0 : i < count; ++i) {
    const uint32_t c = uint32_t(text[i]);
    if (c < 0x80) {
      out.push_back(char(c));
    } else if (c < 0x800) {
      out.push_back(char(0xC0 | (c >> 6)));
      out.push_back(char(0x80 | (c & 0x3F)));
    } else if (c < 0x10000) {
      out.push_back(char(0xE0 | (c >> 12)));
      out.push_back(char(0x80 | ((c >> 6) & 0x3F)));
      out.push_back(char(0x80 | (c & 0x3F)));
    } else {
      out.push_back(char(0xF0 | (c >> 18)));
      out.push_back(char(0x80 | ((c >> 12) & 0x3F)));
      out.push_back(char(0x80 | ((c >> 6) & 0x3F)));
      out.push_back(char(0x80 | (c & 0x3F)));
    }
  }
  return out;
}

std::wstring Widen(const char* text, int count = -1) {
  std::wstring out;
  if (!text) return out;
  const auto* p = reinterpret_cast<const unsigned char*>(text);
  const size_t n = count < 0 ? std::strlen(text) : size_t(count);
  for (size_t i = 0; i < n;) {
    uint32_t c = p[i];
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    c &= extra == 3 ? 0x07 : extra == 2 ? 0x0F : extra == 1 ? 0x1F : 0x7F;
    ++i;
    for (int k = 0; k < extra && i < n; ++k, ++i) c = (c << 6) | (p[i] & 0x3F);
    out.push_back(wchar_t(c));
  }
  return out;
}

thread_local DWORD g_last_error = 0;

}  // namespace

HANDLE CreateEventW(LPSECURITY_ATTRIBUTES, BOOL manual_reset, BOOL initial_state, LPCWSTR) {
  auto* event = new Event();
  event->kind = Kind::kEvent;
  event->manual_reset = manual_reset != 0;
  event->signaled = initial_state != 0;
  return event;
}

HANDLE CreateEventA(LPSECURITY_ATTRIBUTES security, BOOL manual_reset, BOOL initial_state, LPCSTR) {
  return CreateEventW(security, manual_reset, initial_state, nullptr);
}

BOOL SetEvent(HANDLE handle) {
  auto* event = static_cast<Event*>(handle);
  if (!event || event->kind != Kind::kEvent) return FALSE;
  {
    std::lock_guard lock(event->mutex);
    event->signaled = true;
  }
  if (event->manual_reset) event->cv.notify_all();
  else event->cv.notify_one();
  return TRUE;
}

BOOL ResetEvent(HANDLE handle) {
  auto* event = static_cast<Event*>(handle);
  if (!event || event->kind != Kind::kEvent) return FALSE;
  std::lock_guard lock(event->mutex);
  event->signaled = false;
  return TRUE;
}

DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds) {
  auto* event = static_cast<Event*>(handle);
  if (!event || handle == INVALID_HANDLE_VALUE || event->kind != Kind::kEvent) return WAIT_FAILED;
  std::unique_lock lock(event->mutex);
  auto ready = [event] { return event->signaled; };
  if (milliseconds == INFINITE) {
    event->cv.wait(lock, ready);
  } else if (!event->cv.wait_for(lock, std::chrono::milliseconds(milliseconds), ready)) {
    return WAIT_TIMEOUT;
  }
  if (!event->manual_reset) event->signaled = false;
  return WAIT_OBJECT_0;
}

DWORD WaitForSingleObjectEx(HANDLE handle, DWORD milliseconds, BOOL) {
  return WaitForSingleObject(handle, milliseconds);
}

BOOL CloseHandle(HANDLE handle) {
  if (!handle || handle == INVALID_HANDLE_VALUE) return FALSE;
  auto* base = static_cast<HandleBase*>(handle);
  if (base->kind == Kind::kEvent) {
    delete static_cast<Event*>(handle);
    return TRUE;
  }
  if (base->kind == Kind::kFile) {
    auto* file = static_cast<File*>(handle);
    if (file->fd >= 0) close(file->fd);
    delete file;
    return TRUE;
  }
  return FALSE;
}

void Sleep(DWORD milliseconds) {
  std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

DWORD SleepEx(DWORD milliseconds, BOOL) {
  Sleep(milliseconds);
  return 0;
}

// Pseudo handles, as on Windows; only accepted by the thread functions below.
HANDLE GetCurrentThread() { return reinterpret_cast<HANDLE>(intptr_t(-2)); }
HANDLE GetCurrentProcess() { return reinterpret_cast<HANDLE>(intptr_t(-1)); }
DWORD GetCurrentThreadId() { return DWORD(syscall(SYS_gettid)); }
DWORD GetCurrentProcessId() { return DWORD(getpid()); }

// Thread priorities are left to the scheduler on Linux.
BOOL SetThreadPriority(HANDLE, int) { return TRUE; }

HRESULT SetThreadDescription(HANDLE thread, PCWSTR description) {
  if (thread != GetCurrentThread() || !description) return S_OK;
  std::string name = Narrow(description);
  if (name.size() > 15) name.resize(15);
  pthread_setname_np(pthread_self(), name.c_str());
  return S_OK;
}

BOOL QueryPerformanceCounter(LARGE_INTEGER* count) {
  count->QuadPart = std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count();
  return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency) {
  frequency->QuadPart = 1000000000;
  return TRUE;
}

DWORD GetLastError() { return g_last_error; }
void OutputDebugStringA(LPCSTR) {}
void OutputDebugStringW(LPCWSTR) {}

// No Windows modules or embedded resources on Linux.
HMODULE GetModuleHandleW(LPCWSTR) { return nullptr; }
HMODULE GetModuleHandleA(LPCSTR) { return nullptr; }
HMODULE LoadLibraryW(LPCWSTR) { return nullptr; }
HMODULE LoadLibraryA(LPCSTR) { return nullptr; }
BOOL FreeLibrary(HMODULE) { return TRUE; }
FARPROC GetProcAddress(HMODULE, LPCSTR) { return nullptr; }
HRSRC FindResourceW(HMODULE, LPCWSTR, LPCWSTR) { return nullptr; }
HGLOBAL LoadResource(HMODULE, HRSRC) { return nullptr; }
LPVOID LockResource(HGLOBAL) { return nullptr; }
DWORD SizeofResource(HMODULE, HRSRC) { return 0; }

DWORD GetModuleFileNameW(HMODULE module, LPWSTR buffer, DWORD size) {
  if (module || !buffer || !size) return 0;
  char path[4096];
  const ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
  if (n <= 0) return 0;
  path[n] = 0;
  const std::wstring wide = Widen(path);
  const DWORD copy = DWORD(std::min<size_t>(wide.size(), size - 1));
  std::wmemcpy(buffer, wide.data(), copy);
  buffer[copy] = 0;
  return copy;
}

// Callers treat 0 as "cannot query" and keep their conservative path.
SIZE_T VirtualQuery(LPCVOID, PMEMORY_BASIC_INFORMATION, SIZE_T) { return 0; }

// No high-resolution waitable timers: callers fall back to sleeping.
HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD) { return nullptr; }
BOOL SetWaitableTimerEx(HANDLE, const LARGE_INTEGER*, LONG, void*, LPVOID, void*, ULONG) {
  return FALSE;
}

DWORD GetEnvironmentVariableW(LPCWSTR name, LPWSTR buffer, DWORD size) {
  const char* value = std::getenv(Narrow(name).c_str());
  if (!value) {
    g_last_error = ERROR_FILE_NOT_FOUND;
    return 0;
  }
  const std::wstring wide = Widen(value);
  if (!buffer || size <= wide.size()) return DWORD(wide.size() + 1);
  std::wmemcpy(buffer, wide.data(), wide.size());
  buffer[wide.size()] = 0;
  return DWORD(wide.size());
}

DWORD SearchPathW(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR*) { return 0; }

int WideCharToMultiByte(UINT, DWORD, LPCWSTR wide, int wide_count, LPSTR out, int out_size, LPCSTR,
                        LPBOOL) {
  std::string text = Narrow(wide, wide_count);
  if (wide_count < 0) text.push_back('\0');
  if (!out || out_size == 0) return int(text.size());
  if (int(text.size()) > out_size) return 0;
  std::memcpy(out, text.data(), text.size());
  return int(text.size());
}

int MultiByteToWideChar(UINT, DWORD, LPCSTR text, int text_count, LPWSTR out, int out_size) {
  std::wstring wide = Widen(text, text_count);
  if (text_count < 0) wide.push_back(L'\0');
  if (!out || out_size == 0) return int(wide.size());
  if (int(wide.size()) > out_size) return 0;
  std::wmemcpy(out, wide.data(), wide.size());
  return int(wide.size());
}

FILE* _wfopen(const wchar_t* path, const wchar_t* mode) {
  return std::fopen(Narrow(path).c_str(), Narrow(mode).c_str());
}

BOOL MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD) {
  return std::rename(Narrow(from).c_str(), Narrow(to).c_str()) == 0 ? TRUE : FALSE;
}

HANDLE CreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                   DWORD creation, DWORD flags, HANDLE template_file) {
  return CreateFileW(Narrow(path).c_str(), access, share, security, creation, flags, template_file);
}

HANDLE CreateFileW(const char* path, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD creation,
                   DWORD, HANDLE) {
  int flags = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
  if (creation == CREATE_ALWAYS) flags |= O_CREAT | O_TRUNC;
  if (creation == OPEN_ALWAYS) flags |= O_CREAT;
  const int fd = open(path, flags | O_CLOEXEC, 0644);
  if (fd < 0) {
    g_last_error = ERROR_FILE_NOT_FOUND;
    return INVALID_HANDLE_VALUE;
  }
  auto* file = new File();
  file->kind = Kind::kFile;
  file->fd = fd;
  return file;
}

BOOL ReadFile(HANDLE handle, LPVOID buffer, DWORD to_read, LPDWORD read_bytes, LPOVERLAPPED) {
  auto* file = static_cast<File*>(handle);
  if (!file || handle == INVALID_HANDLE_VALUE || file->kind != Kind::kFile) return FALSE;
  const ssize_t n = read(file->fd, buffer, to_read);
  if (read_bytes) *read_bytes = n > 0 ? DWORD(n) : 0;
  return n >= 0 ? TRUE : FALSE;
}

BOOL WriteFile(HANDLE handle, LPCVOID buffer, DWORD to_write, LPDWORD written, LPOVERLAPPED) {
  auto* file = static_cast<File*>(handle);
  if (!file || handle == INVALID_HANDLE_VALUE || file->kind != Kind::kFile) return FALSE;
  const ssize_t n = write(file->fd, buffer, to_write);
  if (written) *written = n > 0 ? DWORD(n) : 0;
  return n >= 0 ? TRUE : FALSE;
}

BOOL GetFileSizeEx(HANDLE handle, LARGE_INTEGER* size) {
  auto* file = static_cast<File*>(handle);
  if (!file || handle == INVALID_HANDLE_VALUE || file->kind != Kind::kFile) return FALSE;
  struct stat st {};
  if (fstat(file->fd, &st) != 0) return FALSE;
  size->QuadPart = st.st_size;
  return TRUE;
}

FILE* _wfopen(const char* path, const wchar_t* mode) {
  return std::fopen(path, Narrow(mode).c_str());
}

BOOL MoveFileExW(const char* from, const char* to, DWORD) {
  return std::rename(from, to) == 0 ? TRUE : FALSE;
}

BOOL ReadProcessMemory(HANDLE process, LPCVOID address, LPVOID buffer, SIZE_T size, SIZE_T* read) {
  if (read) *read = 0;
  if (process != GetCurrentProcess()) return FALSE;
  iovec local{buffer, size};
  iovec remote{const_cast<void*>(address), size};
  const ssize_t n = process_vm_readv(getpid(), &local, 1, &remote, 1, 0);
  if (n < 0) return FALSE;
  if (read) *read = SIZE_T(n);
  return SIZE_T(n) == size ? TRUE : FALSE;
}

BOOL WriteProcessMemory(HANDLE process, LPVOID address, LPCVOID buffer, SIZE_T size,
                        SIZE_T* written) {
  if (written) *written = 0;
  if (process != GetCurrentProcess()) return FALSE;
  iovec local{const_cast<void*>(buffer), size};
  iovec remote{address, size};
  const ssize_t n = process_vm_writev(getpid(), &local, 1, &remote, 1, 0);
  if (n < 0) return FALSE;
  if (written) *written = SIZE_T(n);
  return SIZE_T(n) == size ? TRUE : FALSE;
}

#endif  // !_WIN32
