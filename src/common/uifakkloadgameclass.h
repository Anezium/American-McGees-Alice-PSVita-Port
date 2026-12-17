#ifndef __UIFAKKLOADGAMECLASS_H__
#define __UIFAKKLOADGAMECLASS_H__

#ifdef ALICE_VITA
#include "../../vita/save_slots.h"
#endif
#include "uilistctrl.h"

class FAKKLoadGameItem : public UIListCtrlItem {
protected:
	str m_strings[4];

public:
	FAKKLoadGameItem( str item0, str item1, str item2, str item3 );
	virtual int  getListItemType( int index );
	virtual str  getListItemString( int index );
	virtual int  getListItemValue( int index );
	virtual void DrawListItem( int index, const UIRect2D &drawRect, bool selected );
};

class UIFAKKLoadGameClass : public UIListCtrl {
protected:
	int m_selectedTab;
	int m_page;
	int m_lastNumItems;
#ifdef ALICE_VITA
	VitaSaveSlots m_slots;
	void RequestDelete( Event *ev );
	bool ConfirmingDelete();
	void ClearSaveItems();
#endif
	int SelectedSlot() const { return 6 * m_page + m_selectedTab + 1; }
	int RowForSlot( int slot );

public:
	CLASS_PROTOTYPE( UIFAKKLoadGameClass );

	UIFAKKLoadGameClass();
	~UIFAKKLoadGameClass();

	void         SelectGame( Event *ev );
	void         RefreshTab( Event *ev );
	void         PrevPage( Event *ev );
	void         NextPage( Event *ev );
	void         LoadGame( Event *ev );
	void         RemoveGame( Event *ev );
	void         SaveGame( Event *ev );
	void         SelectTabEvent( Event *ev );
	void         SetupFiles( void );
	virtual void UpdateUIElement( void );
	virtual int  KeyEvent( int key, int time );
	void         CheckErrorState( Event *ev );
	void         ResetPage( Event *ev );
	void         SelectTab( int value );
	void         setMaterial( UIReggedMaterial *shader );
	void         setStaticShader( int index, const char *name );
	int          getStaticShaderIndex( void );
	void         SelectLastGame( void );
};

#endif
