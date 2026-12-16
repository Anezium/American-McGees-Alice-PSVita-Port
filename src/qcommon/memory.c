#include "q_shared.h"
#include "qcommon.h"

#define	ZONEID	0xfacc2

typedef struct memblock_s {
	int					size;
	struct memblock_s	*prev;
	struct memblock_s	*next;
	int					id;
} memblock_t;

static memblock_t	mem_blocks[ TAG_NUM_TOTAL_TAGS ];

/*
========================
Z_Free
========================
*/
void Z_Free( void *ptr ) {
	memblock_t	*block;

	if ( !ptr ) {
		Com_Error( ERR_DROP, "Z_Free: NULL pointer" );
	}

	block = (memblock_t *) ( (byte *)ptr - sizeof(memblock_t));
	if (block->id != ZONEID) {
		Com_Error( ERR_FATAL, "Z_Free: freed a pointer without ZONEID" );
	}

	// check the memory trash tester
	if ( *(int *)((byte *)block + block->size - 4 ) != ZONEID ) {
		Com_Error( ERR_FATAL, "Z_Free: memory block wrote past end" );
	}

	block->prev->next = block->next;
	block->next->prev = block->prev;
	block->prev = block->next = block;
	free( block );
}

/*
================
Z_FreeTags
================
*/
void Z_FreeTags( int tag ) {
	memblock_t	*block, *next;

	for ( block = mem_blocks[ tag ].next ; block != &mem_blocks[ tag ] ; block = next ) {
		next = block->next;
		Z_Free( (byte *)block + sizeof(memblock_t) );
	}
	mem_blocks[ tag ].prev = &mem_blocks[ tag ];
	mem_blocks[ tag ].next = &mem_blocks[ tag ];
}

/*
================
Z_TagMalloc
================
*/
void *Z_TagMalloc( int size, int tag ) {
	memblock_t	*block;

	if ( size <= 0 ) {
		Com_DPrintf( "Z_TagMalloc: Negative or zero size %i tag %i\n", size, tag );
		return NULL;
	}

	if ( !tag ) {
		Com_Error( ERR_FATAL, "Z_TagMalloc: tried to use a 0 tag" );
	}

	size += sizeof(memblock_t);	// account for size of block header
	size += 4;					// space for memory trash tester
	size = (size + 3) & ~3;		// align to 32 bit boundary

	block = malloc( size );
	if ( !block ) {
#ifdef ALICE_VITA
		// Com_Error shuts down the client and server before reporting a
		// fatal error. That teardown can itself allocate from this heap.
		Sys_Error( "Z_TagMalloc: failed on allocation of %i bytes (tag %i)", size, tag );
#else
		Com_Error( ERR_FATAL, "Z_TagMalloc: failed on allocation of %i bytes", size );
#endif
		return NULL;
	}

	block->size = size;
	block->id = ZONEID;
	block->next = &mem_blocks[ tag ];
	block->prev = mem_blocks[ tag ].prev;
	mem_blocks[ tag ].prev->next = block;
	mem_blocks[ tag ].prev = block;

	// marker for memory trash testing
	*(int *)((byte *)block + block->size - 4) = ZONEID;

	return (void *) ((byte *)block + sizeof(memblock_t));
}

/*
========================
Z_CheckHeap
========================
*/
void Z_CheckHeap( void ) {
	int			i;
	memblock_t	*block;

	for ( i = 0 ; i < TAG_NUM_TOTAL_TAGS ; i++ ) {
		for ( block = mem_blocks[ i ].next ; block != &mem_blocks[ i ] ; block = block->next ) {
			if ( *(int *)((byte *)block + block->size - 4 ) != ZONEID ) {
				Com_Error( ERR_FATAL, "Z_CheckHeap: memory block wrote past end" );
			}
		}
	}
}

void Z_TouchMemory( void ) {
	int			start, end;
	int			i, j;
	int			sum;
	memblock_t	*block;

	Z_CheckHeap();

	start = Sys_Milliseconds();

	sum = 0;

	for ( i = 0 ; i < TAG_NUM_TOTAL_TAGS ; i++ ) {
		for ( block = mem_blocks[ i ].next ; block != &mem_blocks[ i ] ; block = block->next ) {
			for ( j = 0 ; j < block->size >> 2 ; j += 64 ) {
				sum += ((int *)block)[j];
			}
		}
	}

	end = Sys_Milliseconds();

	if ( developer->integer == 2 ) {
		Com_DPrintf( "Com_TouchMemory: %i kbytes %i msec\n", sum * 4 / 1024, end - start );
	}
}

void Z_Meminfo_f( void ) {
	int			i;
	int			blocks, totalBlocks;
	int			size, totalSize;
	memblock_t	*block;

	totalBlocks = 0;
	totalSize = 0;

	Com_Printf( "-------------------------------------------\n" );

	for ( i = 1 ; i < TAG_NUM_TOTAL_TAGS ; i++ ) {
		blocks = 0;
		size = 0;
		for ( block = mem_blocks[ i ].next ; block != &mem_blocks[ i ] ; block = block->next ) {
			size += block->size;
			blocks++;
			if ( Cmd_Argc() != 1 ) {
				Com_Printf( "block: %p size: %i", block, block->size );
			}
		}
		Com_Printf( "%6i Kbytes in %6i blocks in ", size / 1024, blocks );
		switch ( i ) {
		case TAG_GENERAL:
			Com_Printf( "general memory pool.\n" );
			break;
		case TAG_BOTLIB:
			Com_Printf( "botlib memory pool.\n" );
			break;
		case TAG_RENDERER:
			Com_Printf( "renderer memory pool.\n" );
			break;
		case TAG_GAME:
			Com_Printf( "game memory pool.\n" );
			break;
		case TAG_CGAME:
			Com_Printf( "cgame memory pool.\n" );
			break;
		case TAG_CLIENT:
			Com_Printf( "client memory pool.\n" );
			break;
		case TAG_TIKI:
			Com_Printf( "tiki memory pool.\n" );
			break;
		case TAG_STRINGS_AND_COMMANDS:
			Com_Printf( "strings and commands memory pool.\n" );
			break;
		case TAG_SOUND:
			Com_Printf( "sound memory pool.\n" );
			break;
		case TAG_STATIC:
			Com_Printf( "static memory pool.\n" );
			break;
		case TAG_STATIC_RENDERER:
			Com_Printf( "static renderer memory pool.\n" );
			break;
		case TAG_TEMP:
			Com_Printf( "temporary memory pool.\n" );
			break;
		default:
			Com_Error( ERR_FATAL, "Z_MemInfo: unknown memory pool\n" );
			break;
		}
		totalBlocks += blocks;
		totalSize += size;
	}

	Com_Printf( "\n%6.2f megabytes in %6i blocks in all memory pools\n", totalSize / ( 1024.0 * 1024.0 ), totalBlocks );
}

void Z_InitMemory( void ) {
	int		i;

	Com_Memset( mem_blocks, 0, sizeof( mem_blocks ) );
	for ( i = 0 ; i < TAG_NUM_TOTAL_TAGS ; i++ ) {
		mem_blocks[ i ].prev = &mem_blocks[ i ];
		mem_blocks[ i ].next = &mem_blocks[ i ];
	}

	Cmd_AddCommand( "meminfo", Z_Meminfo_f );
}

void Z_Shutdown( void ) {
	int		i;

	Z_CheckHeap();

	for ( i = 0 ; i < TAG_NUM_TOTAL_TAGS ; i++ ) {
		Z_FreeTags( i );
	}
}

/*
=================
Hunk_Alloc

Allocate permanent (until the hunk is cleared) memory
=================
*/
void *Hunk_Alloc( int size ) {
	void	*buf;

	buf = Z_TagMalloc( size, TAG_STATIC );
	Com_Memset( buf, 0, size );
	return buf;
}

/*
=================
Hunk_Clear

The server calls this before shutting down or loading a new map
=================
*/
void Hunk_Clear( void ) {
	Z_FreeTags( TAG_STATIC );
}

void *Hunk_AllocateTempMemory( int size ) {
	return Z_TagMalloc( size, TAG_TEMP );
}

/*
==================
Hunk_FreeTempMemory
==================
*/
void Hunk_FreeTempMemory( void *buf ) {
	Z_Free( buf );
}

void Hunk_ClearTempMemory( void ) {
	Z_FreeTags( TAG_TEMP );
}

/*
===================
Hunk_SetMark

The server calls this after the level and game VM have been loaded
===================
*/
void Hunk_SetMark( void ) {
}

/*
===============
Com_TouchMemory

Touch all known used data to make sure it is paged in
===============
*/
void Com_TouchMemory( void ) {
	Z_TouchMemory();
}

/*
========================
Z_Malloc
========================
*/
void *Z_Malloc( int size ) {
	void	*buf;

	buf = Z_TagMalloc( size, TAG_GENERAL );
	Com_Memset( buf, 0, size );
	return buf;
}
