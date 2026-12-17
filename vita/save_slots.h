// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <cstdio>
#include <cstring>
#include <vector>

// UIListCtrl rows are dense and one-based. The six pictured slots on each
// page can have holes. Only new manual saves encode their position.
class VitaSaveSlots {
	std::vector<int> rows;
public:
	enum { pageSize = 6, limit = 4095 }; // FS_ListFiles limit

	static int number( const char *name ) {
		if ( strncmp( name, "vita_slot_", 10 ) || strlen( name + 10 ) != 4 ) return 0;
		int n = 0;
		for ( const char *p = name + 10; *p; ++p ) {
			if ( *p < '0' || *p > '9' ) return 0;
			n = 10 * n + *p - '0';
		}
		return n <= limit ? n : 0;
	}

	static bool nameForSave( int slot, const char *existing, char *out, size_t size ) {
		if ( slot < 1 || slot > limit ) return false;
		int n = existing ? snprintf( out, size, "%s", existing )
		                 : snprintf( out, size, "vita_slot_%04d", slot );
		return n > 0 && (size_t)n < size;
	}

	// Reserve explicit slots before placing old saves and automatic saves
	// in filename order. Updating a timestamp must not move an overwrite.
	template<class Name>
	void rebuild( int count, Name name ) {
		rows.clear();
		for ( int i = 1; i <= count; ++i ) {
			int slot = number( name( i ).c_str() );
			if ( !slot ) continue;
			if ( slot > (int)rows.size() ) rows.resize( slot );
			rows[slot - 1] = i;
		}
		int next = 0;
		for ( int i = 1; i <= count; ++i ) {
			if ( number( name( i ).c_str() ) ) continue;
			while ( next < (int)rows.size() && rows[next] ) ++next;
			if ( next == (int)rows.size() ) rows.push_back( i );
			else rows[next] = i;
		}
	}

	int row( int slot ) const {
		return slot > 0 && slot <= (int)rows.size() ? rows[slot - 1] : 0;
	}

	int lastPage() const {
		// A full page must still allow the first empty slot on the next.
		return (int)rows.size() / pageSize;
	}
};
