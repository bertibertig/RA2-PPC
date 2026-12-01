// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Test harness (port only): the scripted player of the campaign
// playthroughs (RA2_PLAY, CampaignPlay.cpp).
#ifndef RA2_CAMPAIGNPLAY_H
#define RA2_CAMPAIGNPLAY_H

// Between frames (the game loop): the play file's next commands.
void Campaign_Play_Frame(void);
// TriggerClass::Fire_Actions: a trigger (its Name=) fired.
void Campaign_Play_Trigger_Fired(char const *name);

#endif
