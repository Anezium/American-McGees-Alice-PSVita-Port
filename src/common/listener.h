//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
//

#ifndef __LISTENER_H__
#define __LISTENER_H__

#include "class.h"
#include "container.h"
#include "str.h"
#include "vector.h"

typedef enum {
	EV_FROM_CODE,
	EV_FROM_CONSOLE,
	EV_FROM_SCRIPT,
	EV_FROM_ANIMATION
} eventsource_t;

// Posted Event Flags
#define EVENT_LEGS_ANIM		(1<<0)		// this event is associated with an animation for the legs
#define EVENT_TORSO_ANIM	(1<<1)		// this event is associated with an animation for the torso
#define EVENT_DIALOG_ANIM	(1<<2)		// this event is associated with an animation for dialog lip syncing

// Event flags
#define EV_CONSOLE	   (1<<0)		// Allow entry from console
#define EV_CHEAT		   (1<<1)		// Only allow entry from console if cheats are enabled
#define EV_HIDE		   (1<<2)		// Hide from eventlist
#define EV_CACHE		   (1<<3)		// This event is used to cache data in

#define EV_DEFAULT	   -1    		// default flags

#define INUSE_BITS      2
#define MAX_EVENT_USE	( ( 1 << INUSE_BITS ) - 1 )

typedef enum {
	IS_STRING,
	IS_VECTOR,
	IS_BOOLEAN,
	IS_INTEGER,
	IS_FLOAT,
	IS_ENTITY,
	IS_SCRIPTVARIABLE
} vartype;

#define DIRTY_STRING    ( 1 << 0 )
#define DIRTY_VECTOR    ( 1 << 1 )
#define DIRTY_INTEGER   ( 1 << 2 )
#define DIRTY_FLOAT     ( 1 << 3 )

#define DIRTY_ALL       ( 0x7fff )

class Entity;
class CThread;

class EventVar : public Class {
private:
	short  type;
	short  dirtyFlags;
#if defined(ALICE_VITA) && defined(GAME_DLL)
	// Most animation arguments are numbers. Keep the empty representation
	// shared until a getter actually needs to format a token. str detaches
	// on write, including when the archiver restores a string.
	static const str &EmptyToken() {
		static const str empty;
		return empty;
	}
	str    stringValue = EmptyToken();
#else
	str    stringValue;
#endif
	Vector vectorValue;
#if defined(ALICE_VITA) && defined(GAME_DLL)
	// Copies and saves include both caches even when they are dirty.
	int    intValue = 0;
	float  floatValue = 0.0f;
#else
	int    intValue;
	float  floatValue;
#endif

public:

	EventVar() {
		type = IS_INTEGER;
		dirtyFlags = DIRTY_ALL;
		intValue = 0;
		floatValue = 0;
	};

	EventVar( EventVar &ev ) {
		type = ev.type;
		dirtyFlags = ev.dirtyFlags;
		intValue = ev.intValue;
		floatValue = ev.floatValue;
	};

	EventVar( const char *text );
	EventVar( str &text );

	EventVar( int val ) {
		type = IS_INTEGER;
		dirtyFlags = DIRTY_ALL & ~DIRTY_INTEGER;
		intValue = val;
	};

	EventVar( float val ) {
		type = IS_FLOAT;
		dirtyFlags = DIRTY_ALL & ~DIRTY_FLOAT;
		floatValue = val;
	};

	EventVar( const Vector &vec ) {
		type = IS_VECTOR;
		dirtyFlags = DIRTY_ALL & ~DIRTY_VECTOR;
		vectorValue = vec;
	};

#ifdef GAME_DLL
	EventVar( Entity *ent );
	void Archive( Archiver &arc );
#endif

	qboolean    IsVector( Event &ev );
	qboolean    IsNumeric( Event &ev );
	qboolean    GetBoolean( Event &ev );
	float       GetFloat( Event &ev );
	int         GetInteger( Event &ev );
	const char *GetString( Event &ev );
	const char *GetToken( Event &ev );
	Vector      GetVector( Event &ev );
#ifdef GAME_DLL
	Entity     *GetEntity( Event &ev );
#endif
};

class EventArgDef : public Class {
private:
	friend class Program;
	int      type;
	str      name;
	float    minRange[3];
	qboolean minRangeDefault[3];
	float    maxRange[3];
	qboolean maxRangeDefault[3];
	qboolean optional;
public:

	EventArgDef() {
		type = IS_INTEGER;
		//name        = "undefined";
		optional = qfalse;
	};
	void Setup( const char *eventName, const char *argName, const char *argType, const char *argRange );
	void PrintArgument( FILE *event_file = NULL );
	void PrintRange( FILE *event_file = NULL );
#ifdef GAME_DLL
	void Archive( Archiver &arc );
#endif
};

#if !defined( GAME_DLL )
extern "C" {
// interface functions
#if !defined( CGAME_DLL )
void L_ProcessPendingEvents( void );
#endif
void L_InitEvents( void );
void L_ShutdownEvents( void );
}
#else
void L_ProcessPendingEvents( void );
void L_InitEvents( void );
#endif

class Listener;

class Event : public Class {
private:
	friend class Listener;
	friend class Program;
#ifdef GAME_DLL
	friend class Level;
#endif

	int eventnum;
	typedef struct EventInfo {
		unsigned inuse : INUSE_BITS; // must change MAX_EVENT_USE to reflect maximum number stored here
		unsigned source : 2;
		unsigned flags : 9;
		unsigned linenumber : 19; // linenumber does double duty in the case of the console commands
	} EventInfo_t;

	EventInfo_t             info;
	const char             *name;
	const char             *formatspec;
	const char             *argument_names;
	const char             *documentation;
	Container<EventVar>    *data;
	Container<EventArgDef> *definition;
	EventArgDef            *returntype;
	int                     threadnum;
#if defined(ALICE_VITA) && defined(GAME_DLL)
	// Match the unassigned animation pair in Sentient. Zero is valid.
	short                   anim_number = -1;
	short                   anim_frame = -1;
#else
	short                   anim_number;
	short                   anim_frame;
#endif
	SafePtr<Listener>       m_sourceobject;
	//Listener             *obj;
#if defined(ALICE_VITA) && defined(GAME_DLL)
	// Assignment may run before this event is placed on the queue.
	float                   time = 0.0f;
	int                     flags = 0;
#else
	float                   time;
	int                     flags;
#endif

	static void initCommandList( void );
	static void InitializeEventLists( void );
	static void ShutdownEventLists( void );
	static void InitializeDocumentation( void );
	static void ShutdownDocumentation( void );
	static int  compareEvents( const void *arg1, const void *arg2 );

	static Container<str *>   *commandList;
	static Container<int>     *sortedList;
	static Container<Event *> *eventDefList;
	static bool                EventSystemStarted;
	static Container<int>     *flagList;
	friend void                L_ShutdownEvents( void );
	friend void                L_ProcessPendingEvents( void );
#ifdef GAME_DLL
	friend void                L_ArchiveEvents( Archiver &arc );
	friend void                L_UnarchiveEvents( Archiver &arc );
#endif
	friend void                L_InitEvents( void );
	static qboolean            dirtylist;
	static int                 numfinds;
	static int                 numfirstsearch;
	static int                 numcompares;
	static int                 lastevent;
	static void                SortEventList( void );
	static void                PrintEvent( Event *ev );

public:
	CLASS_PROTOTYPE( Event );

	Event *next; // next event in the list, used for event recycling
	Event *prev; // previous event int the list, used for event recycling

	void *operator new( size_t );
	void  operator delete( void * );

	Event();
	Event( Event &ev );
	void SetupDocumentation( void );
	Event( Event *ev );
	Event( int num );
	Event( const char *command, int flags, const char *formatspec,
		const char *argument_names, const char *documentation );
	Event( const char *command );
	Event( str &command );

	virtual ~Event();
#ifdef GAME_DLL
	virtual void Archive( Archiver &arc );
#endif

	void Error( const char *fmt, ... );

	bool        GetBoolean( int pos );
	float       GetFloat( int pos );
	int         GetInteger( int pos );
	const char *GetToken( int pos );
	const char *GetString( int pos );
	Vector      GetVector( int pos );
	qboolean    IsVectorAt( int pos );
	qboolean    IsNumericAt( int pos );

	const char  *getName( void );
	int          NumArgs( void );
	int          getNumArgDefs( void );
	EventArgDef *getArgDef( int index );
	void         AddFloat( float val );
	void         AddInteger( int val );
	void         AddToken( const char *text );
	void         AddTokens( int argc, const char **argv );
#if defined(ALICE_VITA) && defined(GAME_DLL)
	void ReserveArguments( int count ) {
		if ( !data && count > 1 ) {
			data = new Container<EventVar>;
			data->Resize( count );
		}
	}
#endif
	void         AddString( const char *text );
	void         AddString( str &text );
	void         AddVector( const Vector &vec );
	int          GetLineNumber( void );

	void          SetSourceObject( Listener *source );
	Listener     *GetSourceObject( void );
	eventsource_t GetSource( void );
	int           GetAnimationNumber( void );
	int           GetAnimationFrame( void );
	void          SetAnimationNumber( int anim );
	void          SetAnimationFrame( int frame );
	void          SetSource( eventsource_t source );
	void          SetLineNumber( int linenumber );
	int           GetFlags( void );
	void          DeleteDocumentation( void );
#ifdef GAME_DLL
	void              AddEntity( Entity *ent );
	Entity           *GetEntity( int pos );
	void              SetThread( CThread *thread );
	CThread          *GetThread( void );
	void              SetConsoleEdict( struct gentity_s *consoleedict );
	struct gentity_s *GetConsoleEdict( void );
	void              ReturnString( const char *text );
	void              ReturnVector( Vector &vec );
	void              ReturnFloat( float value );
	void              ReturnInteger( int value );
	void              ReturnEntity( Entity *ent );
#endif

	void PrintDocumentation( FILE *event_file = NULL, qboolean html = qfalse );
#ifdef GAME_DLL
	qboolean IsEntityAt( int pos );
#endif
	static int      NumEventDefs( void );
	static Event   *GetEventDef( int num );
	static int      FindEvent( const char *name );
	static qboolean Exists( const char *command );
	static int      FindEvent( str &name );
	static int      NumEventCommands( void );
	static int      MapSortedEventIndex( int index );
	static void     PrintEventDocumentation( Event *event, FILE *event_file = NULL, qboolean html = qfalse );
	static void     ListCommands( const char *mask = NULL );
	static void     ListDocumentation( const char *mask, qboolean print_to_file = qfalse );
	static void     PendingEvents( const char *mask = NULL );

	friend bool operator==( const Event &a, const Event &b );
	friend bool operator!=( const Event &a, const Event &b );
	void        operator=( const Event &ev );

	operator int();
};

extern Event NullEvent;
extern Event EV_Remove;

inline void Event::AddToken( const char *text ) {
	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( 1 );
	}

	EventVar var( text );
	data->AddObject( var );
}

inline void Event::AddTokens( int argc, const char **argv ) {
	int i;

	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( argc );
	}

	for ( i = 0; i < argc; i++ ) {
		assert( argv[i] );
		EventVar var( argv[i] );
		data->AddObject( var );
	}
}

inline void Event::AddString( const char *text ) {
	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( 1 );
	}

	EventVar var( text );
	data->AddObject( var );
}

inline void Event::AddFloat( float val ) {
	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( 1 );
	}

	EventVar var( val );
	data->AddObject( var );
}

inline void Event::AddInteger( int val ) {
	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( 1 );
	}

	EventVar var( val );
	data->AddObject( var );
}

inline void Event::AddVector( const Vector &vec ) {
	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( 1 );
	}

	EventVar var( vec );
	data->AddObject( var );
}

inline void Event::AddString( str &text ) {
	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( 1 );
	}

	EventVar var( text );
	data->AddObject( var );
}

#ifdef GAME_DLL
inline void Event::AddEntity( Entity *ent ) {
	if ( !data ) {
		data = new Container<EventVar>;
		data->Resize( 1 );
	}


	EventVar var( ent );
	data->AddObject( var );
}
#endif

inline float Event::GetFloat( int pos ) {
	if ( !data || ( pos < 1 ) || ( data->NumObjects() < pos ) ) {
		Error( "Index %d out of range.", pos );
		return 0;
	}

	return data->ObjectAt( pos ).GetFloat( *this );
}

inline int Event::GetInteger( int pos ) {
	if ( !data || ( pos < 1 ) || ( data->NumObjects() < pos ) ) {
		Error( "Index %d out of range.", pos );
		return 0;
	}

	return data->ObjectAt( pos ).GetInteger( *this );
}

inline const char *Event::GetToken( int pos ) {
	if ( !data || ( pos < 1 ) || ( data->NumObjects() < pos ) ) {
		Error( "Index %d out of range.", pos );
		return "";
	}

	return data->ObjectAt( pos ).GetToken( *this );
}

inline const char *Event::GetString( int pos ) {
	if ( !data || ( pos < 1 ) || ( data->NumObjects() < pos ) ) {
		Error( "Index %d out of range.", pos );
		return "";
	}

	return data->ObjectAt( pos ).GetString( *this );
}

#ifdef GAME_DLL
inline Entity *Event::GetEntity( int pos ) {
	if ( !data || ( pos < 1 ) || ( data->NumObjects() < pos ) ) {
		Error( "Index %d out of range.", pos );
		return NULL;
	}

	return data->ObjectAt( pos ).GetEntity( *this );
}
#endif

inline Vector Event::GetVector( int pos ) {
	if ( !data || ( pos < 1 ) || ( data->NumObjects() < pos ) ) {
		Error( "Index %d out of range.", pos );
		return vec_zero;
	}

	return data->ObjectAt( pos ).GetVector( *this );
}

class Listener : public Class {
private:
	void ScriptRemove( Event *e );

protected:
	qboolean CheckEventFlags( Event *event );
#if defined(ALICE_VITA) && defined(GAME_DLL)
	// One producer, scoped to consecutive posts with no intervening
	// dispatch, removal, or rescheduling of pending events.
	void PostSequenceEvent( Event *event, float delay, int flags, Event **cursor );
#endif

public:
	CLASS_PROTOTYPE( Listener );

	~Listener();

	virtual bool allowDeadTime( void );
	void         Remove( Event *e );
	void         CancelPendingEvents( void );
	qboolean     PostponeEvent( Event &event, float time );
	void         PostEvent( Event *event, float time, int flags = 0 );
	void         PostEvent( Event &event, float time, int flags = 0 );
#ifdef ALICE_VITA
	void         PostEvent( Event &&event, float time, int flags = 0 ) {
		PostEvent( event, time, flags );
	}
#endif
	qboolean     ProcessEvent( Event *event );
	qboolean     ProcessEvent( Event &event );
	void         CancelEventsOfType( Event *event );
	void         CancelEventsOfType( Event &event );
	qboolean     ValidEvent( Event &e );
	qboolean     ValidEvent( const char *name );
	void         CancelFlaggedEvents( int flags );
	qboolean     EventPending( Event &ev );
	qboolean     ProcessPendingEvents( void );
	int          ValidEventNum( int eventnum );
};

inline qboolean Listener::ProcessEvent( Event &event ) {
	Event *ev;

	ev = new Event( event );
	return ProcessEvent( ev );
}

inline void Listener::PostEvent( Event &event, float time, int flags ) {
	Event *ev;

	ev = new Event( event );
	PostEvent( ev, time, flags );
}

inline void Listener::CancelEventsOfType( Event &event ) {
	CancelEventsOfType( &event );
}

inline int Listener::ValidEventNum( int eventnum ) {
	ClassDef *c;

	c = classinfo();
	if ( ( eventnum < 0 ) || ( eventnum >= c->numEvents ) ) {
		return 0;
	}

	return ( c->responseLookup[eventnum] != NULL );
}

inline qboolean Listener::ValidEvent( Event &e ) {
	ClassDef *c;
	int       ev;

	ev = (int)e;
	c = this->classinfo();
	assert( ( ev >= 0 ) && ( ev < c->numEvents ) );
	if ( ( ev < 0 ) || ( ev >= c->numEvents ) ) {
		warning( "ValidEvent", "Event '%s' out of response range for class '%s'.  Event probably invalid or allocated late.\n",
			!e.name ? "NULL" : e.name, getClassname() );
		return qfalse;
	}

	return (qboolean)( c->responseLookup[ev] != NULL );
}

inline qboolean Listener::ValidEvent( const char *name ) {
	ClassDef *c;
	int       ev;

	ev = Event::FindEvent( name );

	c = this->classinfo();
	assert( ( ev >= 0 ) && ( ev < c->numEvents ) );
	if ( ( ev < 0 ) || ( ev >= c->numEvents ) ) {
		warning( "ValidEvent", "Event '%s' out of response range for class '%s'.  Event probably invalid or allocated late.\n",
			name, getClassname() );
		return qfalse;
	}

	return (qboolean)( c->responseLookup[ev] != NULL );
}

inline bool Event::GetBoolean( int pos ) {
	int val;

	val = this->GetInteger( pos );

	return ( val != 0 ) ? true : false;
}

inline void Event::SetSourceObject( Listener *source ) {
	m_sourceobject = source;
}

inline Listener *Event::GetSourceObject( void ) {
	return m_sourceobject;
}

inline int Event::GetFlags( void ) {
	return info.flags;
}

inline void Event::SetSource( eventsource_t source ) {
	info.source = (unsigned)source;
}

inline void Event::SetLineNumber( int linenumber ) {
	info.linenumber = linenumber;
}

inline const char *Event::getName( void ) {
	assert( name || !eventnum );

	if ( !name ) {
		return "NULL";
	}

	return name;
}

inline qboolean Event::Exists( const char *command ) {
	int num;
	str c;

	if ( !commandList ) {
		initCommandList();
	}

	c = command;
	num = FindEvent( c );
	if ( num ) {
		return qtrue;
	}

	return qfalse;
}

inline int Event::GetAnimationNumber( void ) {
	return anim_number;
}

inline int Event::GetAnimationFrame( void ) {
	return anim_frame;
}

inline void Event::SetAnimationNumber( int anim ) {
	anim_number = anim;
}

inline void Event::SetAnimationFrame( int frame ) {
	anim_frame = frame;
}

inline eventsource_t Event::GetSource( void ) {
	return (eventsource_t)info.source;
}

inline bool operator==( const Event &a, const Event &b ) {
	return a.eventnum == b.eventnum;
}

inline bool operator!=( const Event &a, const Event &b ) {
	return a.eventnum != b.eventnum;
}

inline void Event::operator=( const Event &ev ) {
	eventnum = ev.eventnum;
	info = ev.info;
	if ( ev.data ) {
		int i;

		data = new Container<EventVar>;
		data->Resize( ev.data->NumObjects() );
		for ( i = 1; i < ev.data->NumObjects(); i++ ) {
			data->AddObject( ev.data->ObjectAt( i ) );
		}
	}
	name = ev.name;
	definition = NULL;
	threadnum = ev.threadnum;
	anim_number = ev.anim_number;
	anim_frame = ev.anim_frame;
	m_sourceobject = ev.m_sourceobject;
	time = ev.time;
	flags = ev.flags;
}

inline int Event::GetLineNumber( void ) {
	// linenumber does double duty in the case of the console commands
	if ( info.source == EV_FROM_SCRIPT ) {
		return info.linenumber;
	}

	return 0;
}

inline Event::operator int() {
	return eventnum;
}

inline int Event::NumArgs( void ) {
	if ( !data ) {
		return 0;
	}

	return ( data->NumObjects() );
}

inline int Event::getNumArgDefs( void ) {
	if ( definition ) {
		return definition->NumObjects();
	}

	return 0;
}

inline EventArgDef *Event::getArgDef( int index ) {
	if ( !definition ) {
		return NULL;
	}

	return &definition->ObjectAt( index );
}

extern Event *EventQueue;

void L_ClearEventList( void );
#if defined( GAME_DLL )
#ifdef ALICE_VITA
void L_ForgetQueuePositions( void );
#endif
void L_ShutdownEvents( void );
void L_ArchiveEvents( Archiver &arc );
void L_UnarchiveEvents( Archiver &arc );
#endif

#endif
