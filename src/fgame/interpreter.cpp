#include "g_local.h"
#include "interpreter.h"
#include "scriptmaster.h"
#include "globalcmd.h"
#include "archive.h"
#include "worldspawn.h"
#include "camera.h"
#include "dialog.h"
#include "scriptslave.h"

void Interpreter::ThreadCall( Interpreter *source, dfunction_t *newf, int args ) {
	int i;
	int start;

	Reset();

	start = source->localstack_used - args;
	for ( i = 0; i < args; i++ ) {
		localstack_type[i] = source->localstack_type[start + i];
		switch ( localstack_type[i] ) {
		case ev_string:
			localstack[i] = program->AllocString();
			program->strings[localstack[i]].value = program->StringAt( source->localstack[start + i] ).value;
			break;

		case ev_vector:
			localstack[i] = source->localstack[start + i];
			localstack[i + 1] = source->localstack[start + i + 1];
			localstack[i + 2] = source->localstack[start + i + 2];
			localstack_type[i + 1] = ev_float;
			localstack_type[i + 2] = ev_float;
			i += 2;
			break;

		default:
			localstack[i] = source->localstack[start + i];
			break;
		}
	}

	localstack_used = args;
	localstack_base = 0;

	instruction_pointer = EnterFunction( newf );
	CancelEventsOfType( EV_ScriptThread_Execute );
	PostEvent( EV_ScriptThread_Execute, 0 );
}

Interpreter::Interpreter() {
	localstack_used = 0;
	localstack_base = 0;
	threadnum = 0;
	program = &::program;

	Reset();
}

void Interpreter::Archive( Archiver &arc ) {
	int i;

	Listener::Archive( arc );

	arc.ArchiveInteger( &pr_depth );
	if ( arc.Loading() && ( ( pr_depth < 0 ) || ( pr_depth > MAX_STACK_DEPTH ) ) ) {
		pr_depth = 0;
		arc.FileError( "Invalid script stack." );
		return;
	}

	for ( i = 0; i < pr_depth; i++ ) {
		arc.ArchiveInteger( &pr_stack[i].s );
		arc.ArchiveObjectPointer( (Class **)&pr_stack[i].f );
		arc.ArchiveInteger( &pr_stack[i].stackbase );
	}

	arc.ArchiveRaw( localstack_type, sizeof( localstack_type ) );
	arc.ArchiveRaw( localstack, sizeof( localstack ) );
	arc.ArchiveInteger( &localstack_used );
	arc.ArchiveInteger( &localstack_base );
	if ( arc.Loading() && ( ( localstack_used < 0 ) || ( localstack_used > LOCALSTACK_SIZE ) ) ) {
		localstack_used = 0;
		arc.FileError( "Invalid script stack." );
		return;
	}
	arc.ArchiveBool( &pr_trace );
	arc.ArchiveObjectPointer( (Class **)&pr_xfunction );
	arc.ArchiveInteger( &pr_xstatement );
	arc.ArchiveInteger( &instruction_pointer );
	arc.ArchiveBool( &doneProcessing );
	arc.ArchiveBool( &threadDying );
	updateList.Archive( arc );
	arc.ArchiveInteger( &threadnum );
	arc.ArchiveString( &threadName );
}

Interpreter::~Interpreter() {
	Director.NotifyOtherThreads( threadnum );
	Director.RemoveThread( threadnum );
	CleanupStack( 0, localstack_used );
}

CLASS_DECLARATION( Listener, Interpreter, NULL ) {
	{ &EV_ScriptThread_Execute, &Interpreter::Execute },
	{ NULL, NULL }
};
const char *Interpreter::GlobalString( int ofs ) {
	return "";
}

const char *Interpreter::GlobalStringNoContents( int ofs ) {
	return "";
}

void Interpreter::PrintStatement( dstatement_t *s ) {
	int i;

	if ( s->op < 99 ) {
		Com_Printf( "%s ", pr_opcodes[s->op].name );
		i = strlen( pr_opcodes[s->op].name );
		for ( ; i < 10; i++ ) {
			Com_Printf( " " );
		}
	}

	if ( ( s->op == OP_IF ) || ( s->op == OP_IFNOT ) ) {
		Com_Printf( "%sbranch %i", GlobalString( s->a ), s->b );
	} else if ( s->op == OP_GOTO ) {
		Com_Printf( "branch %i", s->a );
	} else if ( (unsigned)( s->op - OP_STORE_F ) < 6 ) {
		Com_Printf( "%s", GlobalString( s->a ) );
		Com_Printf( "%s", GlobalStringNoContents( s->b ) );
	} else {
		if ( s->a ) {
			Com_Printf( "%s", GlobalString( s->a ) );
		}
		if ( s->b ) {
			Com_Printf( "%s", GlobalString( s->b ) );
		}
		if ( s->c ) {
			Com_Printf( "%s", GlobalStringNoContents( s->c ) );
		}
	}
	Com_Printf( "\n" );
}

void Interpreter::StackTrace( void ) {
	dfunction_t *f;
	int          i;

	if ( pr_depth <= 0 ) {
		Com_Printf( "<NO STACK>\n" );
		return;
	}

	pr_stack[pr_depth].f = pr_xfunction;
	for ( i = pr_depth; i >= 0; i-- ) {
		f = pr_stack[i].f;

		if ( !f ) {
			Com_Printf( "<NO FUNCTION>\n" );
		} else {
			Com_Printf( "%12s : %s\n", f->s_file.c_str(), f->s_name.c_str() );
		}
	}
}

void Interpreter::Profile( void ) {
	dfunction_t *f;
	dfunction_t *best;
	int          max;
	int          num;
	int          i;

	num = 0;
	do {
		max = 0;
		best = NULL;
		for ( i = 0; i < program->numfunctions; i++ ) {
			f = &program->functions[i];
			if ( f->profile > max ) {
				max = f->profile;
				best = f;
			}
		}

		if ( best ) {
			if ( num < 10 ) {
				Com_Printf( "%7i %s\n", best->profile, best->s_name.c_str() );
			}
			num++;
			best->profile = 0;
		}
	} while ( best );
}

void Interpreter::RunError( const char *error, ... ) {
	va_list argptr;
	char    string[1024];

	va_start( argptr, error );
	_vsnprintf( string, sizeof( string ) - 1, error, argptr );
	va_end( argptr );
	string[sizeof( string ) - 1] = 0;

	StackTrace();
	Com_Printf( "%s\n", string );

	pr_depth = 0;

	gi.Error( ERR_DROP, "Program error" );
}

int Interpreter::EnterFunction( dfunction_t *f ) {
	int     i;
	int     c;
	int     o;
	int     stackpos;
	etype_t type;

	if ( pr_depth >= MAX_STACK_DEPTH ) {
		RunError( "stack overflow" );
	}

	pr_stack[pr_depth].s = pr_xstatement;
	pr_stack[pr_depth].f = pr_xfunction;
	pr_stack[pr_depth].stackbase = localstack_base;
	pr_depth++;

	c = f->locals - f->parm_total;
	if ( localstack_used + c > LOCALSTACK_SIZE ) {
		RunError( "EnterFuncton: locals stack overflow\n" );
	}

	o = f->parm_start + f->parm_total;
	for ( i = 0; i < c; i++ ) {
		stackpos = localstack_used + i;
		type = program->pr_global_defs[o + i]->type->type;
		localstack_type[stackpos] = type;
		switch ( localstack_type[stackpos] ) {
		case ev_string:
			localstack[stackpos] = program->AllocString();
			break;

		case ev_vector:
			localstack[stackpos] = program->getInteger( o + i );
			localstack[stackpos + 1] = program->getInteger( o + i + 1 );
			localstack[stackpos + 2] = program->getInteger( o + i + 2 );
			localstack_type[stackpos + 1] = ev_float;
			localstack_type[stackpos + 2] = ev_float;
			i += 2;
			break;

		default:
			localstack[stackpos] = program->getInteger( o + i );
			break;
		}
	}

	localstack_used += c;
	localstack_base = localstack_used - f->locals - 1;

	pr_xfunction = f;

	return f->first_statement - 1;
}

void Interpreter::CleanupStack( int localstack_used, int oldstacktop ) {
	int i;

	for ( i = localstack_used; i < oldstacktop; i++ ) {
		if ( localstack_type[i] == ev_string ) {
			program->FreeString( localstack[i] );
		}
		localstack_type[i] = ev_void;
	}
}

int Interpreter::LeaveFunction( void ) {
	int oldstacktop;

	if ( pr_depth <= 0 ) {
		gi.Error( ERR_DROP, "prog stack underflow" );
	}

	oldstacktop = localstack_used;
	localstack_used -= pr_xfunction->locals;
	if ( localstack_used < 0 ) {
		RunError( "LeaveFunction: locals stack underflow\n" );
	}

	CleanupStack( localstack_used, oldstacktop );

	pr_depth--;
	pr_xfunction = pr_stack[pr_depth].f;
	localstack_base = pr_stack[pr_depth].stackbase;

	return pr_stack[pr_depth].s;
}

void Interpreter::DoMove( void ) {
}

void Interpreter::Reset( void ) {
	CleanupStack( 0, localstack_used );

	pr_depth = 0;
	localstack_used = 0;
	localstack_base = 0;
	pr_trace = false;
	pr_xfunction = NULL;
	pr_xstatement = -1;
	threadDying = false;
	doneProcessing = true;

	memset( localstack, 0, sizeof( localstack ) );
	memset( pr_stack, 0, sizeof( pr_stack ) );
}

qboolean Interpreter::labelExists( const char *label ) {
	int num;

	num = program->findFunction( label );
	if ( num && ( num < program->numfunctions ) ) {
		return qtrue;
	}

	return qfalse;
}

qboolean Interpreter::Goto( const char *label ) {
	int num;

	num = program->findFunction( label );
	if ( ( num >= 0 ) && ( num < program->numfunctions ) ) {
		instruction_pointer = EnterFunction( &program->functions[num] );
		CancelEventsOfType( EV_ScriptThread_Execute );
		PostEvent( EV_ScriptThread_Execute, 0 );
		return qtrue;
	}

	gi.DPrintf( "Can't find function '%s' in program\n", label );
	return qfalse;
}

qboolean Interpreter::Setup( int num, const char *label ) {
	Reset();

	threadnum = num;
	threadName = label;

	return Goto( label );
}


const char *param_types[] = {
	"void",
	"string",
	"float",
	"vector",
	"entity",
	"function"
};

Event *Interpreter::EventForFunction( dfunction_t *func, int args ) {
	Event      *ev;
	int         i;
	int         k;
	int         start;
	int        *arg;
	int         num;
	TargetList *tlist;

	ev = new Event( func->eventnum );
	ev->SetSource( EV_FROM_SCRIPT );
	ev->SetThread( (CThread *)this );
	ev->SetLineNumber( program->statements[instruction_pointer].linenumber );

#ifdef ALICE_VITA
	// Count parameters using the same bounds and word sizes as the
	// dispatch loop. Vectors occupy three stack words but one slot.
	if ( args > 1 ) {
		for ( i = 0, k = 0; i < args && k < MAX_PARMS; i += func->parm_size[k], k++ ) {
		}
		ev->ReserveArguments( k );
	}
#endif
	start = localstack_used - args;
	for ( i = 0, k = 0; ( i < args ) && ( k < MAX_PARMS ); i += func->parm_size[k], k++ ) {
		arg = &localstack[start + i];
		if ( ( func->parm_type[k] != localstack_type[start + i] ) && ( func->parm_type[k] != ev_vector ) &&
			( localstack_type[start + i] != ev_float ) ) {
			RunError( "===============================\nType mismatch on line %d. Func %s expected %s, got %s\n===============================\n",
				program->statements[instruction_pointer].linenumber, func->s_name.c_str(), param_types[func->parm_type[k]],
				param_types[localstack_type[start + i]] );
		}

		switch ( func->parm_type[k] ) {
		case ev_string:
			ev->AddString( program->StringAt( *arg ).value );
			break;

		case ev_float:
			ev->AddFloat( *(float *)arg );
			break;

		case ev_vector:
			ev->AddVector( Vector( ( (float *)arg )[0], ( (float *)arg )[1], ( (float *)arg )[2] ) );
			break;

		case ev_entity:
			num = *arg;
			if ( num > 0 ) {
				ev->AddEntity( G_GetEntity( num - 1 ) );
			} else if ( num < 0 ) {
				tlist = world->GetTargetList( -num );
				if ( tlist ) {
					ev->AddEntity( tlist->GetNextEntity( NULL ) );
				} else {
					ev->AddEntity( NULL );
				}
			} else {
				ev->AddEntity( NULL );
			}
			break;

		default:
			RunError( "Bad type on builtin call" );
			break;
		}
	}

	return ev;
}

void Interpreter::Execute( Event *ev ) {
	eval_t       *a;
	eval_t       *b;
	eval_t       *c;
	dstatement_t *st;
	dfunction_t  *newf;
	int           runaway;
	int           oldstacktop;
	int           num;
	int           i;
	int           n;
	str          *s;
	Listener     *obj;
	Entity       *ent;
	TargetList   *tlist;
	Event        *event;
	CThread      *newthread;
	char          text[32];

	if ( threadDying ) {
		return;
	}

	runaway = 100000;
	updateList.ClearObjectList();
	doneProcessing = false;

	while ( !doneProcessing && !threadDying ) {
		instruction_pointer++;
		if ( ( instruction_pointer < 0 ) || ( instruction_pointer >= program->numstatements ) ) {
			RunError( "Execute: invalid statement %d\n", instruction_pointer );
		}

		st = &program->statements[instruction_pointer];
		if ( st->a < 0 ) {
			if ( ( (unsigned)( localstack_base - st->a ) > LOCALSTACK_SIZE - 3 ) && ( st->op != OP_GOTO ) ) {
				RunError( "Execute: invalid local %d\n", st->a );
			}
			a = (eval_t *)&localstack[localstack_base - st->a];
		} else {
			a = (eval_t *)&program->pr_globals[st->a];
		}

		if ( st->b < 0 ) {
			if ( ( (unsigned)( localstack_base - st->b ) > LOCALSTACK_SIZE - 3 ) && ( st->op != OP_IF ) && ( st->op != OP_IFNOT ) ) {
				RunError( "Execute: invalid local %d\n", st->b );
			}
			b = (eval_t *)&localstack[localstack_base - st->b];
		} else {
			b = (eval_t *)&program->pr_globals[st->b];
		}

		if ( st->c < 0 ) {
			if ( (unsigned)( localstack_base - st->c ) > LOCALSTACK_SIZE - 3 ) {
				RunError( "Execute: invalid local %d\n", st->c );
			}
			c = (eval_t *)&localstack[localstack_base - st->c];
		} else {
			c = (eval_t *)&program->pr_globals[st->c];
		}

		if ( !--runaway ) {
			RunError( "runaway loop error" );
		}

		pr_xfunction->profile++;
		pr_xstatement = instruction_pointer;

		if ( pr_trace ) {
			PrintStatement( st );
		}

		switch ( st->op ) {
		case OP_ADD_F:
			c->_float = a->_float + b->_float;
			break;

		case OP_ADD_V:
			c->vector[0] = a->vector[0] + b->vector[0];
			c->vector[1] = a->vector[1] + b->vector[1];
			c->vector[2] = a->vector[2] + b->vector[2];
			break;

		case OP_ADD_S:
			program->StringAt( c->string ).value = program->StringAt( a->string ).value + program->StringAt( b->string ).value;
			break;

		case OP_ADD_FS:
			sprintf( text, "%d", (int)a->_float );
			program->StringAt( c->string ).value = text + program->StringAt( b->string ).value;
			break;

		case OP_ADD_SF:
			sprintf( text, "%d", (int)b->_float );
			program->StringAt( c->string ).value = program->StringAt( a->string ).value + text;
			break;

		case OP_SUB_F:
			c->_float = a->_float - b->_float;
			break;

		case OP_SUB_V:
			c->vector[0] = a->vector[0] - b->vector[0];
			c->vector[1] = a->vector[1] - b->vector[1];
			c->vector[2] = a->vector[2] - b->vector[2];
			break;

		case OP_MUL_F:
			c->_float = a->_float * b->_float;
			break;

		case OP_MUL_V:
			c->_float = a->vector[0] * b->vector[0] + a->vector[1] * b->vector[1] + a->vector[2] * b->vector[2];
			break;

		case OP_MUL_FV:
			c->vector[0] = a->_float * b->vector[0];
			c->vector[1] = a->_float * b->vector[1];
			c->vector[2] = a->_float * b->vector[2];
			break;

		case OP_MUL_VF:
			c->vector[0] = b->_float * a->vector[0];
			c->vector[1] = b->_float * a->vector[1];
			c->vector[2] = b->_float * a->vector[2];
			break;

		case OP_DIV_F:
			if ( b->_float ) {
				c->_float = a->_float / b->_float;
			} else {
				c->_float = 0;
			}
			break;

		case OP_BITAND:
			c->_float = (int)a->_float & (int)b->_float;
			break;

		case OP_BITOR:
			c->_float = (int)a->_float | (int)b->_float;
			break;

		case OP_GE:
			c->_float = a->_float >= b->_float;
			break;

		case OP_LE:
			c->_float = a->_float <= b->_float;
			break;

		case OP_GT:
			c->_float = a->_float > b->_float;
			break;

		case OP_LT:
			c->_float = a->_float < b->_float;
			break;

		case OP_AND:
			c->_float = a->_float && b->_float;
			break;

		case OP_OR:
			c->_float = a->_float || b->_float;
			break;

		case OP_NOT_F:
			c->_float = !a->_float;
			break;

		case OP_NOT_V:
			c->_float = !a->vector[0] && !a->vector[1] && !a->vector[2];
			break;

		case OP_NOT_S:
			s = &program->StringAt( a->string ).value;
			c->_float = !s || !s->length();
			break;

		case OP_NOT_FNC:
			c->_float = !a->function;
			break;

		case OP_NOT_ENT:
			c->_float = !a->edict;
			break;

		case OP_EQ_F:
			c->_float = a->_float == b->_float;
			break;

		case OP_EQ_V:
			c->_float = ( a->vector[0] == b->vector[0] ) && ( a->vector[1] == b->vector[1] ) && ( a->vector[2] == b->vector[2] );
			break;

		case OP_EQ_S:
			c->_float = !program->StringAt( a->string ).value.cmp( program->StringAt( b->string ).value );
			break;

		case OP_EQ_E:
			c->_float = a->_int == b->_int;
			break;

		case OP_EQ_FNC:
			c->_float = a->function == b->function;
			break;

		case OP_NE_F:
			c->_float = a->_float != b->_float;
			break;

		case OP_NE_V:
			c->_float = ( a->vector[0] != b->vector[0] ) || ( a->vector[1] != b->vector[1] ) || ( a->vector[2] != b->vector[2] );
			break;

		case OP_NE_S:
			c->_float = program->StringAt( a->string ).value.cmp( program->StringAt( b->string ).value );
			break;

		case OP_NE_E:
			c->_float = a->_int != b->_int;
			break;

		case OP_NE_FNC:
			c->_float = a->function != b->function;
			break;

		case OP_ADDSTORE_F:
			b->_float += a->_float;
			break;

		case OP_SUBSTORE_F:
			b->_float -= a->_float;
			break;

		case OP_MULSTORE_F:
			b->_float *= a->_float;
			break;

		case OP_DIVSTORE_F:
			if ( a->_float ) {
				b->_float /= a->_float;
			} else {
				b->_float = 0;
			}
			break;

		case OP_BITORSTORE:
			b->_float = (int)b->_float | (int)a->_float;
			break;

		case OP_BITANDSTORE:
			b->_float = (int)b->_float & (int)a->_float;
			break;

		case OP_INC_F:
			a->_float++;
			break;

		case OP_DEC_F:
			a->_float--;
			break;

		case OP_STORE_F:
		case OP_STORE_ENT:
		case OP_STORE_FNC:
			b->_int = a->_int;
			break;

		case OP_STORE_S:
			if ( st->b == OFS_RETURN ) {
				b->_int = 0;
			}
			program->StringAt( b->string ) = program->StringAt( a->string );
			break;

		case OP_STORE_V:
			b->vector[0] = a->vector[0];
			b->vector[1] = a->vector[1];
			b->vector[2] = a->vector[2];
			break;

		case OP_STORE_FTOS:
			if ( st->b == OFS_RETURN ) {
				b->_int = 0;
			}
			n = (int)a->_float;
			if ( a->_float == n ) {
				sprintf( text, "%d", n );
			} else {
				Com_sprintf( text, sizeof( text ), "%f", a->_float );
			}
			program->StringAt( b->string ).value = text;
			break;

		case OP_IFNOT:
			if ( !a->_int ) {
				instruction_pointer += st->b - 1;
			}
			break;

		case OP_IF:
			if ( a->_int ) {
				instruction_pointer += st->b - 1;
			}
			break;

		case OP_GOTO:
			instruction_pointer += st->a - 1;
			break;

		case OP_THREAD:
			if ( ( a->function <= 0 ) || ( a->function >= program->numfunctions ) ) {
				RunError( "NULL function" );
			}

			if ( ( st->b < 0 ) || ( st->b > localstack_used ) ) {
				RunError( "Execute: locals stack underflow\n" );
			}

			newf = &program->functions[a->function];
			if ( !skill->value && strstr( newf->s_name.c_str(), "FLIP_WALK_STEPS" ) ) {
				program->pr_globals[OFS_RETURN] = 0;
				program->pr_globals[OFS_RETURN + 1] = 0;
				program->pr_globals[OFS_RETURN + 2] = 0;
			} else {
				newthread = Director.CreateThread( newf->s_name.c_str() );
				newthread->ThreadCall( this, newf, st->b );
				program->pr_globals[OFS_RETURN] = newthread->threadnum;
				program->pr_globals[OFS_RETURN + 1] = 0;
				program->pr_globals[OFS_RETURN + 2] = 0;
			}

			oldstacktop = localstack_used;
			localstack_used -= st->b;
			if ( localstack_used < 0 ) {
				RunError( "Execute: locals stack underflow\n" );
			}
			CleanupStack( localstack_used, oldstacktop );
			break;

		case OP_CALL:
			if ( ( a->function <= 0 ) || ( a->function >= program->numfunctions ) ) {
				RunError( "NULL function" );
			}

			if ( ( st->b < 0 ) || ( st->b > localstack_used ) ) {
				RunError( "Execute: locals stack underflow\n" );
			}

			newf = &program->functions[a->function];
			if ( newf->first_statement < 0 ) {
				if ( ValidEventNum( newf->eventnum ) ) {
					ProcessEvent( EventForFunction( newf, st->b ) );
				}

				oldstacktop = localstack_used;
				localstack_used -= st->b;
				if ( localstack_used < 0 ) {
					RunError( "Execute: locals stack underflow\n" );
				}
				CleanupStack( localstack_used, oldstacktop );
				break;
			}

			instruction_pointer = EnterFunction( newf );
			break;

		case OP_CALL_OBJ:
			if ( ( a->function <= 0 ) || ( a->function >= program->numfunctions ) ) {
				RunError( "NULL function" );
			}

			if ( ( st->c < 0 ) || ( st->c > localstack_used ) ) {
				RunError( "Execute: locals stack underflow\n" );
			}

			newf = &program->functions[a->function];
			if ( ( st->b >= 4 ) && ( st->b < 6 ) ) {
				switch ( st->b ) {
				case 4:
					obj = &CameraMan;
					break;

				case 5:
					obj = &dialogText;
					break;

				default:
					obj = NULL;
					RunError( "Execute: Invalid object call\n" );
					break;
				}

				if ( obj->ValidEventNum( newf->eventnum ) ) {
					obj->ProcessEvent( EventForFunction( newf, st->c ) );
				}
			} else if ( b->edict > 0 ) {
				ent = G_GetEntity( b->edict - 1 );
				if ( ent && ent->ValidEventNum( newf->eventnum ) ) {
					if ( !updateList.ObjectInList( ent->entnum ) ) {
						updateList.AddObject( ent->entnum );
						ent->ProcessEvent( EV_ScriptSlave_NewOrders );
					}
					ent->ProcessEvent( EventForFunction( newf, st->c ) );
				}
			} else if ( b->edict < 0 ) {
				tlist = world->GetTargetList( -b->edict );
				if ( tlist ) {
					num = tlist->list.NumObjects();
					if ( num ) {
						event = EventForFunction( newf, st->c );
						for ( i = 1; i < num; i++ ) {
							ent = tlist->list.ObjectAt( i );
							if ( ent->ValidEventNum( newf->eventnum ) ) {
								if ( !updateList.ObjectInList( ent->entnum ) ) {
									updateList.AddObject( ent->entnum );
									ent->ProcessEvent( EV_ScriptSlave_NewOrders );
								}
								ent->ProcessEvent( new Event( event ) );
							} else {
								event->Error( "Entity '%s'(%d) cannot process event %s\n", ent->TargetName(), ent->entnum, event->getName() );
							}
						}

						ent = tlist->list.ObjectAt( i );
						if ( ent->ValidEventNum( newf->eventnum ) ) {
							if ( !updateList.ObjectInList( ent->entnum ) ) {
								updateList.AddObject( ent->entnum );
								ent->ProcessEvent( EV_ScriptSlave_NewOrders );
							}
							ent->ProcessEvent( event );
						} else {
							event->Error( "Entity '%s'(%d) cannot process event %s\n", ent->TargetName(), ent->entnum, event->getName() );
							delete event;
						}
					}
				}
			}

			oldstacktop = localstack_used;
			localstack_used -= st->c;
			if ( localstack_used < 0 ) {
				RunError( "Execute: locals stack underflow\n" );
			}
			CleanupStack( localstack_used, oldstacktop );
			break;

		case OP_PUSH_F:
			if ( localstack_used >= LOCALSTACK_SIZE ) {
				RunError( "Execute: locals stack overflow\n" );
			}
			localstack_type[localstack_used] = ev_float;
			localstack[localstack_used] = a->_int;
			localstack_used++;
			break;

		case OP_PUSH_FTOS:
			if ( localstack_used >= LOCALSTACK_SIZE ) {
				RunError( "Execute: locals stack overflow\n" );
			}
			n = (int)a->_float;
			if ( a->_float == n ) {
				sprintf( text, "%d", n );
			} else {
				Com_sprintf( text, sizeof( text ), "%f", a->_float );
			}
			localstack_type[localstack_used] = ev_string;
			n = program->AllocString();
			program->strings[n].value = text;
			localstack[localstack_used] = n;
			localstack_used++;
			break;

		case OP_PUSH_ENT:
			if ( localstack_used >= LOCALSTACK_SIZE ) {
				RunError( "Execute: locals stack overflow\n" );
			}
			localstack_type[localstack_used] = ev_entity;
			localstack[localstack_used] = a->_int;
			localstack_used++;
			break;

		case OP_PUSH_FNC:
			if ( localstack_used >= LOCALSTACK_SIZE ) {
				RunError( "Execute: locals stack overflow\n" );
			}
			localstack_type[localstack_used] = ev_function;
			localstack[localstack_used] = a->_int;
			localstack_used++;
			break;

		case OP_PUSH_S:
			if ( localstack_used >= LOCALSTACK_SIZE ) {
				RunError( "Execute: locals stack overflow\n" );
			}
			localstack_type[localstack_used] = ev_string;
			n = program->AllocString();
			program->strings[n].value = program->StringAt( a->string ).value;
			localstack[localstack_used] = n;
			localstack_used++;
			break;

		case OP_PUSH_V:
			if ( localstack_used + 3 > LOCALSTACK_SIZE ) {
				RunError( "Execute: locals stack overflow\n" );
			}
			localstack_type[localstack_used] = ev_float;
			localstack[localstack_used] = ( (int *)a->vector )[0];
			localstack_used++;
			localstack_type[localstack_used] = ev_float;
			localstack[localstack_used] = ( (int *)a->vector )[1];
			localstack_used++;
			localstack_type[localstack_used] = ev_float;
			localstack[localstack_used] = ( (int *)a->vector )[2];
			localstack_used++;
			break;

		case OP_DONE:
		case OP_RETURN:
			if ( st->a < 0 ) {
				if ( localstack_type[localstack_base - st->a] == ev_string ) {
					program->pr_globals[OFS_RETURN] = 0;
				} else {
					program->pr_globals[OFS_RETURN] = ( (float *)localstack )[localstack_base - st->a];
					program->pr_globals[OFS_RETURN + 1] = ( (float *)localstack )[localstack_base - st->a + 1];
					program->pr_globals[OFS_RETURN + 2] = ( (float *)localstack )[localstack_base - st->a + 2];
				}
			} else if ( st->a ) {
				program->pr_globals[OFS_RETURN] = program->GetFloat( st->a );
				program->pr_globals[OFS_RETURN + 1] = program->GetFloat( st->a + 1 );
				program->pr_globals[OFS_RETURN + 2] = program->GetFloat( st->a + 2 );
			}

			instruction_pointer = LeaveFunction();
			if ( !pr_depth ) {
				DoMove();
				Director.NotifyOtherThreads( threadnum );
				PostEvent( EV_Remove, 0 );
				doneProcessing = true;
				threadDying = true;
			}
			break;

		default:
			RunError( "Bad opcode %i", st->op );
			break;
		}
	}
}
