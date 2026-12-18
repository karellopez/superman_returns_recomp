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
//
// The same file also answers rex::memory::AllocFixed's question with the ioctl. The runtime commits guest memory with
// AllocFixed: it maps the range with MAP_FIXED_NOREPLACE, and when the range is already mapped (EEXIST: the guest
// memory views always are) it reads /proc/self/maps line by line to check that existing mappings cover the whole
// range without a gap, then changes its protection. The game commits its physical memory 4 KB at a time (both views
// of each page): when the title loads the city that is thousands of /proc/self/maps reads in one frame, about 0.4 s
// of kernel time on the render thread. Here the same check is made with one PROCMAP_QUERY per mapping in the range;
// the mmap, the conditions and the protection change are the runtime's (disassembled from librexruntime.so 0.10.0).
// SR_ALLOC_FIXED_PROCMAP=0 = the runtime's own AllocFixed.
#include <rex/memory/utils.h>

#include <dlfcn.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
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

using AllocFixedFn = void* (*)(void*, size_t, rex::memory::AllocationType, rex::memory::PageAccess);
constexpr char kAllocFixedSymbol[] = "_ZN3rex6memory10AllocFixedEPvmNS0_14AllocationTypeENS0_10PageAccessE";
std::atomic<AllocFixedFn> runtime_alloc_fixed{nullptr};
std::atomic<bool> alloc_fixed_wanted{false};
struct AllocSetup {
  AllocSetup() {
    runtime_alloc_fixed.store(reinterpret_cast<AllocFixedFn>(dlsym(RTLD_NEXT, kAllocFixedSymbol)));
    const char* value = std::getenv("SR_ALLOC_FIXED_PROCMAP");
    alloc_fixed_wanted.store(!(value && value[0] == '0'));
  }
} alloc_setup;

void* RuntimeAllocFixed(void* base_address, size_t length, rex::memory::AllocationType type,
                        rex::memory::PageAccess access) {
  AllocFixedFn fn = runtime_alloc_fixed.load(std::memory_order_relaxed);
  if (!fn) fn = reinterpret_cast<AllocFixedFn>(dlsym(RTLD_NEXT, kAllocFixedSymbol));
  return fn ? fn(base_address, length, type, access) : nullptr;
}

// 1 = existing mappings cover [start, end) without a gap, 0 = they do not, -1 = the ioctl cannot answer.
int CoveredByMappings(int fd, uintptr_t start, uintptr_t end) {
  for (uintptr_t cursor = start; cursor < end;) {
    procmap_query query{};
    query.size = sizeof(query);
    query.query_addr = cursor;
    if (ioctl(fd, PROCMAP_QUERY, &query) != 0) return errno == ENOENT ? 0 : -1;
    if (query.vma_start > cursor || query.vma_end <= cursor) return 0;
    cursor = static_cast<uintptr_t>(query.vma_end);
  }
  return 1;
}

bool RuntimeQueryProtect(void* base_address, size_t& length, rex::memory::PageAccess& access_out) {
  length = 0;
  access_out = rex::memory::PageAccess::kNoAccess;
  QueryProtectFn fn = runtime_query_protect.load(std::memory_order_relaxed);
  if (!fn) fn = reinterpret_cast<QueryProtectFn>(dlsym(RTLD_NEXT, kQueryProtectSymbol));
  return fn && fn(base_address, length, access_out);
}

}  // namespace

namespace rex::memory {

void* AllocFixed(void* base_address, size_t length, AllocationType allocation_type, PageAccess access) {
  const int fd = maps_fd.load(std::memory_order_relaxed);
  // Only a fixed address with a plain access goes this way; everything else is the runtime's own call.
  int prot = -1;
  switch (access) {
    case PageAccess::kNoAccess: prot = PROT_NONE; break;
    case PageAccess::kReadOnly: prot = PROT_READ; break;
    case PageAccess::kReadWrite: prot = PROT_READ | PROT_WRITE; break;
    default: break;
  }
  if (fd < 0 || !alloc_fixed_wanted.load(std::memory_order_relaxed) || !base_address || prot < 0)
    return RuntimeAllocFixed(base_address, length, allocation_type, access);
  // As the runtime: a reserve maps without access, a commit with the requested access.
  const int map_prot = allocation_type == AllocationType::kReserve ? PROT_NONE : prot;
  void* result = mmap(base_address, length, map_prot, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  if (result != MAP_FAILED) return result;
  const int error = errno;
  const auto start = reinterpret_cast<uintptr_t>(base_address);
  if (!length || (uint32_t(allocation_type) & ~1u) != 2u || error != EEXIST || start + length < start) return nullptr;
  const int covered = CoveredByMappings(fd, start, start + length);
  if (covered < 0) {
    errno = error;
    return RuntimeAllocFixed(base_address, length, allocation_type, access);
  }
  if (!covered) return nullptr;
  return mprotect(base_address, length, prot) == 0 ? base_address : nullptr;
}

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
