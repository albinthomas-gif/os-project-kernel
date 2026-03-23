Division of Labor After:

Part 1: System Call Tracing

* Tyler Tran

Part 2 : Timer Kernel Module

* Vincent Zheng

Part 3a : Adding System Calls

* Vincent Zheng

Part 3b : Install and Compile Kernel

* Vincent Zheng

Part 3c : Threads

* Tyler Tran

Part 3d : Linked List

* Tyler Tran

Part 3e : Mutexes

* Albin Thomas

Part 3f : Scheduling Algorithm

* Albin Thomas

File Listing:  
├── part1/  
│ ├── empty.c  
│ └── empty.trace  
│ └── part1.c  
│ └── part1.trace  
│ └── Makefile  
│  
├── part2/  
│ └── src/  
│ └── Makefile  
│  
├── part3/  
│ └── src/  
│ └── Makefile  
│ └── syscalls.c  
│  
├── Makefile  
└── README.md

How to compile and run:

* Kernel system calls   
  * cd \~/syscall-test  
  * make  
  * sudo insmod syscheck.ko  
  * ./test-syscalls  
  * sudo rmmod syscheck  
* Complation, Installation, execution, and removal of elevator:  
  * cd \~/Downloads/project-2-project-2-group-3-main/part3  
  * make clean  
  * make  
  * sudo rmmod syscheck  
  * sudo rmmod elevator  
  * sudo insmod elevator.ko  
  * cd \~/elevator-test  
  * make clean  
  * make  
  * ./consumer \--start  
  * watch \-n 1 cat /proc/elevator  
    * Test with ./producer X

Development Log:

* Vincent Zheng:  
  * Part 2:   
    * I created a kernel module that adds a /proc/timer file. This file shows the current time on the first read and the elapsed time on later reads. I also used ktime\_get\_real\_ts64() to get time and stored the previous time to calculate the difference. And I used copy\_to\_user to send data safely to user space. Used /proc/timer entry in the exit function  
  * Part 3a:   
    * I made stubs and wrappers to add system calls. I also edited the header file, make file and the .tbl file in the kernel so it would function.  
  * Part 3b:  
    *  I downloaded and extracted the kernel. Then I made sure the kernel will compile by adding dependencies and fixing compilation errors. And finally I made sure it was correct after by making sure it was the correct kernel version when I did: uname \-r  
* Tyler Tran:  
  * Part 1:   
    * I created a C program named empty and part1 and added 5 system calls to part1. I then ran some commands to verify the correct number of system calls and used strace to output the calls in a new .trace file for both the empty and part1 file.
  * Part 3c  
    * I implemented a kernel thread using kthread\_run() in the module initialization function and it runs the workerThread() function. The workerThread() acts as the core of the elevator system where it runs in a loop until kthread\_should\_stop() returns true. To ensure thread safety, I used elevator\_mutex to protect shared data such as the elevator state and counters to prevent race conditions. The thread sorts through all the elevator states and stops when the stop\_elevator request is called.  
  * Part 3d  
    * I implemented the linked list using list\_head to manage passengers inside the elevator and waiting on each floor. Each passenger represents a struct passenger where it contains elements such as the type, weight, destination floor, etc. I implemented a single global list of elevator\_list to store the passengers inside the elevator and an array of lists floor\_list\[5\] to represent the queues of passengers waiting on each floor. The passengers are allocated using kmalloc() and kfree() to unload the passengers and implement list\_for\_each\_safe to safely traverse and modify the list.  
* Albin Thomas  
  * Part 3e  
    * I implemented mutex protection for all shared elevator state using a single elevator\_mutex. Every read or write to shared variables (elevator state, floor, weight, passenger lists) is protected by locking the mutex before access and unlocking immediately after. Sleep calls are made outside the lock to avoid blocking other threads.  
  * Part 3f  
    * I implemented the scheduling algorithm using a SCAN strategy in the choose\_next\_floor() function. The algorithm checks passengers on board and passengers waiting on floors to determine whether to go UP or DOWN. It continues in the current direction as long as there is a reason to, then reverses. If no passengers need service the elevator goes IDLE. I also implemented the start\_elevator, issue\_request, and stop\_elevator syscall functions, and added stop/drain logic to transition the elevator to OFFLINE after all passengers are serviced.

    	

Group meetings:

* We met on February 19th to discuss what parts everyone wants to do  
* On February 27th we discussed and setup the VMs as well as started working on the project  
* We met again on March 9th to finish up parts 1-3d as we had to compile the kernel which took a vast amount of time.  
* Our last meeting was 3/23 to touch up and make sure everything was good to submit.