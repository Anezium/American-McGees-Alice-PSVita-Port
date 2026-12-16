// SPDX-License-Identifier: GPL-2.0-only
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <stdatomic.h>
#include <malloc.h>
#include "q_shared.h"
#include "qcommon.h"
#include "save.h"
#include "gxm/device.h"
#include "thumbnail.h"

// Keep the game snapshot on the main thread. The worker only owns frozen
// byte buffers, a copy of the framebuffer and names of previously unused
// files. The slot list is driven by the server header, published last.
enum { LEVEL, SHOT, HEADER, PARTS };
typedef struct {
	char relative[MAX_QPATH + 16], path[MAX_OSPATH];
	void *data;
	int bytes;
} Part;
static struct {
	Part part[PARTS];
	uint32_t *frame;
	int collecting, width, status;
	unsigned started;
} job;
static _Atomic int done;
static SceUID worker = -1;
static int (*copy_frame)( void *, unsigned );
extern int savegame_result;

void Vita_SaveInit( int (*capture)( void *, unsigned ) ) {
	copy_frame = capture;
}

static void discard( void ) {
	for ( int i = 0; i < PARTS; ++i ) free( job.part[i].data );
	free( job.frame );
	memset( &job, 0, sizeof(job) );
}

static int write_all( const Part *part ) {
	SceUID fd = sceIoOpen( part->path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_EXCL, 0666 );
	if ( fd < 0 ) return fd;
	int written = 0, status = 0;
	while ( written < part->bytes ) {
		int n = sceIoWrite( fd, (const char *)part->data + written, part->bytes - written );
		if ( n <= 0 ) {
			status = n ? n : -1;
			break;
		}
		written += n;
	}
	int closed = sceIoClose( fd );
	if ( !status ) status = closed;
	if ( status < 0 ) sceIoRemove( part->path );
	return status;
}

static int flush( SceSize size, void *arg ) {
	(void)size;
	(void)arg;
	if ( job.frame )
		Vita_Downsample( job.frame, AG_WIDTH, AG_HEIGHT, job.width, job.part[SHOT].data );
	for ( int i = 0; i < PARTS; ++i ) {
		job.status = write_all( &job.part[i] );
		if ( job.status < 0 ) {
			while ( i > 0 ) sceIoRemove( job.part[--i].path );
			break;
		}
	}
	atomic_store_explicit( &done, 1, memory_order_release );
	return 0;
}

static int finish( void ) {
	if ( worker >= 0 ) {
		if ( sceKernelWaitThreadEnd( worker, NULL, NULL ) < 0 )
			Sys_Error( "Vita save thread could not be joined" );
		sceKernelDeleteThread( worker );
		worker = -1;
	}
	int ok = job.status >= 0;
	if ( !ok ) {
		savegame_result = SAVE_NOSPACE;
		Com_Printf( "Could not write %s (0x%x)\n", job.part[LEVEL].relative, job.status );
	} else {
		// Sample before releasing the archive, frame and thumbnail.
		struct mallinfo heap = mallinfo();
		Com_Printf( "VITA: save committed %s ms=%u heap_used=%u arena=%u\n",
		            job.part[LEVEL].relative, (sceKernelGetProcessTimeLow() - job.started) / 1000,
		            (unsigned)heap.uordblks, (unsigned)heap.arena );
	}
	discard();
	return ok;
}

void Vita_SavePoll( void ) {
	if ( worker >= 0 && atomic_load_explicit( &done, memory_order_acquire ) ) finish();
}

void Vita_SaveBarrier( const char *relative ) {
	if ( worker >= 0 && (!relative || !strncasecmp( relative, "save", 4 )) ) finish();
}

void Vita_SaveBegin( const char *name ) {
	static const char *ext[PARTS] = { "sav", "tga", "ssv" };
	Vita_SaveBarrier( NULL );
	if ( job.collecting ) discard();
	if ( !copy_frame || !*name || strlen(name) >= MAX_QPATH ||
	     strpbrk( name, "/\\:" ) || strstr( name, ".." ) ) return;
	// Overwriting an existing save keeps the normal synchronous path.
	for ( int i = 0; i < PARTS; ++i ) {
		Part *p = &job.part[i];
		SceIoStat st;
		snprintf( p->relative, sizeof(p->relative), "save/%s.%s", name, ext[i] );
		snprintf( p->path, sizeof(p->path), VITA_DATA_DIR "/%s", p->relative );
		if ( sceIoGetstat( p->path, &st ) >= 0 ) return;
	}
	job.started = sceKernelGetProcessTimeLow();
	job.collecting = 1;
}

static Part *pending( const char *relative ) {
	if ( job.collecting ) {
		for ( int i = 0; i < PARTS; ++i )
			if ( !strcmp( relative, job.part[i].relative ) ) return &job.part[i];
	}
	return NULL;
}

int Vita_SaveBuffer( const char *relative ) {
	return pending( relative ) != NULL;
}

int Vita_SaveTake( const char *relative, void *memory, int size ) {
	Part *part = pending( relative );
	if ( !part ) return 0;
	free( part->data );
	part->data = memory;
	part->bytes = size;
	return 1;
}

int Vita_SaveThumbnail( const char *relative, int sourceWidth, int width, int height ) {
	if ( !copy_frame || width != THUMB_SIZE || height != THUMB_SIZE ||
	     sourceWidth <= 0 || sourceWidth > AG_WIDTH || pending(relative) != &job.part[SHOT] ||
	     job.frame || job.part[SHOT].data ) return 0;
	unsigned bytes = AG_WIDTH * AG_HEIGHT * 4;
	void *frame = memalign( 64, bytes );
	void *image = malloc( THUMB_BYTES );
	if ( !frame || !image || copy_frame( frame, bytes ) ) {
		free( frame );
		free( image );
		return 0;
	}
	job.frame = frame;
	job.width = sourceWidth;
	return Vita_SaveTake( relative, image, THUMB_BYTES );
}

int Vita_SaveEnd( int ok ) {
	if ( !job.collecting ) return ok;
	job.collecting = 0;
	for ( int i = 0; i < PARTS; ++i ) {
		if ( !ok || !job.part[i].data || job.part[i].bytes <= 0 ) {
			discard();
			return 0;
		}
	}
	atomic_store_explicit( &done, 0, memory_order_relaxed );
	worker = sceKernelCreateThread( "AliceSave", flush, 0x10000110, 65536, 0, 0, NULL );
	if ( worker >= 0 ) {
		if ( sceKernelStartThread( worker, 0, NULL ) >= 0 ) return 2;
		sceKernelDeleteThread( worker );
		worker = -1;
	}
	flush( 0, NULL );
	return finish();
}
