// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TEMPORARY TEST HARNESS (port only; m5.7): RA2_SPAWN_TEST and
// RA2_SPAWN_ORDER (SpawnTest.cpp). Remove with SpawnTest.cpp.

#ifndef RA2_SPAWNTEST_H
#define RA2_SPAWNTEST_H

// At the game loop's start (after Combat_Test_Setup): the spawned objects.
void Spawn_Test_Setup(void);
// Between game frames: the due move orders into the event queue.
void Spawn_Test_Frame(void);

#endif
