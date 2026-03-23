#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/mutex.h>
#include <linux/list.h>
#include <linux/slab.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("cop4610-proj2-group3");
MODULE_DESCRIPTION("Elevator kernel module");

/* syscall stubs declared in syscalls.c */
extern int (*STUB_start_elevator)(void);
extern int (*STUB_issue_request)(int, int, int);
extern int (*STUB_stop_elevator)(void);

#define ENTRY_NAME "elevator"
#define PERMS 0644
#define PARENT NULL

static struct proc_dir_entry *elevator_entry;

//the 5 different elevator states
enum elevator_state{
    OFFLINE,
    IDLE,
    LOADING,
    UP,
    DOWN
};

//structs to represent passengers and elevator
struct passenger{
    struct list_head list;
    int type;
    int weight;
    int startFloor;
    int destFloor;
};

//structs to represent passengers and elevator
struct elevator{
    enum elevator_state state;
    int currFloor;
    int loadWeight;
    int passengerCount;
};

//global variable that stores running thread
static struct task_struct *elevator_thread;
static struct elevator elevator_data;
static struct mutex elevator_mutex;
static int total_serviced = 0;

/* needed for scheduling and stop logic */
static int total_waiting = 0;
static int stop_requested = 0;

static LIST_HEAD(elevator_list);
static struct list_head floor_list[5];

//function to unload passengers
void unloadPassengers(void){
    struct list_head *temp;
    struct list_head *dummy;
    struct passenger *p;

    list_for_each_safe(temp, dummy, &elevator_list){
        p = list_entry(temp, struct passenger, list);

        if(p->destFloor == elevator_data.currFloor){
            list_del(temp);        //remove temp from linked list
            elevator_data.passengerCount--;
            elevator_data.loadWeight -= p->weight;
            total_serviced++;
            
            kfree(p);    //deallocated p
        }
    }
}

//function to load passengers
void loadPassengers(void){
    struct list_head *temp;
    struct list_head *dummy;
    struct passenger *p;
    
    list_for_each_safe(temp, dummy, &floor_list[elevator_data.currFloor - 1]){
        p = list_entry(temp, struct passenger, list);
        
        if(elevator_data.passengerCount >=5)
            break;

        if(elevator_data.loadWeight + p->weight > 70)
            break;

        //moves the passengers from the floor to the elevator
        list_del(temp);
        list_add_tail(&p->list, &elevator_list);
        elevator_data.passengerCount++;
        elevator_data.loadWeight += p->weight;
        total_waiting--;
    }
}

/* scheduling algorithm (SCAN): picks next floor based on
 * direction and where passengers are waiting or need to go */
static int choose_next_floor(void)
{
    int cur = elevator_data.currFloor;
    int i, reason_up = 0, reason_down = 0;
    struct passenger *p;
    struct list_head *pos;

    //check if any passengers inside need to go up or down
    list_for_each(pos, &elevator_list) {
        p = list_entry(pos, struct passenger, list);
        if (p->destFloor > cur) reason_up = 1;
        if (p->destFloor < cur) reason_down = 1;
    }

    //check waiting passengers above
    for (i = cur; i < 5; i++)
        if (!list_empty(&floor_list[i])) reason_up = 1;

    //checks waiting passengers below
    for (i = 0; i < cur - 1; i++)
        if (!list_empty(&floor_list[i])) reason_down = 1;

    if (!reason_up && !reason_down) return -1;

    if (elevator_data.state == UP) {
        if (reason_up && cur < 5) return cur + 1;
        if (reason_down && cur > 1) return cur - 1;
    }
    if (elevator_data.state == DOWN) {
        if (reason_down && cur > 1) return cur - 1;
        if (reason_up && cur < 5) return cur + 1;
    }

    if (reason_up && cur < 5) return cur + 1;
    if (reason_down && cur > 1) return cur - 1;

    return -1;
}

static int workerThread(void *data){
    int next_floor; /* declared here to satisfy C89 */

    while(!kthread_should_stop()){
        mutex_lock(&elevator_mutex);

        /* wait in OFFLINE until start_elevator() is called */
        if (elevator_data.state == OFFLINE) {
            mutex_unlock(&elevator_mutex);
            ssleep(1);
            continue;
        }

        //load and unload passengers 
        elevator_data.state = LOADING;
        unloadPassengers();
        loadPassengers();
        mutex_unlock(&elevator_mutex);

        ssleep(1);    //loading time
        
        mutex_lock(&elevator_mutex);

        /* if stop requested and nothing left to service, go OFFLINE */
        next_floor = choose_next_floor();
        if (stop_requested && list_empty(&elevator_list) && next_floor == -1) {
            elevator_data.state = OFFLINE;
            mutex_unlock(&elevator_mutex);
            break;
        }

        /* if passengers waiting on current floor, stay and load them */
        if (next_floor == -1 && !list_empty(&floor_list[elevator_data.currFloor - 1])) {
            mutex_unlock(&elevator_mutex);
            continue;
        }

        /* use scheduling algorithm to pick next floor */
        if (next_floor == -1) {
            elevator_data.state = IDLE;
            mutex_unlock(&elevator_mutex);
            ssleep(1);
            continue;
        }

        if (next_floor > elevator_data.currFloor)
            elevator_data.state = UP;
        else
            elevator_data.state = DOWN;

        elevator_data.currFloor = next_floor;
        mutex_unlock(&elevator_mutex);
        ssleep(2);    //movement time
    }
    return 0;
}

//function that displays the elevator state to /proc/elevator */
static ssize_t elevator_read(struct file *file, char __user *buffer, size_t count, loff_t *ppos){
    char buf[10000];
    int len = 0;
    int i;

    struct passenger *p;
    struct list_head *temp;

    int num_passengers_inside = 0;
    int num_passengers_waiting = 0;

    mutex_lock(&elevator_mutex);
    
    //prints the elevator state, current floor, and load
    switch(elevator_data.state){
        case OFFLINE:
            len += sprintf(buf + len, "Elevator state: OFFLINE\n");
            break;
        case IDLE:
            len += sprintf(buf + len, "Elevator state: IDLE\n");
            break;
        case LOADING:
            len += sprintf(buf + len, "Elevator state: LOADING\n");
            break;
        case UP:
            len += sprintf(buf + len, "Elevator state: UP\n");
            break;
        case DOWN:
            len += sprintf(buf + len, "Elevator state: DOWN\n");
            break;
    }

    len += sprintf(buf + len, "Current floor: %d\n", elevator_data.currFloor);
    len += sprintf(buf + len, "Current load: %d\n", elevator_data.loadWeight);
    len += sprintf(buf + len, "Elevator status: ");
    
    list_for_each(temp, &elevator_list){
        p = list_entry(temp, struct passenger, list);
        char type;
        
        switch(p->type){
            case 0: type = 'P'; break;
            case 1: type = 'L'; break;
            case 2: type = 'B'; break;
            case 3: type = 'V'; break;
        }

        len += sprintf(buf + len, " %c%d", type, p->destFloor);
        num_passengers_inside++;
    }

    len += sprintf(buf + len, "\n\n");
    
     //floors (5 down to 1)
    for(i = 5; i >=  1; i--){
        int waiting = 0;
    
        if(elevator_data.currFloor == i)
            len +=  sprintf(buf + len, "[*] Floor %d: ", i);
        else
            len += sprintf(buf + len, "[ ] Floor %d: ", i);

        list_for_each(temp, &floor_list[i-1]){
            p = list_entry(temp, struct passenger, list);
            char type;
            
            switch(p->type){
                case 0: type = 'P'; break;
                case 1: type = 'L'; break;
                case 2: type = 'B'; break;
                case 3: type = 'V'; break;
            }
            
            len += sprintf(buf + len, "%c%d ", type,  p->destFloor);
            waiting++;
            num_passengers_waiting++;
        }
        
        if(waiting == 0)
            len += sprintf(buf + len, "0");
        
        len += sprintf(buf + len, "\n");
    }

    //statistics
    len += sprintf(buf + len, "\nNumber of passengers: %d\n", num_passengers_inside);
    len += sprintf(buf + len, "Number of passengers waiting: %d\n", num_passengers_waiting);
    len += sprintf(buf + len, "Number of passengers serviced: %d\n", total_serviced);
    mutex_unlock(&elevator_mutex);

    return simple_read_from_buffer(buffer, count, ppos, buf, len);
}

//function to connect /proc file
static const struct proc_ops elevator_fops = {
    .proc_read = elevator_read,
};

/* start_elevator syscall: activates elevator from OFFLINE */
int start_elevator(void)
{
    mutex_lock(&elevator_mutex);
    if (elevator_data.state != OFFLINE) {
        mutex_unlock(&elevator_mutex);
        return 1;
    }
    stop_requested = 0;
    elevator_data.state = IDLE;
    elevator_data.currFloor = 1;
    elevator_data.loadWeight = 0;
    elevator_data.passengerCount = 0;
    mutex_unlock(&elevator_mutex);
    return 0;
}

/* issue_request syscall: adds passenger to floor queue */
int issue_request(int start_floor, int dest_floor, int type)
{
    struct passenger *p;
    
    if (start_floor < 1 || start_floor > 5) return 1;
    if (dest_floor < 1 || dest_floor > 5)   return 1;
    if (start_floor == dest_floor)           return 1;
    if (type < 0 || type > 3)               return 1;

    p = kmalloc(sizeof(*p), GFP_KERNEL);
    if (!p) return -ENOMEM;

    p->type = type;
    p->startFloor = start_floor;
    p->destFloor = dest_floor;
    if (type == 0)      p->weight = 10;
    else if (type == 1) p->weight = 15;
    else if (type == 2) p->weight = 20;
    else                p->weight = 5;
    INIT_LIST_HEAD(&p->list);

    mutex_lock(&elevator_mutex);
    list_add_tail(&p->list, &floor_list[start_floor - 1]);
    total_waiting++;
    mutex_unlock(&elevator_mutex);

    return 0;
}

/* stop_elevator syscall: signals elevator to drain then go OFFLINE */
int stop_elevator(void)
{
    mutex_lock(&elevator_mutex);
    if (stop_requested) {
        mutex_unlock(&elevator_mutex);
        return 1;
    }
    stop_requested = 1;
    mutex_unlock(&elevator_mutex);
    return 0;
}

static int __init elevator_init(void){
    int i;
    
    elevator_data.state = OFFLINE;
    elevator_data.currFloor = 1;
    elevator_data.passengerCount = 0;
    elevator_data.loadWeight = 0;
    
    mutex_init(&elevator_mutex);
    
    for(i = 0; i<5; i++){
        INIT_LIST_HEAD(&floor_list[i]);
    }

    elevator_entry = proc_create(ENTRY_NAME, PERMS, PARENT, &elevator_fops);

    if(!elevator_entry){
        return -ENOMEM;
    }

    /* hook syscall stubs */
    STUB_start_elevator = start_elevator;
    STUB_issue_request  = issue_request;
    STUB_stop_elevator  = stop_elevator;

    elevator_thread = kthread_run(workerThread, NULL, "elevator_thread");

    printk(KERN_INFO "Elevator module loaded\n");
    return 0;
}

static void __exit elevator_exit(void){
    /* unhook stubs before stopping thread */
    STUB_start_elevator = NULL;
    STUB_issue_request  = NULL;
    STUB_stop_elevator  = NULL;

    if(elevator_thread)
        kthread_stop(elevator_thread);

    proc_remove(elevator_entry);
    
    printk(KERN_INFO "Elevator module unloaded\n");
}

module_init(elevator_init);
module_exit(elevator_exit);
