/* mem_mapping_gate() must leave the guest with what mem_mapping_enable() and
   mem_mapping_disable() would: random changes to overlapping mappings, one of
   them switched through the gate, and after each the mapping that answers at
   every page is the last enabled one in the list that covers it.

   Authors: Andreas Zdziarstek (https://github.com/gmcn42) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Include the implementation so the test sees the mapping tables. */
#include "../../src/mem/mem.c"

/* Definitions for what mem.c uses from the CPU, platform and machine code.
   Those paths are not run here. */
__thread int is_cpu_thread;
cpu_state_t  cpu_state;
cpu_events_t cpu_events;
uint32_t     abrt_error;
uint32_t     addr64;
uint32_t     addr64a[8];
uint8_t      ccr1;
int          cpl_override;
int          cpl_override_wp_exempt;
int          cpu_16bitbus;
int          cpu_cyrix_alignment;
uint32_t     cpu_features;
int          cpu_mem_prefetch_cycles;
int          cpu_pc98_hooks;
int          cpu_prefetch_cycles;
int          cpu_rom_prefetch_cycles;
int          cpu_use_exec;
uint32_t     cr2;
uint32_t     cr3;
uint32_t     cr4;
int          is286;
int          is386ex;
int          is486;
int          is6117;
int          is_cxsmm;
int          is_pcjr;
int          isibm486;
uint32_t     mem_size;
uintptr_t    mmut_hit_r;
uintptr_t    mmut_hit_r2;
uint32_t     mmut_hit_r2_page;
uint32_t     mmut_hit_r_page;
uintptr_t    mmut_hit_w;
uint32_t     mmut_hit_w_page;
uint32_t     old_rammask;
int          read_type;
int          timing_misaligned;
int          unmask_a20_in_smm;

const uint32_t *
agpgart_cpu_entry(const mem_mapping_t *map, uint32_t addr, _Atomic uint32_t **gen, uint32_t *val, uint32_t *ra)
{
    (void) map; (void) addr; (void) gen; (void) val; (void) ra;
    return NULL;
}
int agpgart_is_aperture(const mem_mapping_t *map) { (void) map; return 0; }
void cpu_car_reset(void) { }
void mem_debug_check_addr(uint32_t addr, int write) { (void) addr; (void) write; }
void pcjr_waitstates(void *priv) { (void) priv; }
void pclog(const char *fmt, ...) { (void) fmt; }
void
fatal(const char *fmt, ...)
{
    fprintf(stderr, "fatal: %s\n", fmt);
    exit(1);
}
void *
plat_mmap(size_t size, uint8_t executable, uint8_t *large)
{
    (void) executable;
    if (large)
        *large = 0;
    return calloc(1, size);
}
void plat_munmap(void *ptr, size_t size) { (void) size; free(ptr); }
int cpu_pc98_prefetch_cycles_impl(uint32_t addr) { (void) addr; return 0; }
mutex_t *thread_create_mutex(void) { return NULL; }
int thread_wait_mutex(mutex_t *mutex) { (void) mutex; return 1; }
int thread_release_mutex(mutex_t *mutex) { (void) mutex; return 1; }

#define MAPS  5
#define GATED 2 /* Neither first nor last in the list */
#define PAGES 64
#define STEPS 200000

static mem_mapping_t maps[MAPS];
static int           written;

/* Each mapping answers with its number; a disabled one as an address nothing decodes. */
static uint8_t
map_read(uint32_t addr, void *priv)
{
    const mem_mapping_t *map = (const mem_mapping_t *) priv;

    (void) addr;
    return map->enable ? (uint8_t) (map - maps) : 0xff;
}

static void
map_write(uint32_t addr, uint8_t val, void *priv)
{
    const mem_mapping_t *map = (const mem_mapping_t *) priv;

    (void) addr;
    (void) val;
    if (map->enable)
        written = (int) (map - maps);
}

static uint32_t
rnd(uint32_t n)
{
    static uint32_t x = 1;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x % n;
}

static int
expected(uint32_t addr)
{
    int ret = 0xff;

    for (int i = 0; i < MAPS; i++) {
        if (maps[i].enable && (addr >= maps[i].base) && (addr < (maps[i].base + maps[i].size)))
            ret = i;
    }
    return ret;
}

static int
read_at(mem_mapping_t *const *table, uint32_t page)
{
    const mem_mapping_t *map = table[page];

    return map ? map->read_b(page << MEM_GRANULARITY_BITS, map->priv) : 0xff;
}

static int
write_at(mem_mapping_t *const *table, uint32_t page)
{
    const mem_mapping_t *map = table[page];

    written = 0xff;
    if (map)
        map->write_b(page << MEM_GRANULARITY_BITS, 0, map->priv);
    return written;
}

int
main(void)
{
    int skipped = 0;

    is_cpu_thread = 1;
    memset(readlookup, 0xff, sizeof(readlookup));
    memset(writelookup, 0xff, sizeof(writelookup));
    for (int i = 0; i < MAPS; i++)
        mem_mapping_add(&maps[i], (uint32_t) i << 15, 0x8000, map_read, NULL, NULL, map_write, NULL, NULL,
                        NULL, MEM_MAPPING_EXTERNAL, &maps[i]);

    for (int step = 0; step < STEPS; step++) {
        mem_mapping_t *map = &maps[rnd(MAPS)];
        const uint32_t op  = rnd(8);

        if (op < 4) {
            const uint32_t gen = mem_mapping_gen;

            mem_mapping_gate(&maps[GATED], !maps[GATED].enable);
            skipped += (mem_mapping_gen == gen);
        } else if (op == 4)
            mem_mapping_enable(map);
        else if (op < 7)
            mem_mapping_disable(map);
        else
            mem_mapping_set_addr(map, rnd(PAGES - 16) << MEM_GRANULARITY_BITS, (1 + rnd(16)) << MEM_GRANULARITY_BITS);

        for (uint32_t page = 0; page < PAGES; page++) {
            const int want = expected(page << MEM_GRANULARITY_BITS);

            if ((read_at(read_mapping, page) != want) || (read_at(read_mapping_bus, page) != want) ||
                (write_at(write_mapping, page) != want) || (write_at(write_mapping_bus, page) != want)) {
                fprintf(stderr, "FAIL step %d op %u page %02x: want %02x\n", step, op, page, want);
                return 1;
            }
        }
    }

    /* The gate must also have done its job. */
    if (skipped < (STEPS / 20)) {
        fprintf(stderr, "FAIL only %d gate changes left the tables alone\n", skipped);
        return 1;
    }
    printf("PASS %d steps, %d gate changes without a recalculation\n", STEPS, skipped);
    return 0;
}
