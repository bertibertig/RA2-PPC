// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LayerClass of game.exe 1.006 (Layer.cpp) and DisplayClass's Submit and
// Remove (see Layer.h).

#include "Layer.h"

LayerClass Layers[LAYER_COUNT];

// game.exe 0x005348A0
bool LayerClass::Submit(ObjectClass *object, bool sorted)
{
    if (!sorted)
        return Objects.Add(object) >= 0;
    // 0x00534980: before the first object whose Sort_Y is greater
    // (0x005D4AE0).
    int sort = object->Sort_Y();
    int index = 0;
    for (; index < Objects.Count(); index++)
        if (sort < Objects[index]->Sort_Y())
            break;
    return Objects.Insert(index, object);
}

bool LayerClass::Remove(ObjectClass *object)
{
    return Objects.Remove(object);
}

// game.exe 0x00534920
void LayerClass::Sort(void)
{
    for (int i = 0; i < Objects.Count() - 1; i++) {
        ObjectClass *next = Objects[i + 1];
        ObjectClass *object = Objects[i];
        if (next->Sort_Y() < object->Sort_Y()) {
            Objects[i + 1] = object;
            Objects[i] = next;
        }
    }
}

// game.exe 0x00499A40
void Submit_To_Layer(ObjectClass *object)
{
    if (object == 0)
        return;
    if (object->InLayer != LAYER_NONE)
        Remove_From_Layer(object);
    LayerType layer = object->In_Which_Layer();
    if (layer == LAYER_NONE)
        return;
    if (Layers[layer].Submit(object, layer == LAYER_GROUND))
        object->InLayer = layer;
}

// game.exe 0x00499A90 (DisplayClass::Remove, inferred name)
void Remove_From_Layer(ObjectClass *object)
{
    if (object == 0 || object->InLayer == LAYER_NONE)
        return;
    Layers[object->InLayer].Remove(object);
    object->InLayer = LAYER_NONE;
}
