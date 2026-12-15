// SPDX-License-Identifier: GPL-2.0-only
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "thread_test.h"

static int logFile = 12;
static char output[1024 * 1024];
static unsigned written;
static int sceIoWrite( int id, const char *p, unsigned n ) {
	assert(id == logFile && n && n + written <= sizeof(output));
	if ( n > 251 ) n = 251; // short writes
	memcpy(output + written, p, n);
	written += n;
	sched_yield();
	return (int)n;
}
#include "log_queue.h"

int main(void) {
	static char input[sizeof(output)];
	for ( unsigned i = 0; i < sizeof(input); ++i ) input[i] = (char)(i * 193u + i / 7);
	for ( fail_at = 0; fail_at < 5; ++fail_at ) {
		for ( unsigned len = 0; len < 2; ++len ) {
			unsigned size = len ? sizeof(input) : 0;
			written = 0;
			log_start();
			assert((writer.thread < 0) == !!fail_at);
			for ( unsigned n = 0; n < size; ) {
				unsigned step = n < 128 ? 1 : (n * 67u) % (LOG_PAGE * 3) + 1;
				if ( n + step > size ) step = size - n;
				log_append(input + n, step);
				if ( writer.used && (n % 11 == 0) ) log_submit();
				n += step;
			}
			log_close();
			assert(!allocated && written == size && !memcmp(input, output, size));
		}
	}
	puts("Log: 5 MiB ordered across short writes, startup failures and shutdown");
	return 0;
}
