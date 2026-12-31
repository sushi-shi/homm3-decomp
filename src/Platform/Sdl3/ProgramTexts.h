// The texts of the programs that scale the screen on the graphics card.
// Each pixel of the output asks for its color with fTex, its place in the
// texture that is read, 0 to 1 across and down its rows. The game's picture
// fills only a part of its texture; what a first pass drew fills the
// texture whole, its last row first.
//
//   filter (Platform/Scaling.h)        first pass     last pass
//   nearest, linear                                   Plain
//   sharper, 2x and 3x sharper                        Sharper
//   linear and sharpen                                Sharpen
//   Hermite                                           Hermite
//   cubic                                             Cubic
//   Lanczos                                           Lanczos
//   BSA 2x sharper                     Sai            Sharper
//   BSA and sharpen                    Sai            Sharpen
//   BSA and RCAS                       Sai            RcasSharpen
//   FSR                                Easu           Rcas
//   FSR Heroic                         EasuHeroic     Rcas
//   FSR custom                         EasuCustom     RcasCustom
//
// The first pass of 2xSaI draws a picture of twice the size, that of EASU
// one of the size in the window.
//
// Where they come from. Up to Lanczos they are the game's own. 2xSaI (GPL)
// and AMD's FidelityFX Super Resolution (EASU and RCAS, MIT) are never kept
// in this tree: flake.nix fetches them and the build compiles their text in
// (HOMM3_HAS_2XSAI_GLSL, HOMM3_HAS_FSR1). The three changed by the HD mod's
// author for the game's letters are read from the player's own copy of
// HD_VGL2.dll beside the game.
#ifndef HOMM3_PLATFORM_PROGRAMTEXTS_H
#define HOMM3_PLATFORM_PROGRAMTEXTS_H

#include <string>

namespace platform::window {

enum class Program {
    None,
    Plain,
    Sharper,
    Sharpen,
    Hermite,
    Cubic,
    Lanczos,
    Sai,
    Easu,
    Rcas,
    RcasSharpen,
    EasuHeroic,
    EasuCustom,
    RcasCustom,
};

// A program begins with the #version line and, for the last pass, the
// #defines of the color controls that are not neutral; the texts here
// follow them.
//
// What a program can be told (uniforms):
//   tex01                the texture it reads
//   texSize              its size, the step from one pixel to the next
//   dstSize              the size a first pass would give the whole texture
//   coefs                the strength of the sharpening
//   satHue, in_left, in_right, gamma, out_left, out_right
//                        the color controls (Programs.cpp)
class ProgramTexts {
public:
    // library is the game path of HD_VGL2.dll, or empty.
    explicit ProgramTexts(const std::string& library);

    // The vertex program, the same for all.
    static std::string vertex();
    // Empty if this build or this player's files do not have it.
    std::string fragment(Program program) const;

private:
    std::string m_easuHeroic;
    std::string m_easuCustom;
    std::string m_rcasCustom;
};

}

#endif
