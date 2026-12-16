#include "q_shared.h"
#include "qcommon.h"
#include "alias.h"

static AliasList_t *Aliases = NULL;

AliasListNode_t *AliasListNode_New( void ) {
	AliasListNode_t *node;

	node = (AliasListNode_t *)Z_TagMalloc( sizeof( AliasListNode_t ), TAG_TIKI );
	memset( node, 0, sizeof( AliasListNode_t ) );
	memset( node->alias_name, 0, sizeof( node->alias_name ) );
	memset( node->real_name, 0, sizeof( node->real_name ) );
	node->weight = 1.0f;
	node->next = NULL;
	return node;
}

AliasList_t *AliasList_New( const char *name ) {
	AliasList_t *list;

	list = (AliasList_t *)Z_TagMalloc( sizeof( AliasList_t ), TAG_TIKI );
	memset( list, 0, sizeof( AliasList_t ) );
	list->num_in_list = 0;
	list->sorted_list = NULL;
	list->data_list = NULL;
	list->dirty = qfalse;
	if ( name ) {
		strncpy( list->name, name, sizeof( list->name ) );
	} else {
		list->name[0] = 0;
	}
	return list;
}

void Alias_ListClearActors( AliasList_t *list ) {
	AliasListNode_t  *ptr;
	AliasActorNode_t *actor_node;

	for ( ptr = list->data_list; ptr; ptr = ptr->next ) {
		actor_node = ptr->actor_list;
		while ( actor_node ) {
			ptr->actor_list = actor_node->next;
			Z_Free( actor_node );
			actor_node = ptr->actor_list;
		}
	}
}

void Alias_ListClear( AliasList_t *list ) {
	AliasListNode_t *node;
	AliasListNode_t *next;

	Alias_ListClearActors( list );

	if ( list->sorted_list ) {
		Z_Free( list->sorted_list );
	}

	node = list->data_list;
	while ( node ) {
		next = node->next;
		Z_Free( node );
		node = next;
	}

	list->num_in_list = 0;
	list->dirty = qfalse;
	list->sorted_list = NULL;
	list->data_list = NULL;
}

void Alias_ListDelete( AliasList_t *list ) {
	Alias_ListClear( list );
	Z_Free( list );
}

void Alias_ListAddParms( AliasListNode_t *node, const char *parameters ) {
	const char *token;
	float       value;
	int         ivalue;

	if ( !node || !parameters ) {
		return;
	}

	token = COM_GetToken( &parameters, qtrue );
	while ( token && token[0] ) {
		if ( !Q_stricmp( token, "global" ) ) {
			node->global_flag = qtrue;
		} else if ( !Q_stricmp( token, "stop" ) ) {
			node->stop_flag = qtrue;
		} else if ( !Q_stricmp( token, "timeout" ) ) {
			token = COM_GetToken( &parameters, qtrue );
			if ( !token || !token[0] ) {
				return;
			}
			value = atof( token );
			if ( value > 0 ) {
				node->timeout = value;
			} else {
				Com_Printf( "Timeout value out of range in %s alias\n", node->alias_name );
			}
		} else if ( !Q_stricmp( token, "maxuse" ) ) {
			token = COM_GetToken( &parameters, qtrue );
			if ( !token || !token[0] ) {
				return;
			}
			ivalue = atoi( token );
			if ( ivalue > 0 ) {
				node->maximum_use = ivalue;
			} else {
				Com_Printf( "Maximum use value out of range in %s alias\n", node->alias_name );
			}
		} else if ( !Q_stricmp( token, "weight" ) ) {
			token = COM_GetToken( &parameters, qtrue );
			if ( !token || !token[0] ) {
				return;
			}
			value = atof( token );
			if ( value > 0 ) {
				node->weight = value;
			} else {
				Com_Printf( "Weight value out of range in %s alias\n", node->alias_name );
			}
		} else {
			Com_Printf( "Unknown parameter for %s alias\n", node->alias_name );
		}
		token = COM_GetToken( &parameters, qtrue );
	}
}

AliasActorNode_t *AliasActorNode_New( void ) {
	AliasActorNode_t *node;

	node = (AliasActorNode_t *)Z_TagMalloc( sizeof( AliasActorNode_t ), TAG_TIKI );
	memset( node, 0, sizeof( AliasActorNode_t ) );
	if ( node ) {
		node->been_played_this_loop = qfalse;
		node->last_time_played = 0;
		node->number_of_times_played = 0;
		node->next = NULL;
	}
	return node;
}

AliasActorNode_t *Alias_FindActor( AliasListNode_t *node, int actor_number ) {
	AliasActorNode_t *actor_node;

	if ( node ) {
		for ( actor_node = node->actor_list; actor_node; actor_node = actor_node->next ) {
			if ( actor_node->actor_number == actor_number ) {
				return actor_node;
			}
		}
	}

	return NULL;
}

AliasActorNode_t *Alias_ListAddActor( AliasListNode_t *node, int actor_number ) {
	AliasActorNode_t *actor_node;

	actor_node = NULL;

	if ( !node ) {
		return actor_node;
	}

	if ( actor_number != -1 ) {
		if ( Alias_FindActor( node, actor_number ) ) {
			Com_Printf( "Actor %d already added to this %s alias\n", actor_number, node->alias_name );
			return NULL;
		}

		actor_node = AliasActorNode_New();
		if ( !actor_node ) {
			return NULL;
		}

		actor_node->actor_number = actor_number;
		actor_node->next = node->actor_list;
		node->actor_list = actor_node;
	}

	return actor_node;
}

void Alias_ListSort( AliasList_t *list ) {
	AliasListNode_t *root;
	AliasListNode_t *prev;
	AliasListNode_t *ptr;
	AliasListNode_t *smallest;
	AliasListNode_t *smallest_prev = NULL;
	AliasListNode_t *last;
	int              num;
	int              i;
	int              index;

	if ( !list || !list->dirty ) {
		return;
	}

	root = list->data_list;
	list->data_list = NULL;

	if ( list->sorted_list ) {
		Z_Free( list->sorted_list );
	}

	num = list->num_in_list;
	list->sorted_list = (AliasListNode_t **)Z_TagMalloc( num * sizeof( AliasListNode_t * ), TAG_TIKI );
	memset( list->sorted_list, 0, num * sizeof( AliasListNode_t * ) );

	last = NULL;
	index = 0;
	for ( i = 0; i < num; i++ ) {
		prev = root;
		smallest = root;
		for ( ptr = smallest->next; ptr; ptr = ptr->next ) {
			if ( strncmp( ptr->alias_name, smallest->alias_name, strlen( ptr->alias_name ) ) < 0 ) {
				smallest_prev = prev;
				smallest = ptr;
			}
			prev = ptr;
		}

		if ( smallest == root ) {
			root = smallest->next;
		} else {
			smallest_prev->next = smallest->next;
		}

		if ( last && !strncmp( last->alias_name, smallest->alias_name, strlen( last->alias_name ) ) ) {
			if ( strcmp( last->real_name, smallest->real_name ) ) {
				Com_DPrintf( "Duplicate Aliases for %s in list %s.\n", last->alias_name, list->name );
			}
			Z_Free( smallest );
		} else {
			list->sorted_list[index++] = smallest;
			smallest->next = list->data_list;
			list->data_list = smallest;
			last = smallest;
		}
	}

	list->dirty = qfalse;
	list->num_in_list = index;
}

int Alias_IsGlobal( AliasListNode_t *node, int actor_number ) {
	return ( actor_number == -1 ) || ( node->global_flag != 0 );
}

int Alias_ListNumNotUsed( AliasList_t *list, int min_index, int max_index, int actor_number ) {
	int               i;
	int               number_of_aliases;
	int               number_not_used;
	AliasListNode_t  *node;
	AliasActorNode_t *actor_node;

	if ( ( min_index == -1 ) || ( max_index == -1 ) ) {
		return 0;
	}

	number_of_aliases = max_index - min_index + 1;
	number_not_used = 0;

	for ( i = 0; i < number_of_aliases; i++ ) {
		node = list->sorted_list[min_index + i];

		if ( Alias_IsGlobal( node, actor_number ) ) {
			if ( !node->been_played_this_loop ) {
				number_not_used++;
			}
		} else {
			actor_node = Alias_FindActor( node, actor_number );

			if ( !actor_node ) {
				actor_node = Alias_ListAddActor( node, actor_number );
			}

			if ( actor_node && !actor_node->been_played_this_loop ) {
				number_not_used++;
			}
		}
	}

	return number_not_used;
}

AliasListNode_t *Alias_ListFindNode( AliasList_t *list, const char *alias ) {
	int  min;
	int  max;
	int  index;
	int  len;
	int  diff;
	int  i;
	char convalias[MAX_ALIAS_NAME_LENGTH];

	if ( !list ) {
		return NULL;
	}

	if ( !alias ) {
		return NULL;
	}

	if ( list->dirty ) {
		Alias_ListSort( list );
	}

	len = strlen( alias );
	if ( len + 1 > MAX_ALIAS_NAME_LENGTH ) {
		return NULL;
	}

	for ( i = 0; i < len; i++ ) {
		convalias[i] = tolower( alias[i] );
	}
	convalias[i] = 0;

	min = 0;
	max = list->num_in_list - 1;
	while ( max >= min ) {
		index = ( min + max ) >> 1;
		diff = strncmp( convalias, list->sorted_list[index]->alias_name, len );
		if ( diff < 0 ) {
			max = index - 1;
		} else if ( diff > 0 ) {
			min = index + 1;
		} else {
			return list->sorted_list[index];
		}
	}

	return NULL;
}

float randweight( void ) {
	return ( rand() & 0x7fff ) / 32768.0;
}

void Alias_ListFindRandomRange( AliasList_t *list, const char *alias, int *min_index, int *max_index, float *total_weight ) {
	int               min;
	int               max;
	int               index = 0;
	int               len;
	int               diff;
	int               i;
	char              convalias[MAX_ALIAS_NAME_LENGTH];
	float             totalweight;
	int               numfound = 0;
	AliasListNode_t **ptr;

	*min_index = -1;
	*max_index = -1;

	if ( !list ) {
		return;
	}

	if ( !alias ) {
		return;
	}

	if ( list->dirty ) {
		Alias_ListSort( list );
	}

	len = strlen( alias );
	if ( len + 1 > MAX_ALIAS_NAME_LENGTH ) {
		return;
	}

	for ( i = 0; i < len; i++ ) {
		convalias[i] = tolower( alias[i] );
	}
	convalias[i] = 0;

	min = 0;
	max = list->num_in_list - 1;
	while ( max >= min ) {
		index = ( min + max ) >> 1;
		diff = strncmp( convalias, list->sorted_list[index]->alias_name, len );
		if ( diff < 0 ) {
			max = index - 1;
		} else if ( diff > 0 ) {
			min = index + 1;
		} else {
			break;
		}
	}

	if ( max < min ) {
		return;
	}

	totalweight = 0;
	*min_index = index;
	*max_index = index;

	i = index;
	ptr = &list->sorted_list[i];
	for ( ; i >= 0; i-- ) {
		if ( strncmp( convalias, ( *ptr )->alias_name, len ) ) {
			break;
		}
		if ( ( *ptr )->alias_name[len] != '_' ) {
			numfound++;
			totalweight += ( *ptr )->weight;
			*min_index = i;
		}
		ptr--;
	}

	i = index + 1;
	ptr = &list->sorted_list[i];
	for ( ; i < list->num_in_list; i++ ) {
		if ( strncmp( convalias, ( *ptr )->alias_name, len ) ) {
			break;
		}
		if ( ( *ptr )->alias_name[len] != '_' ) {
			numfound++;
			totalweight += ( *ptr )->weight;
			*max_index = i;
		}
		ptr++;
	}

	if ( numfound ) {
		*total_weight = totalweight;
	} else {
		*min_index = -1;
		*max_index = -1;
	}
}

void Alias_ListDump( AliasList_t *list ) {
	int i;

	if ( !list ) {
		return;
	}

	if ( list->dirty ) {
		Alias_ListSort( list );
	}

	Com_DPrintf( "Alias List: %s\n", list->name );
	Com_DPrintf( "Alias Name / Weight / Real Name\n" );
	for ( i = 0; i < list->num_in_list; i++ ) {
		Com_DPrintf( "%32s %3.2f %s\n", list->sorted_list[i]->alias_name, list->sorted_list[i]->weight, list->sorted_list[i]->real_name );
	}
	Com_DPrintf( "%d total aliases\n", list->num_in_list );
}

qboolean Alias_Delete( const char *alias ) {
	return qtrue;
}

void Alias_Dump( void ) {
	if ( !Aliases ) {
		Aliases = AliasList_New( "Global" );
	}
	Alias_ListDump( Aliases );
}

void Alias_Clear( void ) {
	if ( !Aliases ) {
		Aliases = AliasList_New( "Global" );
	}
	Alias_ListClear( Aliases );
}

qboolean Alias_ListAdd( AliasList_t *list, const char *alias, const char *name, const char *parameters ) {
	AliasListNode_t *node;
	int              i;

	if ( !list ) {
		return qfalse;
	}

	if ( !list->dirty ) {
		node = Alias_ListFindNode( list, alias );
		if ( node ) {
			if ( strcmp( name, node->real_name ) ) {
				Com_DPrintf( "Duplicate Aliases for %s in list %s.\n", alias, list->name );
			}
			return qtrue;
		}
	} else {
		for ( node = list->data_list; node; node = node->next ) {
			if ( !strncmp( node->alias_name, alias, strlen( node->alias_name ) ) ) {
				return qtrue;
			}
		}
	}

	node = AliasListNode_New();
	if ( !node ) {
		Sys_Error( "Alias_ListAdd : Out of memory" );
	}

	strncpy( node->alias_name, alias, sizeof( node->alias_name ) - 1 );
	for ( i = 0; i < MAX_ALIAS_NAME_LENGTH; i++ ) {
		node->alias_name[i] = tolower( node->alias_name[i] );
	}
	strncpy( node->real_name, name, sizeof( node->real_name ) - 1 );
	node->global_flag = qfalse;
	node->stop_flag = qfalse;
	node->timeout = 0;
	node->maximum_use = -1;
	node->number_of_times_played = 0;
	node->been_played_this_loop = qfalse;
	node->last_time_played = 0;

	Alias_ListAddParms( node, parameters );

	list->num_in_list++;
	list->dirty = qtrue;
	node->next = list->data_list;
	list->data_list = node;

	return qtrue;
}

const char *Alias_ListFind( AliasList_t *list, const char *alias ) {
	AliasListNode_t *node;

	node = Alias_ListFindNode( list, alias );
	if ( node ) {
		return node->real_name;
	}
	return NULL;
}

void Alias_ListResetAlias( AliasList_t *list, int min_index, int max_index, int actor_number ) {
	int               i;
	int               number_of_aliases;
	AliasListNode_t  *node;
	AliasActorNode_t *actor_node;

	if ( ( min_index == -1 ) || ( max_index == -1 ) ) {
		return;
	}

	number_of_aliases = max_index - min_index + 1;

	for ( i = 0; i < number_of_aliases; i++ ) {
		node = list->sorted_list[min_index + i];

		if ( Alias_IsGlobal( node, actor_number ) ) {
			if ( !node->stop_flag && ( ( Sys_Milliseconds() - list->sorted_list[min_index + i]->last_time_played ) / 1000.0 > list->sorted_list[min_index + i]->timeout ) ) {
				if ( ( list->sorted_list[min_index + i]->maximum_use == -1 ) || ( list->sorted_list[min_index + i]->number_of_times_played < list->sorted_list[min_index + i]->maximum_use ) ) {
					list->sorted_list[min_index + i]->been_played_this_loop = qfalse;
				}
			}
		} else {
			actor_node = Alias_FindActor( node, actor_number );

			if ( actor_node && !node->stop_flag && ( ( Sys_Milliseconds() - actor_node->last_time_played ) / 1000.0 > list->sorted_list[min_index + i]->timeout ) ) {
				if ( ( list->sorted_list[min_index + i]->maximum_use == -1 ) || ( actor_node->number_of_times_played < list->sorted_list[min_index + i]->maximum_use ) ) {
					actor_node->been_played_this_loop = qfalse;
				}
			}
		}
	}
}

void Alias_ListUpdateDialog( AliasList_t *list, const char *alias, int number_of_times_played, byte been_played_this_loop, int last_time_played ) {
	int   min_index;
	int   max_index;
	float total_weight;

	Alias_ListFindRandomRange( list, alias, &min_index, &max_index, &total_weight );

	if ( ( min_index != -1 ) && ( min_index == max_index ) ) {
		list->sorted_list[min_index]->been_played_this_loop = been_played_this_loop;
		list->sorted_list[min_index]->last_time_played = last_time_played;
		list->sorted_list[min_index]->number_of_times_played = number_of_times_played;
	}
}

void Alias_ListAddActorDialog( AliasList_t *list, const char *alias, int actor_number, int number_of_times_played, byte been_played_this_loop, int last_time_played ) {
	int               min_index;
	int               max_index;
	float             total_weight;
	AliasActorNode_t *actor_node;

	Alias_ListFindRandomRange( list, alias, &min_index, &max_index, &total_weight );

	if ( ( min_index != -1 ) && ( min_index == max_index ) ) {
		actor_node = Alias_FindActor( list->sorted_list[min_index], actor_number );

		if ( !actor_node ) {
			actor_node = Alias_ListAddActor( list->sorted_list[min_index], actor_number );
		}

		actor_node->been_played_this_loop = been_played_this_loop;
		actor_node->actor_number = actor_number;
		actor_node->last_time_played = last_time_played;
		actor_node->number_of_times_played = number_of_times_played;
	}
}

const char *Alias_ListFindDialog( AliasList_t *list, const char *alias, int random, int actor_number ) {
	int               min_index;
	int               max_index;
	int               number_of_aliases;
	int               number_not_used;
	int               selected;
	int               count;
	int               i;
	float             total_weight;
	AliasListNode_t  *node;
	AliasActorNode_t *actor_node;

	if ( !list ) {
		return NULL;
	}

	Alias_ListFindRandomRange( list, alias, &min_index, &max_index, &total_weight );

	if ( ( min_index == -1 ) || ( max_index == -1 ) ) {
		return NULL;
	}

	number_of_aliases = max_index - min_index + 1;

	number_not_used = Alias_ListNumNotUsed( list, min_index, max_index, actor_number );

	if ( !number_not_used ) {
		Alias_ListResetAlias( list, min_index, max_index, actor_number );

		number_not_used = Alias_ListNumNotUsed( list, min_index, max_index, actor_number );

		if ( !number_not_used ) {
			return NULL;
		}
	}

	if ( random ) {
		selected = randweight() * number_not_used + 0.5;
		count = 0;

		for ( i = 0; i < number_of_aliases; i++ ) {
			node = list->sorted_list[min_index + i];

			if ( Alias_IsGlobal( node, actor_number ) ) {
				if ( !node->been_played_this_loop ) {
					if ( selected == count ) {
						list->sorted_list[min_index + i]->been_played_this_loop = qtrue;
						list->sorted_list[min_index + i]->last_time_played = Sys_Milliseconds();
						list->sorted_list[min_index + i]->number_of_times_played++;
						return list->sorted_list[min_index + i]->real_name;
					}
					count++;
				}
			} else {
				actor_node = Alias_FindActor( node, actor_number );

				if ( actor_node && !actor_node->been_played_this_loop ) {
					if ( selected == count ) {
						actor_node->been_played_this_loop = qtrue;
						actor_node->last_time_played = Sys_Milliseconds();
						actor_node->number_of_times_played++;
						return list->sorted_list[min_index + i]->real_name;
					}
					count++;
				}
			}
		}
	} else {
		for ( i = 0; i < number_of_aliases; i++ ) {
			node = list->sorted_list[min_index + i];

			if ( Alias_IsGlobal( node, actor_number ) ) {
				if ( !node->been_played_this_loop ) {
					list->sorted_list[min_index + i]->been_played_this_loop = qtrue;
					list->sorted_list[min_index + i]->last_time_played = Sys_Milliseconds();
					list->sorted_list[min_index + i]->number_of_times_played++;
					return list->sorted_list[min_index + i]->real_name;
				}
			} else {
				actor_node = Alias_FindActor( node, actor_number );

				if ( actor_node && !actor_node->been_played_this_loop ) {
					actor_node->been_played_this_loop = qtrue;
					actor_node->last_time_played = Sys_Milliseconds();
					actor_node->number_of_times_played++;
					return list->sorted_list[min_index + i]->real_name;
				}
			}
		}
	}

	return NULL;
}

const char *Alias_ListFindRandom( AliasList_t *list, const char *alias ) {
	int   min_index;
	int   max_index;
	int   number_of_aliases;
	int   i;
	float total_weight;
	float random_weight;
	float weight;

	Alias_ListFindRandomRange( list, alias, &min_index, &max_index, &total_weight );

	if ( ( min_index != -1 ) && ( max_index != -1 ) ) {
		number_of_aliases = max_index - min_index + 1;
	} else {
		number_of_aliases = 0;
	}

	weight = 0;
	random_weight = randweight() * total_weight;

	for ( i = 0; i < number_of_aliases; i++ ) {
		weight += list->sorted_list[min_index + i]->weight;
		if ( weight > random_weight ) {
			return list->sorted_list[min_index + i]->real_name;
		}
	}

	return NULL;
}

const char *Alias_Find( const char *alias ) {
	if ( !Aliases ) {
		Aliases = AliasList_New( "Global" );
	}
	return Alias_ListFind( Aliases, alias );
}

qboolean Alias_Add( const char *alias, const char *name, const char *parameters ) {
	if ( !Aliases ) {
		Aliases = AliasList_New( "Global" );
	}
	return Alias_ListAdd( Aliases, alias, name, parameters );
}

const char *Alias_FindRandom( const char *alias ) {
	if ( !Aliases ) {
		Aliases = AliasList_New( "Global" );
	}
	return Alias_ListFindRandom( Aliases, alias );
}
#ifdef ALICE_VITA
const AliasList_t *Alias_GetGlobalList( void ) {
	return Aliases;
}
#endif
