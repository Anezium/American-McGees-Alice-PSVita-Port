// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Keep the full diagnostics without issuing one memory-card write per
// console line. Producers own one page under the log mutex. The writer
// owns the other until it signals idle. A zero-byte handoff means EOF.
enum { LOG_PAGE = 16384 };
static struct {
	SceUID thread, idle, work;
	char page[2][LOG_PAGE];
	unsigned slot, used;
	atomic_uint published;
} writer = { .thread = -1 };

static void log_write( const char *p, unsigned n ) {
	while ( n ) {
		int w = sceIoWrite( logFile, p, n );
		if ( w <= 0 ) return;
		p += w;
		n -= w;
	}
}

static int log_main( SceSize size, void *arg ) {
	(void)size;
	(void)arg;
	unsigned slot = 0;
	for ( ;; ) {
		if ( sceKernelWaitSema( writer.work, 1, NULL ) < 0 ) return -1;
		unsigned n = atomic_load_explicit( &writer.published, memory_order_acquire );
		if ( !n ) return 0;
		log_write( writer.page[slot], n );
		slot ^= 1;
		sceKernelSignalSema( writer.idle, 1 );
	}
}

static void log_start( void ) {
	writer.slot = writer.used = 0;
	writer.idle = sceKernelCreateSema( "LogIdle", 0, 1, 1, NULL );
	if ( writer.idle < 0 ) return;
	writer.work = sceKernelCreateSema( "LogWork", 0, 0, 1, NULL );
	if ( writer.work >= 0 ) {
		writer.thread = sceKernelCreateThread( "AliceLog", log_main, 0x10000110, 32768, 0, 0, NULL );
		if ( writer.thread >= 0 ) {
			if ( sceKernelStartThread( writer.thread, 0, NULL ) >= 0 ) return;
			sceKernelDeleteThread( writer.thread );
		}
		writer.thread = -1;
		sceKernelDeleteSema( writer.work );
	}
	sceKernelDeleteSema( writer.idle );
}

static void log_submit( void ) {
	// A full page applies backpressure instead of dropping a warning.
	sceKernelWaitSema( writer.idle, 1, NULL );
	atomic_store_explicit( &writer.published, writer.used, memory_order_release );
	writer.used = 0;
	writer.slot ^= 1;
	sceKernelSignalSema( writer.work, 1 );
}

static void log_append( const char *s, unsigned bytes ) {
	if ( writer.thread < 0 ) {
		log_write( s, bytes );
		return;
	}
	while ( bytes ) {
		unsigned n = LOG_PAGE - writer.used;
		if ( n > bytes ) n = bytes;
		memcpy( writer.page[writer.slot] + writer.used, s, n );
		writer.used += n;
		bytes -= n;
		s += n;
		if ( writer.used == LOG_PAGE ) log_submit();
	}
}

static void log_close( void ) {
	if ( writer.thread < 0 ) return;
	if ( writer.used ) log_submit();
	log_submit();
	sceKernelWaitThreadEnd( writer.thread, NULL, NULL );
	sceKernelDeleteThread( writer.thread );
	sceKernelDeleteSema( writer.work );
	sceKernelDeleteSema( writer.idle );
	writer.thread = -1;
}
