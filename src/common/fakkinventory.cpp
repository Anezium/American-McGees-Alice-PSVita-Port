#include "keycodes.h"
#include "uipopupmenu.h"
#include "uiwindowmanager.h"
#include "uiwidget3d.h"
#include "inventory.h"
#include "cl_ui.h"
#include "tiki.h"
#include "bg_public.h"
extern "C" {
#include "client.h"
#include "keys.h"
}

class FakkItemList;

extern Event FakkInventory_Timeout;

class FakkInventory : public UIWidget {
public:
	FakkInventory();
	virtual ~FakkInventory();
	CLASS_PROTOTYPE( FakkInventory );

	virtual void          Draw( void );
	virtual int           KeyEvent( int key, int time );
	inventory_t          *m_inventory;
	SafePtr<FakkItemList> m_itemList;
	inventory_type_t     *m_currentType;
	int                   m_currentItem;
	int                   m_usingMouse;

	void VerifyTypeUp( inventory_type_t *type, int warpmouse );
	void WarpTo( int index );
	void WarpTo( const char *name );
	void NextItem( void );
	void setInventory( inventory_t *inv ) {
		m_inventory = inv;
	}
	void PrevItem( void );
	void PlaySound( int which );
	int  FindFirstItem( int start, int step );
	void ChangeItem( int dir );
	void OnMouseDown( Event *ev );

	void OnMouseMove( Event *ev );
	void OnMouseLeave( Event *ev );
	void OnMouseEnter( Event *ev );
	void Timeout( Event *ev );
};

void FakkInventory::OnMouseMove( Event *ev ) {
}

void FakkInventory::OnMouseLeave( Event *ev ) {
}

void FakkInventory::OnMouseEnter( Event *ev ) {
	m_mouseOver = true;
}

class FakkItemList : public UIWidget {
public:
	FakkItemList();
	virtual ~FakkItemList();
	CLASS_PROTOTYPE( FakkItemList );

	virtual void Draw( void );

	inventory_type_t *m_invType;
	uipopup_describe  m_describe[10];
	inventory_item_t *m_selectedItem;
	inventory_item_t *m_useItem;
	FakkInventory    *m_inventoryWidget;
	int               m_lastSelected;

	void setType( inventory_type_t *type ) {
		m_invType = type;
	}

	void Create( float x, float y, FakkInventory *inv );
	void VerifyItemUp( inventory_item_t *item, int warpmouse );
	bool HasAnyItems( void );
	void OnMenuKilled( Event *ev );
	void OnMouseMove( Event *ev );
	void OnLeftMouseDown( Event *ev );
	void OnRightMouseDown( Event *ev );
	void OnMouseEnter( Event *ev );
	void OnLeftMouseUp( Event *ev );
	void OnRightMouseUp( Event *ev );
	void OnMouseLeave( Event *ev );
};

void FakkItemList::OnLeftMouseUp( Event *ev ) {
}

void FakkItemList::OnRightMouseUp( Event *ev ) {
}

void FakkItemList::OnMouseLeave( Event *ev ) {
}

SafePtr<FakkInventory> s_main_inv;

CLASS_DECLARATION( UIWidget, FakkInventory, NULL ) {
	{ &W_MouseMoved, &FakkInventory::OnMouseMove },
	{ &W_MouseEntered, &FakkInventory::OnMouseEnter },
	{ &W_MouseExited, &FakkInventory::OnMouseLeave },
	{ &W_LeftMouseDown, &FakkInventory::OnMouseDown },
	{ &W_RightMouseDown, &FakkInventory::OnMouseDown },
	{ &FakkInventory_Timeout, &FakkInventory::Timeout },
	{ NULL, NULL }
};

Event FakkInventory_Timeout
	(
	"_timeout",
	EV_DEFAULT,
	NULL,
	NULL,
	"Timeout of the menu from inactivity"
	);

CLASS_DECLARATION( UIWidget, FakkItemList, NULL ) {
	{ &W_LeftMouseDown, &FakkItemList::OnLeftMouseDown },
	{ &W_RightMouseDown, &FakkItemList::OnRightMouseDown },
	{ &W_LeftMouseUp, &FakkItemList::OnLeftMouseUp },
	{ &W_RightMouseUp, &FakkItemList::OnRightMouseUp },
	{ &W_MouseMoved, &FakkItemList::OnMouseMove },
	{ &W_MouseEntered, &FakkItemList::OnMouseEnter },
	{ &W_MouseExited, &FakkItemList::OnMouseLeave },
	{ &W_Destroyed, &FakkItemList::OnMenuKilled },
	{ NULL, NULL }
};

#pragma warning( disable : 4716 )
int CL_Draw3DModel( float x, float y, float w, float h, int hmodel, float *const origin, float *offset, float *delta, float *angles, const char *animname, int frame, float *lightoffset, float *lightcolor, float intensity, float scale, float fov ) {
	refEntity_t ent;
	refdef_t    refdef;
	vec3_t      tmp;

	memset( &refdef, 0, sizeof( refdef ) );
	memset( &ent, 0, sizeof( ent ) );

	AnglesToAxis( angles, ent.axis );

	VectorScale( ent.axis[0], offset[0], tmp );
	VectorMA( tmp, offset[1], ent.axis[1], tmp );
	VectorMA( tmp, offset[2], ent.axis[2], tmp );

	ent.hModel = hmodel;
	ent.uselegs = qtrue;

	VectorAdd( origin, delta, origin );
	VectorAdd( origin, tmp, ent.origin );
	ent.scale = scale;
	ent.crossblend_lerp = -1.0;

	if ( strlen( animname ) ) {
		ent.anim = ent.oldanim = TIKI_Anim_NumForName( re.GetHandle( hmodel ), animname );
		ent.frame = frame;
	}

	refdef.rdflags = RDF_NOWORLDMODEL;
	AxisClear( refdef.viewaxis );
	refdef.fov_x = fov;
	refdef.fov_y = fov;
	refdef.x = (int)x;
	refdef.y = (int)y;
	refdef.width = (int)w;
	refdef.height = (int)h;
	if ( ui_skipDepthClear->integer ) {
		refdef.noDepthClear = 1;
	}

	refdef.time = cl.serverTime;
	re.ClearScene();

	if ( lightoffset ) {
		VectorCopy( ent.origin, origin );
		VectorAdd( origin, lightoffset, origin );
		re.AddLightToScene( origin, intensity, lightcolor[0], lightcolor[1], lightcolor[2], 0 );
	}

	re.AddRefEntityToScene( &ent );
	re.RenderScene( &refdef );
	return 0;
}
#pragma warning( default : 4716 )


bool CL_DoIHaveThisItem( const char *name ) {
	return true;
}

void FakkInventory::PlaySound( int which ) {
	switch ( which ) {
	case INV_SOUND_SELECT:
		S_StartLocalSound( m_inventory->invSelectSound.c_str() );
		break;

	case INV_SOUND_REJECT:
		S_StartLocalSound( m_inventory->invRejectSound.c_str() );
		break;

	case INV_SOUND_CHANGE:
		S_StartLocalSound( m_inventory->invChangeSound.c_str() );
		break;
	}
}

void FakkInventory::Draw( void ) {
}

void FakkItemList::OnMouseEnter( Event *ev ) {
	m_mouseOver = true;
}

static void processInventoryType( inventory_type_t *type ) {
	int               i;
	inventory_item_t *item;

	for ( i = 1; i <= type->items.NumObjects(); i++ ) {
		item = type->items.ObjectAt( i );
		if ( !CL_DoIHaveThisItem( item->name.c_str() ) ) {
			type->items.RemoveObjectAt( i );
			i--;
		}
	}
}

qboolean UI_CloseInventory( void ) {
	if ( !s_main_inv || s_main_inv->isDying() ) {
		return qfalse;
	}

	delete s_main_inv;
	UI_FocusMenuIfExists();
	return qtrue;
}

FakkInventory::FakkInventory() {
	m_currentType = NULL;
	AllowActivate( true );
	setBackgroundColor( UColor( 0, 0, 0, 0 ), true );
}

int FakkInventory::FindFirstItem( int start, int step ) {
	inventory_item_t *item;

	while ( start >= 1 ) {
		if ( start > m_currentType->items.NumObjects() ) {
			break;
		}

		item = m_currentType->items.ObjectAt( start );
		if ( CL_HasInventoryItem( item->name.c_str() ) ) {
			break;
		}

		start += step;
	}

	return start;
}

void FakkInventory::Timeout( Event *ev ) {
	UI_CloseInventory();
}

FakkItemList::~FakkItemList() {
}

void FakkItemList::Create( float x, float y, FakkInventory *inv ) {
	UIRect2D          rect;
	float             width;
	float             w;
	int               i;
	inventory_item_t *item;

	rect.pos.x = x;
	rect.pos.y = y;
	rect.size.height = 0;
	width = 0;
	for ( i = 1; i <= m_invType->items.NumObjects(); i++ ) {
		item = m_invType->items.ObjectAt( i );
		w = item->width;
		width = max( width, w );
		rect.size.height += item->height;
	}

	rect.size.width = width;
	if ( client_inv.invCascade == INV_CASCADE_RIGHT ) {
		InitFrame( NULL, rect.pos.x, rect.pos.y, rect.size.width, rect.size.height, BORDER_NONE, "courier-14" );
	} else if ( client_inv.invCascade == INV_CASCADE_LEFT ) {
		InitFrame( NULL, rect.pos.x - rect.size.width, rect.pos.y, rect.size.width, rect.size.height, BORDER_NONE, "courier-14" );
	} else {
		Com_DPrintf( "FakkItemList::Create : Invalid cascade for inventory list\n" );
	}

	if ( inv ) {
		m_inventoryWidget = inv;
	}
}

bool FakkItemList::HasAnyItems( void ) {
	int               i;
	inventory_item_t *item;

	for ( i = 1; i <= m_invType->items.NumObjects(); i++ ) {
		item = m_invType->items.ObjectAt( i );
		if ( CL_HasInventoryItem( item->name.c_str() ) ) {
			return true;
		}
	}

	return false;
}

void FakkItemList::Draw( void ) {
	inventory_type_t *type;
	inventory_item_t *item;
	bool              selected;
	int               i;
	int               hmodel;
	float             y;
	vec3_t            angles;
	vec3_t            mins;
	vec3_t            maxs;
	vec3_t            origin;
	float             size;
	float             t;

	y = 0.0f;
	type = m_invType;
	if ( type->bgShader ) {
		if ( type->bgTile ) {
			DrawPicTiled( 0.0f, 0.0f, m_frame.size.width, m_frame.size.height, type->bgShader->hMat );
		} else {
			DrawPicStretched( 0.0f, 0.0f, m_frame.size.width, m_frame.size.height, 0.0f, 0.0f, 1.0f, 1.0f, type->bgShader->hMat );
		}
	}

	set2D();
	for ( i = 1; i <= m_invType->items.NumObjects(); i++ ) {
		item = m_invType->items.ObjectAt( i );
		selected = ( m_selectedItem == item );
		if ( selected && item->selItemShader && !item->selItemShaderOnTop ) {
			DrawPicStretched( 0.0f, y, item->width, item->height, 0.0f, 0.0f, 1.0f, 1.0f, m_invType->hoverShader->hMat );
		}

		if ( CL_HasInventoryItem( item->name.c_str() ) ) {
			hmodel = re.RegisterModel( item->invProps.model.c_str() );
			angles[0] = item->invProps.angles[0];
			angles[1] = item->invProps.angles[1];
			angles[2] = item->invProps.angles[2];
			if ( selected ) {
				switch ( item->invProps.move ) {
				case INV_MOVE_BOB:
					t = uii.realtime / 333.0;
					t = sin( (double)t );
					angles[0] = item->invProps.angleDeltas[0] * t + angles[0];
					angles[1] = item->invProps.angleDeltas[1] * t + angles[1];
					angles[2] = t * item->invProps.angleDeltas[2] + angles[2];
					break;

				case INV_MOVE_SPIN:
					angles[0] = item->invProps.angleDeltas[0] * ( uii.realtime / 333.0 ) + angles[0];
					angles[1] = item->invProps.angleDeltas[1] * ( uii.realtime / 333.0 ) + angles[1];
					angles[2] = ( uii.realtime / 333.0 ) * item->invProps.angleDeltas[2] + angles[2];
					break;
				}
			}

			re.ModelBounds( hmodel, mins, maxs );
			origin[2] = ( mins[2] + maxs[2] ) * -0.5;
			origin[1] = ( mins[1] + maxs[1] ) * 0.5;
			size = max( maxs[1] - mins[1], maxs[2] - mins[2] );
			size = max( size, maxs[0] - mins[0] );
			origin[0] = 0.5 * item->invProps.scale * size / 0.268f;
			CL_Draw3DModel( item->width * item->modelWindowX + m_screenFrame.pos.x, m_screenFrame.pos.y + y + item->height * item->modelWindowY, item->width * item->modelWindowWidth, item->height * item->modelWindowHeight,
				hmodel, origin, item->invProps.rotateOffset, item->invProps.offset, angles, item->invProps.anim.c_str(), 0, NULL, NULL, 0.0f, 1.0f, 30.0f );
		}

		set2D();
		if ( selected && item->selItemShader && item->selItemShaderOnTop ) {
			DrawPicStretched( 0.0f, y, item->width, item->height, 0.0f, 0.0f, 1.0f, 1.0f, item->selItemShader->hMat );
		}

		y += item->height;
	}
}

void FakkItemList::OnLeftMouseDown( Event *ev ) {
	char  binding[1024];
	char *src;
	char *token;
	int   ammo;
	int   maxammo;

	if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) {
		UI_CloseInventory();
		return;
	}

	if ( !m_useItem ) {
		return;
	}

	if ( m_inventoryWidget ) {
		m_inventoryWidget->CancelEventsOfType( FakkInventory_Timeout );
		m_inventoryWidget->PostEvent( FakkInventory_Timeout, 5 );
	}

	if ( ev ) {
		src = Key_GetBinding( K_MOUSE1 );
		if ( src ) {
			strcpy( binding, src );
		} else {
			memset( binding, 0, sizeof( binding ) );
		}

		if ( binding[0] ) {
			token = strtok( binding, " " );
			if ( str::icmp( token, "+attackleft" ) ) {
				if ( !str::icmp( token, "+attackright" ) ) {
					OnRightMouseDown( NULL );
				}

				return;
			}
		}
	}

	if ( CL_HasInventoryItem( m_useItem->name.c_str() ) && !( m_useItem->equip & EQUIP_NONE ) ) {
		if ( m_useItem->checkAmmo ) {
			CL_AmmoCount( m_useItem->ammo.c_str(), &ammo, &maxammo );
			if ( !ammo ) {
				if ( m_inventoryWidget ) {
					m_inventoryWidget->PlaySound( INV_SOUND_REJECT );
				}

				return;
			}
		}

		if ( m_useItem->command.length() ) {
			uii.Cbuf_AddText( va( "%s\n", m_useItem->command.c_str() ) );
		} else if ( m_useItem->equip & EQUIP_USE ) {
			uii.Cbuf_AddText( va( "use \"%s\"\n", m_useItem->name.c_str() ) );
		} else {
			if ( m_inventoryWidget ) {
				m_inventoryWidget->PlaySound( INV_SOUND_REJECT );
			}

			return;
		}

		if ( m_inventoryWidget ) {
			m_inventoryWidget->PlaySound( INV_SOUND_SELECT );
		}

		if ( m_inventoryWidget && !m_inventoryWidget->m_usingMouse ) {
			UI_CloseInventory();
		}

		return;
	}

	if ( m_inventoryWidget ) {
		m_inventoryWidget->PlaySound( INV_SOUND_REJECT );
	}
}

void FakkItemList::OnRightMouseDown( Event *ev ) {
	char  binding[1024];
	char *src;
	char *token;
	int   ammo;
	int   maxammo;

	if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) {
		UI_CloseInventory();
		return;
	}

	if ( !m_useItem ) {
		return;
	}

	if ( m_inventoryWidget ) {
		m_inventoryWidget->CancelEventsOfType( FakkInventory_Timeout );
		m_inventoryWidget->PostEvent( FakkInventory_Timeout, 5 );
	}

	if ( ev ) {
		src = Key_GetBinding( K_MOUSE2 );
		if ( src ) {
			strcpy( binding, src );
		} else {
			memset( binding, 0, sizeof( binding ) );
		}

		if ( binding[0] ) {
			token = strtok( binding, " " );
			if ( str::icmp( token, "+attackright" ) ) {
				if ( !str::icmp( token, "+attackleft" ) ) {
					OnLeftMouseDown( NULL );
				}

				return;
			}
		}
	}

	if ( CL_HasInventoryItem( m_useItem->name.c_str() ) && !( m_useItem->equip & EQUIP_NONE ) ) {
		if ( m_useItem->checkAmmo ) {
			CL_AmmoCount( m_useItem->ammo.c_str(), &ammo, &maxammo );
			if ( !ammo ) {
				if ( m_inventoryWidget ) {
					m_inventoryWidget->PlaySound( INV_SOUND_REJECT );
				}

				return;
			}
		}

		if ( m_useItem->command.length() ) {
			uii.Cbuf_AddText( va( "%s\n", m_useItem->command.c_str() ) );
		} else if ( m_useItem->equip & EQUIP_USE ) {
			uii.Cbuf_AddText( va( "use \"%s\"\n", m_useItem->name.c_str() ) );
		} else {
			if ( m_inventoryWidget ) {
				m_inventoryWidget->PlaySound( INV_SOUND_REJECT );
			}

			return;
		}

		if ( m_inventoryWidget ) {
			m_inventoryWidget->PlaySound( INV_SOUND_SELECT );
		}

		if ( m_inventoryWidget && !m_inventoryWidget->m_usingMouse ) {
			UI_CloseInventory();
		}

		return;
	}

	if ( m_inventoryWidget ) {
		m_inventoryWidget->PlaySound( INV_SOUND_REJECT );
	}
}

void FakkItemList::VerifyItemUp( inventory_item_t *item, int warpmouse ) {
	int               i;
	int               y;
	inventory_item_t *entry;

	y = 0;
	if ( m_inventoryWidget ) {
		m_inventoryWidget->CancelEventsOfType( FakkInventory_Timeout );
		m_inventoryWidget->PostEvent( FakkInventory_Timeout, 5 );
	}

	m_selectedItem = item;
	m_useItem = item;
	if ( m_inventoryWidget ) {
		m_inventoryWidget->PlaySound( INV_SOUND_CHANGE );
	}

	if ( warpmouse ) {
		entry = NULL;
		for ( i = 1; i <= m_invType->items.NumObjects(); i++ ) {
			entry = m_invType->items.ObjectAt( i );
			if ( entry == item ) {
				break;
			}

			y += entry->height;
		}

		if ( entry ) {
			CL_SetMousePos( (int)m_screenFrame.pos.x + entry->width / 2, (int)m_screenFrame.pos.y + ( y + entry->height / 2 ) );
		}
	}
}

void FakkItemList::OnMouseMove( Event *ev ) {
	float             y;
	int               i;
	inventory_item_t *item;
	inventory_item_t *hit;

	y = 0;
	hit = NULL;
	UIPoint2D pos = MouseEventToClientPoint( ev );
	for ( i = 1; i <= m_invType->items.NumObjects(); i++ ) {
		item = m_invType->items.ObjectAt( i );
		if ( pos.x >= 0 && item->width > pos.x && pos.y >= y && item->height + y > pos.y ) {
			hit = item;
			break;
		}

		y += item->height;
	}

	if ( hit != m_selectedItem ) {
		if ( hit ) {
			VerifyItemUp( hit, 0 );
		}
	}
}

void FakkItemList::OnMenuKilled( Event *ev ) {
	VerifyItemUp( NULL, 0 );
}

FakkItemList::FakkItemList() : m_invType( NULL ) {
	m_selectedItem = NULL;
	m_useItem = NULL;
	m_inventoryWidget = NULL;
	setBackgroundColor( UColor( 0, 0, 0, 0 ), true );
}

void FakkInventory::VerifyTypeUp( inventory_type_t *type, int warpmouse ) {
	int i;
	int y;

	CancelEventsOfType( FakkInventory_Timeout );
	PostEvent( FakkInventory_Timeout, 5 );
	if ( m_currentType != type ) {
		if ( m_currentType ) {
			delete m_itemList;
		}

		m_currentType = type;
		if ( type ) {
			m_itemList = new FakkItemList;
			m_itemList->setType( m_currentType );
			if ( m_inventory->invCascade == INV_CASCADE_LEFT ) {
				m_itemList->Create( m_screenFrame.pos.x, m_screenFrame.pos.y, this );
			} else if ( client_inv.invCascade == INV_CASCADE_RIGHT ) {
				m_itemList->Create( m_screenFrame.pos.x + m_screenFrame.size.width, m_screenFrame.pos.y, this );
			}
		}

		if ( m_currentType ) {
			PlaySound( INV_SOUND_CHANGE );
		}
	}

	if ( warpmouse && m_itemList ) {
		y = 0;
		for ( i = 1; i <= m_inventory->types.NumObjects(); i++ ) {
			if ( m_inventory->types.ObjectAt( i ) == type ) {
				break;
			}

			y += m_inventory->invHeight;
		}

		CL_SetMousePos( (int)m_screenFrame.pos.x + m_inventory->invWidth / 2,
			(int)m_screenFrame.pos.y + ( y + m_inventory->invHeight / 2 ) );
	}
}

void FakkInventory::WarpTo( int index ) {
	inventory_type_t *type;

	if ( index > 0 ) {
		if ( index <= m_inventory->types.NumObjects() ) {
			type = m_inventory->types.ObjectAt( index );
			if ( type ) {
				VerifyTypeUp( type, 1 );
			}
		}
	}
}

void FakkInventory::WarpTo( const char *name ) {
	int               i;
	int               count;
	inventory_type_t *type;

	count = m_inventory->types.NumObjects();
	for ( i = 1; i <= count; i++ ) {
		type = m_inventory->types.ObjectAt( i );
		if ( name && str::icmp( type->name.c_str(), name ) ) {
			continue;
		}

		VerifyTypeUp( type, 1 );
		if ( name && m_itemList && m_currentType ) {
			m_itemList->VerifyItemUp( m_currentType->items.ObjectAt( 1 ), 1 );
		}

		return;
	}
}

void processInventory( void ) {
	int               i;
	inventory_type_t *type;

	s_processed_inv = client_inv;
	for ( i = 1; i <= s_processed_inv.types.NumObjects(); i++ ) {
		type = s_processed_inv.types.ObjectAt( i );
		processInventoryType( type );
		if ( !type->items.NumObjects() ) {
			delete type;
			s_processed_inv.types.RemoveObjectAt( i );
			i--;
		}
	}
}

void UI_DoInventory( int mouse ) {
	if ( !( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) && !s_main_inv ) {
		processInventory();
		if ( !s_processed_inv.types.NumObjects() ) {
			UI_UpdateCenterPrint( "- No inventory -", 1.0f );
			return;
		}

		s_main_inv = new FakkInventory;
		s_main_inv->setInventory( &s_processed_inv );
		if ( client_inv.invAlign == INV_ALIGN_RIGHT ) {
			s_main_inv->InitFrame( NULL, cls.glconfig.vidWidth + ( client_inv.invHorizOffset - client_inv.invWidth ), client_inv.invVertOffset, 0, 0, BORDER_NONE, "courier-14" );
		} else if ( client_inv.invAlign == INV_ALIGN_LEFT ) {
			s_main_inv->InitFrame( NULL, client_inv.invHorizOffset, client_inv.invVertOffset, 0, 0, BORDER_NONE, "courier-14" );
		} else {
			Com_DPrintf( "UI_DoInventory : Invalid alignment specified for inventory\n" );
		}

		uWinMan.ActivateControl( s_main_inv );
		if ( mouse ) {
			IN_MouseOn();
		}

		s_main_inv->m_usingMouse = mouse;
	}
}

FakkInventory::~FakkInventory() {
	if ( !uWinMan.IsDead() ) {
		VerifyTypeUp( NULL, 0 );
	}
}

void FakkInventory::ChangeItem( int dir ) {
	int idx;
	int typeidx;

	if ( !m_currentType && !m_itemList ) {
		WarpTo( 1 );
	}

	idx = m_currentType->IndexOfItemPtr( m_itemList->m_selectedItem );
	if ( !idx ) {
		idx = 1;
	} else {
		idx = FindFirstItem( idx + dir, dir );
		if ( idx < 1 || idx > m_currentType->items.NumObjects() ) {
			typeidx = m_inventory->types.IndexOfObject( m_currentType );
			if ( !typeidx ) {
				VerifyTypeUp( m_inventory->types.ObjectAt( 1 ), 0 );
				idx = FindFirstItem( 1, dir );
			} else {
				typeidx += dir;
				if ( typeidx > m_inventory->types.NumObjects() ) {
					typeidx = 1;
				} else if ( typeidx < 1 ) {
					typeidx = m_inventory->types.NumObjects();
				}

				VerifyTypeUp( m_inventory->types.ObjectAt( typeidx ), 0 );
				if ( dir > 0 ) {
					idx = FindFirstItem( 1, dir );
				} else {
					idx = FindFirstItem( m_inventory->types.ObjectAt( typeidx )->items.NumObjects(), dir );
				}

				if ( idx > m_inventory->types.ObjectAt( typeidx )->items.NumObjects() || idx < 1 ) {
					idx = 1;
				}
			}
		}
	}

	m_itemList->VerifyItemUp( m_currentType->items.ObjectAt( idx ), 0 );
}

void FakkInventory::NextItem( void ) {
	ChangeItem( 1 );
}

void FakkInventory::PrevItem( void ) {
	ChangeItem( -1 );
}

void FakkInventory::OnMouseDown( Event *ev ) {
	UIPoint2D         pos = MouseEventToClientPoint( ev );
	float             row;
	int               idx;
	inventory_type_t *prev;

	row = floor( pos.y / m_inventory->invHeight );
	idx = (int)( row + 1.0 );
	if ( idx <= m_inventory->types.NumObjects() ) {
		prev = m_currentType;
		VerifyTypeUp( m_inventory->types.ObjectAt( idx ), 1 );
		if ( m_itemList && m_currentType == prev ) {
			m_itemList->VerifyItemUp( m_currentType->items.ObjectAt( 1 ), 1 );
		}
	}
}

int FakkInventory::KeyEvent( int key, int time ) {
	inventory_type_t *type;
	char             *token = NULL;
	bool              selected = false;
	str               action;
	int               idx;
	char              binding[1024];
	char             *src;
	inventory_item_t *item;

	if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) {
		UI_CloseInventory();
		return 0;
	}

	if ( !m_inventory->types.NumObjects() ) {
		return 1;
	}

	if ( m_currentType && m_itemList && m_itemList->m_selectedItem ) {
		selected = true;
	}

	src = Key_GetBinding( key );
	if ( src ) {
		strcpy( binding, src );
	} else {
		memset( binding, 0, sizeof( binding ) );
	}

	if ( binding[0] ) {
		token = strtok( binding, " " );
		if ( !str::icmp( token, "+attackleft" ) ) {
			action = "attackleft";
		} else if ( !str::icmp( token, "+attackright" ) ) {
			action = "attackright";
		} else if ( !str::icmp( token, "warpinv" ) ) {
			token = strtok( NULL, " " );
		} else if ( !str::icmp( token, "inventory" ) ) {
			UI_CloseInventory();
			return 1;
		} else if ( !str::icmp( token, "nextinv" ) ) {
			NextItem();
			return 1;
		} else if ( !str::icmp( token, "previnv" ) ) {
			PrevItem();
			return 1;
		} else {
			token = NULL;
		}
	}

	if ( !selected ) {
		if ( ( !m_usingMouse || ( key != K_UPARROW && key != K_DOWNARROW ) ) && key != K_MWHEELUP && key != K_MWHEELDOWN ) {
			if ( m_usingMouse && ( key == K_RIGHTARROW || key == K_LEFTARROW ) ) {
				if ( !m_currentType || !m_itemList ) {
					return 1;
				}

				if ( m_inventory->invCascade == INV_CASCADE_LEFT && key == K_LEFTARROW ) {
					m_itemList->VerifyItemUp( m_currentType->items.ObjectAt( 1 ), 1 );
				} else if ( m_inventory->invCascade == INV_CASCADE_RIGHT && key == K_RIGHTARROW ) {
					m_itemList->VerifyItemUp( m_currentType->items.ObjectAt( 1 ), 1 );
				}
			} else if ( token ) {
				WarpTo( token );
			}

			PostponeEvent( FakkInventory_Timeout, 5.0f );
			return 1;
		}

		idx = m_inventory->types.IndexOfObject( m_currentType );
		if ( idx == 0 ) {
			idx = 1;
		} else if ( key == K_UPARROW || key == K_MWHEELUP ) {
			idx--;
			if ( idx < 1 ) {
				idx = m_inventory->types.NumObjects();
			}
		} else {
			idx++;
			if ( idx > m_inventory->types.NumObjects() ) {
				idx = 1;
			}
		}

		VerifyTypeUp( m_inventory->types.ObjectAt( idx ), 1 );
		return 1;
	}

	if ( m_usingMouse && ( key == K_LEFTARROW || key == K_RIGHTARROW ) ) {
		if ( m_inventory->invCascade == INV_CASCADE_LEFT && key == K_RIGHTARROW ) {
			VerifyTypeUp( m_currentType, 1 );
			m_itemList->VerifyItemUp( NULL, 0 );
		} else if ( m_inventory->invCascade == INV_CASCADE_RIGHT && key == K_LEFTARROW ) {
			VerifyTypeUp( m_currentType, 1 );
			m_itemList->VerifyItemUp( NULL, 0 );
		}
	} else if ( ( !m_usingMouse || ( key != K_UPARROW && key != K_DOWNARROW ) ) && key != K_MWHEELUP && key != K_MWHEELDOWN && ( !token || str::icmp( token, m_currentType->name.c_str() ) ) ) {
		if ( action.length() ) {
			if ( action == "attackleft" ) {
				if ( m_itemList ) {
					m_itemList->OnLeftMouseDown( NULL );
				}
			} else if ( action == "attackright" ) {
				if ( m_itemList ) {
					m_itemList->OnRightMouseDown( NULL );
				}
			}
		} else if ( token ) {
			WarpTo( token );
		} else {
			CL_Key_ForceCommand( key, time );
			return 1;
		}
	} else {
		item = m_itemList->m_selectedItem;
		type = m_currentType;
		if ( !type->items.NumObjects() ) {
			return 1;
		}

		idx = type->IndexOfItemPtr( item );
		if ( idx == 0 ) {
			idx = 1;
		} else if ( key == K_UPARROW || key == K_MWHEELUP ) {
			idx--;
			if ( idx < 1 ) {
				idx = m_currentType->items.NumObjects();
			}
		} else {
			idx++;
			if ( idx > m_currentType->items.NumObjects() ) {
				idx = 1;
			}
		}

		m_itemList->VerifyItemUp( m_currentType->items.ObjectAt( idx ), 1 );
	}

	PostponeEvent( FakkInventory_Timeout, 5.0f );
	return 1;
}

void UI_NextInventory( void ) {
	UI_DoInventory( 0 );
	if ( s_main_inv ) {
		s_main_inv->WarpTo( 1 );
		s_main_inv->NextItem();
	}
}

void UI_PrevInventory( void ) {
	UI_DoInventory( 0 );
	if ( s_main_inv ) {
		s_main_inv->WarpTo( 1 );
		s_main_inv->PrevItem();
	}
}

void UI_WarpInventory( void ) {
	UI_DoInventory( 0 );
	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: warpinv <slot_name>" );
	}
	if ( s_main_inv ) {
		s_main_inv->WarpTo( Cmd_Argv( 1 ) );
	}
}

void UI_DoInventory_f( void ) {
	UI_DoInventory( 1 );
	if ( s_main_inv ) {
		s_main_inv->WarpTo( 1 );
	}
}

float ( *sin_float )( float ) = (float ( * )( float ))sin;
