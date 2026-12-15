#include "q_shared.h"
#include "qcommon.h"

void MSG_Init( msg_t *buf, byte *data, int length ) {
	Com_Memset (buf, 0, sizeof(*buf));
	buf->data = data;
	buf->maxsize = length;
}

void MSG_Clear( msg_t *buf ) {
	buf->cursize = 0;
	buf->overflowed = qfalse;
	buf->bit = 0;					//<- in bits
}

void MSG_BeginReading( msg_t *msg ) {
	msg->readcount = 0;
	msg->bit = 0;
}

void MSG_ReadByteAlign( msg_t *msg ) {
	if ( msg->bit ) {
		msg->readcount++;
		msg->bit = 0;
	}
}

void *MSG_GetSpace( msg_t *buf, int length ) {
	void	*data;

	if ( buf->bit ) {
		buf->cursize++;
		buf->bit = 0;
	}

	if ( buf->cursize + length > buf->maxsize ) {
		if ( !buf->allowoverflow ) {
			Com_Error( ERR_FATAL, "MSG_GetSpace: overflow without allowoverflow set" );
		}
		if ( length > buf->maxsize ) {
			Com_Error( ERR_FATAL, "MSG_GetSpace: %i is > full buffer size", length );
		}
		Com_Printf( "MSG_GetSpace: overflow\n" );
		MSG_Clear( buf );
		buf->overflowed = qtrue;
	}

	data = buf->data + buf->cursize;
	buf->cursize += length;

	return data;
}

void MSG_WriteData( msg_t *buf, const void *data, int length ) {
	Com_Memcpy( MSG_GetSpace( buf, length ), data, length );
}

/*
=============================================================================

bit functions

=============================================================================
*/

int	overflows;

// negative bit values include signs
void MSG_WriteBits( msg_t *msg, int value, int bits ) {
	int	put;
	int	fraction;

	// this isn't an exact overflow check, but close enough
	if ( msg->maxsize - msg->cursize < 4 ) {
		msg->overflowed = qtrue;
		return;
	}

	if ( bits == 0 || bits < -31 || bits > 32 ) {
		Com_Error( ERR_DROP, "MSG_WriteBits: bad bits %i", bits );
	}

	// check for overflows
	if ( bits != 32 ) {
		if ( bits > 0 ) {
			if ( value > ( ( 1 << bits ) - 1 ) || value < 0 ) {
				overflows++;
			}
		} else {
			int	r;

			r = 1 << (bits-1);

			if ( value >  r - 1 || value < -r ) {
				overflows++;
			}
		}
	}
	if ( bits < 0 ) {
		bits = -bits;
	}

	while ( bits ) {
		if ( msg->bit == 0 ) {
			msg->data[msg->cursize] = 0;
			msg->cursize++;
		}
		put = 8 - msg->bit;
		if ( put > bits ) {
			put = bits;
		}
		fraction = value & ( ( 1 << put ) - 1 );
		msg->data[msg->cursize - 1] |= fraction << msg->bit;
		bits -= put;
		value >>= put;
		msg->bit = ( msg->bit + put ) & 7;
	}
}

int MSG_ReadBits( msg_t *msg, int bits ) {
	int			value;
	int			valueBits;
	int			get;
	int			fraction;
	qboolean	sgn;

	value = 0;
	valueBits = 0;

	if ( bits < 0 ) {
		bits = -bits;
		sgn = qtrue;
	} else {
		sgn = qfalse;
	}

	while ( valueBits < bits ) {
		if ( msg->bit == 0 ) {
			msg->readcount++;
		}
		if ( msg->readcount > msg->cursize ) {
			break;
		}
		get = 8 - msg->bit;
		if ( get > (bits - valueBits) ) {
			get = (bits - valueBits);
		}
		fraction = msg->data[msg->readcount - 1];
		fraction >>= msg->bit;
		fraction &= ( 1 << get ) - 1;
		value |= fraction << valueBits;

		valueBits += get;
		msg->bit = ( msg->bit + get ) & 7;
	}

	if ( sgn ) {
		if ( value & ( 1 << ( bits - 1 ) ) ) {
			value |= -1 ^ ( ( 1 << bits ) - 1 );
		}
	}

	return value;
}


//================================================================================

//
// writing functions
//

void MSG_WriteChar( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 8 );
}

void MSG_WriteByte( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 8 );
}

void MSG_WriteShort( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 16 );
}

void MSG_WriteLong( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 32 );
}

void MSG_WriteFloat( msg_t *sb, float f ) {
	union {
		float	f;
		int	l;
	} dat;

	dat.f = f;
	MSG_WriteBits( sb, dat.l, 32 );
}

void MSG_WriteString( msg_t *sb, const char *s ) {
	if ( !s ) {
		MSG_WriteData (sb, "", 1);
	} else {
		int		l,i;
		char	string[MAX_STRING_CHARS];

		l = strlen( s );
		if ( l >= MAX_STRING_CHARS ) {
			Com_Printf( "MSG_WriteString: MAX_STRING_CHARS" );
			MSG_WriteData (sb, "", 1);
			return;
		}
		Q_strncpyz( string, s, sizeof( string ) );

		// get rid of 0xff chars, because old clients don't like them
		for ( i = 0 ; i < l ; i++ ) {
			if ( ((byte *)string)[i] > 127 ) {
				string[i] = '.';
			}
		}

		MSG_WriteData (sb, string, l+1);
	}
}

void MSG_WriteAngle( msg_t *sb, float f ) {
	MSG_WriteByte (sb, (int)(f*256/360) & 255);
}

void MSG_WriteAngle16( msg_t *sb, float f ) {
	MSG_WriteShort (sb, ANGLE2SHORT(f));
}


//============================================================

//
// reading functions
//

// returns -1 if no more characters are available
int MSG_ReadChar (msg_t *msg ) {
	int	c;

	if ( msg->readcount+1 > msg->cursize ) {
		c = -1;
	} else {
		c = (signed char)MSG_ReadBits( msg, 8 );
	}

	return c;
}

int MSG_ReadByte( msg_t *msg ) {
	int	c;

	if ( msg->readcount+1 > msg->cursize ) {
		c = -1;
	} else {
		c = (unsigned char)MSG_ReadBits( msg, 8 );
	}
	return c;
}

int MSG_ReadShort( msg_t *msg ) {
	int	c;

	if ( msg->readcount+2 > msg->cursize ) {
		c = -1;
	} else {
		c = (short)MSG_ReadBits( msg, 16 );
	}

	return c;
}

int MSG_ReadLong( msg_t *msg ) {
	int	c;

	if ( msg->readcount+4 > msg->cursize ) {
		c = -1;
	} else {
		c = MSG_ReadBits( msg, 32 );
	}

	return c;
}

float MSG_ReadFloat( msg_t *msg ) {
	union {
		byte	b[4];
		float	f;
		int	l;
	} dat;

	if ( msg->readcount+4 > msg->cursize ) {
		dat.f = -1;
	} else {
		dat.l = MSG_ReadBits( msg, 32 );
	}

	return dat.f;
}

char *MSG_ReadString( msg_t *msg ) {
	static char	string[MAX_STRING_CHARS];
	int		l,c;

	MSG_ReadByteAlign( msg );
	l = 0;
	do {
		c = MSG_ReadByte(msg);		// use ReadByte so -1 is out of bounds
		if ( c == -1 || c == 0 ) {
			break;
		}
		// translate all fmt spec to avoid crash bugs
		if ( c == '%' ) {
			c = '.';
		}

		string[l] = c;
		l++;
	} while (l < sizeof(string)-1);

	string[l] = 0;

	return string;
}

char *MSG_ReadStringLine( msg_t *msg ) {
	static char	string[MAX_STRING_CHARS];
	int		l,c;

	MSG_ReadByteAlign( msg );
	l = 0;
	do {
		c = MSG_ReadByte(msg);		// use ReadByte so -1 is out of bounds
		if (c == -1 || c == 0 || c == '\n') {
			break;
		}
		// translate all fmt spec to avoid crash bugs
		if ( c == '%' ) {
			c = '.';
		}
		string[l] = c;
		l++;
	} while (l < sizeof(string)-1);

	string[l] = 0;

	return string;
}

float MSG_ReadAngle16( msg_t *msg ) {
	return SHORT2ANGLE(MSG_ReadShort(msg));
}

void MSG_ReadData( msg_t *msg, void *data, int len ) {
	int		i;

	MSG_ReadByteAlign( msg );
	for (i=0 ; i<len ; i++) {
		((byte *)data)[i] = MSG_ReadByte (msg);
	}
}


/*
=============================================================================

delta functions

=============================================================================
*/

extern cvar_t *cl_shownet;

#define	LOG(x) if( cl_shownet->integer == 4 ) { Com_Printf("%s ", x ); };

void MSG_WriteDelta( msg_t *msg, int oldV, int newV, int bits ) {
	if ( oldV == newV ) {
		MSG_WriteBits( msg, 0, 1 );
		return;
	}
	MSG_WriteBits( msg, 1, 1 );
	MSG_WriteBits( msg, newV, bits );
}

int	MSG_ReadDelta( msg_t *msg, int oldV, int bits ) {
	if ( MSG_ReadBits( msg, 1 ) ) {
		return MSG_ReadBits( msg, bits );
	}
	return oldV;
}

void MSG_WriteDeltaFloat( msg_t *msg, float oldV, float newV ) {
	if ( oldV == newV ) {
		MSG_WriteBits( msg, 0, 1 );
		return;
	}
	MSG_WriteBits( msg, 1, 1 );
	MSG_WriteBits( msg, *(int *)&newV, 32 );
}

float MSG_ReadDeltaFloat( msg_t *msg, float oldV ) {
	if ( MSG_ReadBits( msg, 1 ) ) {
		float	newV;

		*(int *)&newV = MSG_ReadBits( msg, 32 );
		return newV;
	}
	return oldV;
}

/*
============================================================================

usercmd_t communication

============================================================================
*/

/*
=====================
MSG_WriteDeltaUsercmd
=====================
*/
void MSG_WriteDeltaUsercmd( msg_t *msg, usercmd_t *from, usercmd_t *to ) {
	if ( to->serverTime - from->serverTime < 256 ) {
		MSG_WriteBits( msg, 1, 1 );
		MSG_WriteBits( msg, to->serverTime - from->serverTime, 8 );
	} else {
		MSG_WriteBits( msg, 0, 1 );
		MSG_WriteBits( msg, to->serverTime, 32 );
	}
	MSG_WriteDelta( msg, from->angles[0], to->angles[0], 16 );
	MSG_WriteDelta( msg, from->angles[1], to->angles[1], 16 );
	MSG_WriteDelta( msg, from->angles[2], to->angles[2], 16 );
	MSG_WriteDelta( msg, from->forwardmove, to->forwardmove, 8 );
	MSG_WriteDelta( msg, from->rightmove, to->rightmove, 8 );
	MSG_WriteDelta( msg, from->upmove, to->upmove, 8 );
	MSG_WriteDelta( msg, from->buttons, to->buttons, 8 );
	MSG_WriteDelta( msg, from->weapon, to->weapon, 8 );
}


/*
=====================
MSG_ReadDeltaUsercmd
=====================
*/
void MSG_ReadDeltaUsercmd( msg_t *msg, usercmd_t *from, usercmd_t *to ) {
	if ( MSG_ReadBits( msg, 1 ) ) {
		to->serverTime = from->serverTime + MSG_ReadBits( msg, 8 );
	} else {
		to->serverTime = MSG_ReadBits( msg, 32 );
	}
	to->angles[0] = MSG_ReadDelta( msg, from->angles[0], 16);
	to->angles[1] = MSG_ReadDelta( msg, from->angles[1], 16);
	to->angles[2] = MSG_ReadDelta( msg, from->angles[2], 16);
	to->forwardmove = MSG_ReadDelta( msg, from->forwardmove, 8);
	to->rightmove = MSG_ReadDelta( msg, from->rightmove, 8);
	to->upmove = MSG_ReadDelta( msg, from->upmove, 8);
	to->buttons = MSG_ReadDelta( msg, from->buttons, 8);
	to->weapon = MSG_ReadDelta( msg, from->weapon, 8);
}

/*
=============================================================================

entityState_t communication

=============================================================================
*/

typedef struct {
	int		count;
	byte	changeVector[10];
} changeVectorLog_t;

int					numChangeVectorLogs = 31;
changeVectorLog_t	changeVectorLog[1024] = {
	{ 0, { 0xe0, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe1, 0x00, 0x00, 0x0e, 0x04, 0x20, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe0, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0xc0, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xa0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe0, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x80, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xed, 0x07, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0xc0, 0x00, 0x00, 0x00, 0x10, 0x02, 0x00, 0x00, 0x00 } },
	{ 0, { 0xa0, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xed, 0x07, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xc0, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x80, 0x00, 0x00, 0x00, 0x10, 0x02, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0xc0, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe0, 0xc0, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x00, 0x00, 0x00, 0x00, 0x10, 0x02, 0x00, 0x00, 0x00 } },
	{ 0, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe0, 0xc0, 0x00, 0x00, 0x00, 0x10, 0x02, 0x00, 0x00, 0x00 } },
	{ 0, { 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x60, 0x80, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe1, 0x00, 0x00, 0x0e, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x00, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0, { 0xe0, 0xc0, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00 } }
};

int LookupChangeVector( byte *changeVector ) {
	int			i, j;
	qboolean	match;

	for ( i = 0 ; i < numChangeVectorLogs ; i++ ) {
		match = qtrue;
		for ( j = 0 ; j < 10 ; j++ ) {
			if ( changeVector[j] != changeVectorLog[i].changeVector[j] ) {
				match = qfalse;
#ifdef ALICE_VITA
				break;
#endif
			}
		}
		if ( match ) {
			changeVectorLog[i].count++;
			return i;
		}
	}
	return -1;
}

int		msg_vectorsCompressed;
int		msg_vectorsUncompressed;

/*
=================
MSG_ReportChangeVectors_f

Prints out a table from the current statistics for copying to code
=================
*/
void MSG_ReportChangeVectors_f( void ) {
	Com_Printf( "FIND_NEW_CHANGE_VECTORS not defined.\n" );
	Com_Printf( "%i%% of vectors compressed\n", msg_vectorsCompressed * 100 / ( msg_vectorsCompressed + msg_vectorsUncompressed ) );
}

typedef struct {
	char	*name;
	int		offset;
	int		bits;		// 0 = float
} netField_t;

// using the stringizing operator to save typing...
#define	NETF(x) #x,(int)&((entityState_t*)0)->x

netField_t	entityStateFields[] =
{
{ NETF(eType), 8 },
{ NETF(eFlags), 16 },
{ NETF(pos.trType), 8 },
{ NETF(pos.trTime), 32 },
{ NETF(pos.trDuration), 32 },
{ NETF(pos.trBase[0]), 0 },
{ NETF(pos.trBase[1]), 0 },
{ NETF(pos.trBase[2]), 0 },
{ NETF(pos.trDelta[0]), 0 },
{ NETF(pos.trDelta[1]), 0 },
{ NETF(pos.trDelta[2]), 0 },
{ NETF(apos.trType), 8 },
{ NETF(apos.trTime), 32 },
{ NETF(apos.trDuration), 32 },
{ NETF(apos.trBase[0]), 0 },
{ NETF(apos.trBase[1]), 0 },
{ NETF(apos.trBase[2]), 0 },
{ NETF(apos.trDelta[0]), 0 },
{ NETF(apos.trDelta[1]), 0 },
{ NETF(apos.trDelta[2]), 0 },
{ NETF(netorigin[0]), 0 },
{ NETF(netorigin[1]), 0 },
{ NETF(netorigin[2]), 0 },
{ NETF(origin2[0]), 0 },
{ NETF(origin2[1]), 0 },
{ NETF(origin2[2]), 0 },
{ NETF(netangles[0]), 0 },
{ NETF(netangles[1]), 0 },
{ NETF(netangles[2]), 0 },
{ NETF(constantLight), 32 },
{ NETF(loopSound), 16 },
{ NETF(loopSoundVolume), 0 },
{ NETF(loopSoundMinDist), 0 },
{ NETF(parent), 16 },
{ NETF(tag_num), 10 },
{ NETF(attach_use_angles), 1 },
{ NETF(attach_offset[0]), 0 },
{ NETF(attach_offset[1]), 0 },
{ NETF(attach_offset[2]), 0 },
{ NETF(modelindex), 16 },
{ NETF(skinNum), 16 },
{ NETF(anim), 11 },
{ NETF(frame), 10 },
{ NETF(crossblend_time), -16 },
{ NETF(torso_anim), 11 },
{ NETF(torso_frame), 10 },
{ NETF(torso_crossblend_time), -16 },
{ NETF(bonemod[0].tag), -8 },
{ NETF(bonemod[1].tag), -8 },
{ NETF(bonemod[2].tag), -8 },
{ NETF(bonemod[3].tag), -8 },
{ NETF(bonemod[4].tag), -8 },
{ NETF(bonemod[0].scale), 0 },
{ NETF(bonemod[1].scale), 0 },
{ NETF(bonemod[2].scale), 0 },
{ NETF(bonemod[3].scale), 0 },
{ NETF(bonemod[4].scale), 0 },
{ NETF(bonemod[0].angles[0]), 0 },
{ NETF(bonemod[0].angles[1]), 0 },
{ NETF(bonemod[0].angles[2]), 0 },
{ NETF(bonemod[1].angles[0]), 0 },
{ NETF(bonemod[1].angles[1]), 0 },
{ NETF(bonemod[1].angles[2]), 0 },
{ NETF(bonemod[2].angles[0]), 0 },
{ NETF(bonemod[2].angles[1]), 0 },
{ NETF(bonemod[2].angles[2]), 0 },
{ NETF(bonemod[3].angles[0]), 0 },
{ NETF(bonemod[3].angles[1]), 0 },
{ NETF(bonemod[3].angles[2]), 0 },
{ NETF(bonemod[4].angles[0]), 0 },
{ NETF(bonemod[4].angles[1]), 0 },
{ NETF(bonemod[4].angles[2]), 0 },
{ NETF(clientNum), 8 },
{ NETF(groundEntityNum), GENTITYNUM_BITS },
{ NETF(solid), 32 },
{ NETF(scale), 0 },
{ NETF(alpha), 0 },
{ NETF(renderfx), 32 },
{ NETF(renderfx2), 32 }
};


// if (int)f == f and (int)f + ( 1<<(FLOAT_INT_BITS-1) ) < ( 1 << FLOAT_INT_BITS )
// the float will be sent with FLOAT_INT_BITS, otherwise all 32 bits will be sent
#define	FLOAT_INT_BITS	13
#define	FLOAT_INT_BIAS	(1<<(FLOAT_INT_BITS-1))

/*
==================
MSG_WriteDeltaEntity

Writes part of a packetentities message, including the entity number.
Can delta from either a baseline or a previous packet_entity
If to is NULL, a remove entity update will be sent
If force is not set, then nothing at all will be generated if the entity is
identical, under the assumption that the in-order delta code will catch it.
==================
*/
void MSG_WriteDeltaEntity( msg_t *msg, struct entityState_s *from, struct entityState_s *to,
						   qboolean force ) {
	msg_t		*m;
	int			i;
	netField_t	*field;
	int			trunc;
	float		fullFloat;
	int			*fromF, *toF;
	byte		changeVector[10];
	int			numFields;
	int			vec;
	int			surfaceMask;

	m = msg;
	numFields = sizeof(entityStateFields)/sizeof(entityStateFields[0]);

	// a NULL to is a delta remove message
	if ( to == NULL ) {
		if ( from == NULL ) {
			return;
		}
		MSG_WriteBits( m, from->number, GENTITYNUM_BITS );
		MSG_WriteBits( m, 1, 1 );
		return;
	}

	if ( to->number < 0 || to->number >= MAX_GENTITIES ) {
		Com_Error (ERR_FATAL, "MSG_WriteDeltaEntity: Bad entity number: %i", to->number );
	}

#ifdef ALICE_VITA
	// Many visible entities are static. Full equality is sufficient,
	// never required: local-only fields can differ without a delta.
	if ( !force && !memcmp( from, to, sizeof( *to ) ) ) return;
	byte changedFields[sizeof(entityStateFields) / sizeof(entityStateFields[0])];
	_Static_assert( sizeof( changedFields ) <= 8 * sizeof( changeVector ), "entity field mask too small" );
	_Static_assert( MAX_MODEL_SURFACES <= 32, "surface mask too small" );
	int changedCount = 0;
#endif
	Com_Memset( changeVector, 0, sizeof( changeVector ) );

	// build the change vector as bytes so it is endien independent
	for ( i = 0, field = entityStateFields ; i < numFields ; i++, field++ ) {
		fromF = (int *)( (byte *)from + field->offset );
		toF = (int *)( (byte *)to + field->offset );
		if ( *fromF != *toF ) {
			changeVector[ i >> 3 ] |= 1 << ( i & 7 );
#ifdef ALICE_VITA
			changedFields[changedCount++] = i;
#endif
		}
	}

	surfaceMask = 0;
#ifdef ALICE_VITA
	if ( memcmp( to->surfaces, from->surfaces, sizeof( to->surfaces ) ) )
#endif
	{
		for ( i = 0 ; i < MAX_MODEL_SURFACES ; i++ ) {
			if ( to->surfaces[ i ] != from->surfaces[ i ] ) {
				surfaceMask |= 1u << i;
			}
		}
	}

	for ( i = 0 ; i < 10 ; i++ ) {
		if ( changeVector[ i ] ) {
			goto changed;
		}
	}

	if ( !surfaceMask ) {
		// nothing at all changed
		if ( !force ) {
			return;		// nothing at all
		}
		// write two bits for no change
		MSG_WriteBits( m, to->number, GENTITYNUM_BITS );
		MSG_WriteBits( m, 0, 1 );		// not removed
		MSG_WriteBits( m, 0, 1 );		// no delta
		return;
	}

changed:
	vec = LookupChangeVector( changeVector );

	MSG_WriteBits( m, to->number, GENTITYNUM_BITS );
	MSG_WriteBits( m, 0, 1 );			// not removed
	MSG_WriteBits( m, 1, 1 );			// we have a delta

	MSG_WriteBits( m, vec, 5 );
	if ( vec == -1 ) {
		for ( i = 0 ; i + 8 <= numFields ; i += 8 ) {
			MSG_WriteByte( m, changeVector[ i >> 3 ] );
		}
		MSG_WriteBits( m, changeVector[ i >> 3 ], numFields % 8 );
	}

#ifdef ALICE_VITA
	// Emit in the same field order without re-reading every unchanged pair.
	for ( i = 0 ; i < changedCount ; i++ ) {
		field = &entityStateFields[changedFields[i]];
		toF = (int *)( (byte *)to + field->offset );
#else
	for ( i = 0, field = entityStateFields ; i < numFields ; i++, field++ ) {
		fromF = (int *)( (byte *)from + field->offset );
		toF = (int *)( (byte *)to + field->offset );

		if ( *fromF == *toF ) {
			continue;
		}
#endif

		if ( field->bits == 0 ) {
			// float
			fullFloat = *(float *)toF;
			trunc = (int)fullFloat;

			if ( trunc == fullFloat && trunc + FLOAT_INT_BIAS >= 0 &&
				trunc + FLOAT_INT_BIAS < ( 1 << FLOAT_INT_BITS ) ) {
				// send as small integer
				MSG_WriteBits( m, 0, 1 );
				MSG_WriteBits( m, trunc + FLOAT_INT_BIAS, FLOAT_INT_BITS );
			} else {
				// send as full floating point value
				MSG_WriteBits( m, 1, 1 );
				MSG_WriteBits( m, *toF, 32 );
			}
		} else {
			// integer
			MSG_WriteBits( m, *toF, field->bits );
		}
	}

	if ( surfaceMask ) {
		MSG_WriteBits( m, 1, 1 );
		MSG_WriteLong( m, surfaceMask );
		for ( i = 0 ; i < MAX_MODEL_SURFACES ; i++ ) {
			if ( surfaceMask & ( 1u << i ) ) {
				MSG_WriteByte( m, to->surfaces[ i ] );
			}
		}
	} else {
		MSG_WriteBits( m, 0, 1 );
	}
}

/*
==================
MSG_ReadDeltaEntity

The entity number has already been read from the message, which
is how the from state is identified.

If the delta removes the entity, entityState_t->number will be set to MAX_GENTITIES-1

Can go from either a baseline or a previous packet_entity
==================
*/
void MSG_ReadDeltaEntity( msg_t *msg, entityState_t *from, entityState_t *to,
						 int number) {
	int			i;
	netField_t	*field;
	int			*fromF, *toF;
	int			print;
	int			trunc;
	int			startBit, endBit;
	int			numFields;
	int			vec;
	int			surfaceMask;
	byte		*changeVector;
	byte		localVector[10];

	numFields = sizeof(entityStateFields)/sizeof(entityStateFields[0]);

	if ( number < 0 || number >= MAX_GENTITIES) {
		Com_Error( ERR_DROP, "Bad delta entity number: %i", number );
	}

	if ( msg->bit == 0 ) {
		startBit = msg->readcount * 8 - GENTITYNUM_BITS;
	} else {
		startBit = ( msg->readcount - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
	}

	// check for a remove
	if ( MSG_ReadBits( msg, 1 ) == 1 ) {
		Com_Memset( to, 0, sizeof( *to ) );
		to->number = MAX_GENTITIES - 1;
		if ( cl_shownet->integer >= 2 || cl_shownet->integer == -1 ) {
			Com_Printf( "%3i: #%-3i remove\n", msg->readcount, number );
		}
		return;
	}

	// check for no delta
	if ( MSG_ReadBits( msg, 1 ) == 0 ) {
		*to = *from;
		to->number = number;
		return;
	}

	// shownet 2/3 will interleave with other printed info, -1 will
	// just print the delta records`
	if ( cl_shownet->integer >= 2 || cl_shownet->integer == -1 ) {
		print = 1;
		Com_Printf( "%3i: #%-3i ", msg->readcount, to->number );
	} else {
		print = 0;
	}

	vec = MSG_ReadBits( msg, 5 );
	if ( vec == 31 ) {
		msg_vectorsUncompressed++;
		for ( i = 0 ; i + 8 < numFields ; i += 8 ) {
			localVector[ i >> 3 ] = MSG_ReadByte( msg );
		}
		localVector[ i >> 3 ] = MSG_ReadBits( msg, numFields % 8 );
		changeVector = localVector;
		if ( print ) {
			Com_Printf( "<uc> " );
		}
	} else {
		msg_vectorsCompressed++;
		changeVector = changeVectorLog[ vec ].changeVector;
		if ( print ) {
			Com_Printf( "<%2i> ", vec );
		}
	}

	to->number = number;

	for ( i = 0, field = entityStateFields ; i < numFields ; i++, field++ ) {
		fromF = (int *)( (byte *)from + field->offset );
		toF = (int *)( (byte *)to + field->offset );

		if ( ! ( changeVector[ i >> 3 ] & ( 1 << ( i & 7 ) ) ) ) {
			// no change
			*toF = *fromF;
		} else {
			if ( field->bits == 0 ) {
				// float
				if ( MSG_ReadBits( msg, 1 ) == 0 ) {
					// integral float
					trunc = MSG_ReadBits( msg, FLOAT_INT_BITS );
					// bias to allow equal parts positive and negative
					trunc -= FLOAT_INT_BIAS;
					*(float *)toF = trunc;
					if ( print ) {
						Com_Printf( "%s:%i ", field->name, trunc );
					}
				} else {
					// full floating point value
					*toF = MSG_ReadBits( msg, 32 );
					if ( print ) {
						Com_Printf( "%s:%f ", field->name, *(float *)toF );
					}
				}
			} else {
				// integer
				*toF = MSG_ReadBits( msg, field->bits );
				if ( print ) {
					Com_Printf( "%s:%i ", field->name, *toF );
				}
			}
		}
	}

	for ( i = 0 ; i < MAX_MODEL_SURFACES ; i++ ) {
		to->surfaces[ i ] = from->surfaces[ i ];
	}
	if ( MSG_ReadBits( msg, 1 ) ) {
		surfaceMask = MSG_ReadLong( msg );
		for ( i = 0 ; i < MAX_MODEL_SURFACES ; i++ ) {
			if ( surfaceMask & ( 1u << i ) ) {
				to->surfaces[ i ] = MSG_ReadByte( msg );
			}
		}
	}

	if ( print ) {
		if ( msg->bit == 0 ) {
			endBit = msg->readcount * 8 - GENTITYNUM_BITS;
		} else {
			endBit = ( msg->readcount - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
		}
		Com_Printf( " (%i bits)\n", endBit - startBit  );
	}

	VectorCopy( to->netorigin, to->origin );
	VectorCopy( to->netangles, to->angles );
	EulerToQuat( to->angles, to->quat );
	for ( i = 0 ; i < NUM_BONE_CONTROLLERS ; i++ ) {
		if ( to->bonemod[ i ].tag >= 0 ) {
			EulerToQuat( to->bonemod[ i ].angles, to->bonemod[ i ].quat );
		}
	}
}

void MSG_GetNullEntityState( entityState_t *nullState ) {
	int	i;

	Com_Memset( nullState, 0, sizeof( entityState_t ) );
	nullState->alpha = 1.0f;
	nullState->scale = 1.0f;
	nullState->parent = ENTITYNUM_NONE;
	nullState->constantLight = 0xffffff;
	nullState->renderfx = RF_FRAMELERP;
	for ( i = 0 ; i < NUM_BONE_CONTROLLERS ; i++ ) {
		nullState->bonemod[ i ].tag = -1;
		nullState->bonemod[ i ].angles[ 0 ] = 0;
		nullState->bonemod[ i ].angles[ 1 ] = 0;
		nullState->bonemod[ i ].angles[ 2 ] = 0;
		nullState->bonemod[ i ].quat[ 0 ] = 0;
		nullState->bonemod[ i ].quat[ 1 ] = 0;
		nullState->bonemod[ i ].quat[ 2 ] = 0;
		nullState->bonemod[ i ].quat[ 3 ] = 0;
		nullState->bonemod[ i ].scale = 0;
	}
}


/*
============================================================================

plyer_state_t communication

============================================================================
*/

// using the stringizing operator to save typing...
#define	PSF(x) #x,(int)&((playerState_t*)0)->x

netField_t	playerStateFields[] =
{
{ PSF(commandTime), 32 },
{ PSF(pm_type), 8 },
{ PSF(bobCycle), 8 },
{ PSF(pm_flags), 32 },
{ PSF(pm_time), -16 },
{ PSF(pm_runtime), -16 },
{ PSF(origin[0]), 0 },
{ PSF(origin[1]), 0 },
{ PSF(origin[2]), 0 },
{ PSF(velocity[0]), 0 },
{ PSF(velocity[1]), 0 },
{ PSF(velocity[2]), 0 },
{ PSF(gravity), 32 },
{ PSF(speed), 16 },
{ PSF(delta_angles[0]), 16 },
{ PSF(delta_angles[1]), 16 },
{ PSF(delta_angles[2]), 16 },
{ PSF(groundEntityNum), GENTITYNUM_BITS },
{ PSF(feetfalling), 8 },
{ PSF(falldir[0]), 0 },
{ PSF(falldir[1]), 0 },
{ PSF(falldir[2]), 0 },
{ PSF(clientNum), 8 },
{ PSF(viewangles[0]), 0 },
{ PSF(viewangles[1]), 0 },
{ PSF(viewangles[2]), 0 },
{ PSF(viewheight), -8 },
{ PSF(current_music_mood), 8 },
{ PSF(fallback_music_mood), 8 },
{ PSF(music_volume), 0 },
{ PSF(music_volume_fade_time), 0 },
{ PSF(reverb_type), 6 },
{ PSF(reverb_level), 0 },
{ PSF(blend[0]), 0 },
{ PSF(blend[1]), 0 },
{ PSF(blend[2]), 0 },
{ PSF(blend[3]), 0 },
{ PSF(fov), 0 },
{ PSF(camera_angles[0]), 0 },
{ PSF(camera_angles[1]), 0 },
{ PSF(camera_angles[2]), 0 },
{ PSF(camera_origin[0]), 0 },
{ PSF(camera_origin[1]), 0 },
{ PSF(camera_origin[2]), 0 },
{ PSF(camera_offset[0]), 0 },
{ PSF(camera_offset[1]), 0 },
{ PSF(camera_offset[2]), 0 },
{ PSF(damage_angles[0]), 0 },
{ PSF(damage_angles[1]), 0 },
{ PSF(damage_angles[2]), 0 },
{ PSF(camera_time), 0 },
{ PSF(camera_flags), 16 }
};

/*
=============
MSG_WriteDeltaPlayerstate

=============
*/
void MSG_WriteDeltaPlayerstate( msg_t *msg, struct playerState_s *from, struct playerState_s *to ) {
	int				i;
	playerState_t	dummy;
	int				bits;
	int				numFields;
	netField_t		*field;
	int				*fromF, *toF;
	float			fullFloat;
	int				trunc;

	if (!from) {
		from = &dummy;
		Com_Memset (&dummy, 0, sizeof(dummy));
	}

	numFields = sizeof( playerStateFields ) / sizeof( playerStateFields[0] );

	for ( i = 0, field = playerStateFields ; i < numFields ; i++, field++ ) {
		fromF = (int *)( (byte *)from + field->offset );
		toF = (int *)( (byte *)to + field->offset );

		if ( *fromF == *toF ) {
			MSG_WriteBits( msg, 0, 1 );	// no change
			continue;
		}

		MSG_WriteBits( msg, 1, 1 );	// changed

		if ( field->bits == 0 ) {
			// float
			fullFloat = *(float *)toF;
			trunc = (int)fullFloat;

			if ( trunc == fullFloat && trunc + FLOAT_INT_BIAS >= 0 &&
				trunc + FLOAT_INT_BIAS < ( 1 << FLOAT_INT_BITS ) ) {
				// send as small integer
				MSG_WriteBits( msg, 0, 1 );
				MSG_WriteBits( msg, trunc + FLOAT_INT_BIAS, FLOAT_INT_BITS );
			} else {
				// send as full floating point value
				MSG_WriteBits( msg, 1, 1 );
				MSG_WriteBits( msg, *toF, 32 );
			}
		} else {
			// integer
			MSG_WriteBits( msg, *toF, field->bits );
		}
	}


	//
	// send the arrays
	//
	bits = 0;
	for (i=0 ; i<MAX_STATS ; i++) {
		if (to->stats[i] != from->stats[i]) {
			bits |= 1<<i;
		}
	}
	if ( bits ) {
		MSG_WriteBits( msg, 1, 1 );	// changed
		MSG_WriteLong( msg, bits );
		for (i=0 ; i<MAX_STATS ; i++)
			if (bits & (1<<i) )
				MSG_WriteShort (msg, to->stats[i]);
	} else {
		MSG_WriteBits( msg, 0, 1 );	// no change
	}

	bits = 0;
	for (i=0 ; i<MAX_ACTIVE_ITEMS ; i++) {
		if (to->activeItems[i] != from->activeItems[i]) {
			bits |= 1<<i;
		}
	}
	if ( bits ) {
		MSG_WriteBits( msg, 1, 1 );	// changed
		MSG_WriteLong( msg, bits );
		for (i=0 ; i<MAX_ACTIVE_ITEMS ; i++)
			if (bits & (1<<i) )
				MSG_WriteShort (msg, to->activeItems[i]);
	} else {
		MSG_WriteBits( msg, 0, 1 );	// no change
	}

	bits = 0;
	for (i=0 ; i<MAX_INVENTORY ; i++) {
		if (to->inventory_name_index[i] != from->inventory_name_index[i]) {
			bits |= 1<<i;
		}
	}
	if ( bits ) {
		MSG_WriteBits( msg, 1, 1 );	// changed
		MSG_WriteLong( msg, bits );
		for (i=0 ; i<MAX_INVENTORY ; i++)
			if (bits & (1<<i) )
				MSG_WriteShort (msg, to->inventory_name_index[i]);
	} else {
		MSG_WriteBits( msg, 0, 1 );	// no change
	}

	bits = 0;
	for (i=0 ; i<MAX_AMMO ; i++) {
		if (to->ammo_name_index[i] != from->ammo_name_index[i]) {
			bits |= 1<<i;
		}
	}
	if ( bits ) {
		MSG_WriteBits( msg, 1, 1 );	// changed
		MSG_WriteLong( msg, bits );
		for (i=0 ; i<MAX_AMMO ; i++)
			if (bits & (1<<i) )
				MSG_WriteShort (msg, to->ammo_name_index[i]);
	} else {
		MSG_WriteBits( msg, 0, 1 );	// no change
	}

	bits = 0;
	for (i=0 ; i<MAX_AMMOCOUNT ; i++) {
		if (to->ammo_amount[i] != from->ammo_amount[i]) {
			bits |= 1<<i;
		}
	}
	if ( bits ) {
		MSG_WriteBits( msg, 1, 1 );	// changed
		MSG_WriteLong( msg, bits );
		for (i=0 ; i<MAX_AMMOCOUNT ; i++)
			if (bits & (1<<i) )
				MSG_WriteShort (msg, to->ammo_amount[i]);
	} else {
		MSG_WriteBits( msg, 0, 1 );	// no change
	}

	bits = 0;
	for (i=0 ; i<MAX_AMMOCOUNT ; i++) {
		if (to->max_ammo_amount[i] != from->max_ammo_amount[i]) {
			bits |= 1<<i;
		}
	}
	if ( bits ) {
		MSG_WriteBits( msg, 1, 1 );	// changed
		MSG_WriteLong( msg, bits );
		for (i=0 ; i<MAX_AMMOCOUNT ; i++)
			if (bits & (1<<i) )
				MSG_WriteShort (msg, to->max_ammo_amount[i]);
	} else {
		MSG_WriteBits( msg, 0, 1 );	// no change
	}
}


/*
===================
MSG_ReadDeltaPlayerstate
===================
*/
void MSG_ReadDeltaPlayerstate (msg_t *msg, playerState_t *from, playerState_t *to ) {
	int			i;
	int			bits;
	netField_t	*field;
	int			numFields;
	int			startBit, endBit;
	int			print;
	int			*fromF, *toF;
	int			trunc;
	playerState_t	dummy;

	if ( !from ) {
		from = &dummy;
		Com_Memset( &dummy, 0, sizeof( dummy ) );
	}
	*to = *from;

	if ( msg->bit == 0 ) {
		startBit = msg->readcount * 8 - GENTITYNUM_BITS;
	} else {
		startBit = ( msg->readcount - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
	}

	// shownet 2/3 will interleave with other printed info, -2 will
	// just print the delta records
	if ( cl_shownet->integer >= 2 || cl_shownet->integer == -2 ) {
		print = 1;
		Com_Printf( "%3i: playerstate ", msg->readcount );
	} else {
		print = 0;
	}

	numFields = sizeof( playerStateFields ) / sizeof( playerStateFields[0] );
	for ( i = 0, field = playerStateFields ; i < numFields ; i++, field++ ) {
		fromF = (int *)( (byte *)from + field->offset );
		toF = (int *)( (byte *)to + field->offset );

		if ( ! MSG_ReadBits( msg, 1 ) ) {
			// no change
			*toF = *fromF;
		} else {
			if ( field->bits == 0 ) {
				// float
				if ( MSG_ReadBits( msg, 1 ) == 0 ) {
					// integral float
					trunc = MSG_ReadBits( msg, FLOAT_INT_BITS );
					// bias to allow equal parts positive and negative
					trunc -= FLOAT_INT_BIAS;
					*(float *)toF = trunc;
					if ( print ) {
						Com_Printf( "%s:%i ", field->name, trunc );
					}
				} else {
					// full floating point value
					*toF = MSG_ReadBits( msg, 32 );
					if ( print ) {
						Com_Printf( "%s:%f ", field->name, *(float *)toF );
					}
				}
			} else {
				// integer
				*toF = MSG_ReadBits( msg, field->bits );
				if ( print ) {
					Com_Printf( "%s:%i ", field->name, *toF );
				}
			}
		}
	}

	// read the arrays
	if (MSG_ReadBits( msg, 1 ) ) {
		// parse stats
		LOG("PS_STATS");
		bits = MSG_ReadLong (msg);
		for (i=0 ; i<MAX_STATS ; i++) {
			if (bits & (1<<i) ) {
				to->stats[i] = MSG_ReadShort(msg);
			}
		}
	}

	if (MSG_ReadBits( msg, 1 ) ) {
		LOG("PS_ITEMS");
		bits = MSG_ReadLong (msg);
		for (i=0 ; i<MAX_ACTIVE_ITEMS ; i++) {
			if (bits & (1<<i) ) {
				to->activeItems[i] = MSG_ReadShort(msg);
			}
		}
	}

	if (MSG_ReadBits( msg, 1 ) ) {
		LOG("PS_INVENTORY");
		bits = MSG_ReadLong (msg);
		for (i=0 ; i<MAX_INVENTORY ; i++) {
			if (bits & (1<<i) ) {
				to->inventory_name_index[i] = MSG_ReadShort(msg);
			}
		}
	}

	// parse ammo
	if (MSG_ReadBits( msg, 1 ) ) {
		LOG("PS_AMMO");
		bits = MSG_ReadLong (msg);
		for (i=0 ; i<MAX_AMMO ; i++) {
			if (bits & (1<<i) ) {
				to->ammo_name_index[i] = MSG_ReadShort(msg);
			}
		}
	}

	if (MSG_ReadBits( msg, 1 ) ) {
		LOG("PS_AMMO_AMOUNT");
		bits = MSG_ReadLong (msg);
		for (i=0 ; i<MAX_AMMOCOUNT ; i++) {
			if (bits & (1<<i) ) {
				to->ammo_amount[i] = MSG_ReadShort(msg);
			}
		}
	}

	if (MSG_ReadBits( msg, 1 ) ) {
		LOG("PS_MAX_AMMO_AMOUNT");
		bits = MSG_ReadLong (msg);
		for (i=0 ; i<MAX_AMMOCOUNT ; i++) {
			if (bits & (1<<i) ) {
				to->max_ammo_amount[i] = MSG_ReadShort(msg);
			}
		}
	}

	if ( print ) {
		if ( msg->bit == 0 ) {
			endBit = msg->readcount * 8 - GENTITYNUM_BITS;
		} else {
			endBit = ( msg->readcount - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
		}
		Com_Printf( " (%i bits)\n", endBit - startBit  );
	}
}

void MSG_WriteSounds( msg_t *msg, server_sound_t *sounds, int number_of_sounds ) {
	int		i;

	if ( !number_of_sounds ) {
		MSG_WriteBits( msg, 0, 1 );
		return;
	}

	MSG_WriteBits( msg, 1, 1 );
	MSG_WriteBits( msg, number_of_sounds, MAX_SERVER_SOUNDS_BITS );

	for ( i = 0 ; i < number_of_sounds ; i++ ) {
		if ( sounds[ i ].stop_flag ) {
			MSG_WriteBits( msg, 1, 1 );
			MSG_WriteBits( msg, sounds[ i ].entity_number, GENTITYNUM_BITS );
			MSG_WriteBits( msg, sounds[ i ].channel, 6 );
		} else {
			MSG_WriteBits( msg, 0, 1 );
			if ( sounds[ i ].origin[ 0 ] == 0 && sounds[ i ].origin[ 1 ] == 0 && sounds[ i ].origin[ 2 ] == 0 ) {
				MSG_WriteBits( msg, 0, 1 );
			} else {
				MSG_WriteBits( msg, 1, 1 );
				MSG_WriteFloat( msg, sounds[ i ].origin[ 0 ] );
				MSG_WriteFloat( msg, sounds[ i ].origin[ 1 ] );
				MSG_WriteFloat( msg, sounds[ i ].origin[ 2 ] );
			}
			MSG_WriteBits( msg, sounds[ i ].entity_number, GENTITYNUM_BITS );
			MSG_WriteBits( msg, sounds[ i ].channel, 6 );
			MSG_WriteBits( msg, sounds[ i ].sound_index, MAX_SOUNDS_BITS );
			if ( sounds[ i ].volume != DEFAULT_VOL ) {
				MSG_WriteBits( msg, 1, 1 );
				MSG_WriteFloat( msg, sounds[ i ].volume );
			} else {
				MSG_WriteBits( msg, 0, 1 );
			}
			if ( sounds[ i ].min_dist != DEFAULT_MIN_DIST ) {
				MSG_WriteBits( msg, 1, 1 );
				MSG_WriteFloat( msg, sounds[ i ].min_dist );
			} else {
				MSG_WriteBits( msg, 0, 1 );
			}
		}
	}
}

void MSG_ReadSounds( msg_t *msg, server_sound_t *sounds, int *number_of_sounds ) {
	int		i;
	int		number;

	if ( MSG_ReadBits( msg, 1 ) ) {
		number = MSG_ReadBits( msg, MAX_SERVER_SOUNDS_BITS );
		if ( number > MAX_SERVER_SOUNDS ) {
			return;
		}
		*number_of_sounds = number;
		for ( i = 0 ; i < number ; i++ ) {
			if ( MSG_ReadBits( msg, 1 ) == 1 ) {
				sounds[ i ].entity_number = MSG_ReadBits( msg, GENTITYNUM_BITS );
				sounds[ i ].channel = MSG_ReadBits( msg, 6 );
				sounds[ i ].stop_flag = qtrue;
			} else {
				sounds[ i ].stop_flag = qfalse;
				if ( MSG_ReadBits( msg, 1 ) == 1 ) {
					sounds[ i ].origin[ 0 ] = MSG_ReadFloat( msg );
					sounds[ i ].origin[ 1 ] = MSG_ReadFloat( msg );
					sounds[ i ].origin[ 2 ] = MSG_ReadFloat( msg );
				} else {
					VectorSet( sounds[ i ].origin, 0, 0, 0 );
				}
				sounds[ i ].entity_number = MSG_ReadBits( msg, GENTITYNUM_BITS );
				sounds[ i ].channel = MSG_ReadBits( msg, 6 );
				sounds[ i ].sound_index = MSG_ReadBits( msg, MAX_SOUNDS_BITS );
				if ( MSG_ReadBits( msg, 1 ) == 1 ) {
					sounds[ i ].volume = MSG_ReadFloat( msg );
				} else {
					sounds[ i ].volume = DEFAULT_VOL;
				}
				if ( MSG_ReadBits( msg, 1 ) == 1 ) {
					sounds[ i ].min_dist = MSG_ReadFloat( msg );
				} else {
					sounds[ i ].min_dist = DEFAULT_MIN_DIST;
				}
			}
		}
	}
}
