#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <errno.h>
#include <string.h>

#define START_ELEVATOR 548
#define ISSUE_REQUEST 549
#define STOP_ELEVATOR 550

int main(void) {
    long a = syscall(START_ELEVATOR);
    printf("start_elevator returned: %ld, errno=%d (%s)\n", a, errno, strerror(errno));

    errno = 0;
    long b = syscall(ISSUE_REQUEST, 1, 3, 0);
    printf("issue_request returned: %ld, errno=%d (%s)\n", b, errno, strerror(errno));

    errno = 0;
    long c = syscall(STOP_ELEVATOR);
    printf("stop_elevator returned: %ld, errno=%d (%s)\n", c, errno, strerror(errno));

    return 0;
}