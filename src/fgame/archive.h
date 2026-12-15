//-----------------------------------------------------------------------------
//
// Copyright (C) 1997 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Class for archiving objects
//

#ifndef __ARCHIVE_H__
#define __ARCHIVE_H__

#include "g_local.h"
#include "class.h"
#include "container.h"
#include "str.h"
#include "listener.h"
#ifdef ALICE_VITA
#include "vita_archive.h"
#endif

#define ARCHIVE_NULL_POINTER ( -654321 )
#define ARCHIVE_POINTER_VALID ( 0 )
#define ARCHIVE_POINTER_NULL ( ARCHIVE_NULL_POINTER )

#define ARCHIVE_WRITE 0
#define ARCHIVE_READ  1

enum {
	pointer_fixup_normal,
	pointer_fixup_safe
};

typedef struct pointer_fixup_t {
	void **ptr;
	int    index;
	int    type;
	str    name;
} pointer_fixup_t;

class FileRead : public Class {
protected:
	str    filename;
	size_t length;
	byte  *buffer;
	byte  *pos;

public:
	CLASS_PROTOTYPE( FileRead );

	FileRead();
	~FileRead();
	void        Close( void );
	const char *Filename( void );
	size_t      Length( void );
	size_t      Pos( void );
	qboolean    Seek( size_t newpos );
	qboolean    Open( const char *name );
	qboolean    Read( void *dest, size_t size );
};

class Archiver : public Class {
private:
	Container<Class *>           classpointerList;
#ifdef ALICE_VITA
	VitaArchiveIndex             pointerIndex;
	VitaArchivePage              page;
	ClassDef                    *lastDefinition = NULL;
	qboolean                     lastIsEntity = qfalse;
	size_t                       lastNameLength = 0;
	void WritePointer( Class *obj, int &counter );
#endif
	void WriteBytes( const void *data, size_t size );
	void FlushBytes();
	long WritePosition();
	Container<pointer_fixup_t *> fixupList;

protected:
	str          filename;
	qboolean     fileerror;
	fileHandle_t file;
	FileRead     readfile;
	int          archivemode;
	int          numclassespos;
	qboolean     harderror;
	int          num_safepointers;
	int          num_objectpointers;

	void   CheckRead( void );
	void   CheckType( int type );
	int    ReadType( void );
	size_t ReadSize( void );
	void   CheckSize( int type, size_t size );
	void   ArchiveData( int type, void *data, size_t size );

	void CheckWrite( void );
	void WriteType( int type );
	void WriteSize( size_t size );

public:
	CLASS_PROTOTYPE( Archiver );

	Archiver();
	~Archiver();
	void FileError( const char *fmt, ... );
	void Close( void );

	qboolean Read( str &name, qboolean harderror = qtrue );
	qboolean Read( const char *name, qboolean harderror = qtrue );
	Class   *ReadObject( void );

	qboolean Create( str &name, qboolean harderror = qtrue );
	qboolean Create( const char *name, qboolean harderror = qtrue );

	qboolean NoErrors( void );

	void     ArchiveShort( short *num );
	void     ArchiveObject( Class *obj );
	void     ArchiveRaw( void *data, size_t size );
	void     ArchiveEvent( Event *ev );
	void     ArchiveEventPointer( Event **ev );
	qboolean Loading( void );
	qboolean Saving( void );
	void     ArchiveFloat( float *num );
	void     ArchiveString( str *string );
	void     ArchiveVector( Vector *vec );
	void     ArchiveInteger( int *num );
	void     ArchiveBoolean( qboolean *boolean );
	void     ArchiveObjectPointer( Class **ptr );
#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
	void     WriteNullPointers( unsigned count );
#endif
	void     ArchiveSafePointer( SafePtrBase *ptr );
	void     ArchiveBool( bool *boolean );
	void     ArchiveUnsigned( unsigned *unum );
	void     ArchiveByte( byte *num );
	void     ArchiveChar( char *ch );
	void     ArchiveUnsignedShort( unsigned short *num );
	void     ArchiveVec3( vec3_t vec );
	void     ArchiveVec4( vec4_t vec );
};

inline qboolean Archiver::Read( str &name, qboolean harderror ) {
	return Read( name.c_str(), harderror );
}

inline qboolean Archiver::Create( str &name, qboolean harderror ) {
	return Create( name.c_str(), harderror );
}

inline qboolean Archiver::NoErrors( void ) {
	return (qboolean)( !fileerror );
}

inline qboolean Archiver::Loading( void ) {
	return (qboolean)( archivemode == ARCHIVE_READ );
}

inline qboolean Archiver::Saving( void ) {
	return (qboolean)( archivemode == ARCHIVE_WRITE );
}

template <>
inline void Container<str>::Archive( Archiver &arc ) {
	int i, num;

	if ( arc.Loading() ) {
		ClearObjectList();
		arc.ArchiveInteger( &num );
		Resize( num );
	} else {
		num = numobjects;
		arc.ArchiveInteger( &num );
	}
	for ( i = 1; i <= num; i++ ) {
		arc.ArchiveString( AddressOfObjectAt( i ) );
	}
}

template <>
inline void Container<int>::Archive( Archiver &arc ) {
	int i, num;

	if ( arc.Loading() ) {
		ClearObjectList();
		arc.ArchiveInteger( &num );
		Resize( num );
	} else {
		num = numobjects;
		arc.ArchiveInteger( &num );
	}
	for ( i = 1; i <= num; i++ ) {
		arc.ArchiveInteger( AddressOfObjectAt( i ) );
	}
}

#define ArchiveEnum( thing, type )  \
   {                                \
   int tempInt;                     \
                                    \
   tempInt = ( int )( thing );      \
   arc.ArchiveInteger( &tempInt );  \
   ( thing ) = ( type )tempInt;     \
   }

#endif /* archive.h */
