// Victor vertical flip.
//
// Evidence: The DOS library also keeps this in FLIP.C.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Exchange the top and bottom rows, working inward. Save the top
// row first so the flip can be done in place. For a one-bit image,
// save both rows to preserve the bits on either side of the region.
VA(0x00603b20, 0x2d2)  // anchor-caller PCX importers + paired row/bit helper calls
OD_ADDRESS(0x00733310, 0x2d2)
int _export WINAPI flipimage(imgdes* srcimg, imgdes* desimg)
{
    int status = checkrange1_(srcimg);
    if (!status) {
        status = checkrange1_(desimg);
        if (!status) {
            BITMAPINFOHEADER* destinationHeader = desimg->bmh;
            BITMAPINFOHEADER* sourceHeader = srcimg->bmh;
            unsigned int width, height;
            unsigned int rowBytes, allocationBytes;
            unsigned char* temporary;
            if (sourceHeader->biBitCount != destinationHeader->biBitCount)
                return BAD_BPP;
            set_rows_cols_(srcimg, desimg, &height, &width);
            if (srcimg->bmh->biBitCount == victorMonochrome) {
                rowBytes = (width + 7) >> 3;
                allocationBytes = rowBytes * 2 + 8;
            } else {
                rowBytes = (srcimg->bmh->biBitCount >> 3) * width;
                allocationBytes = rowBytes;
            }
            temporary = (unsigned char*)calloc(allocationBytes, 1);
            if (!temporary) {
                status = BAD_MEM;
            } else {
                unsigned int rows = (height + 1) >> 1;
                unsigned short depth = srcimg->bmh->biBitCount;
                int sourceBitOffset = depth * srcimg->stx;
                unsigned int sourceOffset = (srcimg->bmh->biHeight - srcimg->sty - 1)
                * srcimg->buffwidth + sourceBitOffset / 8;
                unsigned char* sourceTop = srcimg->ibuff + sourceOffset;
                unsigned char* sourceBottom = srcimg->ibuff + sourceOffset
                - (height - 1) * srcimg->buffwidth;
                unsigned int destinationStride = desimg->buffwidth;
                int destinationBitOffset = desimg->bmh->biBitCount * desimg->stx;
                unsigned int destinationOffset = (desimg->bmh->biHeight - desimg->sty - 1)
                * destinationStride + destinationBitOffset / 8;
                unsigned char* destinationTop = desimg->ibuff + destinationOffset;
                unsigned char* destinationBottom = desimg->ibuff + destinationOffset
                - (height - 1) * destinationStride;
                if (depth >= victorIndexedColor) {
                    while (rows--) {
                        memcpy(temporary, sourceTop, rowBytes);
                        memcpy(destinationTop, sourceBottom, rowBytes);
                        memcpy(destinationBottom, temporary, rowBytes);
                        sourceTop -= srcimg->buffwidth;
                        destinationTop -= desimg->buffwidth;
                        sourceBottom += srcimg->buffwidth;
                        destinationBottom += desimg->buffwidth;
                    }
                } else {
                    unsigned char* secondTemporary = temporary + rowBytes + 4;
                    while (rows--) {
                        Align1bppBits_(temporary, sourceBottom, srcimg->stx, width);
                        Align1bppBits_(secondTemporary, sourceTop, srcimg->stx, width);
                        Store1bppBits_(destinationTop, temporary, desimg->stx, width);
                        Store1bppBits_(destinationBottom, secondTemporary, desimg->stx, width);
                        sourceTop -= srcimg->buffwidth;
                        destinationTop -= desimg->buffwidth;
                        sourceBottom += srcimg->buffwidth;
                        destinationBottom += desimg->buffwidth;
                    }
                }
                free(temporary);
            }
        }
    }
    return status;
}
