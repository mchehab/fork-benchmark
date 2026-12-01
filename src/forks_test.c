// SPDX-License-Identifier: MIT
#define _GNU_SOURCE

#include <errno.h>
#include <pthread.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#if !defined(FORKS_FORK) && !defined(FORKS_POSIX_SPAWN) && !defined(FORKS_VFORK)
#error "Select one process creation API"
#endif

#if (defined(FORKS_FORK) + defined(FORKS_POSIX_SPAWN) + defined(FORKS_VFORK)) != 1
#error "Select exactly one process creation API"
#endif

#if !defined(FORKS_STATIC) && !defined(FORKS_DYNAMIC)
#error "Select static or dynamic linkage"
#endif

#if defined(FORKS_STATIC) && defined(FORKS_DYNAMIC)
#error "Select exactly one linkage mode"
#endif

extern char **environ;

#define SHELL_PATH "/bin/sh"
#define NANOSECONDS_PER_SECOND 1000000000ULL

#if defined(FORKS_STATIC)
#define TASK_COMMAND "bin/ls-static -1 . >/dev/null"
#define COMMAND_NAME "ls_static_current_directory"
#else
#define TASK_COMMAND "ls -1 . >/dev/null"
#define COMMAND_NAME "ls_current_directory"
#endif

#if defined(FORKS_FORK)
#define API_NAME "fork"
#elif defined(FORKS_POSIX_SPAWN)
#define API_NAME "posix_spawn"
#else
#define API_NAME "vfork"
#endif

#if defined(FORKS_STATIC)
#define LINKAGE_NAME "static"
#else
#define LINKAGE_NAME "dynamic"
#endif

struct worker {
	pthread_mutex_t *start_mutex;
	pthread_cond_t *start_condition;
	int *start_state;
	uint64_t deadline_ns;
	uint64_t completed;
	uint64_t end_ns;
	_Atomic int *error;
};

static uint64_t monotonic_ns(void)
{
	struct timespec time;

	if (clock_gettime(CLOCK_MONOTONIC, &time))
		return 0;
	return (uint64_t)time.tv_sec * NANOSECONDS_PER_SECOND + (uint64_t)time.tv_nsec;
}

static int wait_for_child(pid_t child)
{
	int status;
	pid_t result;

	do {
		result = waitpid(child, &status, 0);
	} while (result < 0 && errno == EINTR);

	return result == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int run_command(void)
{
	char *const child_argv[] = {"sh", "-c", TASK_COMMAND, NULL};
	pid_t child;

#if defined(FORKS_FORK)
	child = fork();
	if (child == 0) {
		execve(SHELL_PATH, child_argv, environ);
		_exit(127);
	}
	if (child < 0)
		return 0;
#elif defined(FORKS_POSIX_SPAWN)
	int error = posix_spawn(&child, SHELL_PATH, NULL, NULL, child_argv, environ);
	if (error) {
		errno = error;
		return 0;
	}
#else
	child = vfork();
	if (child == 0) {
		execve(SHELL_PATH, child_argv, environ);
		_exit(127);
	}
	if (child < 0)
		return 0;
#endif

	return wait_for_child(child);
}

static void *run_worker(void *arg)
{
	struct worker *worker = arg;
	int result = pthread_mutex_lock(worker->start_mutex);

	if (result) {
		atomic_store(worker->error, result);
		worker->end_ns = monotonic_ns();
		return NULL;
	}
	while (*worker->start_state == 0) {
		result = pthread_cond_wait(worker->start_condition, worker->start_mutex);
		if (result) {
			atomic_store(worker->error, result);
			pthread_mutex_unlock(worker->start_mutex);
			worker->end_ns = monotonic_ns();
			return NULL;
		}
	}
	int abort_start = *worker->start_state < 0;
	result = pthread_mutex_unlock(worker->start_mutex);
	if (result || abort_start) {
		if (result)
			atomic_store(worker->error, result);
		worker->end_ns = monotonic_ns();
		return NULL;
	}

	for (;;) {
		uint64_t now = monotonic_ns();

		if (!now) {
			atomic_store(worker->error, errno ? errno : EIO);
			break;
		}
		if (now >= worker->deadline_ns)
			break;
		if (!run_command()) {
			atomic_store(worker->error, errno ? errno : ECHILD);
			break;
		}
		worker->completed++;
	}
	worker->end_ns = monotonic_ns();
	return NULL;
}

static int parse_positive(const char *text, long min, long max, long *value)
{
	char *end;
	long parsed;

	errno = 0;
	parsed = strtol(text, &end, 10);
	if (errno || !*text || *end || parsed < min || parsed > max)
		return 0;
	*value = parsed;
	return 1;
}

static void usage(const char *program)
{
	fprintf(stderr, "Usage: %s --duration SECONDS --workers COUNT\n", program);
}

int main(int argc, char **argv)
{
	long duration_seconds = 1;
	long worker_count = 1;
	pthread_t *threads;
	struct worker *workers;
	pthread_mutex_t start_mutex;
	pthread_cond_t start_condition;
	int start_state = 0;
	_Atomic int error = 0;
	uint64_t start_ns, end_ns = 0, completed = 0;

	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--duration") && i + 1 < argc) {
			if (!parse_positive(argv[++i], 1, 3600, &duration_seconds)) {
				usage(argv[0]);
				return 2;
			}
		} else if (!strcmp(argv[i], "--workers") && i + 1 < argc) {
			if (!parse_positive(argv[++i], 1, 4096, &worker_count)) {
				usage(argv[0]);
				return 2;
			}
		} else {
			usage(argv[0]);
			return 2;
		}
	}

	threads = calloc((size_t)worker_count, sizeof(*threads));
	workers = calloc((size_t)worker_count, sizeof(*workers));
	if (!threads || !workers) {
		perror("allocate workers");
		free(threads);
		free(workers);
		return 1;
	}

	int result = pthread_mutex_init(&start_mutex, NULL);
	if (result) {
		errno = result;
		perror("initialize start mutex");
		free(threads);
		free(workers);
		return 1;
	}
	result = pthread_cond_init(&start_condition, NULL);
	if (result) {
		errno = result;
		perror("initialize start condition");
		pthread_mutex_destroy(&start_mutex);
		free(threads);
		free(workers);
		return 1;
	}

	long created = 0;
	for (; created < worker_count; created++) {
		workers[created] = (struct worker){
			.start_mutex = &start_mutex,
			.start_condition = &start_condition,
			.start_state = &start_state,
			.error = &error,
		};
		result = pthread_create(&threads[created], NULL, run_worker, &workers[created]);
		if (result) {
			atomic_store(&error, result);
			break;
		}
	}

	if (created != worker_count) {
		pthread_mutex_lock(&start_mutex);
		start_state = -1;
		pthread_cond_broadcast(&start_condition);
		pthread_mutex_unlock(&start_mutex);
		for (long i = 0; i < created; i++)
			pthread_join(threads[i], NULL);
		pthread_cond_destroy(&start_condition);
		pthread_mutex_destroy(&start_mutex);
		free(threads);
		free(workers);
		fprintf(stderr, "could not start all worker threads\n");
		return 1;
	}

	start_ns = monotonic_ns();
	if (!start_ns) {
		atomic_store(&error, errno ? errno : EIO);
	} else {
		for (long i = 0; i < worker_count; i++)
			workers[i].deadline_ns = start_ns + (uint64_t)duration_seconds * NANOSECONDS_PER_SECOND;
	}
	pthread_mutex_lock(&start_mutex);
	start_state = start_ns ? 1 : -1;
	pthread_cond_broadcast(&start_condition);
	pthread_mutex_unlock(&start_mutex);

	for (long i = 0; i < worker_count; i++) {
		pthread_join(threads[i], NULL);
		completed += workers[i].completed;
		if (workers[i].end_ns > end_ns)
			end_ns = workers[i].end_ns;
	}
	pthread_cond_destroy(&start_condition);
	pthread_mutex_destroy(&start_mutex);

	if (atomic_load(&error)) {
		errno = atomic_load(&error);
		perror("run workload");
		free(threads);
		free(workers);
		return 1;
	}
	if (end_ns <= start_ns) {
		fprintf(stderr, "invalid measurement interval\n");
		free(threads);
		free(workers);
		return 1;
	}

	double elapsed = (double)(end_ns - start_ns) / (double)NANOSECONDS_PER_SECOND;
	printf("case=%s_%s;api=%s;linkage=%s;workers=%ld;command=%s;"
	       "completed=%llu;duration_seconds=%.9f;throughput=%.9f;\n",
	       API_NAME, LINKAGE_NAME, API_NAME, LINKAGE_NAME, worker_count, COMMAND_NAME,
	       (unsigned long long)completed, elapsed, (double)completed / elapsed);
	free(threads);
	free(workers);
	return 0;
}
