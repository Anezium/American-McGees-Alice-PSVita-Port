// SPDX-License-Identifier: GPL-2.0-only
#include "../src/common/vita_queue_hints.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>

struct Node { float time; Node *next; };
static Node pool[512], *head;
static VitaQueueHints<Node> hints;
static unsigned fullSteps, fastSteps;
static uint32_t rng = 43;
static unsigned pick( unsigned limit ) {
	rng = rng * 1664525u + 1013904223u;
	return (rng >> 8) % limit;
}

static void insert( Node *n, float time ) {
	Node **baseline = &head;
	while ( *baseline && time >= (*baseline)->time ) {
		++fullSteps;
		baseline = &(*baseline)->next;
	}
	Node *mark = hints.prior( time );
	Node **fast = mark ? &mark->next : &head;
	while ( *fast && time >= (*fast)->time ) {
		++fastSteps;
		fast = &(*fast)->next;
	}
	// Check the exact predecessor link, including equal deadlines.
	assert( fast == baseline );
	n->time = time;
	n->next = *fast;
	*fast = n;
	hints.remember( n, time );
}

int main() {
	hints.reset();
	for ( unsigned i = 0; i < 512; ++i ) insert( &pool[i], pick(40) * 0.05f );
	for ( unsigned i = 0; i < 70000; ++i ) {
		if ( i % 331 == 0 ) {
			// A reschedule can leave an unordered suffix.
			hints.reset();
			pool[pick(512)].time += pick(2) ? -3.f : 3.f;
		}
		Node **slot = &head;
		unsigned pos = pick(512);
		while ( pos-- ) slot = &(*slot)->next;
		Node *removed = *slot;
		hints.forget( removed, removed->time );
		*slot = removed->next;
		float when = ((int)pick(100) - 5) * 0.05f + (i / 8192) * 4.f;
		if ( i % 17 == 0 ) when = nextafterf( when, INFINITY );
		if ( i % 2111 == 0 ) when = NAN;
		if ( i % 5333 == 0 ) when = INFINITY;
		if ( i % 631 == 0 ) when = -1.e20f;
		insert( removed, when );
	}
	assert( fastSteps < fullSteps );
	printf("Post queue positions matched, %u of %u forward steps\n", fastSteps, fullSteps );
}
