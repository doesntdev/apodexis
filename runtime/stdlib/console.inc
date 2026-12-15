/* File names are never supplied by APX code. Explicit launcher arguments
 * bind ordinary streams before installing the same kernel restrictions. */
static int console_active;
static int console_failed;
#ifdef APX_TCP_SERVER
/* Per-connection copies, never shared by siblings. Charge a whole write before
 * any bytes are sent, including writes spanning multiple conversion blocks. */
#include "assets.inc"
#include <poll.h>
static size_t tcp_in_left, tcp_out_left;
static int tcp_nonblocking;
static int tcp_wait(int fd, short events) {
    if (!tcp_nonblocking || errno!=EAGAIN) return 0;
    struct pollfd event={fd,events,0};
    int n;
    do n=poll(&event,1,-1); while (n<0 && errno==EINTR);
    return n>0 && (event.revents & (events|POLLHUP|POLLERR));
}
static int tcp_reserve_output(size_t n) {
    if (n > tcp_out_left) {
        console_failed = 1;
        return 0;
    }
    tcp_out_left -= n;
    return 1;
}
#endif
static int console_send(int fd, const void *data, size_t n) {
    const unsigned char *p = data;
    while (n) {
        ssize_t k = write(fd, p, n);
        if (k < 0 && errno == EINTR)
            continue;
#ifdef APX_TCP_SERVER
        if (k < 0 && tcp_wait(fd,POLLOUT)) continue;
#endif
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
    if (op == APX_OP_asset_read) {
#ifdef APX_TCP_SERVER
        return asset_read(a);
#else
        return host_error("capability_denied");
#endif
    }
    if (!console_active)
        return op == APX_OP_cli_read ? host_error("capability_denied") : apx_int(77);
    if (op == APX_OP_cli_read) {
        int64_t want = integer(a);
        if (want <= 0)
            return host_error("positive read count required");
        /* This is an upper bound on a single short read, not on stream size. */
        unsigned char buffer[65536];
        size_t n = (uint64_t)want > sizeof buffer ? sizeof buffer : (size_t)want;
#ifdef APX_TCP_SERVER
        if (!tcp_in_left) return host_error("input limit reached");
        if (n > tcp_in_left) n = tcp_in_left;
#endif
        ssize_t count;
        for (;;) {
            count = read(0, buffer, n);
            if (count < 0 && errno == EINTR) continue;
#ifdef APX_TCP_SERVER
            if (count < 0 && tcp_wait(0,POLLIN)) continue;
#endif
            break;
        }
        if (count < 0) {
            console_failed = 1;
            return host_error("input read failed");
        }
#ifdef APX_TCP_SERVER
        tcp_in_left -= (size_t)count;
#endif
        text_charge((size_t)count);
        return binary_ok(binary_bytes(buffer, (size_t)count));
    }
    if (op == APX_OP_cli_write) {
        /* Validate the full immutable array before emitting any prefix. */
        if (!binary_validate_bytes(a)) {
            console_failed = 1;
            return apx_int(65);
        }
#ifdef APX_TCP_SERVER
        if (!tcp_reserve_output(a->length)) return apx_int(74);
#endif
        if (a->integer == BYTE_VIEW) {
            if (a->scalar.split == a->length) return apx_int(console_send(1,a->text,a->length));
#ifdef APX_TCP_SERVER
            struct iovec spans[] = {{(void *)a->text,a->scalar.split},
                                    {(void *)a->members.suffix,a->length-a->scalar.split}};
            ssize_t n;
            do n=writev(1,spans,2); while (n<0 && (errno==EINTR || tcp_wait(1,POLLOUT)));
            if (n<=0) { console_failed=1; return apx_int(74); }
            size_t sent=(size_t)n;
            if (sent<a->scalar.split && console_send(1,a->text+sent,a->scalar.split-sent)) return apx_int(74);
            size_t skip=sent>a->scalar.split ? sent-a->scalar.split : 0;
            return apx_int(console_send(1,a->members.suffix+skip,a->length-a->scalar.split-skip));
#else
            if (console_send(1,a->text,a->scalar.split)) return apx_int(74);
            return apx_int(console_send(1,a->members.suffix,a->length-a->scalar.split));
#endif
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
#ifdef APX_TCP_SERVER
    if (op == APX_OP_cli_print && !tcp_reserve_output(a->length)) return apx_int(74);
#endif
    text_charge(a->length);
    return apx_int(console_send(op == APX_OP_cli_print ? 1 : 2, a->text, a->length));
}
