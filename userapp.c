#include "userapp.h"

/*
 * Register our process with the kernel module
 * Just write our PID to the /proc/kmlab/status file
 */
void register_process(unsigned int pid)
{
   FILE *fp = fopen("/proc/kmlab/status", "w");
   char pid_str[16];
   
   if (fp == NULL) {
       printf("Failed to open /proc/kmlab/status for writing\n");
       exit(1);
   }
   
   sprintf(pid_str, "%u", pid);
   fprintf(fp, "%s", pid_str);
   fclose(fp);
}

/*
 * Main function - do some CPU work to test the kernel module
 * Takes an optional argument for how long to run (default 10 seconds)
 */
int main(int argc, char* argv[])
{
    int __expire = 10;
    time_t start_time = time(NULL);
    unsigned long counter = 0;

    // Check if user specified a different duration
    if (argc == 2) {
        __expire = atoi(argv[1]);
    }

    // Register ourselves with the kernel module
    register_process(getpid());

    // Do some CPU-intensive work until time runs out
    while (1) {
        for(int i = 0; i < 1000000; i++) {
            counter += i * i;  // Burn some CPU cycles
        }
        if ((int)(time(NULL) - start_time) > __expire) {
            break;
        }
    }

	return 0;
}
