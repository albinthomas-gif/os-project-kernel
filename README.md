# OS Project: Kernel Programming

A Linux kernel programming project built in C, covering system call tracing, kernel modules, and a full elevator scheduling algorithm. Developed as a group project for COP4610 (Operating Systems) at Florida State University.

## Tech Stack

- **Language:** C
- **Environment:** Linux Kernel (custom compiled)
- **Tools:** kthread, kmalloc, mutex, /proc filesystem, strace

## Part 1 — System Call Tracing
Wrote C programs and used `strace` to trace and analyze system calls, comparing an empty program against one with explicit syscalls.

## Part 2 — Timer Kernel Module
Built a `/proc/timer` kernel module that displays the current time on first read and elapsed time on subsequent reads using `ktime_get_real_ts64()`.

## Part 3 — Elevator Kernel Module
Full elevator scheduling system as a loadable kernel module:
- Custom `start_elevator`, `issue_request`, and `stop_elevator` syscalls
- Kernel thread using `kthread_run()` with clean shutdown logic
- Passenger management via `list_head`, `kmalloc`, and `kfree`
- Mutex protection on all shared state to prevent race conditions
- SCAN scheduling algorithm — services floors in current direction before reversing

## How to Run

### Kernel System Calls
```bash
cd ~/syscall-test && make
sudo insmod syscheck.ko
./test-syscalls
sudo rmmod syscheck
```

### Elevator Module
```bash
cd part3 && make clean && make
sudo insmod elevator.ko
./consumer --start
watch -n 1 cat /proc/elevator
./producer X
```

## Team
| Member | Contributions |
|--------|--------------|
| Albin Thomas | Mutex protection, SCAN scheduling algorithm |
| Tyler Tran | System call tracing, kernel threads, linked lists |
| Vincent Zheng | Timer kernel module, syscall stubs, kernel compilation |
