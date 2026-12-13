#ifndef HOMM3_HZKFONT_H
#define HOMM3_HZKFONT_H

// Simplified Chinese SoD stores 94 glyphs per row of character codes.
// The second byte selects the column. Each bitmap row uses whole bytes.
class HzkFont {
public:
    HzkFont(const char* filename, unsigned width, unsigned height);
    virtual ~HzkFont();

    const unsigned char* glyph(const unsigned char* code) const
    {
        return m_data + ((code[0] - 0xa1) * 94 + code[1] - 0xa1)
                        * ((m_width + 7) / 8) * m_height;
    }

private:
    unsigned char* m_data;
    unsigned m_width;
    unsigned m_height;
};

#endif /* HOMM3_HZKFONT_H */
