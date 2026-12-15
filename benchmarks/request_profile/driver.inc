/* Execute one fixture from stdin, not a listening server. The only extra
 * diagnostic syscall is clock_gettime. Never attach this harness to traffic. */
int main(int argc, char **argv) {
    if (argc>2 || (argc==2 && !asset_load(argv[1]))) return 71;
    tcp_in_left=tcp_out_left=1048576;
    fuel_limit=10000000;
    uint64_t start=cpu();
    if (syscall(SYS_close_range, 3u, ~0u, 0) || !apx_worker_limits() || !sandbox()) return 71;
    uint64_t entry=cpu();
    int status=app_run(0,NULL);
    uint64_t end=cpu();
    if (status || level) return 70;
    fprintf(stderr,"%lu %lu %lu\n",entry-start,end-entry,fuel_used);
    for (unsigned i=0;i<METERS;i++) {
        struct Counter c=counters[i];
        if (c.calls) fprintf(stderr,"%u %lu %lu %lu %lu %lu %lu\n",i,c.calls,c.cpu,c.bytes,c.allocations,c.blocks,c.backing);
    }
    return 0;
}
