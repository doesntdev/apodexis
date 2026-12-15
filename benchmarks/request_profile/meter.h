/* Diagnostic image only. No observer state in the shipped runtime. */
#include <stdint.h>
#include <time.h>
#include <stdlib.h>
#include <stdio.h>
#ifndef METER
#define METER 0
#endif
#define METERS 4096
struct Counter { uint64_t calls, cpu, bytes, allocations, blocks, backing; };
struct Call { unsigned which; uint64_t start, children; };
static struct Counter counters[METERS];
static struct Call frames[METERS];
static unsigned level;
static uint64_t cpu(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t)) _Exit(97);
    return (uint64_t)t.tv_sec*1000000000 + t.tv_nsec;
}
void meter_enter(unsigned which) {
    if (which>=METERS || level>=METERS) _Exit(98);
    ++counters[which].calls;
    frames[level++]=(struct Call){which, METER==2?cpu():0, 0};
}
void meter_leave(void) {
    if (!level) _Exit(99);
    struct Call f=frames[--level];
    if (METER==2) {
        uint64_t dt=cpu()-f.start;
        if (dt<f.children) _Exit(98);
        counters[f.which].cpu+=dt-f.children;
        if(level) frames[level-1].children+=dt;
    }
}
static void meter_alloc(size_t bytes, size_t backing) {
    if (!METER || !level) return;
    struct Counter *c=counters+frames[level-1].which;
    if(backing) { c->backing+=backing; c->blocks++; }
    else { c->bytes+=bytes; c->allocations++; }
}
