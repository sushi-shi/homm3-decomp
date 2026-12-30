#ifndef HOMM3_SCALERS_H
#define HOMM3_SCALERS_H

#include "fixed_ints.h"
#include "platform.h"

// A picture of 32-bit pixels, 0x00RRGGBB: blue in the lowest byte, the
// top byte without meaning. pitch counts pixels from one row to the next.
struct TPixelPlane {
    u32* bits;
    i32 width;
    i32 height;
    i32 pitch;

    u32* Row(i32 y) const { return bits + y * pitch; }
};

// How a pixel is sharpened after the bilinear pass.
enum ESharpening {
    SHARPEN_NONE,
    // In that pass (ScaleBilinear), against the pixels to its right and
    // below it: a + (2a - right - below) * k, each term rounded down on its
    // own, k = 1/8, 1/4 and 1/2.
    SHARPEN_TERMS_EIGHTH,
    SHARPEN_TERMS_QUARTER,
    SHARPEN_TERMS_HALF,
    // In a pass of its own (SharpenFiveTap), against all four beside it:
    // a + (4a - left - right - up - down) * k, k = 1/5 and 1/4.
    SHARPEN_CROSS_FIFTH,
    SHARPEN_CROSS_QUARTER
};

// The way from one target pixel to the next in 65536ths of a source pixel,
// for a picture scaled from the width or height W to SW.
enum EScaleStep {
    // W * 65536 / SW: the resizable 16-bit window.
    STEP_PLAIN,
    // (W * 65536 + 32768) / SW: the resizable 32-bit window. The last
    // target pixel lies half a source pixel further on than with the other.
    STEP_HALF_PIXEL_MORE
};

// Each function fills the rectangle out of target, which shows all of
// source scaled to target's size, and reads only the source pixels that
// rectangle needs. Pixels beyond the source's right and bottom edges
// repeat the edge.

// Every target pixel takes the source pixel at its own position times
// the source size over the target size, rounded down.
void ScaleNearest(const TPixelPlane& source, const TPixelPlane& target,
                  const RECT& out);

// Bilinear in 16.16 fixed point, aligned at the top-left corners: target
// x samples source x * step; the top 8 bits of the fraction weigh the
// right and lower neighbours, and each product is rounded down on its own,
// as the HD mod's scalers do it. Then the sharpening.
void ScaleBilinear(const TPixelPlane& source, const TPixelPlane& target,
                   const RECT& out, ESharpening sharpening,
                   EScaleStep step = STEP_HALF_PIXEL_MORE);

// One of the SHARPEN_CROSS steps in 16.16 fixed point, clamped, edges
// repeated: from source into target, both of the same size.
void SharpenFiveTap(const TPixelPlane& source, const TPixelPlane& target,
                    const RECT& out, ESharpening sharpening);

// A small picture at a smaller size: source is reduced to all of target.
// Each target pixel is the mean of the 4 x 4 source pixels round its
// place, weighed by the cubic B-spline of their distance across and down;
// pixels beyond the edges repeat the edge.
//
//     weight  1/6 .  2/3  . 1/6        distance  0    2/3
//            .  '  |    |  '  .                  1    1/6
//       ____.______|____|______.____             2    0
//          -2     -1  0  1     2
//
// rgb565: both pictures are RGB565 colours widened with zeros, and the
// target's colours stay so.
void ReduceSoftly(const TPixelPlane& source, const TPixelPlane& target,
                  bool rgb565);

// The pixels of a reduced picture, except those along its edges, sharpened
// in place against their four neighbours: a + strength (4 a - left - right
// - up - down), rounded down. The sum is the HD mod's to the last bit, so
// its small pictures come out the same. With rgb565 it counts in that
// format's steps.
void SharpenInside(const TPixelPlane& picture, double strength, bool rgb565);

// 2xSaI, Derek Liauw Kie Fa's enlargement to twice the size, as the HD
// edition's "BSA" filters (Graphics.GDI.Scaling 4 and 5) have it. Each
// source pixel A of the rectangle blocks (in source pixels) becomes a
// 2 x 2 block of target, a picture twice the source's size. The block
// keeps A and makes the other three from A's neighbours, by which of them
// count as one colour; pixels beyond the edges repeat the edge.
//
//     I E F J
//     G A B K         +---+---+
//     H C D L  ---->  | A | . |
//     M N O P         +---+---+
//                     | . | . |
//                     +---+---+
//
// Two colours count as one when their lengths (MakeColorLengths) differ
// by about 15 of 255 or less, whatever their hues; averages of two or four
// colours shift each channel's own bits out before adding.
//
// 2xSaI is GPL and never kept in this tree: the build compiles it in from
// flake.nix (HOMM3_HAS_2XSAI). Have2xSaI says whether it did; the filters
// that need it fall back to the bilinear ones without it.
bool Have2xSaI();
void Scale2xSaI(const TPixelPlane& source, const TPixelPlane& target,
                const RECT& blocks);

// One of the functions above with its pictures: the rows of out can be
// filled in any order and by any thread, with the same result.
struct TScalePass {
    enum EKernel {
        KERNEL_NEAREST,
        KERNEL_BILINEAR,
        KERNEL_FIVE_TAP,
        // out is in source pixels.
        KERNEL_2XSAI,
        // target is the colour length table seen as a picture of 4096 x
        // 4096: each entry the length of the colour of its own index.
        KERNEL_COLOR_LENGTHS
    };
    EKernel kernel;
    TPixelPlane source;
    TPixelPlane target;
    ESharpening sharpening;
    EScaleStep step;

    void Run(const RECT& out) const;
};

// Threads that share the rows of a pass. The thread that calls Run takes
// the last band of rows itself and returns when every band is done, so
// one pass can read what the pass before it wrote.
//
//   out  +----------------+
//        | band 1         |  worker 1
//        +----------------+
//        | band 2         |  worker 2
//        +----------------+
//        | band 3         |  the calling thread
//        +----------------+
class TScalerThreads {
public:
    // The most Graphics.Threads can ask for, the calling thread among them.
    enum { MAX_THREADS = 16 };
    TScalerThreads();
    ~TScalerThreads();

    // threads counts the calling one; 1 or less starts no worker.
    void Start(i32 threads);
    void Stop();
    i32 Threads() const { return m_workers + 1; }

    // A band has at least minimumRows rows, so a short rectangle uses
    // fewer threads.
    void Run(const TScalePass& pass, const RECT& out, i32 minimumRows);

private:
    struct TWorker {
        TScalerThreads* owner;
        HANDLE thread;
        // Set by Run when band holds work, and by Stop.
        HANDLE start;
        // Set by the worker when its band is done.
        HANDLE done;
        RECT band;
    };
    static unsigned __stdcall WorkerMain(void* worker);

    enum { MAX_WORKERS = MAX_THREADS - 1 };
    TWorker m_worker[MAX_WORKERS];
    i32 m_workers;
    const TScalePass* m_pass;
    volatile bool m_stopping;
};

// The length of every 24-bit colour for 2xSaI's colour test, made once
// with the threads given: 64 MB. The colour's luma Y and its two colour
// differences are weighed as xBRZ weighs differences of colours (ITU-R
// BT.2020: Y = 0.2627 R + 0.678 G + 0.0593 B; B - Y and R - Y halved over
// 1 - 0.0593 and 1 - 0.2627), and the length of that vector times 394758
// is cut to an integer. False when the memory cannot be had.
bool MakeColorLengths(TScalerThreads& threads);

#endif
