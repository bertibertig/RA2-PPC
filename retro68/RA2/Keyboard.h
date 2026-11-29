// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WWKeyboardClass of game.exe 1.006 (Westwood's keyboard queue, the
// descendant of RA1's WIN32LIB KEYBOARD.CPP; the global pointer is
// 0x00832468). Partial: the keys only (see Keyboard.cpp).

#ifndef RA2_KEYBOARD_H
#define RA2_KEYBOARD_H

#include <windows.h>

// The bits Put_Key_Message adds to a virtual key (as in RA1's KEY.H).
enum {
    WWKEY_SHIFT_BIT = 0x100,
    WWKEY_CTRL_BIT = 0x200,
    WWKEY_ALT_BIT = 0x400,
    WWKEY_RLS_BIT = 0x800
};

class WWKeyboardClass {
public:
    WWKeyboardClass();
    unsigned short Check(void);
    unsigned short Get(void);
    bool Put_Element(unsigned short value);
    bool Put_Key_Message(unsigned short key, bool release);
    void Clear(void);
    bool Message_Handler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

private:
    bool Is_Buffer_Full(void) const;
    bool Is_Buffer_Empty(void) const;
    unsigned short Fetch_Element(void);

    unsigned short Buffer[256];  // +0x114
    int Head;                    // +0x314 next element to read
    int Tail;                    // +0x318 next free slot
};

extern WWKeyboardClass *WWKeyboard;  // 0x00832468

#endif
