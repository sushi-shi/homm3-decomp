#ifndef HOMM3_HDBUTTON_H
#define HOMM3_HDBUTTON_H

#include "fixed_ints.h"
#include "bitmap16.h"
#include "button.h"

// A button of the HD edition's own dialogs: a golden plate of any size with
// a black caption in one of the game's fonts, a light edge under the letters.
// Pressed, the plate darkens inside a black line:
//
//     ##########
//     #++++++++#
//     #+      +#
//     #++++++++#
//     ##########
class THDButton : public button {
public:
    // The edition's captions are texts or, on a close button, the cross of
    // its font of symbols, "1" there.
    enum EFace {
        TEXT_FACE,
        SYMBOL_FACE
    };
    // The heights of the letters in the edition's dialogs, for which the
    // game's middle and small fonts stand. A translation with long words
    // asks for the smaller captions (LC_SmallerFontSize).
    enum {
        CAPTION_HEIGHT = 18,
        SMALLER_CAPTION_HEIGHT = 16,
        SYMBOL_HEIGHT = 19
    };

    // The plate is cut out of its picture, so it is no larger than 422 x 48.
    // The button ends its dialog with its id.
    THDButton(i32 x, i32 y, i32 width, i32 height, i32 id, const char* caption,
              EFace face, i32 captionHeight, i32 hotkey);
    virtual ~THDButton();

    virtual void Draw() const;
    virtual i32 GetRealWidth() const { return width; }
    virtual i32 GetRealHeight() const { return height; }

    // The height of the letters in the language of the edition's texts.
    static i32 CaptionHeight();
    // The player's copy has the plate's picture (GldBtn).
    static bool HasPlate();

private:
    Bitmap16Bit m_up;
    Bitmap16Bit m_down;
};

#endif
