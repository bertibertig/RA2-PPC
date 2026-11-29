// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LayerClass of game.exe 1.006 (Layer.cpp; a DynamicVectorClass of
// ObjectClass pointers, 0x18 bytes) and the five display layers of
// DisplayClass (0x00852578, one LayerClass per LayerType).
//
// Draw order for the renderer: Layers[LAYER_UNDERGROUND] first, then
// SURFACE, GROUND, AIR, TOP; within a layer from index 0 up. The ground
// layer is kept sorted by Sort_Y (Render_Coord X + Y, so objects nearer
// the screen's bottom come later and are drawn over the ones behind
// them): Submit inserts in order, Sort makes one bubble pass per frame
// for objects that moved. Objects at rest stand in the ground layer.

#ifndef RA2_LAYER_H
#define RA2_LAYER_H

#include "Object.h"
#include "Typelist.h"

class LayerClass
{
public:
    int Count(void) const { return Objects.Count(); }
    ObjectClass *operator[](int index) const { return Objects[index]; }

    // game.exe 0x005348A0 (LayerClass::AddObject): at the end, or with
    // `sorted` before the first object with a greater Sort_Y
    // (0x00534980).
    bool Submit(ObjectClass *object, bool sorted = false);
    // DynamicVectorClass::Remove.
    bool Remove(ObjectClass *object);
    // game.exe 0x00534920 (inferred name Sort): one bubble pass by Sort_Y
    // (DisplayClass::AI runs it each frame on the ground layer).
    void Sort(void);
    void Clear(void) { Objects.Clear(); }

    TypeList<ObjectClass *> Objects;
};

// DisplayClass's layers (0x00852578; LayerType order).
extern LayerClass Layers[LAYER_COUNT];

// game.exe 0x00499A40 (DisplayClass::Submit, inferred name): the object
// into its layer (In_Which_Layer); out of the old one first when it is in
// one. The ground layer stays sorted.
void Submit_To_Layer(ObjectClass *object);
// The object out of its layer (DisplayClass::Remove).
void Remove_From_Layer(ObjectClass *object);

#endif
