#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include "smtp_server.h"
#include "pop3_server.h"

pid_t smtp_pid = -1;
pid_t pop3_pid = -1;

struct monitor_args {
	pid_t *pid_ptr;
	int (*server_start)(void);
	const char *label;
};

/*
 * Monitor the SMTP and POP3 server processes.
 * If they shut down, turn them on again.
 */
void *manager_monitor(void *arg)
{
	struct monitor_args *args = (struct monitor_args *)arg;

	while (1) {
		int status;
		pid_t restart_pid;

		if (waitpid(*args->pid_ptr, &status, 0) == -1) {
			printf("%s waitpid() failed: '%s'\n",
			       args->label, strerror(errno));
			continue;
		}
		restart_pid = fork();
		if (restart_pid == 0) {
			printf("Restarting %s server\n", args->label);
			exit(args->server_start());
		} else {
			printf("Manager is monitoring %s server, pid %u\n",
			       args->label, restart_pid);
			*args->pid_ptr = restart_pid;
		}
		sleep(1);
	}
	return NULL;
}


int main()
{
	pthread_t smtp_thread, pop3_thread;
	struct monitor_args smtp_args = {
		.pid_ptr = &smtp_pid,
		.server_start = smtp_server_start,
		.label = "SMTP"
	};
	struct monitor_args pop3_args = {
		.pid_ptr = &pop3_pid,
		.server_start = pop3_server_start,
		.label = "POP3"
	};

	smtp_pid = fork();
	if (smtp_pid == 0)
		exit(smtp_server_start());
	pop3_pid = fork();
	if (pop3_pid == 0)
		exit(pop3_server_start());
	pthread_create(&smtp_thread, NULL, manager_monitor, &smtp_args);
	pthread_create(&pop3_thread, NULL, manager_monitor, &pop3_args);
	pthread_join(smtp_thread, NULL);
	pthread_join(pop3_thread, NULL);
	return 0;
}
