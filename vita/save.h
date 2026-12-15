// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// All calls into this interface are from the game thread.
void Vita_SaveInit( int (*capture)( void *pixels, unsigned bytes ) );
void Vita_SaveBegin( const char *name );
int Vita_SaveBuffer( const char *relative );
int Vita_SaveTake( const char *relative, void *memory, int size );
int Vita_SaveThumbnail( const char *relative, int sourceWidth, int width, int height );
int Vita_SaveEnd( int ok );
void Vita_SaveBarrier( const char *relative );
void Vita_SavePoll( void );
