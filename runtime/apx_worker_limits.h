#ifndef APX_WORKER_LIMITS_H
#define APX_WORKER_LIMITS_H
#include <sys/resource.h>

/* Only infrastructure launching a budgeted job selects these limits. A
 * stricter shell/container policy always wins, including its soft limits. */
static int apx_lower_limit(int resource, rlim_t ceiling) {
    struct rlimit current;
    if (getrlimit(resource, &current)) return 0;
    if (current.rlim_cur > ceiling) current.rlim_cur = ceiling;
    if (current.rlim_max > ceiling) current.rlim_max = ceiling;
    return setrlimit(resource, &current) == 0;
}
static int apx_worker_limits(void) {
    return apx_lower_limit(RLIMIT_CPU, 30) &&
           apx_lower_limit(RLIMIT_AS, 512u*1024u*1024u) &&
           apx_lower_limit(RLIMIT_STACK, 8u*1024u*1024u) &&
           apx_lower_limit(RLIMIT_FSIZE, 32u*1024u*1024u);
}
#endif
