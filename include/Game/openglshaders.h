#ifndef HOMM3_OPENGLSHADERS_H
#define HOMM3_OPENGLSHADERS_H

#include <string>

#include "fixed_ints.h"

// The programs that scale the picture of the OpenGL modes on the graphics
// card. Each pixel of the output asks for its colour with fTex, its place
// in the texture that is read, 0 to 1 across and down its rows. The game's
// picture fills only a part of its texture; what a first pass drew fills
// the texture whole, its last row first.
//
//   filter (Graphics.OpenGL.Scaling)   first pass     last pass
//   0 None, 1 Linear                                  PLAIN
//   2 Linear + Sharpen                                SHARPEN
//   3 Hermite                                         HERMITE
//   4 Cubic                                           CUBIC
//   5 Lanczos                                         LANCZOS
//   6 BSA + Sharpen                    2XSAI          SHARPEN
//   7 BSA + RCAS                       2XSAI          RCAS_SHARPEN
//   8 FSR                              EASU           RCAS
//   9 FSR Heroic                       EASU_HEROIC    RCAS
//   10 Custom                          EASU_CUSTOM    RCAS_CUSTOM
//
// The first pass of 2xSaI draws a picture of twice the size, that of EASU
// one of the size in the window.
//
// Where they come from. Up to LANCZOS they are the game's own. 2xSaI (GPL)
// and AMD's FidelityFX Super Resolution (EASU and RCAS, MIT) are never kept
// in this tree: flake.nix fetches them and the build compiles their text in
// (HOMM3_HAS_2XSAI_GLSL, HOMM3_HAS_FSR1). The three changed by the HD
// edition's author for the game's letters are read from the player's own
// copy of HD_VGL2.dll beside the game.
enum EOpenGlShader {
    OPENGL_SHADER_PLAIN,
    OPENGL_SHADER_SHARPEN,
    OPENGL_SHADER_HERMITE,
    OPENGL_SHADER_CUBIC,
    OPENGL_SHADER_LANCZOS,
    OPENGL_SHADER_2XSAI,
    OPENGL_SHADER_EASU,
    OPENGL_SHADER_RCAS,
    OPENGL_SHADER_RCAS_SHARPEN,
    OPENGL_SHADER_EASU_HEROIC,
    OPENGL_SHADER_EASU_CUSTOM,
    OPENGL_SHADER_RCAS_CUSTOM,
    OPENGL_SHADER_COUNT
};

// The texts of the programs, in GLSL 1.10 to 4.60. A program begins with
// the #version line and, for the last pass, the #defines of the colour
// controls that are not neutral; the texts here follow them.
//
// What a program can be told (uniforms):
//   tex01                the texture it reads
//   texSize              its size, the step from one pixel to the next
//   dstSize              the size a first pass would give the whole texture
//   coefs                the strength of the sharpening
//   satHue, in_left, in_right, gamma, out_left, out_right
//                        the colour controls (openglrenderer.cpp)
class TOpenGlShaderTexts {
public:
    // Read the HD edition's programs. Call on the game's thread; the
    // thread that draws reads the texts afterwards.
    void Load();

    // Whether this build and this player's files have the program.
    bool Has(EOpenGlShader shader) const;
    // The vertex program, the same for all.
    static std::string VertexText();
    std::string FragmentText(EOpenGlShader shader) const;

private:
    std::string m_easuHeroic;
    std::string m_easuCustom;
    std::string m_rcasCustom;
};

#endif
