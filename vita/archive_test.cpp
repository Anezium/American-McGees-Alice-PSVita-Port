// SPDX-License-Identifier: GPL-2.0-only
#include "../src/fgame/vita_archive.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <random>
#include <algorithm>

struct Objects {
	std::vector<int *> entries;
	int NumObjects() { return (int)entries.size(); }
	int *ObjectAt( int i ) { return entries.at(i - 1); }
	int AddObject( int *p ) {
		entries.push_back( p );
		return NumObjects();
	}
};

static void check_pages() {
	std::vector<unsigned char> expected, actual;
	size_t pos = 0;
	unsigned writes = 0;
	VitaArchivePage page;
	auto write = [&]( const void *p, size_t n ) {
		if ( pos+n > actual.size() ) actual.resize(pos+n);
		memcpy(actual.data()+pos, p, n);
		pos += n;
		++writes;
	};
	std::mt19937 rnd( 20261215 );
	unsigned char source[8193];
	for ( unsigned char &b : source ) b = (unsigned char)rnd();
	for ( int i = 0; i < 200; ++i ) {
		size_t start = expected.size();
		for ( int j = 0; j < 1024; ++j ) {
			static const unsigned sizes[] = { 0, 1, 4, 12, 16, 4095, 4096, 4097, 8192 };
			size_t n = j < 9 ? sizes[j] : (j & 7) ? 4 : rnd() % 24;
			page.Append( source + 1, n, write );
			expected.insert( expected.end(), source + 1, source + 1 + n );
		}
		page.Flush( write );
		assert( pos == expected.size() );
		unsigned length = (unsigned)(pos - start);
		pos = start + 1;
		page.Append( &length, 4, write );
		page.Flush( write );
		memcpy( expected.data() + pos - 4, &length, 4 );
		pos = expected.size();
	}
	assert( writes < 4000 && actual == expected );
	std::printf( "PASS: %zu archived bytes, %u writes including object lengths\n", actual.size(), writes );
}

static void check_nested() {
	VitaArchivePage page;
	std::vector<unsigned char> expected, actual;
	std::mt19937 rnd( 20261215 );
	unsigned local = 0, remote = 0;
	auto write = [&]( const void *data, size_t n ) {
		const auto *p = static_cast<const unsigned char *>(data);
		actual.insert( actual.end(), p, p + n );
	};
	auto append = [&]( const void *data, size_t n ) {
		const auto *p = static_cast<const unsigned char *>(data);
		expected.insert( expected.end(), p, p + n );
		page.Append( p, n, write );
		assert( page.Position() == expected.size() );
		assert( page.Buffered() + actual.size() == page.Position() );
	};
	auto patch = [&]( size_t pos ) {
		uint32_t n = expected.size() - pos - 4;
		memcpy( expected.data() + pos, &n, 4 );
		if ( page.Patch32( pos, n ) ) ++local;
		else {
			++remote;
			page.Flush( write );
			memcpy( actual.data() + pos, &n, 4 );
		}
	};
	unsigned char bytes[8201] = {};
	for ( int i = 0; i < 250; ++i ) {
		page.Reset();
		actual.clear();
		expected.clear();
		append( bytes, 4093 + (i % 7) );
		size_t root = page.Position();
		append( bytes, 4 );
		for ( int j = 0; j < 80; ++j ) {
			size_t start = page.Position();
			append( bytes, 4 );
			append( bytes, (j == 25) ? sizeof(bytes) : rnd() % 192 );
			patch( start );
		}
		patch( root );
		assert( !page.Patch32( page.Position()-3, 0 ) );
		assert( !page.Patch32( page.Position()+1, 0 ) );
		page.Flush( write );
		assert( actual == expected );
	}
	assert( local > 19000 && remote >= 500 );
	std::printf( "PASS: %u nested size patches in page, %u in file\n", local, remote );
}

static void check_empty_registers() {
	const int nullIndex = -654321;
	std::vector<unsigned char> expected, actual;
	VitaArchivePage page;
	auto write = [&]( const void *data, size_t n ) {
		auto p = static_cast<const unsigned char *>(data);
		actual.insert( actual.end(), p, p + n );
	};
	unsigned char bytes[4096] = {};
	for ( unsigned offset = 4087; offset <= 4096; ++offset ) {
		page.Reset();
		actual.clear();
		expected.assign( offset, 0 );
		page.Append( bytes, offset, write );
		unsigned seq = 0;
		for ( unsigned n : { 0u, 1u, 511u, 512u, 513u, 16384u, 9u } ) {
			char wire[32];
			unsigned len = VitaArchivePointer( wire, 0, seq, nullIndex );
			for ( unsigned i = 0; i < n; ++i ) expected.insert( expected.end(), wire, wire + len );
			page.NullRun( n, nullIndex, write );
			len = VitaArchivePointer( wire, 1, seq, 1 );
			page.NamedPointer( seq++, 1, write );
			expected.insert( expected.end(), wire, wire + len );
			assert( page.Position() == expected.size() );
			assert( page.Position() == actual.size() + page.Buffered() );
		}
		page.Flush( write );
		assert( actual == expected );
	}
	std::puts( "PASS: sparse 16384-register archives at ten page boundaries" );
}

// A record may patch its own length without leaving the current page.
// A surrounding record can still need a fixup in an already flushed page.
static void check_whole_records() {
	VitaArchivePage page;
	std::vector<unsigned char> expected, actual;
	auto write = [&]( const void *data, size_t n ) {
		auto p = static_cast<const unsigned char *>(data);
		actual.insert( actual.end(), p, p + n );
	};
	unsigned char bytes[4096] = {};
	for ( unsigned offset : { 0u, 1u, 4092u, 4093u, 4095u, 4096u } ) {
		page.Reset();
		actual.clear();
		expected.assign( offset, 0 );
		page.Append( bytes, offset, write );
		unsigned calls = 0;
		auto pack = [&]( unsigned char *p ) {
			++calls;
			uint32_t n = 0x8675309;
			memcpy( p, &n, sizeof(n) );
			return sizeof(n);
		};
		assert( !page.Record( 4097, write, pack ) );
		assert( !calls && !actual.size() && page.Position() == offset );
		for ( unsigned bound : { 4u, 4096u, 128u, 4u } ) {
			size_t start = page.Position();
			assert( page.Record( bound, write, pack ) );
			assert( page.Patch32( start, calls ) );
			expected.resize( start + 4 );
			memcpy( expected.data() + start, &calls, 4 );
			assert( page.Position() == expected.size() );
			assert( page.Position() == actual.size() + page.Buffered() );
		}
		page.Flush( write );
		assert( calls == 4 && actual == expected );
	}
	std::puts( "PASS: bounded v1 records, fallback and flush boundaries" );
}

int main() {
	check_whole_records();
	check_empty_registers();
	check_nested();
	check_pages();
	Objects actual;
	std::vector<int *> expected;
	int values[16384] = {};
	std::mt19937 rnd( 777u );
	VitaArchiveIndex lookup;
	lookup.PrepareLevel();
	for ( int i = 0; i < 100000; ++i ) {
		int *key = values + rnd() % 16384;
		auto it = std::find( expected.begin(), expected.end(), key );
		int want = (int)(it - expected.begin()) + 1;
		if ( it == expected.end() ) expected.push_back( key );
		if ( i == 991 || i == 45000 ) lookup.Clear();
		assert( lookup.Add( actual, key ) == want );
	}
	assert( actual.entries == expected );
	for ( unsigned seq : { 0u, 1u, 9u, 10u, 99u, 100u, 101u, 999u, 1000u,
	                       1001u, 1099u, 9999u, 10000u, 2147483647u } ) {
		for ( int named : { 0, 1 } ) {
			int id = named ? 2345 : -654321;
			char wire[32], reference[32];
			unsigned n = VitaArchivePointer( wire, named, seq, id );
			memcpy( reference, &named, 4 );
			unsigned cursor = 4;
			if ( named ) {
				int size = std::sprintf( reference + 8, "none%d", (int)seq );
				memcpy( reference + 4, &size, 4 );
				cursor += 4 + size;
			}
			memcpy( reference + cursor, &id, 4 );
			assert( n == cursor + 4 && !memcmp( wire, reference, n ) );
		}
	}
	std::puts( "PASS: 100000 pointer bindings, 28 version 1 records" );
}
