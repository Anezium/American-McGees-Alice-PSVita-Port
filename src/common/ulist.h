#ifndef __ULIST_H__
#define __ULIST_H__

template <class T>
class UListItem {
public:
	T item;

	UListItem<T> *next, *prev;
};

template <class T>
class UList {
private:
	UListItem<T>  m_top;
	UListItem<T> *m_at;
	int           m_count;
public:
	UList();
	~UList();

	void AddHead( T &head );
	void AddTail( const T &tail );

	bool IterateFromHead(); // Returns true if landed on an item
	bool IterateFromTail(); // ...
	bool IterateNext();
	bool IteratePrev(); // ...

	T   &getCurrent();
	void RemoveCurrentSetNext();
	void RemoveCurrentSetPrev();
	bool IsCurrentValid() { return m_at != NULL; }
	bool IsCurrentHead() { return m_at == m_top.next; }
	bool IsCurrentTail() { return m_at == m_top.prev; }

	void InsertBeforeCurrent( T & );
	void InsertAfterCurrent( T & );

	int getCount() { return m_count; }

	void RemoveAllItems();

	void *getPosition() { return m_at; }
	void  setPosition( void *pos ) { m_at = reinterpret_cast<UListItem<T> *>( pos ); }
};

template <class T>
UList<T>::UList( void ) : m_at( NULL ), m_count( 0 ) {
	m_top.next = &m_top;
	m_top.prev = &m_top;
}

template <class T>
UList<T>::~UList( void ) {
	RemoveAllItems();
}

template <class T>
void UList<T>::RemoveAllItems( void ) {
	UListItem<T> *at, *next = NULL;

	for ( at = m_top.next; at && at != &m_top; at = next ) {
		next = at->next;
		delete at;
	}

	m_top.next = &m_top;
	m_top.prev = &m_top;

	m_count = 0;
}

template <class T>
void UList<T>::AddHead( T &head ) {
	UListItem<T> *newone = new UListItem<T>;

	newone->item = head;
	newone->next = m_top.next;
	newone->prev = &m_top;

	newone->next->prev = newone;
	m_top.next = newone;
	m_count++;
}

template <class T>
void UList<T>::AddTail( const T &tail ) {
	UListItem<T> *newone = new UListItem<T>;

	newone->item = tail;
	newone->next = &m_top;
	newone->prev = m_top.prev;

	newone->next->prev = newone;
	newone->prev->next = newone;
	m_count++;
}

template <class T>
bool UList<T>::IterateFromHead( void ) {
	if ( m_top.next == &m_top ) { // Empty list
		m_at = NULL;              // So we'll GPF if we try to access

		return false;
	} else {
		m_at = m_top.next;
		return true;
	}
}

template <class T>
bool UList<T>::IterateFromTail( void ) {
	if ( m_top.prev == &m_top ) { // Empty list
		m_at = NULL;
		return false;
	} else {
		m_at = m_top.prev;
		return true;
	}
}

template <class T>
bool UList<T>::IterateNext( void ) {
	assert( m_at );
	m_at = m_at->next;

	if ( m_at == &m_top ) {
		m_at = NULL;
		return false;
	} else {
		return true;
	}
}

template <class T>
bool UList<T>::IteratePrev( void ) {
	assert( m_at );
	m_at = m_at->prev;

	if ( m_at == &m_top ) {
		m_at = NULL;
		return false;
	} else {
		return true;
	}
}

template <class T>
T &UList<T>::getCurrent( void ) {
	assert( m_at );
	return m_at->item;
}

template <class T>
void UList<T>::RemoveCurrentSetNext( void ) {
	UListItem<T> *toRemove = m_at;
	assert( toRemove );

	IterateNext();
	toRemove->next->prev = toRemove->prev;
	toRemove->prev->next = toRemove->next;

	delete toRemove;
	m_count--;
}

template <class T>
void UList<T>::RemoveCurrentSetPrev( void ) {
	UListItem<T> *toRemove = m_at;
	assert( toRemove );

	IteratePrev();
	toRemove->next->prev = toRemove->prev;
	toRemove->prev->next = toRemove->next;

	delete toRemove;
	m_count--;
}

template <class T>
void UList<T>::InsertBeforeCurrent( T &which ) {
	UListItem<T> *newone = new UListItem<T>;

	assert( m_at );
	newone->item = which;

	newone->next = m_at;
	newone->prev = m_at->prev;

	newone->next->prev = newone;
	newone->prev->next = newone;
	m_count++;
}

template <class T>
void UList<T>::InsertAfterCurrent( T &which ) {
	UListItem<T> *newone = new UListItem<T>;

	assert( m_at );
	newone->item = which;

	newone->next = m_at->next;
	newone->prev = m_at;

	newone->next->prev = newone;
	newone->prev->next = newone;
	m_count++;
}

#endif
