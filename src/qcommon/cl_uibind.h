#ifndef __CL_UIBIND_H__
#define __CL_UIBIND_H__

#include "uiwidget.h"

class bind_item_t {
public:
	str               name;
	str               command;
	str               anim;
	bool              animFlag;
	float             animValue;
	UIReggedMaterial *material;

	bind_item_t( str name, str command, UIReggedMaterial *material, str anim, bool loop, float yaw )
		: name( name ), command( command ), anim( anim ), animFlag( loop ), animValue( yaw ), material( material ) {}
	~bind_item_t() {}
};

class bind_t {
public:
	int                      width;
	int                      height;
	int                      fillwidth;
	int                      commandwidth;
	int                      commandheight;
	int                      primarykeywidth;
	int                      primarykeyheight;
	int                      alternatekeywidth;
	int                      alternatekeyheight;
	int                      align;
	UColor                   titlebgcolor;
	UColor                   titlefgcolor;
	UColor                   activefgcolor;
	UColor                   activebgcolor;
	UColor                   activebordercolor;
	UColor                   inactivefgcolor;
	UColor                   inactivebgcolor;
	UColor                   highlightfgcolor;
	UColor                   highlightbgcolor;
	UColor                   selectfgcolor;
	UColor                   selectbgcolor;
	str                      changesound;
	str                      activesound;
	str                      entersound;
	str                      headers[3];
	UIReggedMaterial        *headermats[3];
	UIReggedMaterial        *fillmaterial;
	Container<bind_item_t *> binds;

	bind_t();
	~bind_t();
	void Clear( void );
};

class AliceDialogText : public UIWidget {
public:
	CLASS_PROTOTYPE( AliceDialogText );
	Container<str>    m_lines;
	int               m_maxlines;
	int               m_maxwidth;
	float             m_fadeinspeed;
	float             m_fadetime;
	float             m_fadespeed;
	int               m_position;
	float             m_holdtime;
	float             m_time;
	float             m_textalpha;
	int               m_starttime;
	UIReggedMaterial *m_leftframe;
	UIReggedMaterial *m_rightframe;
	int               m_scrolloffset;
	int               m_lastlines;
#ifdef ALICE_VITA
	bool              m_jpFont;
#endif

	AliceDialogText();
	void         OnSizeChanged( Event *ev );
	void         Create( const UISize2D &size, const UColor &fgColor, const UColor &bgColor, float alpha );
	void         SpecialCommand( const char *text );
	virtual void Draw( void );
	virtual void Print( const char *text );
};

bool CL_LoadBind( const char *filename, bind_t *bind );

#endif
