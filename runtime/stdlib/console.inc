/* File names are never supplied by APX code. Explicit launcher arguments
 * bind ordinary streams before installing the same kernel restrictions. */
static int console_active;
static int console_failed;
static int console_send(int fd, const void *data, size_t n) {
    const unsigned char *p = data;
    while (n) {
        ssize_t k = write(fd, p, n);
        if (k < 0 && errno == EINTR)
            continue;
        if (k <= 0) {
            console_failed = 1;
            return 74;
        }
        p += (size_t)k;
        n -= (size_t)k;
    }
    return 0;
}
static ApxValue *console_op(int op, ApxValue *a) {
    if (!console_active)
        return op == APX_OP_cli_read ? host_error("capability_denied") : apx_int(77);
    if (op == APX_OP_cli_read) {
        int64_t want = integer(a);
        if (want <= 0)
            return host_error("positive read count required");
        /* This is an upper bound on a single short read, not on stream size. */
        unsigned char buffer[65536];
        size_t n = (uint64_t)want > sizeof buffer ? sizeof buffer : (size_t)want;
        ssize_t count;
        do
            count = read(0, buffer, n);
        while (count < 0 && errno == EINTR);
        if (count < 0) {
            console_failed = 1;
            return host_error("input read failed");
        }
        text_charge((size_t)count);
        return binary_ok(binary_bytes(buffer, (size_t)count));
    }
    if (op == APX_OP_cli_write) {
        /* Validate the full immutable array before emitting any prefix. */
        if (!binary_validate_bytes(a)) {
            console_failed = 1;
            return apx_int(65);
        }
        unsigned char buffer[8192];
        for (size_t at = 0; at < a->length;) {
            size_t n = a->length - at;
            if (n > sizeof buffer) n = sizeof buffer;
            for (size_t i = 0; i < n; i++)
                buffer[i] = (unsigned char)apx_array_i64_at(a, (int64_t)(at + i));
            if (console_send(1, buffer, n)) return apx_int(74);
            at += n;
        }
        return apx_int(0);
    }
    require_kind(a, VSTR);
    text_charge(a->length);
    return apx_int(console_send(op == APX_OP_cli_print ? 1 : 2, a->text, a->length));
}
