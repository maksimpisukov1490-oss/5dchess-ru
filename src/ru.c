// 5D Chess Russian localization runtime patcher (Linux native build 1.1.0f-11-16)
// Loaded via LD_PRELOAD. Patches the running game in memory; does not touch the binary.
#include "ru_data.h"

typedef unsigned char u8;
typedef unsigned int u32;
typedef signed int i32;
typedef unsigned long u64;

static inline long syscall1(long n, long a){
    long r; __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a):"rcx","r11","memory"); return r;
}
static inline long syscall3(long n, long a, long b, long c){
    long r; __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a),"S"(b),"d"(c):"rcx","r11","memory"); return r;
}
static inline long syscall4(long n, long a, long b, long c, long d){
    long r; register long r10 __asm__("r10") = d;
    __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a),"S"(b),"d"(c),"r"(r10):"rcx","r11","memory"); return r;
}
static inline long syscall6(long n, long a, long b, long c, long d, long e, long f){
    long r; register long r10 __asm__("r10") = d; register long r8 __asm__("r8") = e; register long r9 __asm__("r9") = f;
    __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a),"S"(b),"d"(c),"r"(r10),"r"(r8),"r"(r9):"rcx","r11","memory"); return r;
}
#define SYS_read 0
#define SYS_close 3
#define SYS_mmap 9
#define SYS_mprotect 10
#define SYS_openat 257
#define AT_FDCWD -100

extern void *malloc(unsigned long);

typedef void (*orig_font_fn)(void* out, void* font, int size, const char* charset, const int* extra, int extra_count);
static orig_font_fn g_orig_font = 0;

// Wraps make_font_atlas_data: packs Cyrillic glyphs and rebuilds the glyph table
// so that CP1251 bytes (0x80..0xFF) can be rendered by the game's byte-based text code.
void ru_make_font_atlas(void* out, void* font, int size, const char* charset, const int* extra, int extra_count){
    g_orig_font(out, font, size, charset, (const int*)ru_extra_cp, ru_extra_count);
    u8* o = (u8*)out;
    int old_first = *(int*)(o+0);
    int old_count = *(int*)(o+4);
    u8* old_ptr = *(u8**)(o+8);
    int ex_count = *(int*)(o+0x10);
    u8* ex_ptr = *(u8**)(o+0x18);
    u8* nt = (u8*)malloc(256UL*28UL);
    if(!nt) return;
    for(int i=0;i<256*28;i++) nt[i]=0;
    // ASCII glyphs -> slots for signed bytes 0..127 (index byte+128)
    if(old_first == 0x20 && old_count == 95 && old_ptr){
        for(int i=0;i<95;i++){
            const u8* src = old_ptr + i*28;
            int byte = 0x20 + i;
            u8* dst = nt + (byte+128)*28;
            for(int j=0;j<28;j++) dst[j]=src[j];
        }
    }
    // Cyrillic glyphs from extra codepoints -> CP1251 byte slots
    if(ex_ptr && ex_count > 0){
        for(int i=0;i<ex_count;i++){
            u8* rec = ex_ptr + i*32;
            u32 cp = *(u32*)(rec+0x1c);
            int byte = -1;
            if(cp >= 0x0410 && cp <= 0x044f) byte = 0xC0 + (int)(cp - 0x0410);
            else if(cp == 0x0401) byte = 0xA8;
            else if(cp == 0x0451) byte = 0xB8;
            if(byte >= 0){
                int idx = (int)(signed char)byte + 128;
                u8* dst = nt + idx*28;
                for(int j=0;j<28;j++) dst[j]=rec[j];
            }
        }
    }
    *(int*)(o+0) = -128;
    *(int*)(o+4) = 256;
    *(u8**)(o+8) = nt;
}

static u64 find_base(void){
    static u8 aux[2048];
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)"/proc/self/auxv", 0, 0);
    if(fd < 0) return 0;
    long n = syscall3(SYS_read, fd, (long)aux, sizeof(aux));
    syscall1(SYS_close, fd);
    if(n <= 0) return 0;
    u64 phdr = 0;
    for(long i=0;i+16<=n;i+=16){
        u64 t = *(u64*)(aux+i);
        u64 v = *(u64*)(aux+i+8);
        if(t == 3){ phdr = v; break; }
        if(t == 0) break;
    }
    if(!phdr) return 0;
    u64 base = phdr - 0x40;
    if(*(u32*)base == 0x464c457f) return base;
    u64 p = phdr & ~0xfffUL;
    for(int i=0;i<64;i++){
        if(*(u32*)p == 0x464c457f) return p;
        p -= 0x1000;
    }
    return 0;
}

static int exe_is_game(void){
    char buf[512];
    long n = syscall3(89 /*readlink*/, (long)"/proc/self/exe", (long)buf, sizeof(buf)-1);
    if(n <= 0) return 0;
    buf[n] = 0;
    static const char needle[] = "5dchesswithmultiversetimetravel";
    const long m = (long)sizeof(needle)-1;
    if(n < m) return 0;
    for(long i=0; i+m<=n; i++){
        int ok=1;
        for(long j=0;j<m;j++) if(buf[i+j]!=needle[j]){ok=0;break;}
        if(ok) return 1;
    }
    return 0;
}

__attribute__((constructor)) static void ru_init(void){
    if(!exe_is_game()) return;
    u64 base = find_base();
    if(!base) return;
    // Only patch the exact game build this translation was made for.
    {
        static const u8 sig1[] = {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec};
        const u8* p = (const u8*)(base + 0x28ca0UL);
        for(int i=0;i<16;i++) if(p[i] != sig1[i]) return;
        const u8* q = (const u8*)(base + 0x9e784UL);
        if(!(q[0]==0x4c && q[1]==0x8d && q[2]==0x15)) return;
        if(*(u8*)(base + 0xa05c7UL) != 0xe8) return;
    }

    // Mapping for translated strings and the trampoline, within +-2GB of the binary.
    long sz = 0x100000;
    u8* near = 0;
    for(int i=0;i<24;i++){
        u64 hint = base + 0x2000000UL + (u64)i * 0x200000UL;
        long r = syscall6(SYS_mmap, (long)hint, sz, 7, 0x22 | 0x100000, -1, 0);
        if(r > 0 && (u64)r == hint){ near = (u8*)r; break; }
    }
    if(!near) return;

    u8* strbase = near + 0x1000;
    for(unsigned long i=0;i<sizeof(ru_blob);i++) strbase[i] = ru_blob[i];

    if(syscall3(SYS_mprotect, (long)(base+0x4000), 0xe1000, 7) != 0) return;

    // Patch RIP-relative string references.
    for(int i=0;i<ru_xref_count;i++){
        u32 disp_off = ru_xref_patches[i].off;
        u32 sidx = ru_xref_patches[i].str;
        u64 newptr = (u64)(strbase + ru_str_off[sidx]);
        i32 disp = (i32)(newptr - (base + (u64)disp_off + 4));
        *(i32*)(base + disp_off) = disp;
    }
    // Patch pointer tables in .data.rel.ro / .data.
    syscall3(SYS_mprotect, (long)(base+0x116000), 0x9000, 3);
    for(int i=0;i<ru_data_count;i++){
        u32 vaddr = ru_data_patches[i].off;
        u32 sidx = ru_data_patches[i].str;
        u64 newptr = (u64)(strbase + ru_str_off[sidx]);
        *(u64*)(base + vaddr) = newptr;
    }

    // Redirect make_font_atlas_data calls through the near trampoline.
    g_orig_font = (orig_font_fn)(void*)(base + 0x28ca0);
    u64 wrapper = (u64)(void*)&ru_make_font_atlas;
    u8* stub = near;
    stub[0]=0x48; stub[1]=0xb8;
    for(int i=0;i<8;i++) stub[2+i] = (u8)((wrapper >> (8*i)) & 0xff);
    stub[10]=0xff; stub[11]=0xe0;
    for(int i=0;i<ru_call_count;i++){
        u32 cs = ru_call_sites[i];
        if(*(u8*)(base+cs) != 0xe8) continue;
        i32 disp = (i32)((u64)near - (base + (u64)cs + 5));
        *(i32*)(base + cs + 1) = disp;
    }
}
