// SPDX-License-Identifier: GPL-2.0-only
#ifndef ALICE_VITA_ARCHIVE_H
#define ALICE_VITA_ARCHIVE_H

#include <stdint.h>
#include <string.h>

static inline unsigned VitaArchivePointer( char *out, int named, unsigned serial, int index );

// Archive version 1 serializes individual fields through the game's file
// interface. Track the logical end independently of disk/file-buffer
// writes. Most nested object lengths are still in the open page.
class VitaArchivePage {
	unsigned char block[4096];
	unsigned char *bytes;
	unsigned limit;
	VitaArchivePage( const VitaArchivePage & ) = delete;
	VitaArchivePage &operator=( const VitaArchivePage & ) = delete;
	unsigned used;
	// Only advance the file offset on a flush. The hot field writer only
	// needs to maintain the page cursor, including unaligned fields.
	size_t start;
public:
	VitaArchivePage() : bytes(block), limit(sizeof(block)), used(0), start(0) {}

	void Reset() {
		bytes = block;
		limit = sizeof(block);
		used = 0;
		start = 0;
	}

	// A new memory-backed file can supply the first page itself. Writes
	// are still private until the ordinary flush, including size fixups.
	void BeginFile( unsigned char *first, unsigned size ) {
		Reset();
		if ( first && size >= sizeof(block) ) {
			bytes = first;
			limit = size;
		}
	}
	size_t Position() const { return start + used; }
	unsigned Buffered() const { return used; }

	bool Patch32( size_t offset, uint32_t value ) {
		if ( offset < start || offset > Position() || Position() - offset < 4 )
			return false;
		memcpy( bytes + (offset - start), &value, 4 );
		return true;
	}

	template<typename Write>
	void Flush( Write write ) {
		if ( used ) {
			write( bytes, used );
			// A later write may grow or seek the file. Do not retain any
			// borrowed address, even for the final class-count patch.
			bytes = block;
			limit = sizeof(block);
			start += used;
			used = 0;
		}
	}

	// A bounded record is emitted whole or left to the ordinary writer.
	template<typename Write, typename Pack>
	bool Record( unsigned bound, Write write, Pack pack ) {
		if ( bound > sizeof(block) ) return false;
		if ( bound > limit - used ) Flush( write );
		used += pack( bytes + used );
		return true;
	}

	template<typename Write>
	void Append( const void *src, size_t count, Write write ) {
		if ( count > limit - used ) {
			Flush( write );
			if ( count > sizeof(block) ) {
				write( src, count );
				start += count;
				return;
			}
		}
		if ( count ) {
			if ( count == 4 ) memcpy( bytes + used, src, 4 );
			else if ( count == 8 ) memcpy( bytes + used, src, 8 );
			else if ( count == 12 ) memcpy( bytes + used, src, 12 );
			else memcpy( bytes + used, src, count );
			used += count;
		}
	}

	// A null pointer has no name or sequence number. Scripts keep thousands
	// of empty register slots. Emit complete version-1 records a page at a
	// time, including when a preceding name leaves the cursor unaligned.
	template<typename Write>
	void NullRun( unsigned count, int nullIndex, Write write ) {
		const int record[2] = { 0, nullIndex };
		static_assert( sizeof(record) == 8, "archive pointer field size" );
		while ( count ) {
			if ( limit - used < sizeof(record) ) Flush( write );
			unsigned n = (limit - used) / sizeof(record);
			if ( n > count ) n = count;
			for ( unsigned i = 0; i < n; ++i )
				memcpy( bytes + used + i * sizeof(record), record, sizeof(record) );
			used += n * sizeof(record);
			count -= n;
		}
	}

	template<typename Write>
	void NamedPointer( unsigned serial, int index, Write write ) {
		// 3 integer fields, "none", then up to 10 decimal digits.
		if ( limit - used < 26 ) Flush( write );
		unsigned n = VitaArchivePointer( (char *)bytes + used, 1, serial, index );
		used += n;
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

	void PrepareLevel() {
		if ( capacity ) return;
		slots = new int[8192]();
		capacity = 8192;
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
static inline unsigned VitaArchivePointer( char *out, int named,
                                          unsigned serial, int index ) {
	static_assert( sizeof(int) == 4, "archive field size" );
	memcpy( out, &named, 4 );
	unsigned cursor = 4;
	// Savegame pointer serials start at zero. Most fit in two pairs of
	// decimal digits. Keep the general encoder for larger counters.
	if ( named && serial < 10000 ) {
		static const char pairs[] =
			"00010203040506070809101112131415161718192021222324"
			"25262728293031323334353637383940414243444546474849"
			"50515253545556575859606162636465666768697071727374"
			"75767778798081828384858687888990919293949596979899";
		const unsigned high = serial / 100;
		const unsigned low = serial % 100;
		unsigned length = 4;
		memcpy( out + 8, "none", 4 );
		if ( high >= 10 ) {
			memcpy( out + 12, pairs + high * 2, 2 );
			length += 2;
		} else if ( high ) {
			out[12] = '0' + high;
			++length;
		}
		if ( serial >= 10 ) {
			memcpy( out + 8 + length, pairs + low * 2, 2 );
			length += 2;
		} else {
			out[12] = '0' + serial;
			++length;
		}
		memcpy( out + 4, &length, 4 );
		cursor = 8 + length;
	} else if ( named ) {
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
