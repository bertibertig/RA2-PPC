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
// RA2_START_MISSION=ALL05 (port-only test switch, Phase 7 m7.4): the
// scenario file of that MAPSEL.INI stage (its Scenario=) for the campaign
// start, with the campaign's mission number set as if the missions
// before it had been won; 0 when the switch is unset or unknown.
char const *Campaign_Play_Start_Mission(void);

#endif
