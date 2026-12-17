// cl_scrn.c -- master for refresh, status bar, console, chat, notify, etc

#include "q_shared.h"
#include "client.h"

qboolean	scr_initialized;		// ready to draw

cvar_t	*cl_timegraph;
cvar_t	*cl_debuggraph;
cvar_t	*cl_graphheight;
cvar_t	*cl_graphscale;
cvar_t	*cl_graphshift;

stereoFrame_t	s_scr_stereoFrame;

/*
===============================================================================

DEBUG GRAPH

===============================================================================
*/

typedef struct
{
	float	value;
	int		color;
} graphsamp_t;

static	int			current;
static	graphsamp_t	values[1024];

/*
==============
SCR_DebugGraph
==============
*/
void SCR_DebugGraph (float value, int color)
{
	values[current&1023].value = value;
	values[current&1023].color = color;
	current++;
}

/*
==============
SCR_DrawDebugGraph
==============
*/
void SCR_DrawDebugGraph (void)
{
	int		a, x, y, w, i, h;
	float	v;

	//
	// draw the graph
	//
	w = cls.glconfig.vidWidth;
	x = 0;
	y = cls.glconfig.vidHeight;
	re.SetColor( g_color_table[0] );
	re.DrawBox(x, y - cl_graphheight->integer,
		w, cl_graphheight->integer );
	re.SetColor( NULL );

	for (a=0 ; a<w ; a++)
	{
		i = (current-1-a+1024) & 1023;
		v = values[i].value;
		v = v * cl_graphscale->integer + cl_graphshift->integer;

		if (v < 0)
			v += cl_graphheight->integer * (1+(int)(-v / cl_graphheight->integer));
		h = (int)v % cl_graphheight->integer;
		re.DrawBox( x+w-1-a, y - h, 1, h );
	}
}

//=============================================================================

/*
==================
SCR_Init
==================
*/
void SCR_Init( void ) {
	cl_timegraph = Cvar_Get ("timegraph", "0", CVAR_CHEAT);
	cl_debuggraph = Cvar_Get ("debuggraph", "0", CVAR_CHEAT);
	cl_graphheight = Cvar_Get ("graphheight", "32", CVAR_CHEAT);
	cl_graphscale = Cvar_Get ("graphscale", "1", CVAR_CHEAT);
	cl_graphshift = Cvar_Get ("graphshift", "0", CVAR_CHEAT);

	scr_initialized = qtrue;
}

/*
==================
SCR_DrawScreenField

This will be called twice if rendering in stereo mode
==================
*/
void SCR_DrawScreenField( void ) {
	// wide aspect ratio screens need to have the sides cleared
	// unless they are displaying game renderings
	if ( cls.state != CA_ACTIVE ) {
		if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
			re.SetColor( g_color_table[0] );
			re.DrawBox( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight );
			re.SetColor( NULL );
		}
	}

	switch( cls.state ) {
	case CA_UNINITIALIZED:
		Com_Error( ERR_FATAL, "SCR_DrawScreenField: cls.state == CA_UNINITIALIZED" );
		break;
	case CA_DISCONNECTED:
	case CA_AUTHORIZING:
		break;
	case CA_LOADING:
	case CA_PRIMED:
		CL_CGameRendering( s_scr_stereoFrame );
	case CA_CONNECTING:
	case CA_CHALLENGING:
	case CA_CONNECTED:
		// connecting clients will only show the connection dialog
		UI_DrawConnect();
		break;
	case CA_CINEMATIC:
		SCR_DrawCinematic();
		break;
	case CA_ACTIVE:
		CL_CGameRendering( s_scr_stereoFrame );
		break;
	}
}

void UpdateStereoSide( stereoFrame_t stereoFrame ) {
	s_scr_stereoFrame = stereoFrame;
	re.BeginFrame( stereoFrame );
	UI_Update();
}

static int s_scr_recursive;

qboolean SCR_InUpdateScreen( void ) {
	return s_scr_recursive > 0 ? qtrue : qfalse;
}

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.
==================
*/
void SCR_UpdateScreen( void ) {
	static int	belowframerate;
	static int	belowlastplaytime = 10000;

	if ( !scr_initialized ) {
		return;				// not initialized yet
	}

	CL_StartHunkUsers();

	if ( ++s_scr_recursive > 2 ) {
		Com_Error( ERR_FATAL, "SCR_UpdateScreen: recursively called" );
	}
	s_scr_recursive = 1;

	// if running in stereo, we need to draw the frame twice
	if ( cls.glconfig.stereoEnabled ) {
		UpdateStereoSide( STEREO_LEFT );
		UpdateStereoSide( STEREO_RIGHT );
	} else {
		UpdateStereoSide( STEREO_CENTER );
	}

	if ( com_speeds->integer ) {
		re.EndFrame( &time_frontend, &time_backend );
	} else {
		re.EndFrame( NULL, NULL );
	}

	s_scr_recursive = 0;

	if ( fps->integer == 1 && cls.state == CA_ACTIVE ) {
		if ( currentfps > TARGET_FRAMERATE * 1.1f ) {
			belowframerate = 0;
		} else if ( !belowframerate && currentfps < TARGET_FRAMERATE ) {
			belowlastplaytime = 10000;
			belowframerate = 1;
		}

		if ( belowframerate && cls.realtime > belowlastplaytime ) {
			belowlastplaytime = cls.realtime + 4000;
			S_StartLocalSound( "sound/misc/lowframerate.wav" );
		}
	}
}
