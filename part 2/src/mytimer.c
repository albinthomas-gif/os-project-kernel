#include <linux/module.h>
#include <linux/init.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/ktime.h>
#include <linux/kernel.h>

#define PROC_NAME "timer"
#define BUFFER_LEN 256

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Vincent Zheng");
MODULE_DESCRIPTION("A simple timer module");

static struct proc_dir_entry *proc_entry;
static struct timespec64 last_time;
static bool timer_started = false;

static ssize_t timer_read(struct file *file, char __user *buffer, size_t count, loff_t *offset)
{
    struct timespec64 current_time;
    char output[BUFFER_LEN];
    int len;

    if (*offset > 0)
        return 0;

    ktime_get_real_ts64(&current_time);

    if (!timer_started) {
        len = scnprintf(output, BUFFER_LEN, "current time: %lld.%09ld\n",
                        (long long)current_time.tv_sec, current_time.tv_nsec);
        timer_started = true;
    } else {
        long long diff_sec = (long long)current_time.tv_sec - (long long)last_time.tv_sec;
        long diff_nsec = current_time.tv_nsec - last_time.tv_nsec;

        if (diff_nsec < 0) {
            diff_sec--;
            diff_nsec += 1000000000L;
        }

        len = scnprintf(output, BUFFER_LEN,
                        "current time: %lld.%09ld\nelapsed time: %lld.%09ld\n",
                        (long long)current_time.tv_sec, current_time.tv_nsec,
                        diff_sec, diff_nsec);
    }

    last_time = current_time;

    if (len > count)
        len = count;

    if (copy_to_user(buffer, output, len))
        return -EFAULT;

    *offset = len;
    return len;
}

static const struct proc_ops timer_proc_ops = {
    .proc_read = timer_read,
};

static int __init ModuleInit(void)
{
    timer_started = false;

    proc_entry = proc_create(PROC_NAME, 0444, NULL, &timer_proc_ops);
    if (!proc_entry)
        return -ENOMEM;

    return 0;
}

static void __exit ModuleExit(void)
{
    if (proc_entry)
        proc_remove(proc_entry);
}

module_init(ModuleInit);
module_exit(ModuleExit);