// SPDX-License-Identifier: CC0-1.0
// Walks along an ObjectList. A ListWalk stays valid when an item is removed on the way: RemoveFromList moves
// every registered walk (g_activeListFrames) that stands on the item back to the one before it. A SimpleListWalk is
// not registered.
#ifndef LIST_WALK_H
#define LIST_WALK_H

#include "common.h"
#include "base_object.h"
#include "list_iter.h"
#include "functions/object_list.h"

inline void BeginListWalk(ListFrame* it, ObjectList* list)
{
    it->list = list;
    it->link = (u8*)list;
    it->offset = it->list->offset;
    it->prev = g_activeListFrames;
    g_activeListFrames = it;
}

// Returns the next item, null at the end.
template <class T> inline T* NextInList(ListFrame* it)
{
    T* item = *(T**)it->link;
    it->link = (u8*)item + it->offset;
    return item;
}

inline void EndListWalk(ListFrame* it)
{
    g_activeListFrames = it->prev;
}

// A walk that lasts as long as its scope (NextInList).
struct ListWalk : ListFrame {
    ListWalk(ObjectList* l) { BeginListWalk(this, l); }
    ~ListWalk() { EndListWalk(this); }
};

// A walk whose frame stays off g_activeListFrames, for a loop that leaves the items in the list: one removed while the
// walk stands on it ends the walk early.
//     SimpleListWalk<Crab> walk;
//     for (Crab* crab = walk.First(&crabs); crab; crab = walk.Next(crab->crabLink.next))
// It keeps no place of its own, so a walk may also begin at an item, with Next alone.
template <class T> struct SimpleListWalk : ListFrame {
    T* First(ObjectList* l) { return (T*)l->head; }
    T* Next(void* next) { return (T*)next; }
};

#endif
