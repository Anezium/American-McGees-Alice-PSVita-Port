//-----------------------------------------------------------------------------
//
// Copyright (C) 1997 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Class for archiving objects
//

#include "archive.h"
#ifdef ALICE_VITA
extern "C" unsigned char *FS_VitaBeginLevel( fileHandle_t, unsigned * );
#endif
#include "entity.h"
#include "level.h"
#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
#include "program.h"
#endif

enum {
	ARC_NULL,
	ARC_Vector,
	ARC_Vec3,
	ARC_Vec4,
	ARC_Integer,
	ARC_Unsigned,
	ARC_Byte,
	ARC_Char,
	ARC_Short,
	ARC_UnsignedShort,
	ARC_Float,
	ARC_Double,
	ARC_Boolean,
	ARC_String,
	ARC_Raw,
	ARC_Object,
	ARC_ObjectPointer,
	ARC_SafePointer,
	ARC_Event,
	ARC_EventPointer,
	ARC_Quat,
	ARC_Entity,
	ARC_Bool,
	ARC_NUMTYPES
};

static const char *typenames[] = {
	"NULL", "vector", "vec3", "vec4", "int", "unsigned", "byte", "char", "short", "unsigned short",
	"float", "double", "qboolean", "string", "raw data", "object", "objectpointer",
	"safepointer", "event", "eventpointer", "quaternion", "entity", "bool"
};

#define ArchiveHeader   ( *( int * )"ALICE" )
#define ArchiveVersion	1                       // This must be changed any time the format changes!
#define ArchiveInfo     "Alice Archive Version 1" // This must be changed any time the format changes!

#define ARCHIVE( func, type ) \
void Archiver::Archive##func( type *v ) { \
	ArchiveData( ARC_##func, v, sizeof( type ) ); \
}

ARCHIVE( Byte, byte );
ARCHIVE( Char, char );
ARCHIVE( Boolean, qboolean );
ARCHIVE( Bool, bool );

CLASS_DECLARATION( Class, FileRead, NULL ) {
	{ NULL, NULL }
};

FileRead::FileRead() {
	length = 0;
	buffer = NULL;
	pos = 0;
}

FileRead::~FileRead() {
	Close();
}

void FileRead::Close( void ) {
	if ( buffer ) {
		gi.Free( (void *)buffer );
		buffer = NULL;
	}

	filename = "";
	length = 0;
	pos = 0;
}

const char *FileRead::Filename( void ) {
	return filename.c_str();
}

size_t FileRead::Length( void ) {
	return length;
}

size_t FileRead::Pos( void ) {
	return pos - buffer;
}

qboolean FileRead::Seek( size_t newpos ) {
	if ( !buffer ) {
		return qfalse;
	}

	if ( newpos > length ) {
		return qfalse;
	}

	pos = buffer + newpos;

	return qtrue;
}

qboolean FileRead::Open( const char *name ) {
	byte *tempbuf;
	assert( name );

	assert( !buffer );
	Close();

	if ( !name ) {
		return qfalse;
	}

	length = gi.FS_ReadFile( name, (void **)&tempbuf, qtrue );
	if ( length == (size_t)( -1 ) ) {
		return qfalse;
	}
	// create our own space
	buffer = (byte *)gi.Malloc( length );
	// copy the file over to our space
	memcpy( buffer, tempbuf, length );
	// free the file
	gi.FS_FreeFile( tempbuf );

	filename = name;
	pos = buffer;

	return qtrue;
}

qboolean FileRead::Read( void *dest, size_t size ) {
	assert( dest );
	assert( buffer );
	assert( pos );

	if ( !dest ) {
		return qfalse;
	}

	if ( size <= 0 ) {
		return qfalse;
	}

	if ( size > length - ( pos - buffer ) ) {
		return qfalse;
	}

	memcpy( dest, pos, size );
	pos += size;

	return qtrue;
}

CLASS_DECLARATION( Class, Archiver, NULL ) {
	{ NULL, NULL }
};

Archiver::Archiver() {
	file = 0;
	fileerror = qfalse;
	harderror = qtrue;
	num_safepointers = 0;
	num_objectpointers = 0;
	assert( ( sizeof( typenames ) / sizeof( typenames[0] ) ) == ARC_NUMTYPES );
}

inline void Archiver::WriteBytes( const void *data, size_t size ) {
#ifdef ALICE_VITA
	page.Append( data, size, [this]( const void *p, size_t n ) { gi.FS_Write( p, n, file ); } );
#else
	gi.FS_Write( data, size, file );
#endif
}

inline void Archiver::FlushBytes() {
#ifdef ALICE_VITA
	page.Flush( [this]( const void *p, size_t n ) { gi.FS_Write( p, n, file ); } );
#endif
}

inline long Archiver::WritePosition() {
#ifdef ALICE_VITA
#ifdef ALICE_VITA_VERIFY_ARCHIVE
	if ( (size_t)gi.FS_FTell( file ) + page.Buffered() != page.Position() )
		FileError( "Archive write cursor mismatch." );
#endif
	return (long)page.Position();
#else
	FlushBytes();
	return gi.FS_FTell( file );
#endif
}

void Archiver::Close( void ) {
#ifdef ALICE_VITA
	pointerIndex.Clear();
#endif
	if ( file ) {
		if ( archivemode == ARCHIVE_WRITE ) {
			int numobjects;

			// write out the number of classpointers
			FlushBytes();
			gi.FS_FSeek( file, numclassespos, FS_SEEK_SET );
			numclassespos = gi.FS_FTell( file );
			numobjects = classpointerList.NumObjects();
			ArchiveInteger( &numobjects );
			FlushBytes();
		}

		gi.FS_FCloseFile( file );
		file = NULL;
	}

	readfile.Close();

	if ( archivemode == ARCHIVE_READ ) {
		int              i, num;
		Class           *classptr;
		pointer_fixup_t *fixup;

		num = fixupList.NumObjects();
		for ( i = 1; i <= num; i++ ) {
			fixup = fixupList.ObjectAt( i );
			classptr = classpointerList.ObjectAt( fixup->index );
			if ( fixup->type == pointer_fixup_normal ) {
				Class **fixupptr;
				fixupptr = (Class **)fixup->ptr;
				*fixupptr = classptr;
			} else if ( fixup->type == pointer_fixup_safe ) {
				SafePtrBase *fixupptr;
				fixupptr = (SafePtrBase *)fixup->ptr;
				fixupptr->InitSafePtr( classptr );
			}
			delete fixup;
		}
		fixupList.FreeObjectList();
		classpointerList.FreeObjectList();
	}

	num_objectpointers = 0;
	num_safepointers = 0;
}

Archiver::~Archiver() {
	if ( file ) {
		Close();
	}

	readfile.Close();
}

void Archiver::FileError( const char *fmt, ... ) {
	va_list argptr;
	char    text[1024];

	va_start( argptr, fmt );
	_vsnprintf( text, sizeof( text ) - 1, fmt, argptr );
	va_end( argptr );
	text[sizeof( text ) - 1] = 0;

	fileerror = qtrue;
	Close();
	if ( archivemode == ARCHIVE_READ ) {
		if ( harderror ) {
			gi.Error( ERR_DROP, "Error while loading %s : %s\n", filename.c_str(), text );
		} else {
			gi.Printf( "Error while loading %s : %s\n", filename.c_str(), text );
		}
	} else {
		if ( harderror ) {
			gi.Error( ERR_DROP, "Error while writing to %s : %s\n", filename.c_str(), text );
		} else {
			gi.Printf( "Error while writing to %s : %s\n", filename.c_str(), text );
		}
	}
}

/****************************************************************************************

  File Read/Write functions

*****************************************************************************************/

qboolean Archiver::Read( const char *name, qboolean harderror ) {
	int      header;
	unsigned version;
	str      info;
	int      num;
	int      i;
	Class   *null;

	this->harderror = harderror;

	assert( name );
	if ( !name ) {
		FileError( "NULL pointer for filename in Archiver::Read.\n" );
		return qfalse;
	}

	fileerror = qfalse;

	archivemode = ARCHIVE_READ;

	filename = name;

	if ( !readfile.Open( filename.c_str() ) ) {
		if ( harderror ) {
			FileError( "Couldn't open file." );
		}
		return qfalse;
	}

	ArchiveRaw( &header, sizeof( header ) );
	if ( header != ArchiveHeader ) {
		readfile.Close();
		FileError( "Not a valid Alice archive." );
		return qfalse;
	}

	ArchiveUnsigned( &version );
	if ( version > ArchiveVersion ) {
		readfile.Close();
		FileError( "Archive is from version %.2f.  Check http://www.rogue-ent.com for an update.", version );
		return qfalse;
	}

	if ( version < ArchiveVersion ) {
		readfile.Close();
		FileError( "Archive is out of date." );
		return qfalse;
	}

	ArchiveString( &info );
	gi.DPrintf( "%s\n", info.c_str() );

	// setup out class pointers
	ArchiveInteger( &num );
	if ( ( num < 0 ) || ( num > (int)readfile.Length() ) ) {
		FileError( "Invalid object count %d.", num );
		return qfalse;
	}
	classpointerList.Resize( num );
	null = NULL;
	for ( i = 1; i <= num; i++ ) {
		classpointerList.AddObject( null );
	}

	return qtrue;
}

qboolean Archiver::Create( const char *name, qboolean harderror ) {
	unsigned header;
	unsigned version;
	str      info;
	int      numZero = 0;

	this->harderror = harderror;

	assert( name );
	if ( !name ) {
		FileError( "NULL pointer for filename in Archiver::Create.\n" );
		return qfalse;
	}

	fileerror = qfalse;

	archivemode = ARCHIVE_WRITE;

	filename = name;

	file = gi.FS_FOpenFileWrite( filename.c_str() );
	if ( !file ) {
		FileError( "Couldn't open file." );
		return qfalse;
	}

#ifdef ALICE_VITA
	unsigned capacity;
	unsigned char *initial = FS_VitaBeginLevel( file, &capacity );
	page.BeginFile( initial, capacity );
	lastDefinition = NULL;
	if ( strstr( name, ".sav" ) && !classpointerList.NumObjects() ) {
		// The village alone has about 3500 references. Avoid growing
		// both the index and its backing array during the snapshot.
		classpointerList.Resize( 4096 );
		pointerIndex.PrepareLevel();
	}
#endif
	header = ArchiveHeader;
	ArchiveRaw( &header, sizeof( header ) );
	version = ArchiveVersion;
	ArchiveUnsigned( &version );
	info = ArchiveInfo;
	ArchiveString( &info );

	numclassespos = WritePosition();
	ArchiveInteger( &numZero );

	return qtrue;
}


inline void Archiver::CheckRead( void ) {
	assert( archivemode == ARCHIVE_READ );
	if ( !fileerror && ( archivemode != ARCHIVE_READ ) ) {
		FileError( "File read during a write operation." );
	}
}

inline void Archiver::CheckWrite( void ) {
	assert( archivemode == ARCHIVE_WRITE );
	if ( !fileerror && ( archivemode != ARCHIVE_WRITE ) ) {
		FileError( "File write during a read operation." );
	}
}

inline size_t Archiver::ReadSize( void ) {
	size_t s;

	s = 0;
	if ( !fileerror ) {
		if ( !readfile.Read( &s, sizeof( s ) ) ) {
			FileError( "Unexpected end of file." );
		}
		s = LittleLong( s );
	}

	return s;
}

inline void Archiver::CheckSize( int type, size_t size ) {
	size_t s;

	if ( !fileerror ) {
		s = ReadSize();

		if ( size != s ) {
			FileError( "Invalid data size of %d on %s.", s, typenames[type] );
		}
	}
}

inline void Archiver::WriteSize( size_t size ) {
	WriteBytes( &size, sizeof( size ) );
}

inline int Archiver::ReadType( void ) {
	int t;

	if ( !fileerror ) {
		if ( readfile.Read( &t, sizeof( t ) ) ) {
			return LittleLong( t );
		}

		FileError( "Unexpected end of file." );
	}

	return ARC_NULL;
}

inline void Archiver::WriteType( int type ) {
	WriteBytes( &type, sizeof( type ) );
}

inline void Archiver::CheckType( int type ) {
	int t;

	assert( ( type >= 0 ) && ( type < ARC_NUMTYPES ) );

	if ( !fileerror ) {
		t = ReadType();
		if ( t != type ) {
			FileError( "Expecting %s", typenames[type] );
		}
	}
}

/****************************************************************************************

  File Archive functions

*****************************************************************************************/

//#define ARCHIVE_USE_TYPES 1

inline void Archiver::ArchiveData( int type, void *data, size_t size ) {
	if ( archivemode == ARCHIVE_READ ) {
#ifndef NDEBUG
		CheckRead();
#endif
#ifdef ARCHIVE_USE_TYPES
		CheckType( type );
#endif

		if ( !fileerror && size && !readfile.Read( data, size ) ) {
			FileError( "Unexpected end of file." );
		}
	} else {
#ifndef NDEBUG
		CheckWrite();
#endif
#ifdef ARCHIVE_USE_TYPES
		WriteType( type );
#endif

		if ( !fileerror && size ) {
			WriteBytes( data, size );
		}
	}
}


void Archiver::ArchiveVector( Vector *vec ) {
	ArchiveData( ARC_Vector, vec, sizeof( Vector ) );
	if ( archivemode == ARCHIVE_READ ) {
		vec->x = LittleFloat( &vec->x );
		vec->y = LittleFloat( &vec->y );
		vec->z = LittleFloat( &vec->z );
	}
}

void Archiver::ArchiveInteger( int *num ) {
	ArchiveData( ARC_Integer, num, sizeof( int ) );
	if ( archivemode == ARCHIVE_READ ) {
		*num = LittleLong( *num );
	}
}

void Archiver::ArchiveUnsigned( unsigned *unum ) {
	ArchiveData( ARC_Unsigned, unum, sizeof( unsigned ) );
	if ( archivemode == ARCHIVE_READ ) {
		*unum = LittleLong( *unum );
	}
}

void Archiver::ArchiveShort( short *num ) {
	ArchiveData( ARC_Short, num, sizeof( short ) );
	if ( archivemode == ARCHIVE_READ ) {
		*num = LittleShort( *num );
	}
}

void Archiver::ArchiveUnsignedShort( unsigned short *num ) {
	ArchiveData( ARC_UnsignedShort, num, sizeof( unsigned short ) );
	if ( archivemode == ARCHIVE_READ ) {
		*num = LittleShort( *num );
	}
}

void Archiver::ArchiveFloat( float *num ) {
	ArchiveData( ARC_Float, num, sizeof( float ) );
	if ( archivemode == ARCHIVE_READ ) {
		*num = LittleFloat( num );
	}
}

void Archiver::ArchiveVec3( vec3_t vec ) {
	ArchiveData( ARC_Vec3, vec, sizeof( vec3_t ) );
	if ( archivemode == ARCHIVE_READ ) {
		vec[0] = LittleFloat( &vec[0] );
		vec[1] = LittleFloat( &vec[1] );
		vec[2] = LittleFloat( &vec[2] );
	}
}

void Archiver::ArchiveVec4( vec4_t vec ) {
	ArchiveData( ARC_Vec4, vec, sizeof( vec4_t ) );
	if ( archivemode == ARCHIVE_READ ) {
		vec[0] = LittleFloat( &vec[0] );
		vec[1] = LittleFloat( &vec[1] );
		vec[2] = LittleFloat( &vec[2] );
		vec[3] = LittleFloat( &vec[3] );
	}
}

#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
void Archiver::WriteNullPointers( unsigned count ) {
	if ( fileerror || !Saving() ) return;
	page.NullRun( count, ARCHIVE_NULL_POINTER,
	              [this]( const void *p, size_t n ) { gi.FS_Write( p, n, file ); } );
}

void Archiver::WritePointer( Class *obj, int &counter ) {
	if ( fileerror ) return;
	if ( !obj ) {
		const int record[2] = { 0, ARCHIVE_NULL_POINTER };
		WriteBytes( record, sizeof(record) );
		return;
	}
	int index = pointerIndex.Add( classpointerList, obj );
	page.NamedPointer( counter++, index,
	                   [this]( const void *p, size_t n ) { gi.FS_Write( p, n, file ); } );
}
#endif

void Archiver::ArchiveObjectPointer( Class **ptr ) {
#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
	if ( archivemode == ARCHIVE_WRITE ) {
		WritePointer( *ptr, num_objectpointers );
		return;
	}
#endif
	int    index = 0;
	str    name;
	Class *obj = *ptr;
	int    named;

	name = "none";
	named = ( obj != NULL );
	ArchiveInteger( &named );
	if ( named == 1 ) {
		name += num_objectpointers++;
		ArchiveString( &name );
	}

	if ( archivemode == ARCHIVE_READ ) {
		pointer_fixup_t *fixup;
		ArchiveData( ARC_ObjectPointer, &index, sizeof( index ) );

		//
		// see if the variable was NULL
		//
		if ( index == ARCHIVE_NULL_POINTER ) {
			*ptr = NULL;
		} else {
			// init the pointer with NULL until we can fix it
			*ptr = NULL;

			fixup = new pointer_fixup_t;
			fixup->name = name;
			fixup->ptr = (void **)ptr;
			fixup->index = index;
			fixup->type = pointer_fixup_normal;
			fixupList.AddObject( fixup );
		}
	} else {
		if ( *ptr ) {
			index = classpointerList.AddUniqueObject( *ptr );
		} else {
			index = ARCHIVE_NULL_POINTER;
		}
		ArchiveData( ARC_ObjectPointer, &index, sizeof( index ) );
	}
}

void Archiver::ArchiveSafePointer( SafePtrBase *ptr ) {
#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
	if ( archivemode == ARCHIVE_WRITE ) {
		WritePointer( ptr->Pointer(), num_safepointers );
		return;
	}
#endif
	int    index = 0;
	str    name;
	Class *obj = ptr->Pointer();
	int    named;

	name = "none";
	named = ( obj != NULL );
	ArchiveInteger( &named );
	if ( named == 1 ) {
		name += num_safepointers++;
		ArchiveString( &name );
	}

	if ( archivemode == ARCHIVE_READ ) {
		pointer_fixup_t *fixup;

		ArchiveData( ARC_SafePointer, &index, sizeof( &index ) );

		//
		// see if the variable was NULL
		//
		if ( index == ARCHIVE_NULL_POINTER ) {
			ptr->InitSafePtr( NULL );
		} else {
			// init the pointer with NULL until we can fix it
			ptr->InitSafePtr( NULL );

			// Add new fixup
			fixup = new pointer_fixup_t;
			fixup->ptr = (void **)ptr;
			fixup->name = name;
			fixup->index = index;
			fixup->type = pointer_fixup_safe;
			fixupList.AddObject( fixup );
		}
	} else {
		if ( ptr->Pointer() ) {
			Class *obj;

			obj = ptr->Pointer();
			index = classpointerList.AddUniqueObject( obj );
		} else {
			index = ARCHIVE_NULL_POINTER;
		}
		ArchiveData( ARC_SafePointer, &index, sizeof( index ) );
	}
}

void Archiver::ArchiveEvent( Event *ev ) {
	if ( archivemode == ARCHIVE_READ ) {
#ifndef NDEBUG
		CheckRead();
#endif
#ifdef ARCHIVE_USE_TYPES
		CheckType( ARC_Event );
#endif

		if ( !fileerror ) {
			ev->Archive( *this );
		}
	} else {
#ifndef NDEBUG
		CheckWrite();
#endif
#ifdef ARCHIVE_USE_TYPES
		WriteType( ARC_Event );
#endif

		//FIXME!!!! Make this handle null events
		if ( ev == NULL ) {
			NullEvent.Archive( *this );
		} else {
			ev->Archive( *this );
		}
	}
}

void Archiver::ArchiveEventPointer( Event **ev ) {
	int index;

	if ( archivemode == ARCHIVE_READ ) {
#ifndef NDEBUG
		CheckRead();
#endif
#ifdef ARCHIVE_USE_TYPES
		CheckType( ARC_EventPointer );
#endif
		ArchiveInteger( &index );

		if ( !fileerror ) {
			if ( index == ARCHIVE_POINTER_VALID ) {
				*ev = new Event;
				( *ev )->Archive( *this );
			} else {
				( *ev ) = NULL;
			}
		}
	} else {
#ifndef NDEBUG
		CheckWrite();
#endif
		if ( *ev ) {
			index = ARCHIVE_POINTER_VALID;
		} else {
			index = ARCHIVE_NULL_POINTER;
		}

#ifdef ARCHIVE_USE_TYPES
		WriteType( ARC_EventPointer );
#endif

		ArchiveInteger( &index );
		if ( *ev ) {
			( *ev )->Archive( *this );
		}
	}
}

void Archiver::ArchiveRaw( void *data, size_t size ) {
	ArchiveData( ARC_Raw, data, size );
}

void Archiver::ArchiveString( str *string ) {
	if ( archivemode == ARCHIVE_READ ) {
		size_t s;
		char  *data;

#ifndef NDEBUG
		CheckRead();
#endif
#ifdef ARCHIVE_USE_TYPES
		CheckType( ARC_String );
#endif

		if ( !fileerror ) {
			s = ReadSize();
			if ( !fileerror && s > readfile.Length() ) {
				FileError( "Invalid string size of %d.", s );
			}
			if ( !fileerror ) {
				data = new char[s + 1];
				if ( data ) {
					if ( s && !readfile.Read( data, s ) ) {
						FileError( "Unexpected end of file." );
					}
					data[s] = 0;

					*string = data;

					delete[] data;
				}
			}
		}
	} else {
#ifndef NDEBUG
		CheckWrite();
#endif
#ifdef ARCHIVE_USE_TYPES
		WriteType( ARC_String );
#endif
		WriteSize( string->length() );
		WriteBytes( string->m_data->data, string->length() );
	}
}

Class *Archiver::ReadObject( void ) {
	ClassDef *cls;
	Class    *obj;
	str       classname;
	long      objstart;
	long      endpos;
	int       index;
	size_t    size;
	qboolean  isent;
	int       type;

	CheckRead();

	type = ReadType();
	if ( ( type != ARC_Object ) && ( type != ARC_Entity ) ) {
		FileError( "Expecting %s or %s", typenames[ARC_Object], typenames[ARC_Entity] );
	}

	size = ReadSize();
	ArchiveString( &classname );

	cls = getClass( classname.c_str() );
	if ( !cls ) {
		FileError( "Invalid class %s.", classname.c_str() );
		return NULL;
	}

	isent = checkInheritance( &Entity::ClassInfo, cls );
	if ( type == ARC_Entity ) {
		if ( !isent ) {
			FileError( "Non-Entity class object '%s' saved as an Entity based object.", classname.c_str() );
		}

		ArchiveInteger( &level.spawn_entnum );
		//
		// make sure to setup spawnflags properly
		//
		ArchiveInteger( &level.spawnflags );
	} else if ( isent ) {
		FileError( "Entity class object '%s' saved as non-Entity based object.", classname.c_str() );
	}

	ArchiveInteger( &index );
	objstart = readfile.Pos();

	if ( !fileerror && ( ( index <= 0 ) || ( index > classpointerList.NumObjects() ) ) ) {
		FileError( "Invalid object index %d.", index );
	}
	if ( fileerror ) {
		level.spawn_entnum = -1;
		return NULL;
	}


	obj = (Class *)cls->newInstance();
	if ( !obj ) {
		FileError( "Failed to on new instance of class %s.", classname.c_str() );
	} else {
		gi.UpdateLoadingScreen();
		obj->Archive( *this );
		gi.UpdateLoadingScreen();
	}

	if ( !fileerror ) {
		endpos = readfile.Pos();
		if ( ( endpos - objstart ) > size ) {
			FileError( "Object read past end of object's data" );
		} else if ( ( endpos - objstart ) < size ) {
			FileError( "Object didn't read entire data from file" );
		}
	}

	//
	// register this pointer with our list
	//
	classpointerList.AddObjectAt( index, obj );

	return obj;
}

#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
// These two leaf classes account for most objects in a level archive.
// Mirror their v1 writers in program.cpp. They have no nested objects,
// no custom base data and no side effects on save. Large strings and
// every other class follow the ordinary virtual Archive path.
static bool Vita_WriteScriptRecord( VitaArchivePage &page, VitaArchiveIndex &lookup,
                                   Container<Class *> &objects, int &serial, fileHandle_t file,
                                   Class *obj, ClassDef *definition ) {
	const bool function = definition == &dfunction_t::ClassInfo;
	dfunction_t *fn = function ? static_cast<dfunction_t *>( obj ) : NULL;
	def_t *var = function ? NULL : static_cast<def_t *>( obj );
	const str &name = function ? fn->s_name : var->name;
	const unsigned nameLength = name.length();
	const unsigned fileLength = function ? fn->s_file.length() : 0;
	if ( nameLength > 1024 || fileLength > 1024 ) return false;

	constexpr unsigned functionName = sizeof( "dfunction_t" ) - 1;
	constexpr unsigned variableName = sizeof( "def_t" ) - 1;
	static_assert( ArchiveVersion == 1 && sizeof( int ) == 4 && MAX_PARMS == 16 &&
	               sizeof( fn->parm_size ) == 16 && sizeof( fn->parm_type ) == 16,
	               "packed script records are specific to archive v1" );

	// Includes header, index and either 8 ints + 2 strings + two byte
	// arrays, or 3 ints + 1 string + at most 3 * 26 pointer bytes.
	const unsigned bound = 16 + (function ? functionName + 72 : variableName + 94)
	                       + nameLength + fileLength;
	return page.Record( bound,
		[&]( const void *p, size_t n ) { gi.FS_Write( p, n, file ); },
		[&]( byte *out ) {
			byte *cursor = out;
			auto integer = [&]( int value ) {
				memcpy( cursor, &value, 4 );
				cursor += 4;
			};
			auto text = [&]( const str &s, unsigned length ) {
				integer( length );
				if ( length ) {
					memcpy( cursor, s.c_str(), length );
					cursor += length;
				}
			};
			auto pointer = [&]( Class *p ) {
				int index = p ? lookup.Add( objects, p ) : ARCHIVE_NULL_POINTER;
				cursor += VitaArchivePointer( (char *)cursor, p != NULL, p ? serial++ : 0, index );
			};
			integer( ARC_Object );
			integer( 0 );
			if ( function ) {
				integer( functionName );
				memcpy( cursor, definition->classname, functionName );
				cursor += functionName;
			} else {
				integer( variableName );
				memcpy( cursor, definition->classname, variableName );
				cursor += variableName;
			}
			integer( lookup.Add( objects, obj ) );
			byte *start = cursor;
			if ( function ) {
				integer( fn->eventnum );
				integer( fn->first_statement );
				integer( fn->parm_start );
				integer( fn->parm_total );
				integer( fn->locals );
				integer( fn->profile );
				text( fn->s_name, nameLength );
				text( fn->s_file, fileLength );
				integer( fn->maxparms );
				integer( fn->numparms );
				memcpy( cursor, fn->parm_size, sizeof( fn->parm_size ) );
				cursor += sizeof( fn->parm_size );
				memcpy( cursor, fn->parm_type, sizeof( fn->parm_type ) );
				cursor += sizeof( fn->parm_type );
			} else {
				pointer( var->type );
				text( var->name, nameLength );
				integer( var->ofs );
				integer( var->localofs );
				pointer( var->scope );
				integer( var->initialized );
				pointer( var->type ); // Repeated in version 1.
			}
			const uint32_t length = cursor - start;
			memcpy( out + 4, &length, 4 );
			return (unsigned)( cursor - out );
		} );
}
#endif

void Archiver::ArchiveObject( Class *obj ) {
	int      index;
	size_t   size;
	qboolean isent;

	if ( archivemode == ARCHIVE_READ ) {
		str       classname;
		ClassDef *cls;
		long      objstart;
		long      endpos;
		int       type;

		gi.UpdateLoadingScreen();
		CheckRead();
		type = ReadType();
		if ( ( type != ARC_Object ) && ( type != ARC_Entity ) ) {
			FileError( "Expecting %s or %s", typenames[ARC_Object], typenames[ARC_Entity] );
		}

		size = ReadSize();
		ArchiveString( &classname );

		cls = getClass( classname.c_str() );
		if ( !cls ) {
			FileError( "Invalid class %s.", classname.c_str() );
		}

		if ( obj->classinfo() != cls ) {
			FileError( "Archive has a '%s' object, but was expecting a '%s' object.", classname.c_str(), obj->getClassname() );
		}

		isent = obj->isSubclassOf( Entity );
		if ( type == ARC_Entity ) {
			int entnum;
			if ( !isent ) {
				FileError( "Non-Entity class object '%s' saved as an Entity based object.", classname.c_str() );
			}

			ArchiveInteger( &entnum );
			( (Entity *)obj )->SetEntNum( entnum );
			//
			// make sure to setup spawnflags properly
			//
			ArchiveInteger( &level.spawnflags );
		} else if ( isent ) {
			FileError( "Entity class object '%s' saved as non-Entity based object.", classname.c_str() );
		}

		ArchiveInteger( &index );
		objstart = readfile.Pos();

		if ( !fileerror && ( ( index <= 0 ) || ( index > classpointerList.NumObjects() ) ) ) {
			FileError( "Invalid object index %d.", index );
		}
		if ( fileerror ) {
			return;
		}

		gi.UpdateLoadingScreen();
		obj->Archive( *this );
		gi.UpdateLoadingScreen();

		if ( !fileerror ) {
			endpos = readfile.Pos();
			if ( ( endpos - objstart ) > size ) {
				FileError( "Object read past end of object's data" );
			} else if ( ( endpos - objstart ) < size ) {
				FileError( "Object didn't read entire data from file" );
			}
		}

		//
		// register this pointer with our list
		//
		classpointerList.AddObjectAt( index, obj );
		gi.UpdateLoadingScreen();
	} else {
		long sizepos;
		long objstart = 0;
		long endpos;

		assert( obj );
		if ( !obj ) {
			FileError( "NULL object in WriteObject" );
		}

#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
		// Script functions and definitions come in long runs of the
		// same registered class. ClassDef metadata is immutable.
		ClassDef *definition = obj->classinfo();
		if ( lastDefinition != definition ) {
			lastIsEntity = obj->isSubclassOf( Entity );
			lastNameLength = strlen( definition->classname );
			lastDefinition = definition;
		}
		isent = lastIsEntity;
#ifdef ALICE_VITA_VERIFY_ARCHIVE
		if ( isent != obj->isSubclassOf( Entity ) || lastNameLength != strlen(obj->getClassname()) )
			FileError( "Archive class metadata mismatch" );
#endif
		CheckWrite();
		if ( !fileerror && !isent &&
		     ( definition == &dfunction_t::ClassInfo || definition == &def_t::ClassInfo ) &&
		     Vita_WriteScriptRecord( page, pointerIndex, classpointerList, num_objectpointers, file, obj, definition ) )
			return;
		sizepos = WritePosition() + 4;
		const uint32_t header[3] = { (uint32_t)(isent ? ARC_Entity : ARC_Object), 0, (uint32_t)lastNameLength };
		WriteBytes( header, sizeof(header) );
		WriteBytes( definition->classname, lastNameLength );
#else
		isent = obj->isSubclassOf( Entity );
		CheckWrite();
		if ( isent ) {
			WriteType( ARC_Entity );
		} else {
			WriteType( ARC_Object );
		}

		sizepos = WritePosition();
		size = 0;
		WriteSize( size );

		str classname;
		classname = obj->getClassname();
		ArchiveString( &classname );
#endif

		if ( isent ) {
			// Write out the entity number
			ArchiveInteger( &( (Entity *)obj )->entnum );
			//
			// make sure to setup spawnflags properly
			//
			ArchiveInteger( &( (Entity *)obj )->spawnflags );
		}

		// write out pointer index for this class pointer
#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
		index = pointerIndex.Add( classpointerList, obj );
#else
		index = classpointerList.AddUniqueObject( obj );
#endif
		ArchiveInteger( &index );

		if ( !fileerror ) {
			objstart = WritePosition();
			obj->Archive( *this );
		}

		if ( !fileerror ) {
			endpos = WritePosition();
			size = endpos - objstart;
#ifdef ALICE_VITA
			static_assert( sizeof(size) == 4, "Version 1 uses four-byte lengths" );
			if ( !page.Patch32( sizepos, size ) ) {
				// For large objects the length has already been sent to
				// the file. Patch only that field and restore the cursor.
				FlushBytes();
				gi.FS_FSeek( file, sizepos, FS_SEEK_SET );
				gi.FS_Write( &size, sizeof(size), file );
				gi.FS_FSeek( file, endpos, FS_SEEK_SET );
			}
#else
			gi.FS_FSeek( file, sizepos, FS_SEEK_SET );
			WriteSize( size );
			FlushBytes();

			if ( !fileerror ) {
				gi.FS_FSeek( file, endpos, FS_SEEK_SET );
			}
#endif
		}
	}
}
