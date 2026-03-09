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

#define ENTRY_NAME "elevator"
#define PERMS 0644
#define PARENT NULL

static struct proc_dir_entry *elevator_entry;

//the  5 different elevator states
enum elevator_state{
    OFFLINE,
    IDLE,
    LOADING,
    UP,
    DOWN
};

struct passenger{
    struct list_head list;
    int type;
    int weight;
    int startFloor;
    int destFloor;
};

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

        list_del(temp);
        list_add_tail(&p->list, &elevator_list);
        elevator_data.passengerCount++;
        elevator_data.loadWeight += p->weight;
    }
}

static int workerThread(void *data){
    while(!kthread_should_stop()){
        mutex_lock(&elevator_mutex);
        unloadPassengers();
        loadPassengers();
        mutex_unlock(&elevator_mutex);

        ssleep(1);    //loading time
        
        mutex_lock(&elevator_mutex);
        
        if(elevator_data.state == UP){
            elevator_data.currFloor++;
            
            if(elevator_data.currFloor == 5)
                elevator_data.state = DOWN;
        }    
        else if(elevator_data.state == DOWN){
            elevator_data.currFloor--;
            
            if(elevator_data.currFloor == 1)
                elevator_data.state = UP;
        }
        
        mutex_unlock(&elevator_mutex);
        ssleep(2);    //movement time
    }
    return 0;
}

static ssize_t elevator_read(struct file *file, char __user *buffer, size_t count, loff_t *ppos){
    char buf[10000];
    int len = 0;
    int i;

    struct passenger *p;
    struct list_head *temp;

    int num_passengers_inside = 0;
    int num_passengers_waiting = 0;

    mutex_lock(&elevator_mutex);
    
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

    elevator_thread = kthread_run(workerThread, NULL, "elevator_thread");

    printk(KERN_INFO "Elevator module loaded\n");
    return 0;
}

static void __exit elevator_exit(void){
    if(elevator_thread)
        kthread_stop(elevator_thread);

    proc_remove(elevator_entry);
    
    printk(KERN_INFO "Elevator module unloaded\n");
}

module_init(elevator_init);
module_exit(elevator_exit);





