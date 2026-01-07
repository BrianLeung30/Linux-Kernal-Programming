/*
 * GitHub Copilot code completion was used in this assignment.
 * I never prompted the ChatBot for any code.
 */

#define LINUX

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#include <linux/list.h>
#include <linux/slab.h>
#include<linux/uaccess.h>
#include "kmlab_given.h"
#include <linux/timer.h>
#include <linux/workqueue.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Brian Leung");
MODULE_DESCRIPTION("CPTS360 KM PA");

#define DEBUG 1

/*
 * Data structure to store information about each tracked process
 * We need the list_head for kernel linked list operations,
 * pid to identify the process, and cpu_time to track usage
 */
typedef struct {
    struct list_head list;
    unsigned int pid;
    unsigned long cpu_time;
} proc_list;

/*
 * Global variables for our module
 */
static LIST_HEAD(process_list);            // Main list of tracked processes
struct proc_dir_entry *kmlab_dir = NULL;  // /proc/kmlab directory
struct proc_dir_entry *kmlab_file = NULL; // /proc/kmlab/status file
static struct timer_list cpu_timer;       // Timer that fires every 5 seconds
static struct work_struct cpu_work;       // Work item for updating CPU usage
static DEFINE_SPINLOCK(process_list_lock); // Protects the process list

/*
 * This function runs in a workqueue to update CPU usage for all processes
 * We can't do this directly in the timer callback because it might sleep,
 * so we schedule this work to run later in a safe context
 */
static void update_cpu_usage_work(struct work_struct* work)
{
   proc_list *entry, *tmp;
   unsigned long cpu_time;
   int ret;
   unsigned long flags;

   // Lock the list while we're modifying it
   spin_lock_irqsave(&process_list_lock, flags);
   list_for_each_entry_safe(entry, tmp, &process_list, list) {
      ret = get_cpu_use(entry->pid, &cpu_time);
      if (ret == 0) {
         // Process still exists, update its CPU time
         entry->cpu_time = cpu_time;
      } else {
         // Process died, remove it from our list
         list_del(&entry->list);
         kfree(entry);
      }
   }
   spin_unlock_irqrestore(&process_list_lock, flags);
}

// Initialize our work structure
static void init_cpu_work(void)
{
   INIT_WORK(&cpu_work, update_cpu_usage_work);
}

// Make sure to cancel any pending work when cleaning up
static void cleanup_cpu_work(void)
{
   cancel_work_sync(&cpu_work);
}

/*
 * Timer callback - this gets called every 5 seconds
 * We schedule the actual work and then reschedule ourselves
 */
static void timer_callback(struct timer_list *timer)
{
   schedule_work(&cpu_work);
   mod_timer(&cpu_timer, jiffies + (5 * HZ));  // Reschedule for 5 seconds later
}

// Start our 5-second timer
static int start_cpu_timer(void)
{
   timer_setup(&cpu_timer, timer_callback, 0);
   mod_timer(&cpu_timer, jiffies + (5 * HZ));
   return 0;
}

// Stop the timer when we're done
static void stop_cpu_timer(void)
{
   del_timer(&cpu_timer);
}

/*
 * Add a new process to our tracking list
 * We allocate memory and add it to the head of the list
 */
static int add_process(unsigned int pid)
{
   proc_list* new_proc;
   unsigned long flags;

   // Allocate memory for the new process entry
   new_proc = kmalloc(sizeof(proc_list), GFP_KERNEL);
   if (!new_proc) {
      pr_err("Failed to allocate memory for new process\n");
      return -1;
   }

   // Initialize the process data
   new_proc->pid = pid;
   new_proc->cpu_time = 0;

   // Add to the list with proper locking
   spin_lock_irqsave(&process_list_lock, flags);
   list_add(&new_proc->list, &process_list);
   spin_unlock_irqrestore(&process_list_lock, flags);

   return 0;
}

/*
 * This gets called when someone writes to /proc/kmlab/status
 * We expect them to write a PID that we should start tracking
 */
static ssize_t kmlab_write(struct file* file, const char __user *buffer, size_t count, loff_t *pos)
{
   char pid_str[16];
   unsigned int pid;
   int ret;

   // Make sure the input isn't too long
   if (count >= sizeof(pid_str))
      return -1;

   // Copy the PID string from user space
   if (copy_from_user(pid_str, buffer, count))
      return -1;

   // Null terminate and convert to integer
   pid_str[count] = '\0';
   ret = kstrtouint(pid_str, 10, &pid);
   if (ret) {
      pr_err("Invalid PID format\n");
      return -1;
   }

   // Add this process to our tracking list
   ret = add_process(pid);
   if (ret) return ret;

   return count;
}

/*
 * This gets called when someone reads from /proc/kmlab/status
 * We output all the processes we're tracking and their current CPU usage
 */
static ssize_t kmlab_read(struct file* file, char __user *buffer, size_t count, loff_t *pos)
{
   proc_list *entry;
   char *output_buf;
   int len = 0;
   int ret;
   unsigned long flags;

   // Prevent multiple reads
   if (*pos > 0)
      return 0;

   // Allocate a buffer to build our output
   output_buf = kmalloc(PAGE_SIZE, GFP_KERNEL);
   if (!output_buf)
      return -1;

   // Go through our process list and build the output string
   spin_lock_irqsave(&process_list_lock, flags);
   list_for_each_entry(entry, &process_list, list) {
      len += snprintf(output_buf + len, PAGE_SIZE - len, "%u: %lu\n", entry->pid, entry->cpu_time);

      // Don't overflow our buffer
      if (len >= PAGE_SIZE - 50)
         break;
   }
   spin_unlock_irqrestore(&process_list_lock, flags);

   // Copy to user space
   if (len > count) len = count;

   ret = copy_to_user(buffer, output_buf, len);
   if (ret) {
      kfree(output_buf);
      return -1;
   }

   *pos += len;
   kfree(output_buf);

   return len;
}

// File operations for our /proc file
static const struct proc_ops kmlab_proc_fops = {
   .proc_read = kmlab_read,
   .proc_write = kmlab_write,
};

/*
 * Module initialization - called when the module is loaded
 */
static int __init kmlab_init(void)
{
   // Create the /proc/kmlab directory
   kmlab_dir = proc_mkdir("kmlab", NULL);
   if (kmlab_dir == NULL) {
       pr_err("Failed to create /proc/kmlab directory\n");
       return -1;
   }

   // Create the /proc/kmlab/status file
   kmlab_file = proc_create("status", 0666, kmlab_dir, &kmlab_proc_fops);
   if (kmlab_file == NULL) {
       pr_err("Failed to create /proc/kmlab/status\n");
       proc_remove(kmlab_dir);
       return -1;
   }
   
   // Start our timer and initialize work queue
   start_cpu_timer();
   init_cpu_work();

   return 0;   
}

/*
 * Module cleanup - called when the module is unloaded
 */
static void __exit kmlab_exit(void)
{
   // Stop our timer and cancel any pending work
   stop_cpu_timer();
   cleanup_cpu_work();

   // Clean up our process list
   proc_list* entry, *tmp;
   unsigned long flags;
   spin_lock_irqsave(&process_list_lock, flags);
   list_for_each_entry_safe(entry, tmp, &process_list, list) {
      list_del(&entry->list);
      kfree(entry);
   }
   spin_unlock_irqrestore(&process_list_lock, flags);

   // Remove our /proc entries
   if (kmlab_file) {
      proc_remove(kmlab_file);
   }

   if (kmlab_dir) {
      proc_remove(kmlab_dir);
   }
}

// Tell the kernel which functions to call for init and cleanup
module_init(kmlab_init);
module_exit(kmlab_exit);
