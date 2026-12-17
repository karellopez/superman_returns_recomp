// Linux: a fast rex::memory::QueryProtect.
//
// The runtime calls rex::memory::QueryProtect from its access-violation handler on every write-watch fault (the
// renderer protects guest pages to notice CPU writes into textures and buffers). Its Linux version reads and parses
// the whole /proc/self/maps on each call. The game has thousands of mappings, so every fault costs milliseconds, and
// a video frame that the CPU writes into a watched texture faults once per page: the title screen's attract video
// ran at about 1.4 pictures a second.
//
// Linux 6.11 and newer answer the same question for one address with the PROCMAP_QUERY ioctl on /proc/self/maps.
// This definition in the executable replaces the runtime's for the whole process: the runtime calls QueryProtect
// through its GOT and the executable exports the symbol (CMakeLists.txt). The results are the same as the runtime's:
// false when no mapping holds the address; otherwise length = end of the mapping - address and the access from the
// mapping's r/w/x bits. Older kernels (or SR_QUERY_PROTECT_PROCMAP=0) use the runtime's own version.
//
// It runs inside the SIGSEGV handler: everything it needs is set up before main(), and a call only does ioctl().
#include <rex/memory/utils.h>

#include <dlfcn.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdlib>

#ifndef PROCMAP_QUERY
struct procmap_query {
  __u64 size;
  __u64 query_flags;
  __u64 query_addr;
  __u64 vma_start;
  __u64 vma_end;
  __u64 vma_flags;
  __u64 vma_page_size;
  __u64 vma_offset;
  __u64 inode;
  __u32 dev_major;
  __u32 dev_minor;
  __u32 vma_name_size;
  __u32 build_id_size;
  __u64 vma_name_addr;
  __u64 build_id_addr;
};
#define PROCMAP_QUERY _IOWR('f', 17, struct procmap_query)
#endif

namespace {

using QueryProtectFn = bool (*)(void*, size_t&, rex::memory::PageAccess&);
constexpr char kQueryProtectSymbol[] = "_ZN3rex6memory12QueryProtectEPvRmRNS0_10PageAccessE";
constexpr uint64_t kReadable = 0x01, kWritable = 0x02, kExecutable = 0x04;

bool ProcmapWanted() {
  const char* value = std::getenv("SR_QUERY_PROTECT_PROCMAP");
  return !(value && value[0] == '0');
}

// Set up once before main(); until then (and on kernels without PROCMAP_QUERY) calls go to the runtime's version.
std::atomic<QueryProtectFn> runtime_query_protect{nullptr};
std::atomic<int> maps_fd{-1};
struct Setup {
  Setup() {
    runtime_query_protect.store(reinterpret_cast<QueryProtectFn>(dlsym(RTLD_NEXT, kQueryProtectSymbol)));
    if (ProcmapWanted()) maps_fd.store(open("/proc/self/maps", O_RDONLY | O_CLOEXEC));
  }
} setup;

bool RuntimeQueryProtect(void* base_address, size_t& length, rex::memory::PageAccess& access_out) {
  length = 0;
  access_out = rex::memory::PageAccess::kNoAccess;
  QueryProtectFn fn = runtime_query_protect.load(std::memory_order_relaxed);
  if (!fn) fn = reinterpret_cast<QueryProtectFn>(dlsym(RTLD_NEXT, kQueryProtectSymbol));
  return fn && fn(base_address, length, access_out);
}

}  // namespace

namespace rex::memory {

bool QueryProtect(void* base_address, size_t& length, PageAccess& access_out) {
  const int fd = maps_fd.load(std::memory_order_relaxed);
  if (fd < 0) return RuntimeQueryProtect(base_address, length, access_out);
  const int saved_errno = errno;
  procmap_query query{};
  query.size = sizeof(query);
  query.query_addr = reinterpret_cast<uintptr_t>(base_address);
  if (ioctl(fd, PROCMAP_QUERY, &query) != 0) {
    const int error = errno;
    errno = saved_errno;
    if (error == ENOENT) {  // No mapping holds the address.
      length = 0;
      access_out = PageAccess::kNoAccess;
      return false;
    }
    // Kernel without PROCMAP_QUERY (ENOTTY/EINVAL) or another failure: the runtime's version.
    if (error == ENOTTY || error == EINVAL || error == EOPNOTSUPP) maps_fd.store(-1, std::memory_order_relaxed);
    return RuntimeQueryProtect(base_address, length, access_out);
  }
  errno = saved_errno;
  length = static_cast<size_t>(query.vma_end - query.query_addr);
  const bool read = query.vma_flags & kReadable, write = query.vma_flags & kWritable,
             execute = query.vma_flags & kExecutable;
  if (!read && !write && !execute) access_out = PageAccess::kNoAccess;
  else if (execute) access_out = write ? PageAccess::kExecuteReadWrite : PageAccess::kExecuteReadOnly;
  else access_out = write ? PageAccess::kReadWrite : PageAccess::kReadOnly;
  return true;
}

}  // namespace rex::memory
