#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Public Victor vertical region flip. Paired rows go through a temporary so
// source and destination may be the same image. Monochrome regions use two
// bit-range temporaries to preserve neighboring pixels. Each loop steps all
// four row pointers after every copied pair, including the last; the
// pointers are not read again. The header snapshots exist only for the
// depth check, destination first.
int __stdcall flipimage(imgdes* source, imgdes* destination)
{
    int status = victorValidateBitmap(source);
    if (!status) {
        status = victorValidateBitmap(destination);
        if (!status) {
            BITMAPINFOHEADER* destinationHeader = destination->bmh;
            BITMAPINFOHEADER* sourceHeader = source->bmh;
            if (sourceHeader->biBitCount != destinationHeader->biBitCount)
                return victorUnsupportedBitDepth;
            unsigned int width, height;
            victorMinimumDimensions(source, destination, &height, &width);
            unsigned int rowBytes, allocationBytes;
            if (source->bmh->biBitCount == victorMonochrome) {
                rowBytes = (width + 7) >> 3;
                allocationBytes = rowBytes * 2 + 8;
            } else {
                rowBytes = (source->bmh->biBitCount >> 3) * width;
                allocationBytes = rowBytes;
            }
            unsigned char* temporary = static_cast<unsigned char*>(calloc(allocationBytes, 1));
            if (!temporary) {
                status = -14;
            } else {
                unsigned int rows = (height + 1) >> 1;
                unsigned short depth = source->bmh->biBitCount;
                int sourceBitOffset = depth * source->stx;
                unsigned int sourceOffset = (source->bmh->biHeight - source->sty - 1)
                * source->buffwidth + sourceBitOffset / 8;
                unsigned char* sourceTop = source->ibuff + sourceOffset;
                unsigned char* sourceBottom = source->ibuff + sourceOffset
                - (height - 1) * source->buffwidth;
                unsigned int destinationStride = destination->buffwidth;
                int destinationBitOffset = destination->bmh->biBitCount * destination->stx;
                unsigned int destinationOffset = (destination->bmh->biHeight - destination->sty - 1)
                * destinationStride + destinationBitOffset / 8;
                unsigned char* destinationTop = destination->ibuff + destinationOffset;
                unsigned char* destinationBottom = destination->ibuff + destinationOffset
                - (height - 1) * destinationStride;
                if (depth >= victorIndexedColor) {
                    while (rows--) {
                        memcpy(temporary, sourceTop, rowBytes);
                        memcpy(destinationTop, sourceBottom, rowBytes);
                        memcpy(destinationBottom, temporary, rowBytes);
                        sourceTop -= source->buffwidth;
                        destinationTop -= destination->buffwidth;
                        sourceBottom += source->buffwidth;
                        destinationBottom += destination->buffwidth;
                    }
                } else {
                    unsigned char* secondTemporary = temporary + rowBytes + 4;
                    while (rows--) {
                        victorExtractBits(temporary, sourceBottom, source->stx, width);
                        victorExtractBits(secondTemporary, sourceTop, source->stx, width);
                        victorInsertBits(destinationTop, temporary, destination->stx, width);
                        victorInsertBits(destinationBottom, secondTemporary, destination->stx, width);
                        sourceTop -= source->buffwidth;
                        destinationTop -= destination->buffwidth;
                        sourceBottom += source->buffwidth;
                        destinationBottom += destination->buffwidth;
                    }
                }
                free(temporary);
            }
        }
    }
    return status;
}
