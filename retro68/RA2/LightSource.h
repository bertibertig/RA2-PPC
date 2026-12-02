// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LightSourceClass of game.exe 1.006 (LightSource.cpp, file name
// inferred; vtable 0x007A5560, 0x4C bytes, vector 0x00A6E818): a point
// light (buildings' and lamp posts' LightIntensity=, LightVisibility=,
// LightRed/Green/Blue=) that brightens the cells around it.
//
// Phase 7 (m7.2): the port has no lighting by light sources yet
// (Cell.cpp, Process_Colour_Components). This class only carries the
// light sources of a Windows save through a load and the next save, with
// the exe's fields, so a port save keeps them (18 in ALL01T.sav, 36 in
// SOV01T.sav). Nothing in the port creates, draws or removes one;
// Clear_All empties the vector with the scenario.

#ifndef RA2_LIGHTSOURCE_H
#define RA2_LIGHTSOURCE_H

#include "Abstract.h"
#include "Typelist.h"

class LightSourceClass : public AbstractClass
{
public:
    // The load constructor (0x00537BA0's NoInitClass part): no unique ID,
    // not in the vector (Get_All lists the loaded lights).
    explicit LightSourceClass(NoInitClass const &);
    virtual ~LightSourceClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_LIGHTSOURCE; }
    virtual int Size_Of(void) const { return 0x4C; }

    // Load 0x00537BA0 / Save 0x00537BF0: AbstractClass's, no pointers,
    // no extras.
    virtual void Persist(PersistImage &image);

    // Port: every light source deleted (the scenario clear and a load).
    static void Clear_All(void);

    int Intensity;          // +0x24 LightIntensity (1/1000)
    int Tint[3];            // +0x28 red, green, blue (1/1000)
    int DetailLevel;        // +0x34
    CoordStruct Location;   // +0x38
    int Visibility;         // +0x44 LightVisibility (leptons)
    bool IsActive;          // +0x48

    // 0x00A6E818: every light source.
    static TypeList<LightSourceClass *> Array;
};

#endif
