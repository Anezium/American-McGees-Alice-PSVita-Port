// SPDX-License-Identifier: GPL-2.0-only
#include "save_slots.h"
#include <cassert>
#include <string>

int main() {
	VitaSaveSlots slots;
	char name[64];
	auto rebuild = [&]( std::vector<std::string> files ) {
		slots.rebuild( files.size(), [&]( int row ) { return files.at( row - 1 ); } );
	};
	rebuild( {} );
	assert( slots.lastPage() == 0 && !slots.row( 1 ) );
	assert( slots.nameForSave( 4, nullptr, name, sizeof( name ) ) );
	assert( !strcmp( name, "vita_slot_0004" ) );
	rebuild( { name } );
	assert( !slots.row( 1 ) && slots.row( 4 ) == 1 && !slots.row( 5 ) );

	// Legacy filenames and autosaves can sort on either side of fixed slots.
	rebuild( { "gvillage0000", "vita_slot_0002", "vita_slot_0006", "wforest0001" } );
	assert( slots.row( 1 ) == 1 && slots.row( 2 ) == 2 && slots.row( 3 ) == 4 );
	assert( !slots.row( 4 ) && slots.row( 6 ) == 3 && slots.lastPage() == 1 );
	assert( slots.nameForSave( 3, "wforest0001", name, sizeof( name ) ) );
	assert( !strcmp( name, "wforest0001" ) );
	assert( slots.nameForSave( 7, nullptr, name, sizeof( name ) ) );
	assert( !strcmp( name, "vita_slot_0007" ) );
	rebuild( { "vita_slot_0002", name } );
	assert( !slots.row( 1 ) && slots.row( 2 ) == 1 && !slots.row( 6 ) && slots.row( 7 ) == 2 );
	assert( !slots.row( 8 ) && !slots.row( 0 ) );
	rebuild( { name } );
	assert( !slots.row( 2 ) && slots.row( 7 ) == 1 );
	assert( slots.number( "vita_slot_0000" ) == 0 && slots.number( "vita_slot_9999" ) == 0 );
	assert( !slots.number( "vita_slot_01" ) && !slots.number( "vita_slot_00a1" ) );
	assert( !slots.nameForSave( 0, nullptr, name, sizeof( name ) ) );
	assert( !slots.nameForSave( 4096, nullptr, name, sizeof( name ) ) );
}
