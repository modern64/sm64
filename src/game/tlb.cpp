// TLB support for Goddard (the Mario head on the title screen).
//
// load_dynlist() in decomp/src/goddard/renderer.c DMAs its dynlist data into
// a heap buffer and maps it at virtual address 0x04000000 with osMapTLB, then
// walks it through 0x04xxxxxx pointers.
//
// Recompiled code turns a virtual address into rdram + (addr - 0x80000000),
// computed in 64 bits, so 0x04000000 lands 0x84000000 bytes into the 4 GiB
// rdram reservation. When a page is mapped, make that spot accessible and copy
// the physical page into it. The dynlist data is only read while mapped, so a
// copy behaves the same as a real mapping.

#include <cstdint>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#   define WIN32_LEAN_AND_MEAN
#   include <Windows.h>
#else
#   include <sys/mman.h>
#   include <unistd.h>
#endif

#include "recomp.h"

namespace {
    constexpr uint32_t kseg0_base = 0x80000000u;
    constexpr uint32_t rdram_size = 8 * 1024 * 1024;
    // An odd/even entry set to this means "no page".
    constexpr uint32_t invalid_paddr = 0xFFFFFFFFu;

    bool make_accessible(uint8_t* ptr, size_t size) {
#ifdef _WIN32
        DWORD old_protect;
        return VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE) != nullptr &&
               VirtualProtect(ptr, size, PAGE_READWRITE, &old_protect) != 0;
#else
        static const uintptr_t host_page = uintptr_t(sysconf(_SC_PAGESIZE));
        uintptr_t start = uintptr_t(ptr) & ~(host_page - 1);
        uintptr_t end = (uintptr_t(ptr) + size + host_page - 1) & ~(host_page - 1);
        return mprotect(reinterpret_cast<void*>(start), end - start, PROT_READ | PROT_WRITE) == 0;
#endif
    }

    void map_page(uint8_t* rdram, uint32_t vaddr, uint32_t paddr, uint32_t page_size) {
        if (paddr == invalid_paddr || paddr >= rdram_size || paddr + page_size > rdram_size) {
            return;
        }
        // Same arithmetic the recompiled memory accesses use (MEM_W in recomp.h).
        uint8_t* dst = rdram + (uint64_t(int64_t(int32_t(vaddr))) - 0xFFFFFFFF80000000ull);
        uint8_t* src = rdram + paddr;
        if (!make_accessible(dst, page_size)) {
            fprintf(stderr, "osMapTLB: failed to make 0x%08X accessible\n", vaddr);
            return;
        }
        // Both ends are page aligned, so the word byteswapping in rdram is preserved.
        memcpy(dst, src, page_size);
    }
}

// void osMapTLB(s32 index, OSPageMask pm, void* vaddr, u32 evenpaddr, u32 oddpaddr, s32 asid)
extern "C" void osMapTLB_recomp(uint8_t* rdram, recomp_context* ctx) {
    uint32_t page_mask = uint32_t(ctx->r5);
    uint32_t vaddr = uint32_t(ctx->r6);
    uint32_t even_paddr = uint32_t(ctx->r7);
    uint32_t odd_paddr = uint32_t(MEM_W(0x10, ctx->r29));

    // Only user-segment (TLB-mapped) addresses go through the TLB. main.c also
    // calls osMapTLB(0, b, NULL, 0, 0, 0) with garbage, which this skips.
    if (vaddr == 0 || vaddr >= kseg0_base) {
        return;
    }

    // OS_PM_4K = 0x0000, OS_PM_16K = 0x6000, OS_PM_64K = 0x1E000, ...
    uint32_t page_size = (page_mask >> 1) + 0x1000;
    map_page(rdram, vaddr, even_paddr, page_size);
    map_page(rdram, vaddr + page_size, odd_paddr, page_size);
}
