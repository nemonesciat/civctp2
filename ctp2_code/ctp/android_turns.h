//----------------------------------------------------------------------------
//
// Play by text (Android build): an email game's turn goes on through the
// phone's own messaging. At the end of a turn the saved game is offered to
// Android's share sheet (Messages, WhatsApp, ...); a turn file opened from a
// message is loaded. The Java side is CTP2Activity (shareTurn, turn files
// it receives) and TurnProvider (the file for the other app).
//
//----------------------------------------------------------------------------

#ifndef ANDROID_TURNS_H__
#define ANDROID_TURNS_H__

#if defined(__ANDROID__)

// Offers the saved turn to Android's share sheet; text goes with it.
void android_ShareTurn(char const * path, char const * text);

// Offers the last turn shared again (the share sheet may have been closed):
// the one shared in this run, else the newest "CTP2 Email To" save.
void android_ShareLastTurn();

// Once a frame on the main thread: loads a turn file that arrived.
void android_TurnsFrame();

// Shows or hides the on-screen keyboard (a text field took or lost the
// keyboard focus).
void android_ShowKeyboard(bool shown);

#endif

#endif
