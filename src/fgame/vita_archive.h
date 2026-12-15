// SPDX-License-Identifier: GPL-2.0-only
#ifndef ALICE_VITA_ARCHIVE_H
#define ALICE_VITA_ARCHIVE_H

#include <stdint.h>
#include <string.h>

// Archive version 1 serializes individual fields through the game's file
// interface. Batch adjacent writes. The caller drains before seeks, tells
// and close, including the nested object length fixups.
class VitaArchivePage {
	unsigned char bytes[4096];
	unsigned used;
public:
	VitaArchivePage() : used(0) {}

	template<typename Write>
	void Flush( Write write ) {
		if ( used ) {
			write( bytes, used );
			used = 0;
		}
	}

	template<typename Write>
	void Append( const void *src, size_t count, Write write ) {
		if ( count > sizeof(bytes) - used ) {
			Flush( write );
			if ( count > sizeof(bytes) ) {
				write( src, count );
				return;
			}
		}
		if ( count ) {
			if ( count == 4 ) memcpy( bytes + used, src, 4 );
			else memcpy( bytes + used, src, count );
			used += count;
		}
	}
};

// Keep the archive's original 1-based encounter order. The table stores
// indices only, so growing the underlying list cannot invalidate a slot.
class VitaArchiveIndex {
	int *slots;
	unsigned capacity;

	static unsigned bucket( const void *value, unsigned count ) {
		uint32_t h = (uint32_t)( (uintptr_t)value >> 2 );
		h = (h ^ (h >> 16)) * 0x9e3779b1u;
		return (h ^ (h >> 16)) & (count - 1);
	}
	VitaArchiveIndex( const VitaArchiveIndex & ) = delete;
	VitaArchiveIndex &operator=( const VitaArchiveIndex & ) = delete;

public:
	VitaArchiveIndex() : slots( NULL ), capacity( 0 ) {}
	~VitaArchiveIndex() { delete[] slots; }

	void Clear() {
		delete[] slots;
		slots = NULL;
		capacity = 0;
	}

	template<typename List, typename T>
	int Add( List &objects, T *object ) {
		const int used = objects.NumObjects();
		if ( (unsigned)used >= capacity / 2 ) {
			unsigned size = capacity ? capacity * 2 : 256;
			while ( (unsigned)used >= size / 2 ) size *= 2;
			int *next = new int[size]();
			for ( int i = 1; i <= used; ++i ) {
				unsigned at = bucket( objects.ObjectAt(i), size );
				while ( next[at] ) at = (at + 1) & (size - 1);
				next[at] = i;
			}
			delete[] slots;
			slots = next;
			capacity = size;
		}
		unsigned at = bucket( object, capacity );
		while ( slots[at] ) {
			if ( objects.ObjectAt( slots[at] ) == object ) return slots[at];
			at = (at + 1) & (capacity - 1);
		}
		return slots[at] = objects.AddObject( object );
	}
};

// Archive version 1 records an int, optional length-prefixed "none%d"
// name, then an int index. There is no trailing NUL or field alignment.
static inline unsigned VitaArchivePointer( char (&out)[32], int named,
                                          unsigned serial, int index ) {
	static_assert( sizeof(int) == 4, "archive field size" );
	memcpy( out, &named, 4 );
	unsigned cursor = 4;
	if ( named ) {
		char digits[10];
		unsigned n = 0;
		do {
			digits[n++] = '0' + serial % 10;
			serial /= 10;
		} while ( serial );
		const unsigned length = n + 4;
		memcpy( out + cursor, &length, 4 );
		memcpy( out + cursor + 4, "none", 4 );
		cursor += 8;
		while ( n ) out[cursor++] = digits[--n];
	}
	memcpy( out + cursor, &index, 4 );
	return cursor + 4;
}

#endif
