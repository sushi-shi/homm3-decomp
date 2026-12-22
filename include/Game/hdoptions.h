#ifndef HOMM3_HDOPTIONS_H
#define HOMM3_HDOPTIONS_H

// Options of the high-resolution interface. They are read once at
// start-up from _HD3_Data\Settings\sod.ini beside the executable, a text
// file of lines such as
//
//     <Graphics.Resolution> = 1920x1080 {any comment}
//
// Keys the file does not name keep the values below, which leave the
// game exactly as it was: an 800 x 600 screen with the original layout.
struct THDOptions {
    // Graphics.Resolution. A size outside 800..4000 x 600..4000 (the
    // file's own default is 1x1) asks for a size chosen from the desktop.
    int resolutionX;
    int resolutionY;
    // UI.HiRezCore. When off the screen stays 800 x 600 and every window
    // keeps its original place.
    bool hiRezCore;

    THDOptions();
    void Load();
};

extern THDOptions gHDOptions;

#endif
