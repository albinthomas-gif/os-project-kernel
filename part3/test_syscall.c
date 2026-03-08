#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>

#define START_ELEVATOR 548
#define ISSUE_REQUEST 549
#define STOP_ELEVATOR 550

int main(void) {
    long start_result = syscall(START_ELEVATOR);
    long request_result = syscall(ISSUE_REQUEST, 1, 3, 0);
    long stop_result = syscall(STOP_ELEVATOR);

    printf("start_elevator returned: %ld\n", start_result);
    printf("issue_request returned: %ld\n", request_result);
    printf("stop_elevator returned: %ld\n", stop_result);

    return 0;
}