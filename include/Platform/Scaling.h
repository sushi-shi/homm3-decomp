#ifndef HOMM3_PLATFORM_SCALING_H
#define HOMM3_PLATFORM_SCALING_H

#include <string>

#include "fixed_ints.h"
#include "Call.h"

// How the window shows the game's screen in its own size, and the colors
// it gives it. scalingNearest and scalingLinear are there on every system;
// the others are programs of the graphics card, and where it does not take
// one, Hermite or linear is shown instead and the log says so.
namespace platform {

enum ScalingFilter {
    scalingNearest,
    scalingLinear,
    // Linear, and each pixel against the ones to its right and below it, by
    // an eighth, a quarter and a half.
    scalingSharper,
    scaling2xSharper,
    scaling3xSharper,
    // Linear, and each pixel against the four beside it.
    scalingLinearSharpen,
    scalingHermite,
    scalingCubic,
    scalingLanczos,
    // These draw the picture twice. "BSA" is 2xSaI, and FSR is AMD's
    // FidelityFX Super Resolution 1.0. A build has them only if it was
    // given their sources (docs/hd-graphics.md).
    scalingBsa2xSharper,
    scalingBsaSharpen,
    scalingBsaRcas,
    scalingFsr,
    // The HD mod's own changes of FSR, from the player's HD_VGL2.dll.
    scalingFsrHeroic,
    scalingFsrCustom,
    scalingFilterCount
};

// The hue, the saturation and the gamma that change nothing, and the darkest
// and the brightest level.
const float colorNeutral = 0.5f;
const float levelBlack = 0.0f;
const float levelFull = 1.0f;

// The colors of the scaled picture. Every value is a fraction, 0 to 1. The
// hue is turned first, then the saturation changes, then each channel goes
// through its levels, and the levels of all channels come last:
//
//     1 |          ____ outputRight
//       |        /                    inputLeft and below becomes
//       |      /   bent by gamma      outputLeft, inputRight and above
//       |    /                        outputRight
//       |___/ outputLeft
//     0 +---|------|---- 1
//        inputLeft inputRight
struct ScreenColors {
    enum Channel { channelAll, channelRed, channelGreen, channelBlue, channelCount };

    // 0.5 leaves the hue and the saturation as they are.
    float hue = colorNeutral;
    float saturation = colorNeutral;
    float inputLeft[channelCount] = { levelBlack, levelBlack, levelBlack, levelBlack };
    float inputRight[channelCount] = { levelFull, levelFull, levelFull, levelFull };
    // 0.5 is a straight line, more is brighter.
    float gamma[channelCount] = { colorNeutral, colorNeutral, colorNeutral, colorNeutral };
    float outputLeft[channelCount] = { levelBlack, levelBlack, levelBlack, levelBlack };
    float outputRight[channelCount] = { levelFull, levelFull, levelFull, levelFull };
};

struct Scaling {
    ScalingFilter filter = scalingNearest;
    // Keep the picture's proportions, with black bars, or stretch it.
    bool keepAspect = true;
    ScreenColors colors;
    // Draw with the graphics card's programs whatever the filter is, so that
    // the player can choose any other while the window is open.
    bool programs = false;
    // The game path of HD_VGL2.dll, for the last two filters; empty for none.
    std::string programLibrary;
};

// Before the window opens, and again at any time while it is open. Without
// a call the window scales as its system does best (System.h).
void PLATFORM_CALL setScaling(const Scaling& scaling);
// Whether the open window can show a filter.
bool PLATFORM_CALL hasScaling(ScalingFilter filter);

}

#endif
