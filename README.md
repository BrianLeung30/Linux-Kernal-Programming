[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/Y6rn9wyW)
#### CPTS 360 Programming Assignment 3

Base code and documentation for WSU CPTS360 Programming Assignment 3 (Kernel Programming)


**Files:**

`Makefile`	      _Compiles your kernel module and userspace application_

`userapp.c/h`		        _Userspace test application_

`kmlab_given.h`		        _Obtain CPU use of a process (no modification needed)_

`kmlab.c`		        _Kernel module that needs to be implemented_

`kmlab_test.sh`		        _A shell script to test your implementation_

`example_output_pid_x_y.txt`			_Sample outputs when running `kmlab_test.sh` Note: your system may have completely different time values_

`dmesg_trace.txt`		        _Outputs from kernel ring buffer. This is for demonstration only to show how the timer/workqueue is used. In your module, you are not required to write to kernel ring buffer_


### AI Usage
#### ChatGPT Prompt:
Components There are several main functions that make this module work. The kmlab_write() function is where the process registration begins. When a user writes a PID into /proc/kmlab/status, this function receives it, checks that it’s valid, and then calls add_process() to create a new entry for tracking. The kmlab_read() function does the opposite it lets users read the current status of all tracked processes. It goes through the process list and formats the output as “PID: CPU_TIME” so that it can be read easily in userspace. The add_process() function is where the actual creation of a process entry happens. It allocates memory, sets up the PID and CPU time values, and safely adds the new entry into the list using proper locking. Another important function is update_cpu_usage_work(), which updates the CPU statistics for each tracked process. This function is part of a workqueue, meaning it runs outside of interrupt context so it can safely perform memory operations. It calls get_cpu_use() to refresh each process’s CPU time and automatically removes any processes that no longer exist. Finally, timer_callback() is a timer function that runs every five seconds. Every time it runs, it schedules the workqueue to update CPU usage and then resets itself to repeat again later. The module relies on several key system components that work together. One is the kernel timer, which is configured to trigger every five seconds using HZ and jiffies. The timer itself doesn’t do heavy work; instead, it schedules the workqueue to handle that part. The workqueue is there so that time-consuming operations can happen in a safe environment where it’s okay to block or allocate memory. The spinlock is another essential part of the system it makes sure the process list is not modified by multiple threads at once, which could lead to data corruption or crashes. Lastly, the /proc interface is what connects everything to userspace. It lets users read and write data to the module through /proc/kmlab/status, which serves as the main communication point between the kernel and userspace programs. How It Works When the module first loads, it initializes all these components. It creates the /proc/kmlab directory and the status file, sets up the timer and workqueue, and prepares an empty process list. From this point, the system is ready to start tracking PIDs. When a user writes a PID into the status file, kmlab_write() is called, which safely copies the data from userspace using copy_from_user(). It then checks the PID string with kstrtouint() to make sure it’s valid before passing it to add_process(). That function allocates memory for a new proc_list entry and adds it to the linked list. The spinlock is always used here to make sure the list is modified safely. Once the process is registered, the timer and workqueue handle everything else automatically. Every five seconds, the timer fires and triggers timer_callback(). This function re-schedules itself for another five seconds and queues up the workqueue. When the workqueue runs, update_cpu_usage_work() iterates through every entry in the process list, calling get_cpu_use() to check each process’s CPU time. If a process has ended, the function removes it from the list and frees its memory. The spinlock is used again here to protect the list during iteration and modification. This repeating cycle makes sure that the module always has up-to-date information on the CPU usage of all tracked processes. Reading data from the module works in a similar way but in the other direction. When a user reads from /proc/kmlab/status, the kernel calls kmlab_read(). This function allocates a temporary buffer, locks the list, and goes through all the tracked processes. For each one, it writes a line into the buffer in the format “PID: CPU_TIME”. Once it’s done, it uses copy_to_user() to safely send the data back to userspace and then frees the buffer and releases the lock. This design makes sure that even if multiple users read or write at the same time, the data stays consistent and the kernel remains stable. Each part of the module communicates with the others in a coordinated way. The timer and workqueue work together so that updates happen regularly without interrupting other kernel activities. Data transfer between userspace and kernel is handled safely with copy_from_user() and copy_to_user(). The spinlock ensures that no two parts of the code try to change the process list at once, and memory management is handled carefully to prevent leaks. Everything is designed to work continuously and safely under normal kernel conditions. Finally, when the module is unloaded, it shuts down in a controlled order. It first stops the timer so that no new updates are scheduled, cancels the workqueue to make sure nothing is still running, and then locks the list one last time. It goes through and frees all the process entries, removes the /proc files, and cleans up all remaining memory. This prevents any leaks or dangling pointers from being left behind. The result is a system that starts cleanly, runs continuously while loaded, and shuts down cleanly when removed. make this more clear. Shorten it down to 1 page long
#### ChatGPT response:
Components
This module is built around several main functions and system components that work together to track process CPU usage. The kmlab_write() function begins the tracking process—when a user writes a PID into /proc/kmlab/status, it validates the PID and calls add_process(), which allocates memory, initializes tracking data, and safely adds the process to a linked list using a spinlock. The kmlab_read() function does the reverse: it locks the list, formats each entry as “PID: CPU_TIME,” and sends it to userspace.

CPU usage updates are handled by update_cpu_usage_work(), a function running in a workqueue to avoid blocking the kernel. It iterates through the process list, updates CPU time via get_cpu_use(), and removes entries for processes that no longer exist. The timer_callback() function triggers every five seconds, scheduling the workqueue to update CPU usage and resetting itself to repeat.

The system relies on key kernel mechanisms:

Kernel Timer: triggers updates at fixed intervals without doing heavy work itself.

Workqueue: performs the actual updates safely outside interrupt context.

Spinlock: prevents concurrent list modifications.

/proc Interface: provides communication between kernel and userspace via /proc/kmlab/status.

How It Works
When loaded, the module initializes the /proc/kmlab directory, sets up the timer and workqueue, and prepares an empty process list. Writing a PID to /proc/kmlab/status triggers kmlab_write(), which copies and validates the data before calling add_process() to register it. From then on, the timer and workqueue automatically update CPU usage every five seconds.

Each timer tick activates timer_callback(), which re-schedules itself and queues the workqueue. The workqueue runs update_cpu_usage_work(), updating CPU times for all tracked processes and cleaning up those that have ended. The spinlock ensures thread-safe access throughout.

Reading from /proc/kmlab/status calls kmlab_read(), which locks the list, formats the data, copies it to userspace, and then releases resources. This ensures consistent, safe interaction even under concurrent access.

When the module is removed, it stops the timer, cancels the workqueue, frees all process entries, removes the /proc files, and releases all memory. The system thus starts cleanly, updates continuously, and shuts down without leaks or instability.
#### GitHub Copilot:
I used the code completion feature for this project. I never prompted the chat bot for code.
