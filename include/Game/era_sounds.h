#ifndef HOMM3_ERA_SOUNDS_H
#define HOMM3_ERA_SOUNDS_H

class button;

// The two sound settings of ERA_SystemOptionsExtension (SoundSettings, 0x1000b920).
namespace Era {
// "Different Click Sounds": a button sounds when it goes down and, unlike that, when it comes
// up. To be called when the game has its own click sound and after each change.
void switchClickSounds();
// The plugin sees buttons at draw time, including selection changes by the keyboard.
void buttonDrawn(const button& shown);
void buttonGone(const button& gone);
// Also used by the buttons drawn in a panel.
void releaseSound();

// "Background Sounds": what the objects around the middle of the map view sound like.
bool mapSoundsOff();
// After a change on the map.
void switchMapSounds();
}
#endif
