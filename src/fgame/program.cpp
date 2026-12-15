#include "g_local.h"
#include "listener.h"
#include "program.h"
#include "compiler.h"
#include "archive.h"

int dfunction_t::GetEventNum( void ) {
	return eventnum;
}

int dfunction_t::GetParmBits( void ) {
	return *(int *)parm_type;
}

int dfunction_t::GetMaxParms( void ) {
	return maxparms;
}

void Program::CreateEventDefs( void ) {
	int i;
	int n;

	n = Event::NumEventDefs();
	for ( i = 1; i <= n; i++ ) {
		CreateDefForEvent( Event::GetEventDef( i ) );
	}
}

void Program::Compile( const char *filename ) {
	Compiler compiler( *this );
	str      oldfilename( s_file );
	char    *buffer;
	int      fileindex;

	gi.UpdateLoadingScreen();
	s_file = filename;
	if ( gi.FS_ReadFile( filename, (void **)&buffer, qtrue ) < 0 ) {
		s_file = oldfilename;
		gi.Printf( "Couldn't load %s\n", filename );
		throw "Error";
	}

	gi.UpdateLoadingScreen();
	fileindex = filenames.AddObject( s_file );
	if ( !compiler.CompileFile( buffer, filename, fileindex ) ) {
		s_file = oldfilename;
		gi.FS_FreeFile( buffer );
		gi.Printf( "Compile failed.\n" );
		throw "Error";
	}

	gi.UpdateLoadingScreen();
	gi.FS_FreeFile( buffer );
	s_file = oldfilename;
}

void Program::Load( const char *filename ) {
	FreeData();
	gi.UpdateLoadingScreen();
	BeginCompilation();
	gi.UpdateLoadingScreen();
	CreateEventDefs();
	gi.UpdateLoadingScreen();

	try {
		Compile( filename );
	} catch ( ... ) {
	}

	gi.UpdateLoadingScreen();
	if ( !FinishCompilation() ) {
		gi.Error( ERR_DROP, "Compile failed." );
	}
	gi.UpdateLoadingScreen();
}

ClassDef type_t::ClassInfo(
	"type_t", NULL, "Class",
	(ResponseDef<Class> *)type_t::Responses,
	(void *(*)(void))type_t::_newInstance, sizeof( type_t ) );

str complextypestring = "COMPLEX TYPE";

str emptystring;
str resultstring = "<RESULT>";
str immediatestring = "IMMEDIATE";

Program::Program( void ) {
	str temp( "temp" );
	int i;

	def_tail = 0;
	types = &type_function;
	type_function.next = NULL;

	for ( i = 0; i < 1024; i++ ) {
		strings[i].inuse = false;
		strings[i].value = emptystring;
	}
	strings[0].inuse = true;

	filenames.FreeObjectList();
}

Program::~Program( void ) {
	FreeData();
}

CLASS_DECLARATION( Class, dfunction_t, NULL ) {
	{ NULL, NULL }
};
Class *type_t::_newInstance( void ) {
	return new type_t( (etype_t)-1, NULL, NULL, NULL );
}

ClassDef *type_t::classinfo( void ) {
	return &type_t::ClassInfo;
}


ResponseDef<type_t> type_t::Responses[] = {
	{ NULL, NULL }
};

CLASS_DECLARATION( Class, def_t, NULL ) {
	{ NULL, NULL }
};

CLASS_DECLARATION( Class, Program, NULL ) {
	{ NULL, NULL }
};
int Program::AllocString( void ) {
	int i;

	for ( i = 0; i < 1024; i++ ) {
		if ( !strings[i].inuse ) {
			strings[i].inuse = true;
			strings[i].value.CapLength( 0 );
			return i;
		}
	}

	gi.Error( ERR_DROP, "Program::GetFreeString : Too many strings allocated!\n" );
	return 0;
}

void Program::FreeString( int index ) {
	if ( ( index < 0 ) || ( index >= 1024 ) ) {
		return;
	}

	strings[index].inuse = false;
	strings[index].value.CapLength( 0 );
}

localstr_t &Program::StringAt( int index ) {
	if ( ( index < 0 ) || ( index >= 1024 ) ) {
		gi.Error( ERR_DROP, "Program::StringAt : Invalid string %d\n", index );
	}

	return strings[index];
}

int Program::CountUsedStrings( void ) {
	int i;
	int count;

	count = 0;

	for ( i = 0; i < 1024; i++ ) {
		if ( strings[i].inuse ) {
			count++;
		}
	}

	return count;
}

bool Program::FinishCompilation( void ) {
	def_t *d;
	bool   errors;

	errors = false;

	for ( d = def_head.next; d; d = d->next ) {
		if ( ( d->type->type == ev_function ) && !d->scope ) {
			if ( !d->initialized ) {
				gi.Printf( "function %s was not defined\n", d->name.c_str() );
				errors = true;
			}
		}
	}

	return !errors;
}

int Program::findFunction( const char *name ) {
	int i;

	for ( i = 0; i < numfunctions; i++ ) {
		if ( !functions[i].s_name.cmp( name ) ) {
			return i;
		}
	}

	return -1;
}

void dfunction_t::Archive( Archiver &arc ) {
	Class::Archive( arc );

	arc.ArchiveInteger( &eventnum );
	arc.ArchiveInteger( &first_statement );
	arc.ArchiveInteger( &parm_start );
	arc.ArchiveInteger( &parm_total );
	arc.ArchiveInteger( &locals );
	arc.ArchiveInteger( &profile );
	arc.ArchiveString( &s_name );
	arc.ArchiveString( &s_file );
	arc.ArchiveInteger( &maxparms );
	arc.ArchiveInteger( &numparms );
	arc.ArchiveRaw( parm_size, sizeof( parm_size ) );
	arc.ArchiveRaw( parm_type, sizeof( parm_type ) );
}

def_t::def_t() {
	type = NULL;
	next = NULL;
	ofs = 0;
	localofs = 0;
	scope = NULL;
	initialized = 0;
}

void def_t::Archive( Archiver &arc ) {
	Class::Archive( arc );

	arc.ArchiveObjectPointer( (Class **)&type );
	arc.ArchiveString( &name );
	arc.ArchiveInteger( &ofs );
	arc.ArchiveInteger( &localofs );
	arc.ArchiveObjectPointer( (Class **)&scope );
	arc.ArchiveInteger( &initialized );
	arc.ArchiveObjectPointer( (Class **)&type );
}

def_t::def_t( type_t *t, const str &n ) {
	type = t;
	name = n;
	next = NULL;
	ofs = 0;
	localofs = 0;
	scope = NULL;
	initialized = 0;
}


def_t *Program::GetDef( type_t *type, const char *name, def_t *scope, bool allocate, Lexer *lexer ) {
	def_t *def;
	int    ofs;
	char   element[68];

	for ( def = def_head.next; def; def = def->next ) {
		if ( !strcmp( def->name.c_str(), name ) ) {
			if ( !def->scope || ( def->scope == scope ) ) {
				if ( type && ( def->type != type ) && lexer ) {
					lexer->ParseError( "Type mismatch on redeclaration of %s", name );
				}

				return def;
			}
		}
	}

	if ( !allocate ) {
		return NULL;
	}

	if ( numpr_globals + 3 > MAX_REGS ) {
		gi.Error( ERR_DROP, "Exceeded max script variables." );
	}

	def = new def_t;
	def->next = NULL;
	def_tail->next = def;
	def_tail = def;
	def->name = name;
	def->type = type;
	def->scope = scope;
	ofs = numpr_globals;
	def->ofs = ofs;
	if ( scope ) {
		def->localofs = locals_start - numpr_globals - 1;
	} else {
		def->localofs = ofs;
	}

	pr_global_defs[numpr_globals] = def;
	if ( type->type == ev_vector ) {
		sprintf( element, "%s_x", name );
		GetDef( &type_float, element, scope, true, lexer );
		sprintf( element, "%s_y", name );
		GetDef( &type_float, element, scope, true, lexer );
		sprintf( element, "%s_z", name );
		GetDef( &type_float, element, scope, true, lexer );
	} else {
		numpr_globals += type_size[type->type];
	}

	return def;
}

int Program::CopyString( const char *string ) {
	int index;

	index = AllocString();

	if ( string )
		strings[index].value = string;
	else
		strings[index].value = emptystring;

	return index;
}

def_t *Program::BeginCompilation( void ) {
	int i;

	numpr_globals = 4;
	locals_end = 4;
	locals_start = 4;
	numstatements = 0;
	numfunctions = 0;

	for ( i = 0; i < 1024; i++ ) {
		strings[i].inuse = false;
		strings[i].value.CapLength( 0 );
	}
	strings[0].inuse = true;

	def_tail = &def_head;

	for ( i = 0; i < 4; i++ ) {
		pr_global_defs[i] = &def_void;
	}

	types = &type_function;
	type_function.next = NULL;
	pr_error_count = 0;

	GetDef( &type_void, "cam", NULL, true, NULL );
	return GetDef( &type_void, "dialogtext", NULL, true, NULL );
}

void Program::FreeData( void ) {
	type_t *type;
	type_t *next;
	def_t  *def;
	def_t  *nextdef;
	int     i;

	for ( type = types; type != &type_function; type = next ) {
		next = type->next;
		if ( type->def ) {
			delete type->def;
		}
		delete type;
	}
	types = &type_function;
	type_function.next = NULL;

	for ( def = def_head.next; def; def = nextdef ) {
		nextdef = def->next;
		delete def;
	}
	def_head.next = NULL;
	def_tail = 0;

	for ( i = 0; i < 1024; i++ ) {
		strings[i].inuse = false;
		strings[i].value = emptystring;
	}
	strings[0].inuse = true;

	memset( pr_global_defs, 0, sizeof( pr_global_defs ) );
	memset( pr_globals, 0, sizeof( pr_globals ) );
	numpr_globals = 0;
	locals_start = 0;
	locals_end = 0;
	memset( statements, 0, sizeof( statements ) );
	numstatements = 0;

	for ( i = 0; i < MAX_FUNCTIONS; i++ ) {
		functions[i].eventnum = 0;
		functions[i].first_statement = 0;
		functions[i].parm_start = 0;
		functions[i].parm_total = 0;
		functions[i].locals = 0;
		functions[i].profile = 0;
		functions[i].s_name = emptystring;
		functions[i].s_file = emptystring;
		functions[i].maxparms = 0;
		functions[i].numparms = 0;
		memset( functions[i].parm_size, 0, sizeof( functions[i].parm_size ) );
		memset( functions[i].parm_type, 0, sizeof( functions[i].parm_type ) );
	}

	numfunctions = 0;
	pr_error_count = 0;
	s_file = emptystring;
}

void type_t::Archive( Archiver &arc ) {
	int i;

	Class::Archive( arc );

	ArchiveEnum( type, etype_t );
	if ( arc.Loading() ) {
#if defined(ALICE_VITA)
		// The six built-in types and their definitions are process globals.
		// Program::Archive has already read these definitions. Keep the
		// original addresses when reading their second appearance, since
		// the per-level allocator is discarded before the next level saves.
		if ( this == &type_void ) def = &def_void;
		else if ( this == &type_string ) def = &def_string;
		else if ( this == &type_float ) def = &def_float;
		else if ( this == &type_vector ) def = &def_vector;
		else if ( this == &type_entity ) def = &def_entity;
		else if ( this == &type_function ) def = &def_function;
		else
#endif
			def = new def_t;
	}

	arc.ArchiveObject( def );
	arc.ArchiveObjectPointer( (Class **)&aux_type );
	arc.ArchiveInteger( &num_parms );
	if ( arc.Loading() && ( num_parms > MAX_PARMS ) ) {
		arc.FileError( "Invalid parameter count %d.", num_parms );
		return;
	}
	arc.ArchiveInteger( &min_parms );
	for ( i = 0; i < num_parms; i++ ) {
		arc.ArchiveObjectPointer( (Class **)&parm_types[i] );
	}
}

type_t *Program::FindType( type_t *type ) {
	type_t *check;
	def_t  *newdef;
	int     i;

	for ( check = types; check != NULL; check = check->next ) {
		if ( check->type == type->type && check->aux_type == type->aux_type ) {
			if ( ( check->min_parms == -1 || check->min_parms == type->min_parms ) && check->num_parms == type->num_parms ) {
				for ( i = 0; i < type->num_parms; i++ ) {
					if ( check->parm_types[i] != type->parm_types[i] ) {
						break;
					}
				}

				if ( i == type->num_parms ) {
					return check;
				}
			}
		}
	}

	check = new type_t( (etype_t)-1, NULL, NULL, NULL );
	*check = *type;
	check->next = types;
	types = check;

	newdef = new def_t;
	newdef->name = complextypestring;
	newdef->type = check;
	check->def = newdef;

	return check;
}

void Program::CreateDefForEvent( Event *ev ) {
	type_t       type( (etype_t)-1, NULL );
	dfunction_t *func;
	def_t       *def;
	EventArgDef *arg;
	type_t      *t;
	int          numargs;
	int          optional;
	int          i;

	if ( ev->definition ) {
		numargs = ev->definition->NumObjects();
		if ( numargs > MAX_PARMS ) {
			gi.DPrintf( "Event '%s' has too many arguments for function call.\n", ev->getName() );
			return;
		}
	} else {
		numargs = 0;
	}

	if ( numfunctions >= MAX_FUNCTIONS ) {
		gi.Error( ERR_DROP, "Exceeded max functions while declaring events." );
	}

	func = &functions[numfunctions];
	func->parm_total = 0;
	func->parm_start = numpr_globals;
	memset( &type, 0, sizeof( type_t ) );
	type.type = ev_function;
	if ( ev->returntype ) {
		switch ( ev->returntype->type ) {
		case IS_STRING:
			type.aux_type = &type_string;
			break;

		case IS_VECTOR:
			type.aux_type = &type_vector;
			break;

		case IS_ENTITY:
			type.aux_type = &type_entity;
			break;

		default:
			type.aux_type = &type_float;
			break;
		}
	} else {
		type.aux_type = &type_void;
	}

	type.num_parms = 0;
	type.min_parms = 0;
	optional = 0;
	for ( i = 1; i <= numargs; i++ ) {
		arg = !ev->definition ? NULL : &ev->definition->ObjectAt( i );
		if ( !optional ) {
			optional = arg->optional;
			if ( !optional ) {
				type.min_parms++;
			}
		}

		switch ( arg->type ) {
		case IS_STRING:
			t = &type_string;
			break;

		case IS_VECTOR:
			t = &type_vector;
			break;

		case IS_ENTITY:
			t = &type_entity;
			break;

		default:
			t = &type_float;
			break;
		}

		func->parm_total += type_size[t->type];
		func->parm_size[type.num_parms] = type_size[t->type];
		func->parm_type[type.num_parms] = t->type;
		type.parm_types[type.num_parms] = t;
		type.num_parms++;
	}

	t = FindType( &type );
	def = GetDef( t, ev->getName(), NULL, true, NULL );
	def->initialized = 1;
	setInteger( def->ofs, numfunctions );
	func->eventnum = (int)*ev;
	func->first_statement = -1;
	func->s_name = def->name;
	func->s_file = s_file;
	func->maxparms = def->type->num_parms;
	func->numparms = def->type->min_parms;
	func->locals = 0;
	numfunctions++;
}

void Program::Archive( Archiver &arc ) {
	int     i;
	int     num;
	type_t *type;
	type_t *prevtype;
	def_t  *def;
	def_t  *prevdef;

	Class::Archive( arc );

	arc.ArchiveObject( &def_void );
	arc.ArchiveObject( &def_string );
	arc.ArchiveObject( &def_float );
	arc.ArchiveObject( &def_vector );
	arc.ArchiveObject( &def_entity );
	arc.ArchiveObject( &def_function );
	arc.ArchiveObject( &type_void );
	arc.ArchiveObject( &type_string );
	arc.ArchiveObject( &type_float );
	arc.ArchiveObject( &type_vector );
	arc.ArchiveObject( &type_entity );
	arc.ArchiveObject( &type_function );

	arc.ArchiveInteger( &numpr_globals );
	if ( arc.Loading() && ( numpr_globals < 0 || numpr_globals > MAX_REGS ) ) {
		arc.FileError( "Invalid global count %d.", numpr_globals );
		return;
	}
	arc.ArchiveRaw( pr_globals, sizeof( pr_globals ) );
	arc.ArchiveInteger( &locals_start );
	arc.ArchiveInteger( &locals_end );
	for ( i = 0; i < 1024; i++ ) {
		arc.ArchiveBool( &strings[i].inuse );
		arc.ArchiveString( &strings[i].value );
	}

	arc.ArchiveInteger( &numstatements );
	if ( arc.Loading() && ( numstatements < 0 || numstatements > MAX_STATEMENTS ) ) {
		arc.FileError( "Invalid statement count %d.", numstatements );
		return;
	}
	arc.ArchiveRaw( statements, sizeof( statements[0] ) * numstatements );
	arc.ArchiveInteger( &numfunctions );
	if ( arc.Loading() && ( numfunctions < 0 || numfunctions > MAX_FUNCTIONS ) ) {
		arc.FileError( "Invalid function count %d.", numfunctions );
		return;
	}
	for ( i = 0; i < numfunctions; i++ ) {
		arc.ArchiveObject( &functions[i] );
	}

	if ( arc.Saving() ) {
		num = 0;
		for ( type = types; type; type = type->next ) {
			num++;
		}
	}
	arc.ArchiveInteger( &num );
	if ( arc.Saving() ) {
		for ( type = types; type; type = type->next ) {
			arc.ArchiveObject( type );
		}
	} else {
		prevtype = types;
		for ( i = 0; i < num; i++ ) {
			type = new type_t( (etype_t)-1, NULL, NULL, NULL );
			arc.ArchiveObject( type );
			type->next = NULL;
			prevtype->next = type;
			prevtype = type;
		}
	}

	if ( arc.Saving() ) {
		num = 0;
		for ( def = def_head.next; def; def = def->next ) {
			num++;
		}
	}
	arc.ArchiveInteger( &num );
	if ( arc.Saving() ) {
		for ( def = def_head.next; def; def = def->next ) {
			arc.ArchiveObject( def );
		}
	} else {
		def_tail = &def_head;
		prevdef = &def_head;
		for ( i = 0; i < num; i++ ) {
			def = new def_t;
			arc.ArchiveObject( def );
			def->next = NULL;
			prevdef->next = def;
			prevdef = def;
		}
	}

	arc.ArchiveInteger( &pr_error_count );
	filenames.Archive( arc );
	arc.ArchiveString( &s_file );
	for ( i = 0; i < MAX_REGS; i++ ) {
#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
		if ( arc.Saving() && !pr_global_defs[i] ) {
			int start = i;
			while ( i + 1 < MAX_REGS && !pr_global_defs[i + 1] ) ++i;
			arc.WriteNullPointers( i - start + 1 );
			continue;
		}
#endif
		arc.ArchiveObjectPointer( (Class **)&pr_global_defs[i] );
	}
}
