#ifndef HOMM3_HZKFONT_H
#define HOMM3_HZKFONT_H

// Each lead byte selects a row of 94 glyphs. The second byte selects
// the column. Both code ranges begin at 0xa1.
class CHZFont {
public:
    CHZFont(char* filename, unsigned width, unsigned height);
    virtual ~CHZFont();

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
